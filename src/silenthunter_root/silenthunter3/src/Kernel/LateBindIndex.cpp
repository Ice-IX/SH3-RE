// LateBindIndex.cpp - sRuntimeInstance::SolveLateBindings when [Stability] FixLateBindingIndex (KRN-71) or [Debug]
// LoadTimeLog is on (Runtime.cpp calls KrnSolveLateBindings; docs/stability/LOAD_TIMES.md section 3).
//
// The original pass (Runtime.cpp, 1.4b 0x10018720) looks every pending binding up with a linear search: a list's
// top level (FindBypID, mode 0) or GlobalFind (the object, geometry, material and instance lists with every
// sub-object, mode 1).  It runs at the end of every scene file, and a binding whose object is not loaded yet stays
// pending, so every pass searches the whole world once per pending binding.
//
// The index finds the same object without the search.  Per pass, for each list searched (and once for GlobalFind)
// it walks the objects in EXACTLY the order the search visits them (the same Sweep / SweepSubObjects calls, with a
// collector in place of sStdIDFinder) and keeps, for every ID, the FIRST object met: the one the search returns.
// Its place in that order (the ordinal) also gives the number of objects the search would have visited.
//
// The index is only valid while nothing searched changes.  Within a pass only the bindings' callbacks change the
// world, so after each callback the indexes are dropped (built again at the next lookups), except after the three
// callbacks of Kernel itself that cannot change what is searched:
//   AssignBinding (Load.cpp)      parent->AddChild(child): sObject::AddChild sets child / sibling / parent /
//                                 refcount / the transform; no list, sub-object chain or ID (no class of this
//                                 project overrides AddChild)
//   AddVisibleSector (Object.cpp) a plain sVisSectorRec on the sector's own list (not an sAutoList)
//   CloneGeometry (Load.cpp)      only when it cloned nothing (the clone's constructors may link objects)
// Further rules: a pass called from a callback (nested) and Bind's single solves use the original search; a list
// is indexed only from its third lookup since the last build (its first lookups use the search: a list looked up
// once or twice costs no more than before).  The write of the found pointer into the binding's target is assumed
// not to alias a searched structure (an object's next / ID / sub-object chains): [Debug] LateBindingCheck verifies
// all of this in the game, lookup by lookup.
#include <string.h>
#include "KernelImpl.h"
#include "LoadTimes.h"

void __cdecl AssignBinding(sBind *b);       // Load.cpp
void __cdecl CloneGeometry(sBind *b);       // Load.cpp
void __cdecl AddVisibleSector(sBind *b);    // Object.cpp

namespace
{
// ------------------------------------------------------------------ memory: a private heap (the game's heap sees
// the same allocations with the index on as off)
HANDLE s_heap;
void *LbAlloc(size_t n)
{
    if (!s_heap)
        s_heap = HeapCreate(0, 0, 0);
    return s_heap ? HeapAlloc(s_heap, 0, n) : 0;
}
void LbFree(void *p)
{
    if (p)
        HeapFree(s_heap, 0, p);
}

// ------------------------------------------------------------------ the index
struct Entry
{
    unsigned int id0, id1;
    sRuntimeInstance *obj;          // 0: an empty slot
    unsigned int ordinal;           // the object's place in the search order (0: the first object visited)
};

struct Index
{
    sRuntimeInstance **list;        // the list head of FindBypID (mode 0); 0 for GlobalFind (mode 1)
    bool inUse;                     // a slot of the current pass
    bool built;
    bool failed;                    // no memory: this list is searched
    unsigned int lookups;           // since the last build (or drop)
    unsigned int count;             // objects visited by a search that finds nothing
    Entry *tab;
    unsigned int cap, fill;         // cap: a power of two; at most half full
};

const int kIndexes = 8;             // lists per pass (more: searched)
Index s_ix[kIndexes];
int s_depth;                        // > 0: a pass inside a callback of a pass

inline unsigned int Slot(unsigned int id0, unsigned int id1, unsigned int mask)
{
    unsigned int h = id0 * 0x9e3779b1u ^ (id1 + 0x7f4a7c15u) * 0x85ebca77u;
    return (h ^ h >> 15) & mask;
}

bool Grow(Index *ix)
{
    unsigned int cap = ix->cap ? ix->cap * 2 : 1024;
    Entry *t = (Entry *)LbAlloc(cap * sizeof(Entry));
    if (!t)
        return false;
    memset(t, 0, cap * sizeof(Entry));
    for (unsigned int i = 0; i < ix->cap; i++) {
        Entry &e = ix->tab[i];
        if (!e.obj)
            continue;
        unsigned int s = Slot(e.id0, e.id1, cap - 1);
        while (t[s].obj)
            s = (s + 1) & (cap - 1);
        t[s] = e;
    }
    LbFree(ix->tab);
    ix->tab = t;
    ix->cap = cap;
    return true;
}

// an object visited by the search, in the search's order: the first object with an ID is kept (the search stops
// there).  An object without both IDs is never found by a binding (Bind keeps only IDs with both halves nonzero).
void Add(Index *ix, sRuntimeInstance *o)
{
    unsigned int ordinal = ix->count++;
    if (ix->failed || !o->ID[0] || !o->ID[1])
        return;
    if ((ix->fill + 1) * 2 > ix->cap && !Grow(ix)) {
        ix->failed = true;
        return;
    }
    unsigned int mask = ix->cap - 1;
    unsigned int s = Slot(o->ID[0], o->ID[1], mask);
    for (; ix->tab[s].obj; s = (s + 1) & mask) {
        Entry &e = ix->tab[s];
        if (e.id0 == o->ID[0] && e.id1 == o->ID[1]) {
            if (g_krnLbTestOrder) {     // the test harness's deliberately wrong index: the LAST object wins
                e.obj = o;
                e.ordinal = ordinal;
            }
            return;
        }
    }
    Entry &e = ix->tab[s];
    e.id0 = o->ID[0];
    e.id1 = o->ID[1];
    e.obj = o;
    e.ordinal = ordinal;
    ix->fill++;
}

const Entry *Find(const Index *ix, const unsigned int *id)
{
    unsigned int mask = ix->cap - 1;
    for (unsigned int s = Slot(id[0], id[1], mask); ix->tab[s].obj; s = (s + 1) & mask)
        if (ix->tab[s].id0 == id[0] && ix->tab[s].id1 == id[1])
            return &ix->tab[s];
    return 0;
}

// The search's visitor: sStdIDFinder::Message (Runtime.cpp, 1.4b 0x100187b0) without the comparison; mode 1
// descends into the sub-objects exactly as it does (o->SweepSubObjects with a finder, flags 0).
struct Collector : public sVirtual
{
    Index *ix;
    bool deep;
    virtual int Message(int msg, unsigned int p1, unsigned int p2)
    {
        (void)msg;
        (void)p2;
        sRuntimeInstance *o = (sRuntimeInstance *)p1;   // sAutoList::Sweep passes the object as this dword
        Add(ix, o);
        if (deep)
            o->SweepSubObjects(this, 0);
        return 0;
    }
};

void Build(Index *ix, KrnLbPass &st)
{
    ix->count = 0;
    ix->fill = 0;
    ix->failed = false;
    if (ix->tab)
        memset(ix->tab, 0, ix->cap * sizeof(Entry));
    Collector c;
    c.ix = ix;
    if (ix->list) {                 // FindBypID(id, 0): the list's top level
        c.deep = false;
        if (*ix->list)
            (*ix->list)->Sweep(&c, 0);
    } else {                        // GlobalFind (Object.cpp, 1.4b 0x1000c870): four lists in this order, mode 1
        c.deep = true;
        if (sObject::globallist)
            sObject::globallist->Sweep(&c, 0);
        if (sGeometry::globallist)
            sGeometry::globallist->Sweep(&c, 0);
        if (sMaterial::globallist)
            sMaterial::globallist->Sweep(&c, 0);
        if (sRuntimeInstance::globallist)
            sRuntimeInstance::globallist->Sweep(&c, 0);
    }
    ix->built = !ix->failed;
    st.builds++;
    st.indexed += ix->count;
}

Index *IndexFor(sRuntimeInstance **list)
{
    for (int i = 0; i < kIndexes; i++)
        if (s_ix[i].inUse && s_ix[i].list == list)
            return &s_ix[i];
    for (int i = 0; i < kIndexes; i++)
        if (!s_ix[i].inUse) {
            Index *ix = &s_ix[i];
            ix->inUse = true;
            ix->list = list;
            ix->built = false;
            ix->lookups = 0;
            return ix;
        }
    return 0;
}

// a callback ran: the indexes are dropped (built again from their third lookup on)
void Drop(KrnLbPass &st)
{
    bool any = false;
    for (int i = 0; i < kIndexes; i++) {
        any |= s_ix[i].built;
        s_ix[i].built = false;
        s_ix[i].lookups = 0;
    }
    st.dirty += any;
}

void EndPass()
{
    for (int i = 0; i < kIndexes; i++)
        s_ix[i].inUse = s_ix[i].built = false;
}

inline sRuntimeInstance *Search(sBind *b)
{
    return b->list ? (*b->list)->FindBypID(b->ID, 0) : GlobalFind(b->ID);
}

void Mismatch(sBind *b, const Entry *e, sRuntimeInstance *found)
{
    char line[200];
    _snprintf(line, sizeof(line) - 1, "LateBindingCheck: %s ID %08x %08x: the index gives %p (object %u of the "
              "search order), the search %p", b->list ? "list" : "GlobalFind", b->ID[0], b->ID[1],
              e ? (void *)e->obj : (void *)0, e ? e->ordinal : 0u, (void *)found);
    line[sizeof(line) - 1] = 0;
    KrnLtText(line);
}
}   // namespace

// The pass of Runtime.cpp's SolveLateBindings statement for statement (the same bindings in the same order, the
// same callbacks, the same deletes); only the lookup differs with the index, plus the counters of the log.
void KrnSolveLateBindings(bool once, bool index)
{
    bool useIndex = index && !once && !s_depth;
    bool log = g_krnLtOn != 0;
    bool check = useIndex && g_krnLbCheck;
    unsigned int buildAfter = check ? 1 : 3;
    KrnLbPass st;
    memset(&st, 0, sizeof(st));
    st.once = once;
    st.solver = useIndex;
    st.visitsKnown = useIndex;
    if (log)
        for (sBind *b = sRuntimeInstance::bindlist; b && !once; b = (sBind *)b->next)
            st.pendingIn++;     // (not counted for Bind's single solves: they come by the thousand)
    LONGLONG t0 = log ? LtNow() : 0;
    s_depth++;
    sBind **pp = &sRuntimeInstance::bindlist;
    while (*pp) {
        sBind *b = *pp;
        sRuntimeInstance **t = b->target ? b->target : (sRuntimeInstance **)&b->target;
        if (b->ID[0] && b->ID[1]) {
            Index *ix = useIndex ? IndexFor(b->list) : 0;
            if (ix && !ix->built && !ix->failed && ++ix->lookups >= buildAfter)
                Build(ix, st);
            if (ix && ix->built) {
                const Entry *e = Find(ix, b->ID);
                sRuntimeInstance *r = e ? e->obj : 0;
                st.visits += e ? e->ordinal + 1 : ix->count;
                if (check) {
                    sRuntimeInstance *s = Search(b);
                    if (s != r) {
                        st.mismatches++;
                        Mismatch(b, e, s);
                        r = s;          // the original's result
                    }
                }
                *t = r;
            } else {
                *t = Search(b);
                st.visitsKnown = 0;
            }
            if (b->list) {
                st.listLookups++;
                st.listMisses += !*t;
            } else {
                st.globalLookups++;
                st.globalMisses += !*t;
            }
        }
        if (*t) {
            if (b->callback) {
                void (__cdecl *cb)(sBind *) = b->callback;
                sRuntimeInstance *before = *t;
                cb(b);
                if (useIndex && cb != AssignBinding && cb != AddVisibleSector &&
                    (cb != CloneGeometry || *t != before))
                    Drop(st);
            }
            delete b;
            st.resolved++;
        } else
            pp = (sBind **)&b->next;
        if (once)
            break;
    }
    s_depth--;
    if (useIndex)
        EndPass();
    if (!log)
        return;
    st.ticks = LtNow() - t0;
    for (sBind *b = sRuntimeInstance::bindlist; b && !once; b = (sBind *)b->next)
        st.pendingOut++;
    if (!st.visitsKnown)
        st.visits = 0;
    g_krnLtSceneBind += st.ticks;
    KrnLtBindPass(&st);
}

// LoadTimes.h SH3LoadTimes::BindCallback (the test harness only): Kernel's own late-binding callbacks
SH3BindCallback KrnLbCallback(int which)
{
    return which == 0 ? AssignBinding : which == 1 ? CloneGeometry : which == 2 ? AddVisibleSector : 0;
}
