// KGun.cpp - wpn_KGun, the K-gun depth charge thrower (our file name; the runtime class name
// "wpn_KGun" and its description "KGunCtrl Render Controller." are attested).  TU 11 of the map
// in re/docs/sh3sim.md: 0x10010220-0x10010d9f.  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: a K-gun (or Y-gun) side thrower of an escort.  The ship's AI
// asks for charges thrown to a distance; the thrower picks the nearest entry of its "ranges" list
// and throws each charge at 45 degrees with the speed for that vacuum range (v = sqrt(range * g)),
// forward/up in the thrower's frame, plus the ship's own motion and a random tumble; after each
// throw it reloads for "reload_time" seconds (slower with a crew factor *m_pA8 < 1).  It does not
// work under water or with the mount value *m_pA4 >= 0.6 (by its use, damaged).  In multiplayer
// each throw is sent (message 0x976) with the charge's velocity and depth.
#include "SimAttached.h"
#include "../property/property.h"
#include "Amun.h"
#include "SimUnit.h"
#include "SimSer.h"
#include "SimMath.h"
#include <math.h>

#define KGUN_CLASSID            0x3EB22BBC

// The net side (0x84 bytes, vftable 0x10035b40).
SIM_WEAPON_NET(CSimKGunNet, 0x2DD7CB05)

// A record (8 bytes).   // FITTED
struct SKGunRec
{
    int m_n0, m_n4;
};

// vftable 0x10035a48 (27 slots), 0xec bytes.
// A copy of a block (0 for none or an empty one).   // FITTED
inline void *SimDupBlock(const void *src, unsigned int size)
{
    if (src && size) {
        void *p = EngAlloc(size, 0, 0);
        memcpy(p, src, size);
        return p;
    }
    return 0;
}

class wpn_KGun : public CSimAttached
{
public:
    char     *m_pAC;                        // +0xAC  owned by the original instance; "Barrel" name, then the arbor/charge object
    int       m_nB0;                        // +0xB0  "fire_effect" prototype
    int       m_nRecs;                      // +0xB4  "ammo_storage": (amun_DepthCharge prototype, charges left)
    SKGunRec *m_pRecs;                      // +0xB8  owned
    int       m_nItems;                     // +0xBC  "ranges" count
    int      *m_pItems;                     // +0xC0  owned; the throw ranges (floats, m)
    SSimAutoList m_List;                    // +0xC4  in the ship's list of K-guns (unit + 0x334)
    float     m_fD4;                        // +0xD4  20: the detonation depth set (m, at least 20)
    float     m_fD8, m_fDC, m_fE0;          // +0xD8  throw speed (m/s); (int) charges still to throw; (int) the record thrown
    float     m_fE4;                        // +0xE4  15: "reload_time" (s)
    int       m_nE8;                        // +0xE8  (float) the reload countdown

    __declspec(noinline) wpn_KGun(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)   // FITTED noinline (out of line in the original: this in edx)
    {
        m_pAC = 0;
        m_nB0 = 0;
        m_nRecs = 0;
        m_pRecs = 0;
        m_nItems = 0;
        m_pItems = 0;
        m_fD8 = 0;
        m_fDC = m_fE0 = 0;
        m_nE8 = 0;
        m_fD4 = 20.0f;
        m_fE4 = 15.0f;
    }
    wpn_KGun(wpn_KGun &other) : CSimAttached(other)
    {
        m_pAC = other.m_pAC;
        m_nB0 = other.m_nB0;
        m_nRecs = other.m_nRecs;
        m_pRecs = (SKGunRec *)SimDupBlock(other.m_pRecs, m_nRecs * 8);
        m_nItems = other.m_nItems;
        m_pItems = (int *)SimDupBlock(other.m_pItems, m_nItems * 4);
        m_fD4 = other.m_fD4;
        m_fD8 = 0;
        m_fDC = m_fE0 = 0;
        m_fE4 = other.m_fE4;
        m_nE8 = 0;
    }
    virtual ~wpn_KGun()
    {
        if (m_pRoot == this) {
            if (m_pAC)
                EngFree(m_pAC);
        }
        DeleteBindings();
        if (m_pRecs)
            EngFree(m_pRecs);
        if (m_pItems)
            EngFree(m_pItems);
    }
    virtual unsigned int GetClassID() { return KGUN_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == KGUN_CLASSID || CSimAttached::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new wpn_KGun(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10010810
    virtual int Init();                                                    // 0x10010860
    virtual void Update(float dt);                                         // 0x10010a60
    virtual void CreateNet();                                              // 0x10010820
    virtual void Fire(int, int, float, float);                                // 26 0x100108f0
};

class wpn_KGunClass : public CRuntimeProps
{
public:
    __declspec(noinline) wpn_KGunClass();      // 0x10010310 (FITTED noinline: out of line in the original)
    virtual unsigned int GetClassID() { return KGUN_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new wpn_KGun(list, (sObject *)id0);
    }
};

static wpn_KGunClass s_KGunClass;

// FUNCTION: SH3SIM 0x10010220 CSimKGunNet::GetClassID
// FUNCTION: SH3SIM 0x10010230 CSimKGunNet::IsKindOf
// FUNCTION: SH3SIM 0x10010260 wpn_KGun::IsKindOf
// FUNCTION: SH3SIM 0x100102a0 wpn_KGun::Clone
// FUNCTION: SH3SIM 0x100102d0 wpn_KGun::GetClassID
// FUNCTION: SH3SIM 0x100102e0 wpn_KGunClass::CreateInstance
// FUNCTION: SH3SIM 0x100105a0 ??0wpn_KGun@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x10010640 ??_Gwpn_KGun@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10010660 ??0wpn_KGun@@QAE@AAV0@@Z
// FUNCTION: SH3SIM 0x10010780 ??1wpn_KGun@@UAE@XZ

// FUNCTION: SH3SIM 0x10010310
wpn_KGunClass::wpn_KGunClass()
{
    ExportClass("wpn_KGun", "KGunCtrl Render Controller.", (RuntimeCategory)1001,
        new CAllocStrProp("Barrel", "Visual barrel object.", (char **)offsetof(wpn_KGun, m_pAC),
        new CListProp("ammo_storage", "The k-gun's ammo storage.", (void *)offsetof(wpn_KGun, m_pRecs), (void *)offsetof(wpn_KGun, m_nRecs), 8,
            new CGroupProp("", "", 0,
                new CInstanceProp("type", "object->amun_DepthCharge", "The depth charge's type.", 0,
                    (sRuntimeInstance **)sObject::globallist, 0, 0,
                new CCopyProp("amount", "int", "The shells amount of this type", (void *)0x4, 4,0)),0),
        new CListProp("ranges", "The k-gun's ranges [m].", (void *)offsetof(wpn_KGun, m_pItems), (void *)offsetof(wpn_KGun, m_nItems), 4,
            new CCopyProp("range", "float", "[m].", 0, 4,0),
        new CCopyProp("reload_time", "float", "Time to reload a depth charge [s].", (void *)offsetof(wpn_KGun, m_fE4), 4,
        new CInstanceProp("fire_effect", "object", "The k-gun's fire effect.", (void *)offsetof(wpn_KGun, m_nB0),
            (sRuntimeInstance **)sObject::globallist, 0, 0,0))))));
}
ENG_ASSERT_OFFSET(wpn_KGun, m_pAC, 0xac);
ENG_ASSERT_OFFSET(wpn_KGun, m_pRecs, 0xb8);
ENG_ASSERT_OFFSET(wpn_KGun, m_nRecs, 0xb4);
ENG_ASSERT_OFFSET(wpn_KGun, m_pItems, 0xc0);
ENG_ASSERT_OFFSET(wpn_KGun, m_nItems, 0xbc);
ENG_ASSERT_OFFSET(wpn_KGun, m_fE4, 0xe4);
ENG_ASSERT_OFFSET(wpn_KGun, m_nB0, 0xb0);
#include "../Stability/Stability.h"   // (after the class ctor: an include before it changes that ctor's stack slots)
// FUNCTION: SH3SIM 0x10010810
sRuntimeClass *wpn_KGun::GetRuntimeClass()
{
    return &s_KGunClass;
}

// FUNCTION: SH3SIM 0x10010820
void wpn_KGun::CreateNet()
{
    new CSimKGunNet(this);
}

// SimFindByName behind the original's inline null tests (our name, as Cannon.cpp).
__forceinline sObject *SimFindNamed(sObject *obj, char *name)
{
    if (obj && name && *name)
        return SimFindByName(obj, name);
    return 0;
}

// FUNCTION: SH3SIM 0x10010860
int wpn_KGun::Init()
{
    if (CSimController::Init())
        return 1;
    Bind();
    sObject *o = SimFindNamed((sObject *)target, m_pAC);
    m_pAC = (char *)o;
    if (!o)
        return 1;
    STAB_DO(if (o->geometry) *(float *)((char *)o->geometry + 0xA8) = 1.0f) STAB_ORIG(*(float *)((char *)o->geometry + 0xA8) = 1.0f)   // SIM-115: no geometry
    if (!FindController(0, 0x2DD99997, 0))
        return 1;
    m_List.m_nC = (int)this;
    m_List.Link((sAutoList **)((char *)m_Link.m_pTarget + 0x334));
    return 0;
}

// Throw n charges of record rec at the range table entry nearest to dist (not under water, not
// with the mount damaged): the throw speed for that range, the charges' depth (at least 20).
// FUNCTION: SH3SIM 0x100108f0
void wpn_KGun::Fire(int rec, int n, float depth, float dist)
{
    if (((sObject *)target)->world.t[1] < 0)
        return;
    if (*m_pA4 >= 0.6f)
        return;
    if (rec < 0 || rec >= m_nRecs)
        return;
    int cnt = m_nItems;
    if (!cnt)
        return;
#define KGUN_R(k) (((float *)m_pItems)[k])
    int j;
    for (j = 0; j < m_nItems && dist > KGUN_R(j); j++)
        ;
    float r;
    if (j == 0)
        r = KGUN_R(0);
    else if (j == cnt)
        r = KGUN_R(cnt - 1);
    else
        r = KGUN_R(j) - dist < dist - KGUN_R(j - 1) ? KGUN_R(j) : KGUN_R(j - 1);
#undef KGUN_R
    if (r == 0)
        return;
    if ((m_fD8 = (float)sqrt(r * 9.8100004f)) == 0)
        return;
    *(int *)&m_fE0 = rec;
    int max = m_pRecs[rec].m_n4;
    *(int *)&m_fDC = n < 0 ? 0 : n > max ? max : n;
    m_fD4 = depth > 20.0f ? depth : 20.0f;
    running = true;
}

void SimMulM3(float *out, SSimMat3 &m, float *v);                          // Hydro.cpp 0x10006520

// The reload runs (at the crew factor *m_pA8) while the mount is sound; then each step throws one
// charge of the record: a copy of its object at the thrower, with the thrower's arbor, a random
// tumble and the throw speed up and forward plus the boat's point velocity; the throw effect.
// FUNCTION: SH3SIM 0x10010a60
void wpn_KGun::Update(float dt)
{
    if (*(float *)&m_nE8 != 0 && !(*m_pA4 >= 0.6f)) {
        if ((*(float *)&m_nE8 -= dt * *m_pA8) <= 0)
            m_nE8 = 0;
        return;
    }
    if (!((sController *)m_Link.m_pTarget)->target || !*(int *)&m_fDC || *m_pA4 >= 0.6f) {
        running = false;
        return;
    }
    SKGunRec *r = &m_pRecs[*(int *)&m_fE0];
    sObject *proto = (sObject *)r->m_n0;
    if (proto) {
        r->m_n4--;
        CSimUnitBase *u = (CSimUnitBase *)m_Link.m_pTarget;
        sObject *parent = ((sObject *)u->target)->parent;
        sObject *o = (sObject *)proto->Clone();
        o->RecCloneSubHierarchy(proto);
        o->ChangeParent(parent, false);
        o->UpdateMatrix(1);
        o->local = ((sObject *)m_pAC)->world;
        o->local.flag = true;
        sObject *a = (sObject *)m_pAC;
        sObject *c;
        if (!a)
            c = 0;
        else {
            c = (sObject *)a->Clone();
            c->RecCloneSubHierarchy(a);
            c->ChangeParent(o, false);
            c->UpdateMatrix(1);
        }
        sRefTarget::DeleteList((sRefTarget **)&c->controllers);
        c->local.Init(true, true);
        o->UpdateMatrix(1);
        amun_DepthCharge *dc = (amun_DepthCharge *)SimFindCtl(o, 0x30022BA9, 0); STAB_DO(if (!dc) goto stab_nodc)   // SIM-115: a charge object without its controller
        float v[3];
        float z = SimRandom(-0.5f, 0.5f) * 3.1415925f;
        v[0] = SimRandom(-5.0f, 5.0f) * 3.1415925f;
        v[1] = 0;
        v[2] = z;
        SimMulM3(dc->m_vE0, *(SSimMat3 *)&((sObject *)target)->world, v);
        float s = m_fD8 * 0.070709996f;
        v[1] = s;
        v[2] = s;
        v[0] = 0;
        SimMulM3(dc->m_vVel, *(SSimMat3 *)&((sObject *)target)->world, v);
        v[0] = o->local.t[0] * 10.0f;
        v[1] = o->local.t[1] * 10.0f;
        v[2] = o->local.t[2] * 10.0f;
        VectorInverseTransform(*(float (*)[3])v, u->m_Frame.T(), *(float (*)[3])v);
        u->GetPointVelocity(v, v);
        dc->m_vVel[0] += v[0] * 0.1f;
        dc->m_vVel[1] += v[1] * 0.1f;
        dc->m_vVel[2] += v[2] * 0.1f;
        dc->m_fDetonateDepth = m_fD4;
        dc->m_Link.Set(u);
        dc->m_bMaster = m_bMaster;
        if (m_bMaster && m_pNet)
            m_pNet->Message(0x976, *(int *)&m_fE0, (unsigned int)dc);
    }
    STAB_DO(stab_nodc:) if (m_nB0) {   // SIM-115
        sObject *fx = SimSpawn((sObject *)m_nB0, (sObject *)m_pAC, 0);
        fx->ChangeParent((sObject *)target, true);
    }
    m_nE8 = *(int *)&m_fE4;
    (*(int *)&m_fDC)--;
}

// ---------------------------------------------------------------- CSimKGunNet
// Its members are TU 30's (SimNet.cpp range 0x1002ad90-0x1002b4af); written here, where the class
// is declared (FITTED placement).

// FUNCTION: SH3SIM 0x1002ad90
int CSimKGunNet::SendNetMessage(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0x976) {
        sKGunFireMsg *m = new sKGunFireMsg(false);
        *(char *)&m->m_b38 = (char)p1;     // the byte as passed (no bool conversion in the original)
        amun_DepthCharge *dc = (amun_DepthCharge *)p2;
        m->m_n3C = *(int *)&dc->m_fDetonateDepth;
        m->m_v40[0] = dc->m_vVel[0];
        m->m_v40[1] = dc->m_vVel[1];
        m->m_v40[2] = dc->m_vVel[2];
        SSimID id = m_ID;
        SIDNet &to = m->m_To;
        to.id = id.id;
        to.machine = id.machine;
        GetDefaultMessenger()->Post(m, 0, 0);
        return 1;
    }
    return CSimNetCtl::SendNetMessage(msg, p1, p2);
}

// The messenger's clock (IMessenger slot 7 returns the network time as a float).   // our view (as SimNet.cpp)
struct CSimClock
{
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3();
    virtual void v4(); virtual void v5(); virtual void v6();
    virtual float GetTime();                                               // 7
};

// SimRandom (Cannon.cpp) and SimMul (SimUnit.h) as the original's LTCG inlined them into CSimKGunNet::OnNetMessage:
// the spin's v[2] goes into the product unrounded from its x87 register.  The stage-2 guards made LTCG call them
// instead (v[2] stored to a float first); docs/stability/FLOAT_RESTORE.md.   // FITTED
static __forceinline float KGunNetRandom(float lo, float hi)
{
    if (lo >= hi)
        return hi;
    return (float)((Random32() * (1.0 / 4294967296.0)) * (hi - lo)) + lo;
}
static __forceinline void KGunNetMul(float *out, SSimMat3 &m, float *v)
{
    float a = m.m[0][0] * v[0] + m.m[0][1] * v[1] + m.m[0][2] * v[2];
    float b = m.m[1][0] * v[0] + m.m[1][1] * v[1] + m.m[1][2] * v[2];
    out[2] = m.m[2][0] * v[0] + m.m[2][1] * v[1] + m.m[2][2] * v[2];
    out[0] = a;
    out[1] = b;
}

// The slave throws the charge of the record the master threw: the launch flash at the thrower, a
// new charge at the thrower's arm (its arm object cloned below it), the master's depth setting and
// velocity, a random spin, then the charge is run for the message's age.
// FUNCTION: SH3SIM 0x1002ae40
int CSimKGunNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() != 0x976)
        return CSimNetCtl::OnNetMessage(msg);
    sKGunFireMsg *f = (sKGunFireMsg *)msg;
    wpn_KGun *k = (wpn_KGun *)m_pCtl;
    STAB_RETV((signed char)f->m_b38 < 0 || (signed char)f->m_b38 >= k->m_nRecs, 1) SKGunRec *r = &k->m_pRecs[(signed char)f->m_b38];   // SIM-107: record index from the peer
    if (r->m_n0) {
        sObject *flash = (sObject *)k->m_nB0;
        if (flash) {
            sObject *o = SimSpawn(flash, (sObject *)k->m_pAC, 0);
            o->ChangeParent((sObject *)k->target, true);
        }
        sObject *proto = (sObject *)r->m_n0;
        sObject *world = ((sObject *)((CSimController *)k->m_Link.m_pTarget)->target)->parent;
        sObject *d = 0;
        if (proto) {
            d = (sObject *)proto->Clone();
            d->RecCloneSubHierarchy(proto);
            d->ChangeParent(world, false);
            d->UpdateMatrix(1);
        }
        d->local = ((sObject *)k->m_pAC)->world;
        d->local.flag = true;
        d->UpdateMatrix(1);
        sObject *arm = (sObject *)k->m_pAC;
        sObject *a = 0;
        if (arm) {
            a = (sObject *)arm->Clone();
            a->RecCloneSubHierarchy(arm);
            a->ChangeParent(d, false);
            a->UpdateMatrix(1);
        }
        sRefTarget::DeleteList((sRefTarget **)&a->controllers);
        a->local.Init(true, true);
        d->UpdateMatrix(1);
        amun_DepthCharge *dc = (amun_DepthCharge *)SimFindCtl(d, DEPTHCHARGE_CLASSID, 0); STAB_RETV(!dc, 1)   // SIM-115
        float v[3];
        v[0] = KGunNetRandom(-5.0f, 5.0f) * 3.1415925f;
        v[1] = 0;
        v[2] = KGunNetRandom(-0.5f, 0.5f) * 3.1415925f;
        KGunNetMul(dc->m_vE0, *(SSimMat3 *)&((sObject *)target)->world, v);
        dc->m_vVel[0] = f->m_v40[0];
        dc->m_vVel[1] = f->m_v40[1];
        dc->m_vVel[2] = f->m_v40[2];
        *(int *)&dc->m_fDetonateDepth = f->m_n3C;
        dc->m_Link.Set(k->m_Link.m_pTarget);
        dc->m_bMaster = false;
        dc->Action(0);
        float dt = ((CSimClock *)GetDefaultMessenger())->GetTime() - f->m_TimePosted;
        if (dt > 0.0005f)
            dc->Action(dt);
    }
    return 1;
}

// The records' counts, then the thrower's timers.
// FUNCTION: SH3SIM 0x1002b100
void CSimKGunNet::SerializeState(CMsgStream *s)
{
    wpn_KGun *k = (wpn_KGun *)m_pCtl;
    for (int i = 0; i < k->m_nRecs; i++)
        SimSerIntI(s, &k->m_pRecs[i].m_n4);
    SimSerIntI(s, &k->m_fD4);
    SimSerIntI(s, &k->m_fD8);
    SimSerIntI(s, &k->m_fDC);
    SimSerIntI(s, &k->m_fE0); STAB_DO(if (!s->writing && (*(int *)&k->m_fE0 < 0 || *(int *)&k->m_fE0 >= k->m_nRecs)) { *(int *)&k->m_fE0 = 0; if (!k->m_nRecs) *(int *)&k->m_fDC = 0; })   // SIM-107: record index from the stream
    SimSerIntI(s, &k->m_nE8);
}
