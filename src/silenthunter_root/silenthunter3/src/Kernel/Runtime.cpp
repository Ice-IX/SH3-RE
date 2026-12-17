// Runtime.cpp - the runtime-class layer of Kernel.dll (real file name unknown; chosen name).
//
// 0x10018110-0x100194ef, between OTLENG_dx.CPP and TEXMGR_dx.CPP.  It opens with the deleting
// destructors of sRuntimeInstance, sRefTarget and sController (their vftables: .rdata
// 0x10056840-0x100568c4), followed by the functions below.  Its dynamic initializers are the
// binding hash table and sAssocTable::GlobalRepository (0x100479e0, 0x10047a30).
#include <stdlib.h>
#include <string.h>
#include "KernelImpl.h"
#include "LoadTimes.h"            // [Debug] LoadTimeLog: every SolveLateBindings call

sRuntimeClass *sRuntimeClass::list = 0;                 // 0x10077678
sBind *sRuntimeInstance::bindlist = 0;                  // 0x1007767c
sRuntimeInstance *sRuntimeInstance::globallist = 0;     // 0x10077680

// pending bindings indexed by {owner, target} (key mode 3); .data 0x100686c4 (vftable, 10, 3),
// allocated by the initializer 0x100479e0
static sHashTable bindhash(10, 3);

// --------------------------------------------------------------------------- sAutoList
// FUNCTION: KERNEL 0x10018270
sAutoList::sAutoList(sAutoList **list)
{
    next = 0;
    Link(list);
}

// FUNCTION: KERNEL 0x100182c0
void sAutoList::Link(sAutoList **list)
{
    if (list) {
        if (*list) {
            next = *list;
            next->pprev = &next;
        } else
            next = 0;
        pprev = list;
        *list = this;
    } else
        pprev = 0;
}

// FUNCTION: KERNEL 0x10018300
void sAutoList::Remove()
{
    if (pprev)
        *pprev = next;
    if (next)
        next->pprev = pprev;
    pprev = 0;
    next = 0;
}

// FUNCTION: KERNEL 0x10018330
sAutoList *sAutoList::Sweep(sVirtual *finder, unsigned int flags)
{
    for (sAutoList *p = this; p; p = p->next) {
        sAutoList *r = (sAutoList *)finder->Message(flags, (unsigned int)p, 0);
        if (r)
            return r;
    }
    return 0;
}

// --------------------------------------------------------------------------- sRuntimeClass
// FUNCTION: KERNEL 0x10018360
sRuntimeClass::sRuntimeClass(char *n, unsigned short v, RuntimeCategory c)
    : sAutoList((sAutoList **)&list)
{
    name = n;
    version = v;
    category = (unsigned short)c;
}

// FUNCTION: KERNEL 0x100183c0
sRuntimeClass *sRuntimeClass::GetRuntimeClass(char *n)
{
    if (!n)
        return 0;
    for (sRuntimeClass *c = list; c; c = (sRuntimeClass *)c->next)
        if (!_strcmpi(c->name, n))
            return c;
    return 0;
}

// FUNCTION: KERNEL 0x10018410
sRuntimeInstance *sRuntimeClass::Create(char *n, sRuntimeInstance **list, unsigned int id0, unsigned int id1)
{
    sRuntimeClass *c = GetRuntimeClass(n);
    if (!c)
        return 0;
    return c->CreateInstance(list, id0, id1);
}

// --------------------------------------------------------------------------- sRuntimeInstance
// FUNCTION: KERNEL 0x10018440
sRuntimeInstance::sRuntimeInstance(sRuntimeInstance **list)
    : sAutoList((sAutoList **)list)
{
    ID[0] = ID[1] = 0;
    bindings = 0;
}

// FUNCTION: KERNEL 0x100184b0
sRuntimeInstance::sRuntimeInstance(sRuntimeInstance &other)
    : sAutoList(0)
{
    ID[0] = other.ID[0];
    ID[1] = (other.ID[1] ^ Random32()) | 1;
    bindings = 0;
}

// FUNCTION: KERNEL 0x10018500
sRuntimeInstance::~sRuntimeInstance()
{
    DeleteBindings();
    delete bindings;
}

// FUNCTION: KERNEL 0x10018550
void sRuntimeInstance::DeleteBindings()
{
    if (!bindhash.table)
        return;
    sRuntimeInstance *e = ((sRuntimeInstance **)bindhash.table)[bindhash.HashFunc((unsigned int)this)];
    while (e) {
        sRuntimeInstance *n = (sRuntimeInstance *)e->next;
        if (*(sRuntimeInstance **)e->ID[0] == this) {
            sBind *b = (sBind *)e->ID[1];
            if (b->target)
                *b->target = 0;
            if (b->callback)
                b->callback(b);
            delete b;
        }
        e = n;
    }
}

// FUNCTION: KERNEL 0x100185c0
void sRuntimeInstance::Bind(unsigned int *id, sRuntimeInstance **target, sRuntimeInstance **list, bool solve,
                            void (__cdecl *callback)(sBind *), int user)
{
    sBind *b;
    sRuntimeInstance *key[2];
    if (!id[0] && !id[1]) {
        *target = 0;
        return;
    }
    key[0] = this;
    key[1] = (sRuntimeInstance *)target;
    if (target && (b = (sBind *)bindhash.Find((unsigned int *)key)) != 0) {
        b->Remove();
        b->Link((sAutoList **)&bindlist);
        if (b->target)
            *b->target = 0;
        if (b->callback)
            b->callback(b);
        b->ID[0] = id[0];
        b->ID[1] = id[1];
    } else
        b = new(__FILE__, __LINE__) sBind(id);
    b->list = list;
    b->callback = callback;
    b->target = target;
    b->user = user;
    b->owner = this;
    if (!b->bindings)
        bindhash.Add((unsigned int *)&b->owner, b);
    if (solve)
        SolveLateBindings(true);
}

static void SolveLateBindingsLogged(bool once);

// FUNCTION: KERNEL 0x10018720
void sRuntimeInstance::SolveLateBindings(bool once)
{
    if (g_krnLtOn) {                // [Debug] LoadTimeLog: the same pass, timed and counted (below)
        SolveLateBindingsLogged(once);
        return;
    }
    sBind **pp = &bindlist;
    while (*pp) {
        sBind *b = *pp;
        sRuntimeInstance **t = b->target ? b->target : (sRuntimeInstance **)&b->target;
        if (b->ID[0] && b->ID[1]) {
            if (b->list)
                *t = (*b->list)->FindBypID(b->ID, 0);
            else
                *t = GlobalFind(b->ID);
        }
        if (*t) {
            if (b->callback)
                b->callback(b);
            delete b;
        } else
            pp = (sBind **)&b->next;
        if (once)
            break;
    }
}

// [Debug] LoadTimeLog (LoadTimes.h): SolveLateBindings with its time and counts for LoadTimes.log.  The pass is the
// original's statement for statement (the same searches in the same order, the same callbacks, the same deletes);
// only counters and two clock reads are added.  The pending counts are taken outside the clock (full passes only).
static void SolveLateBindingsLogged(bool once)
{
    KrnLbPass st;
    memset(&st, 0, sizeof(st));
    st.once = once;
    for (sBind *b = sRuntimeInstance::bindlist; b && !once; b = (sBind *)b->next)
        st.pendingIn++;     // (not counted for Bind's single solves: they come by the thousand)
    LONGLONG t0 = LtNow();
    sBind **pp = &sRuntimeInstance::bindlist;
    while (*pp) {
        sBind *b = *pp;
        sRuntimeInstance **t = b->target ? b->target : (sRuntimeInstance **)&b->target;
        if (b->ID[0] && b->ID[1]) {
            if (b->list) {
                *t = (*b->list)->FindBypID(b->ID, 0);
                st.listLookups++;
                st.listMisses += !*t;
            } else {
                *t = GlobalFind(b->ID);
                st.globalLookups++;
                st.globalMisses += !*t;
            }
        }
        if (*t) {
            if (b->callback)
                b->callback(b);
            delete b;
            st.resolved++;
        } else
            pp = (sBind **)&b->next;
        if (once)
            break;
    }
    st.ticks = LtNow() - t0;
    for (sBind *b = sRuntimeInstance::bindlist; b && !once; b = (sBind *)b->next)
        st.pendingOut++;
    g_krnLtSceneBind += st.ticks;
    KrnLtBindPass(&st);
}

// FUNCTION: KERNEL 0x100187b0
int sStdIDFinder::Message(int msg, unsigned int p1, unsigned int p2)
{
    sRuntimeInstance *o = (sRuntimeInstance *)p1;
    if (id0) {
        if (o->ID[0] == id0) {
            if (!id1)
                goto found;
            if (o->ID[1] == id1)
                goto found;
        }
    } else if (id1) {
        if (mode & 2) {
            if (o->IsKindOf(id1))
                goto found;
        } else if (o->GetClassID() == id1)
            goto found;
    }
    p1 = 0;
found:
    if ((mode & 1) && !p1) {
        sStdIDFinder f(id0, id1, mode);
        return (int)o->SweepSubObjects(&f, 0);
    }
    return p1;
}

// FUNCTION: KERNEL 0x10018850
sRuntimeInstance *sRuntimeInstance::FindByID(unsigned int id0, unsigned int id1, unsigned char mode)
{
    sStdIDFinder f(id0, id1, mode);
    return (sRuntimeInstance *)Sweep(&f, 0);
}

// FUNCTION: KERNEL 0x100188b0
sRuntimeInstance *sRuntimeInstance::FindSubObjectByID(unsigned int id0, unsigned int id1, unsigned char mode)
{
    sStdIDFinder f(id0, id1, mode);
    return (sRuntimeInstance *)SweepSubObjects(&f, 0);
}

// --------------------------------------------------------------------------- sRefTarget
// FUNCTION: KERNEL 0x100188f0
sRefTarget::sRefTarget(sRuntimeInstance **list)
    : sRuntimeInstance(list)
{
    refcount = 0;
    subObjects = 0;
    controllers = 0;
    name = 0;
}

// FUNCTION: KERNEL 0x10018920
sRefTarget::sRefTarget(sRefTarget &other)
    : sRuntimeInstance(other)
{
    sAutoList *tmp;
    refcount = 0;
    subObjects = 0;
    controllers = 0;
    tmp = 0;
    name = other.name ? new(__FILE__, __LINE__) char[strlen(other.name) + 1] : 0;
    if (name)
        strcpy(name, other.name);
    for (sRuntimeInstance *s = other.subObjects; s; s = (sRuntimeInstance *)s->next) {
        sRuntimeInstance *c = s->Clone();
        if (c)
            c->Link(&tmp);
    }
    for (sAutoList *c = tmp; c; c = tmp) {
        c->Remove();
        c->Link((sAutoList **)&subObjects);
    }
    // tmp is 0 again here: 1.4b does not reset it (no store before the second loop)
    for (sController *k = other.controllers; k; k = (sController *)k->next) {
        sController *c = (sController *)k->Clone();
        if (c) {
            c->Link(&tmp);
            c->refcount++;
        }
    }
    for (sAutoList *c = tmp; c; c = tmp) {
        c->Remove();
        c->Link((sAutoList **)&controllers);
    }
}

// FUNCTION: KERNEL 0x10018b50
sRefTarget::~sRefTarget()
{
    EngFree(name);
    while (subObjects) {
        sRuntimeInstance *s = subObjects;
        s->Remove();
        if (s->IsKindOf(5))
            ((sRefTarget *)s)->DeleteMe();
        else
            delete s;
    }
    DeleteList((sRefTarget **)&controllers);
}

// FUNCTION: KERNEL 0x10018c50
void sRefTarget::DeleteList(sRefTarget **list)
{
    while (*list) {
        sRefTarget *t = *list;
        t->Remove();
        t->DeleteMe();
    }
}

// FUNCTION: KERNEL 0x10018c90
void sRefTarget::DeleteCtlList(sController **list)
{
    sController *c;
    for (c = *list; c; c = (sController *)c->next)
        if (c->refcount > 1)
            c->Assign(0, 0, 0);
    while (*list) {
        c = *list;
        c->Remove();
        c->DeleteMe();
    }
}

// FUNCTION: KERNEL 0x10018cf0
void sRefTarget::Action(float dt)
{
    sController *c = controllers;
    while (c) {
        sController *n = (sController *)c->next;
        if (c->running)
            c->Action(dt);
        c = n;
    }
}

// FUNCTION: KERNEL 0x10018d20
sAutoList *sRefTarget::SweepSubObjects(sVirtual *finder, unsigned int flags)
{
    sAutoList *r = controllers->Sweep(finder, flags);
    if (r)
        return r;
    return subObjects->Sweep(finder, flags);
}

// FUNCTION: KERNEL 0x10018d80
sRefTarget *sRefTarget::FindByName(char *n)
{
    sStdNameFinder f(n);
    return (sRefTarget *)Sweep(&f, 0);
}

// --------------------------------------------------------------------------- sController
// FUNCTION: KERNEL 0x10018dd0
sController::sController(sRuntimeInstance **list)
    : sRefTarget(list)
{
    self = 0;
    running = false;
    target = 0;
    changedFlag = 0;
    enableFlag = 0;
    speed = 1.0f;
}

// FUNCTION: KERNEL 0x10018e10
sController::sController(sController &other)
    : sRefTarget(other)
{
    self = other.self == &other ? this : 0;
    running = other.running;
    target = 0;
    speed = other.speed;
    changedFlag = 0;
    enableFlag = 0;
}

// --------------------------------------------------------------------------- sHashTable
// FUNCTION: KERNEL 0x10018e60
sHashTable::sHashTable(int b, int mode)
{
    if (b >= 20)
        b = 20;
    keyMode = mode;
    bits = b;
    table = new(__FILE__, __LINE__) sRuntimeInstance *[1 << b];
    memset(table, 0, 4 << bits);
}

// FUNCTION: KERNEL 0x10018ee0
void sHashTable::Clean()
{
    int n = 1 << bits;
    for (int i = 0; i < n; i++)
        while (((sRuntimeInstance **)table)[i]) {
            ((sRuntimeInstance *)((sRuntimeInstance **)table)[i]->ID[1])->bindings = 0;
            delete ((sRuntimeInstance **)table)[i];
        }
}

// FUNCTION: KERNEL 0x10018f30
void sHashTable::Add(unsigned int *id, sRuntimeInstance *inst)
{
    sRuntimeInstance *e = new(__FILE__, __LINE__) sRuntimeInstance((sRuntimeInstance **)table + HashFunc(*id));
    if (keyMode == 3)
        e->ID[0] = (unsigned int)id;
    switch (keyMode) {
    case 1:
        e->ID[1] = id[1];
    case 0:
        e->ID[0] = id[0];
        break;
    case 2:
        e->ID[0] = id[0];
    case 3:
        e->ID[1] = (unsigned int)inst;
        if (inst) {
            delete inst->bindings;
            inst->bindings = (sBind *)e;
        }
        break;
    }
}

// FUNCTION: KERNEL 0x10018fe0
sRuntimeInstance *sHashTable::Find(unsigned int *id)
{
    sRuntimeInstance *e = ((sRuntimeInstance **)table)[HashFunc(*id)];
    switch (keyMode) {
    case 0:
        return e->FindByID(id[0], 0, 0);
    case 1:
        return e->FindByID(id[0], id[1], 0);
    case 2:
        e = e->FindByID(id[0], 0, 0);
        break;
    case 3:
        for (; e; e = (sRuntimeInstance *)e->next)
            if (((unsigned int *)e->ID[0])[0] == id[0] && ((unsigned int *)e->ID[0])[1] == id[1])
                break;
        break;
    }
    if (e)
        return (sRuntimeInstance *)e->ID[1];
    return 0;
}

// --------------------------------------------------------------------------- sAutoPointer
// FUNCTION: KERNEL 0x10019080
sAutoPointer::sAutoPointer()
{
    bindings = 0;
    ref = (sRefTarget **)&bindings;
}

// FUNCTION: KERNEL 0x100190b0
void sAutoPointer::Assign(sRefTarget *t, void **slot, sVirtual *notify, unsigned int msg)
{
    Remove();
    if (t)
        Link((sAutoList **)&t->subObjects);
    ID[0] = (unsigned int)notify;
    ID[1] = msg;
    if (!slot)
        slot = (void **)&bindings;
    ref = (sRefTarget **)slot;
    *slot = t;
}

// FUNCTION: KERNEL 0x10019140
void sAutoPointer::DeleteMe()
{
    *ref = 0;
    if (pprev) {
        ID[0] = 0;
        return;
    }
    if (ID[0])
        ((sVirtual *)ID[0])->Message(ID[1], 0, 0);
}

// --------------------------------------------------------------------------- sAssocTable
// Get/Set/Remove hash the key byte-wise; the inline Hash() (same value) is a shift-xor chain
#define KEYHASH(k) ((unsigned char)((k) >> 24 ^ (k) >> 16 ^ (k) >> 8 ^ (k)))

sAssocTable sAssocTable::GlobalRepository;

// FUNCTION: KERNEL 0x10019170
sAssocTable::~sAssocTable()
{
    for (int i = 0; i < 256; i++) {
        for (unsigned int j = 0; j < bucket[i].count; j++)
            DeleteVirtual(&bucket[i].data[j].value);
        EngFree(bucket[i].data);
    }
}

// FUNCTION: KERNEL 0x10019250
void sAssocTable::DeleteVirtual(unsigned int *v)
{
    if (v[-1] & 0x80000000) {
        if (((sVirtual *)*v)->IsKindOf(5))
            ((sRefTarget *)*v)->DeleteMe();
        else
            delete (sVirtual *)*v;
    }
}

// FUNCTION: KERNEL 0x10019290
unsigned int *sAssocTable::Get(unsigned int k)
{
    unsigned int hi = bucket[KEYHASH(k)].count;
    Entry *d = bucket[KEYHASH(k)].data;
    pos = 0;
    while (pos != hi) {
        unsigned int mid = (pos + hi) >> 1;
        if (d[mid].key < k)
            pos = mid + 1;
        else if (d[mid].key > k)
            hi = mid;
        else
            return &d[mid].value;
    }
    return 0;
}

// FUNCTION: KERNEL 0x10019310
void sAssocTable::Set(unsigned int k, unsigned int v)
{
    unsigned int *p = Get(k);
    if (p) {
        DeleteVirtual(p);
        *p = v;
        return;
    }
    unsigned int h = KEYHASH(k);
    if (bucket[h].capacity == bucket[h].count) {
        Entry *old = bucket[h].data;
        bucket[h].capacity += 16;
        bucket[h].data = new(__FILE__, __LINE__) Entry[bucket[h].capacity];
        memcpy(bucket[h].data, old, bucket[h].count * sizeof(Entry));
        delete[] old;
    }
    memmove(&bucket[h].data[pos + 1], &bucket[h].data[pos], (bucket[h].count++ - pos) * sizeof(Entry));
    bucket[h].data[pos].key = k;
    bucket[h].data[pos].value = v;
}

// FUNCTION: KERNEL 0x10019450
void sAssocTable::Remove(unsigned int k)
{
    unsigned int *p = Get(k);
    if (p) {
        unsigned int h = KEYHASH(k);
        DeleteVirtual(p);
        Entry *e = (Entry *)((char *)p - offsetof(Entry, value));     // Get returns &entry->value
        memcpy(e, e + 1, (char *)&bucket[h].data[bucket[h].count--] - (char *)(e + 1));
    }
}

// Deleting destructors this object opens with (bound by name; see the file head):
// FUNCTION: KERNEL 0x10018110 sRuntimeInstance::`vector deleting destructor'
// FUNCTION: KERNEL 0x100181b0 sRefTarget::`vector deleting destructor'
// FUNCTION: KERNEL 0x10018210 sController::`vector deleting destructor'
