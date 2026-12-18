// test_late_binding.cpp - [Stability] FixLateBindingIndex (KRN-71, Kernel/LateBindIndex.cpp): the late-binding
// solver with the index must do EXACTLY what the original search does.  Run by run_lb_tests.py, which runs this
// program several times next to OUR Kernel.dll (switch off, on, with [Debug] LoadTimeLog / LateBindingCheck, and
// with the deliberately wrong index of the teeth) and compares the traces.
//
// The world: tagged objects (TObj: sObject, TSector: sSector, TRef: sRefTarget) in the four lists GlobalFind
// searches and in two lists of the test's own, with sub-objects, controllers and render controllers (GlobalFind's
// mode 1 descends into them; a list search, mode 0, does not), many objects sharing an ID (the first one in the
// search order must win), objects whose IDs are set after construction, and pending bindings of every kind:
// to a list and global, with a target slot and without (AddVisibleSector), with Kernel's own callbacks
// (AssignBinding, CloneGeometry, AddVisibleSector: the index keeps itself across them) and with the test's callbacks
// that create objects at a list's head or as sub-objects, delete objects, change IDs, add bindings (with and without
// Bind's single solve, which runs inside the pass) and bind a slot again; a clone that CloneGeometry makes may be
// linked at its list's head.  Between the passes new objects
// arrive (as the next scene file would) and some IDs change.
//
// The trace (stdout): every callback in the order it ran, with the object it got; after every pass every target
// slot, the remaining pending list in order, every object's parent / child links (AssignBinding), the visible
// sectors (AddVisibleSector) and the geometry slots (CloneGeometry).  Objects are named by tag, never by address.
//
// Environment (read by SH3_StabilitySwitch below, which Kernel.dll asks at its initialisation):
//   LB_INDEX=1   [Stability] FixLateBindingIndex on (Enabled is always 1)
//   LB_TEETH=1   SetBindTestOrder(1): the index keeps the LAST object of an ID (the test must then differ)
//   LB_SEED=n    the world's seed (default 1)
//   LB_SCALE=n   the world's size (default 4)
// [Debug] LoadTimeLog / LateBindingCheck come from communitypatches.ini next to this program (run_lb_tests.py).
//
// Usage: test_late_binding.exe   exit status 0 = the program ran (the comparison is run_lb_tests.py's)
#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Kernel.h"
#include "LoadTimes.h"

static int EnvInt(const char *name, int def)
{
    char v[32];
    DWORD n = GetEnvironmentVariableA(name, v, sizeof(v));
    return n && n < sizeof(v) ? atoi(v) : def;
}

// a DLL's Stability.h asks the exe for these (GetProcAddress of the main module): this program is that exe
extern "C" __declspec(dllexport) int __cdecl SH3_StabilityEnabled(void) { return 1; }
extern "C" __declspec(dllexport) int __cdecl SH3_StabilitySwitch(const char *name, int def)
{
    if (!strcmp(name, "FixLateBindingIndex"))
        return EnvInt("LB_INDEX", 0);
    return def;
}

// ------------------------------------------------------------------ the trace
static char *s_trace;
static size_t s_n, s_cap;
static void T(const char *fmt, ...)
{
    char line[512];
    va_list a;
    va_start(a, fmt);
    int n = _vsnprintf(line, sizeof(line) - 1, fmt, a);
    va_end(a);
    if (n < 0)
        n = sizeof(line) - 1;
    line[n] = 0;
    if (s_n + n + 2 > s_cap) {
        s_cap = (s_cap + n + 2) * 2;
        s_trace = (char *)realloc(s_trace, s_cap);
    }
    memcpy(s_trace + s_n, line, n);
    s_n += n;
    s_trace[s_n++] = '\n';
}

// ------------------------------------------------------------------ tags: object -> name, never the address
struct Reg { const void *p; int tag; };
static Reg s_reg[1 << 16];
static int s_nextTag = 1;
static unsigned int RegSlot(const void *p)
{
    unsigned int h = (unsigned int)(size_t)p * 0x9e3779b1u;     // (hash of the address only; never printed)
    return h >> 16;
}
static void Register(const void *p, int tag)
{
    unsigned int s = RegSlot(p);
    while (s_reg[s].p && s_reg[s].p != p)
        s = (s + 1) & 0xffff;
    s_reg[s].p = p;
    s_reg[s].tag = tag;
}
static int TagOf(const void *p)
{
    if (!p)
        return 0;
    for (unsigned int s = RegSlot(p); s_reg[s].p; s = (s + 1) & 0xffff)
        if (s_reg[s].p == p)
            return s_reg[s].tag;
    return -1;      // not ours (or deleted: -2)
}

// ------------------------------------------------------------------ a deterministic generator (not Kernel's)
static unsigned int s_rng = 1;
static unsigned int Rnd(unsigned int n)
{
    s_rng = s_rng * 1103515245u + 12345u;
    return (s_rng >> 8) % n;
}

// ------------------------------------------------------------------ the objects
struct TRef : public sRefTarget
{
    int tag;
    int linkClone;      // Clone (CloneGeometry) links the clone at the head of this object's list
    sRuntimeInstance **home;
    TRef(sRuntimeInstance **list) : sRefTarget(list), tag(s_nextTag++), linkClone(0), home(list) { Register(this, tag); }
    virtual sRuntimeInstance *Clone();
};
struct TObj : public sObject
{
    int tag;
    TObj(sRuntimeInstance **list) : sObject(0, 0, list), tag(s_nextTag++) { Register(this, tag); }
};
struct TSector : public sSector
{
    int tag;
    TSector(sRuntimeInstance **list) : sSector(0, 0, list), tag(s_nextTag++) { Register(this, tag); }
};

sRuntimeInstance *TRef::Clone()
{
    TRef *c = new TRef(linkClone ? home : 0);
    c->ID[0] = ID[0];
    c->ID[1] = linkClone ? ID[1] : ID[1] ^ 0x100;   // a linked clone: the same ID, now first in its list
    T("  clone of %d -> %d%s", tag, c->tag, linkClone ? " (linked)" : "");
    return c;
}

// sBind as Kernel lays it out (KernelImpl.h; not in the client view)
struct BindView : public sRuntimeInstance
{
    sRuntimeInstance *owner;
    sRuntimeInstance **target;
    sRuntimeInstance **list;
    intptr_t user;      // (pointer-sized: Bind's user, X3)
    void (__cdecl *callback)(sBind *);
};

static sRuntimeInstance *s_listA, *s_listB;     // the test's own lists (mode 0 searches)

// the lists bindings name; 0 = GlobalFind
static sRuntimeInstance **ListByNo(int k)
{
    switch (k) {
    case 0: return &s_listA;
    case 1: return &s_listB;
    case 2: return (sRuntimeInstance **)&sObject::globallist;
    case 3: return (sRuntimeInstance **)&sGeometry::globallist;
    default: return 0;
    }
}
static const char *ListName(sRuntimeInstance **l)
{
    return l == &s_listA ? "A" : l == &s_listB ? "B" : l == (sRuntimeInstance **)&sObject::globallist ? "obj" :
           l == (sRuntimeInstance **)&sGeometry::globallist ? "geo" : l ? "?" : "global";
}

// every object the test made, for picking (deleted ones are cleared)
const int kMaxObj = 20000;
static sRefTarget *s_obj[kMaxObj];
static int s_kind[kMaxObj];         // 0 TRef leaf (deletable), 1 TRef with sub-objects, 2 TObj, 3 TSector
static int s_nObj;

static const unsigned int kPool = 48;      // id0 1..kPool, id1 1..3: many objects share an ID
static void RandomId(unsigned int *id)
{
    id[0] = 0x1000 + 1 + Rnd(kPool);
    id[1] = 1 + Rnd(3);
}
static void Track(sRefTarget *o, int kind)
{
    if (s_nObj < kMaxObj) {
        s_obj[s_nObj] = o;
        s_kind[s_nObj++] = kind;
    }
}
static TRef *NewRef(sRuntimeInstance **list, bool idLater)
{
    TRef *r = new TRef(list);
    if (!idLater)
        RandomId(r->ID);
    Track(r, 0);
    return r;
}
static void SetIdLater(sRuntimeInstance *o)
{
    if (!o->ID[0])
        RandomId(o->ID);
}
// sub-objects (mode 1 only): subObjects, controllers and, for an sObject, renderControllers
static void AddSubs(sRefTarget *o, int depth)
{
    int n = Rnd(4);
    for (int i = 0; i < n; i++) {
        int where = Rnd(3);
        TRef *s = new TRef(0);
        RandomId(s->ID);
        sAutoList **chain = where == 0 ? (sAutoList **)&o->subObjects : where == 1 ? (sAutoList **)&o->controllers :
                            o->IsKindOf(8) ? (sAutoList **)&((sObject *)o)->renderControllers :
                            (sAutoList **)&o->subObjects;
        s->Link(chain);
        if (depth < 2 && Rnd(3) == 0)
            AddSubs(s, depth + 1);
    }
}

static void Populate(int scale)
{
    for (int i = 0; i < 30 * scale; i++) {
        TObj *o = new TObj((sRuntimeInstance **)&sObject::globallist);
        bool later = Rnd(5) == 0;
        if (!later)
            RandomId(o->ID);
        Track(o, 2);
        if (Rnd(2))
            AddSubs(o, 0);
        if (later)
            SetIdLater(o);      // the ID is set after the object is linked (as the scene loader's chunks do)
    }
    for (int i = 0; i < 4 * scale; i++) {
        TSector *s = new TSector((sRuntimeInstance **)&sObject::globallist);
        RandomId(s->ID);
        Track(s, 3);
    }
    for (int i = 0; i < 15 * scale; i++) {
        TRef *g = NewRef((sRuntimeInstance **)&sGeometry::globallist, false);
        g->refcount = Rnd(2);
        g->linkClone = Rnd(4) == 0;
    }
    for (int i = 0; i < 8 * scale; i++) {
        TRef *m = NewRef((sRuntimeInstance **)&sMaterial::globallist, Rnd(4) == 0);
        if (Rnd(2)) {
            AddSubs(m, 0);
            s_kind[s_nObj - 1] = 1;
        }
        SetIdLater(m);
    }
    for (int i = 0; i < 8 * scale; i++)
        NewRef(&sRuntimeInstance::globallist, false);
    for (int i = 0; i < 25 * scale; i++) {
        TRef *a = NewRef(Rnd(2) ? &s_listA : &s_listB, Rnd(6) == 0);
        if (Rnd(3) == 0) {
            AddSubs(a, 0);          // found by GlobalFind? no: the lists A and B are not global; mode 0 skips them
            s_kind[s_nObj - 1] = 1;
        }
        SetIdLater(a);
    }
}

// ------------------------------------------------------------------ bindings
const int kSlots = 4096;
static sRuntimeInstance *s_slot[kSlots];
static int s_nSlot;
static TRef *s_owner[64];
static SH3BindCallback s_assign, s_clone, s_visible;
static int s_nextUser = 1;
static int s_cbBudget;          // callbacks that create / add may not run away

static void Bind1(int kindOfCb, bool solve);

static int SlotNo(sRuntimeInstance **t)
{
    return t >= s_slot && t < s_slot + kSlots ? (int)(t - s_slot) : -1;
}
static void Report(sBind *b0, const char *what)
{
    BindView *b = (BindView *)b0;
    int s = SlotNo(b->target);      // no slot: the pass wrote the object into the binding's target field
    int got = s >= 0 ? TagOf(*b->target) : TagOf((void *)b->target);
    T("cb %s user %d slot %d list %s -> %d", what, (int)b->user, s, ListName(b->list), got);
}
static void __cdecl CbRecord(sBind *b) { Report(b, "record"); }
static void __cdecl CbCreate(sBind *b0)
{
    BindView *b = (BindView *)b0;
    Report(b0, "create");
    if (s_cbBudget <= 0)
        return;
    s_cbBudget--;
    // a new object at the head of a list, with an ID that is likely pending or a duplicate of an existing one
    int k = Rnd(5);
    if (k == 4) {               // a sub-object of an object of the object list (GlobalFind only)
        for (int i = 0; i < s_nObj; i++) {
            int j = (i + Rnd(s_nObj)) % s_nObj;
            if (s_obj[j] && s_kind[j] == 2) {
                TRef *s = new TRef(0);
                s->ID[0] = b->ID[0];
                s->ID[1] = b->ID[1];
                s->Link((sAutoList **)&s_obj[j]->subObjects);
                T("  new sub-object %d of %d", s->tag, ((TObj *)s_obj[j])->tag);
                return;
            }
        }
        return;
    }
    sRuntimeInstance **l = k == 0 ? &s_listA : k == 1 ? &s_listB : k == 2 ? (sRuntimeInstance **)&sGeometry::globallist :
                           &sRuntimeInstance::globallist;
    TRef *r = NewRef(l, false);
    if (Rnd(2)) {
        r->ID[0] = b->ID[0];
        r->ID[1] = b->ID[1];
    }
    T("  new %d in %s", r->tag, ListName(l));
}
static void __cdecl CbDelete(sBind *b)
{
    Report(b, "delete");
    for (int tries = 0; tries < 50; tries++) {
        int j = Rnd(s_nObj);
        if (s_obj[j] && s_kind[j] == 0) {
            TRef *o = (TRef *)s_obj[j];
            bool inSlot = false;
            for (int i = 0; i < s_nSlot && !inSlot; i++)
                inSlot = s_slot[i] == o;
            if (inSlot || o->refcount)
                continue;       // (the test prints the slots; a dangling slot would print a reused address)
            T("  delete %d", o->tag);
            Register(o, -2);
            s_obj[j] = 0;
            delete o;           // ~sAutoList unlinks it
            return;
        }
    }
}
static void __cdecl CbReId(sBind *b)
{
    Report(b, "reid");
    for (int tries = 0; tries < 50; tries++) {
        int j = Rnd(s_nObj);
        if (s_obj[j]) {
            unsigned int old0 = s_obj[j]->ID[0], old1 = s_obj[j]->ID[1];
            RandomId(s_obj[j]->ID);
            T("  reid %d %x:%x -> %x:%x", TagOf(s_obj[j]), old0, old1, s_obj[j]->ID[0], s_obj[j]->ID[1]);
            return;
        }
    }
}
static void __cdecl CbBind(sBind *b)
{
    Report(b, "bind");
    if (s_cbBudget <= 0)
        return;
    s_cbBudget--;
    Bind1(0, false);
    Bind1(Rnd(2) ? 0 : 1, true);    // Bind's single solve inside a pass
}
static void __cdecl CbRebind(sBind *b0)
{
    BindView *b = (BindView *)b0;
    Report(b0, "rebind");
    if (s_cbBudget <= 0 || !s_nSlot)
        return;
    s_cbBudget--;
    // bind an existing slot of the same owner again (Bind finds its sBind in the hash and moves it to the head)
    int s = Rnd(s_nSlot);
    unsigned int id[2];
    RandomId(id);
    T("  rebind slot %d", s);
    b->owner->Bind(id, &s_slot[s], ListByNo(Rnd(5)), false, CbRecord, s_nextUser++);
}
// (No callback runs a full pass: the binding being solved is still pending then, the inner pass would solve and
// delete it and the outer one delete it again, in 1.4b as with the index.  Bind's single solve inside a callback
// is the nesting that exists: CbBind.)

// one binding: the kind of callback (0 record, 1 create, 2 delete, 3 reid, 4 bind, 5 rebind, 6 record,
// 7 AssignBinding, 8 CloneGeometry, 9 AddVisibleSector, 10 none)
static void Bind1(int k, bool solve)
{
    unsigned int id[2];
    RandomId(id);
    if (Rnd(4) == 0)
        id[0] += kPool;         // not there yet: arrives later (or never)
    TRef *owner = s_owner[Rnd(64)];
    int user = s_nextUser++;
    if (k == 7) {               // AssignBinding: the child's parent slot, the object list (sObjects only)
        for (int tries = 0; tries < 50; tries++) {
            int j = Rnd(s_nObj);
            if (s_obj[j] && s_kind[j] == 2 && !((sObject *)s_obj[j])->parent) {
                sObject *child = (sObject *)s_obj[j];
                // (Bind's user is an intptr_t in Kernel's interface; Load.cpp passes the child object in it, so must we)
                child->Bind(id, (sRuntimeInstance **)&child->parent, (sRuntimeInstance **)&sObject::globallist, solve,
                            s_assign, (intptr_t)child);
                return;
            }
        }
        return;
    }
    if (k == 9) {               // AddVisibleSector: no slot, the object list
        for (int tries = 0; tries < 50; tries++) {
            int j = Rnd(s_nObj);
            if (s_obj[j] && s_kind[j] == 3) {
                ((sSector *)s_obj[j])->AddVisibleSectorID(id, solve);
                return;
            }
        }
        return;
    }
    if (s_nSlot >= kSlots)
        return;
    sRuntimeInstance **slot = &s_slot[s_nSlot++];
    if (k == 8) {
        owner->Bind(id, slot, (sRuntimeInstance **)&sGeometry::globallist, solve, s_clone, user);
        return;
    }
    static void (__cdecl *const cbs[])(sBind *) = { CbRecord, CbCreate, CbDelete, CbReId, CbBind, CbRebind, CbRecord };
    void (__cdecl *cb)(sBind *) = k < 7 ? cbs[k] : 0;
    sRuntimeInstance **target = Rnd(8) ? slot : 0;
    sRuntimeInstance **list = ListByNo(Rnd(5));
    owner->Bind(id, target, list, solve, cb, user);
}

static int PickKind()
{
    unsigned int r = Rnd(100);
    return r < 30 ? 0 : r < 36 ? 1 : r < 40 ? 2 : r < 44 ? 3 : r < 48 ? 4 : r < 51 ? 5 : r < 53 ? 6 : r < 70 ? 7 :
           r < 80 ? 8 : r < 88 ? 9 : 10;
}

// ------------------------------------------------------------------ the state after a pass
static void Dump(int pass)
{
    T("== state after pass %d", pass);
    for (int i = 0; i < s_nSlot; i++)
        if (s_slot[i])
            T("slot %d = %d", i, TagOf(s_slot[i]));
    int n = 0;
    for (sBind *p = sRuntimeInstance::bindlist; p; p = (sBind *)((sAutoList *)p)->next, n++) {
        BindView *b = (BindView *)p;
        // AssignBinding's and AddVisibleSector's user is an object (the child, the sector): named by its tag
        bool obj = b->callback == s_assign || b->callback == s_visible;
        int user = obj ? TagOf((const void *)b->user) : (int)b->user;
        T("pending %d: user %s%d owner %d slot %d list %s id %x:%x", n, obj ? "object " : "", user, TagOf(b->owner),
          SlotNo(b->target),
          ListName(b->list), b->ID[0], b->ID[1]);
    }
    for (int i = 0; i < s_nObj; i++) {
        if (!s_obj[i])
            continue;
        if (s_kind[i] >= 2) {
            sObject *o = (sObject *)s_obj[i];
            if (o->parent || o->child)
                T("obj %d parent %d child %d sibling %d", TagOf(o), TagOf(o->parent), TagOf(o->child),
                  TagOf(o->sibling));
        }
        if (s_kind[i] == 3) {
            struct Rec { sSector *sector; Rec *next; };     // sVisSectorRec (KernelImpl_Object.h)
            for (Rec *r = (Rec *)((sSector *)s_obj[i])->visibleSectors; r; r = r->next)
                T("sector %d sees %d", TagOf(s_obj[i]), TagOf(r->sector));
        }
    }
}

int main()
{
    s_rng = (unsigned int)EnvInt("LB_SEED", 1);
    HMODULE k = GetModuleHandleA("Kernel.dll");
    SH3LoadTimesFn fn = k ? (SH3LoadTimesFn)GetProcAddress(k, SH3_LOADTIMES_EXPORT) : 0;
    const SH3LoadTimes *api = fn ? fn() : 0;
    if (!api || api->version != SH3_LOADTIMES_VERSION || !api->BindCallback) {
        printf("FAIL: Kernel.dll has no %s table of version %d\n", SH3_LOADTIMES_EXPORT, SH3_LOADTIMES_VERSION);
        return 2;
    }
    s_assign = api->BindCallback(0);
    s_clone = api->BindCallback(1);
    s_visible = api->BindCallback(2);
    if (!s_assign || !s_clone || !s_visible || api->BindCallback(3)) {
        printf("FAIL: BindCallback\n");
        return 2;
    }
    if (EnvInt("LB_TEETH", 0))
        api->SetBindTestOrder(1);
    if (api->logOn)
        api->LoadBegin("test_late_binding", -1);
    T("log %d check %d", api->logOn, api->bindCheck);

    for (int i = 0; i < 64; i++)
        s_owner[i] = new TRef(0);       // owners: in no list (never found, never deleted)
    Populate(EnvInt("LB_SCALE", 4));
    int pass = 0;
    for (int file = 0; file < 8; file++) {
        // a "scene file": its bindings (some solved at once), then its pass
        int nb = 150 + Rnd(150);
        s_cbBudget = 60;
        for (int i = 0; i < nb; i++)
            Bind1(PickKind(), Rnd(10) == 0);
        T("-- pass %d (file %d)", ++pass, file);
        sRuntimeInstance::SolveLateBindings(false);
        Dump(pass);
        // between the files: new objects (with pending IDs among them) and a few changed IDs
        Populate(1 + file % 3);
        for (int i = 0; i < 10; i++) {
            int j = Rnd(s_nObj);
            if (s_obj[j])
                RandomId(s_obj[j]->ID);
        }
        for (int i = 0; i < 40; i++) {
            unsigned int id[2];
            RandomId(id);
            id[0] += kPool;     // some of the missing IDs appear
            TRef *r = NewRef(Rnd(2) ? &s_listA : (sRuntimeInstance **)&sGeometry::globallist, false);
            r->ID[0] = id[0];
            r->ID[1] = id[1];
        }
    }
    s_cbBudget = 0;
    T("-- final pass");
    sRuntimeInstance::SolveLateBindings(false);
    Dump(++pass);
    if (api->logOn) {
        api->LoadReady();
        api->Frame();
    }
    fwrite(s_trace, 1, s_n, stdout);
    printf("objects %d bindings %d passes %d\n", s_nObj, s_nextUser - 1, pass);
    fflush(stdout);
    ExitProcess(0);     // (no teardown: the test's objects are not all deletable through Kernel's destructors)
}
