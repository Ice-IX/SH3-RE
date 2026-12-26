// KGun.cpp - wpn_KGun, the K-gun depth charge thrower (our file name; the runtime class name
// "wpn_KGun" and its description "KGunCtrl Render Controller." are attested).  TU 11 of the map
// in re/archive/docs/sh3sim.md: 0x10010220-0x10010d9f.  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: a K-gun (or Y-gun) side thrower of an escort.  The ship's AI
// asks for charges thrown to a distance; the thrower picks the nearest entry of its "ranges" list
// and throws each charge at 45 degrees with the speed for that vacuum range (v = sqrt(range * g)),
// forward/up in the thrower's frame, plus the ship's own motion and a random tumble; after each
// throw it reloads for "reload_time" seconds (slower with a crew factor *m_pCrewFactor < 1).  It does not
// work under water or with the mount value *m_pBoundDamage >= 0.6 (by its use, damaged).  In multiplayer
// each throw is sent (message 0x976) with the charge's velocity and depth.
#include "SimAttached.h"
#include "../property/property.h"
#include "Amun.h"
#include "SimUnit.h"
#include "SimSer.h"
#include "SimMath.h"
#include <math.h>

// The net side (0x84 bytes, vftable 0x10035b40).
SIM_WEAPON_NET(CSimKGunNet, 0x2DD7CB05)

#include "Hydro.h"   // unit_Ship::m_pKGuns
#include "SimInline.h"   // SimFindNamed, SimFindCtlHere, SubFind, SimDupBlock, SimSerFloats, SimAngDist, SimSub3, SimMad3, SimFastSqrt, SimRandExp

#include "../Sim/KGun.h"   // wpn_KGun, SKGunRec (moved there, cleanup C5; after SimInline.h: its copy uses SimDupBlock)

class wpn_KGunClass : public CRuntimeProps
{
public:
    wpn_KGunClass();      // 0x10010310
    virtual unsigned int GetClassID() { return KGUN_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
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
        new CAllocStrProp("Barrel", "Visual barrel object.", (char **)offsetof(wpn_KGun, m_pBarrel),
        new CListProp("ammo_storage", "The k-gun's ammo storage.", (void *)offsetof(wpn_KGun, m_pRecs), (void *)offsetof(wpn_KGun, m_nRecs), sizeof(SKGunRec),
            new CGroupProp("", "", 0,
                new CInstanceProp("type", "object->amun_DepthCharge", "The depth charge's type.", (void *)offsetof(SKGunRec, m_pProto),
                    (sRuntimeInstance **)sObject::globallist, 0, 0,
                new CCopyProp("amount", "int", "The shells amount of this type", (void *)offsetof(SKGunRec, m_nLeft), 4,0)),0),
        new CListProp("ranges", "The k-gun's ranges [m].", (void *)offsetof(wpn_KGun, m_pItems), (void *)offsetof(wpn_KGun, m_nItems), sizeof(float),
            new CCopyProp("range", "float", "[m].", 0, 4,0),
        new CCopyProp("reload_time", "float", "Time to reload a depth charge [s].", (void *)offsetof(wpn_KGun, m_fReloadTime), 4,
        new CInstanceProp("fire_effect", "object", "The k-gun's fire effect.", (void *)offsetof(wpn_KGun, m_nFireEffect),
            (sRuntimeInstance **)sObject::globallist, 0, 0,0))))));
}
ENG_ASSERT_OFFSET(wpn_KGun, m_pBarrel, 0xac);
ENG_ASSERT_OFFSET(wpn_KGun, m_pRecs, 0xb8);
ENG_ASSERT_OFFSET(wpn_KGun, m_nRecs, 0xb4);
ENG_ASSERT_OFFSET(wpn_KGun, m_pItems, 0xc0);
ENG_ASSERT_OFFSET(wpn_KGun, m_nItems, 0xbc);
ENG_ASSERT_OFFSET(wpn_KGun, m_fReloadTime, 0xe4);
ENG_ASSERT_OFFSET(wpn_KGun, m_nFireEffect, 0xb0);
ENG_ASSERT_SIZE(SKGunRec, 0x8);
ENG_ASSERT_OFFSET(SKGunRec, m_pProto, 0x0);
ENG_ASSERT_OFFSET(SKGunRec, m_nLeft, 0x4);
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


// FUNCTION: SH3SIM 0x10010860
int wpn_KGun::Init()
{
    if (CSimController::Init())
        return 1;
    Bind();
    sObject *o = SimFindNamed((sObject *)target, m_pBarrel);
    m_pBarrel = (char *)o;
    if (!o)
        return 1;
    STAB_DO(if (o->geometry) o->geometry->minRenderDim = 1.0f) STAB_ORIG(o->geometry->minRenderDim = 1.0f)   // SIM-115: no geometry
    if (!FindController(0, 0x2DD99997, 0))
        return 1;
    m_List.m_nMember = (intptr_t)this;
    m_List.Link((sAutoList **)&((unit_Ship *)m_Link.m_pTarget)->m_pKGuns);
    return 0;
}

// Throw n charges of record rec at the range table entry nearest to dist (not under water, not
// with the mount damaged): the throw speed for that range, the charges' depth (at least 20).
#include "SimModHooks.h"   // the mod API's weapon events (WP4; nothing without the API)
// FUNCTION: SH3SIM 0x100108f0
void wpn_KGun::Fire(int rec, int n, float depth, float dist)
{
    if (((sObject *)target)->world.t[1] < 0)
        return;
    if (*m_pBoundDamage >= 0.6f)
        return;
    if (rec < 0 || rec >= m_nRecs)
        return;
    int cnt = m_nItems;
    if (!cnt)
        return;
    int j;
    for (j = 0; j < m_nItems && dist > m_pItems[j]; j++)
        ;
    float r;
    if (j == 0)
        r = m_pItems[0];
    else if (j == cnt)
        r = m_pItems[cnt - 1];
    else
        r = m_pItems[j] - dist < dist - m_pItems[j - 1] ? m_pItems[j] : m_pItems[j - 1];
    if (r == 0)
        return;
    if ((m_fThrowSpeed = (float)sqrt(r * 9.8100004f)) == 0)
        return;
    *(int *)&m_fThrowRec = rec;
    int max = m_pRecs[rec].m_nLeft;
    *(int *)&m_fChargesLeft = n < 0 ? 0 : n > max ? max : n;
    if (SH3MOD_DLL_LISTENING(SH3EV_WEAPON_FIRED))
        SimModWeaponFired(SH3WK_DEPTH_CHARGE_THROWER, (CSimUnitBase *)m_Link.m_pTarget, *(int *)&m_fChargesLeft, max);
    m_fDepth = depth > 20.0f ? depth : 20.0f;
    running = true;
}

void SimMulM3(float *out, SSimMat3 &m, float *v);                          // Hydro.cpp 0x10006520

// The reload runs (at the crew factor *m_pCrewFactor) while the mount is sound; then each step throws one
// charge of the record: a copy of its object at the thrower, with the thrower's arbor, a random
// tumble and the throw speed up and forward plus the boat's point velocity; the throw effect.
// FUNCTION: SH3SIM 0x10010a60
void wpn_KGun::Update(float dt)
{
    if (*(float *)&m_nReloadLeft != 0 && !(*m_pBoundDamage >= 0.6f)) {
        if ((*(float *)&m_nReloadLeft -= dt * *m_pCrewFactor) <= 0)
            m_nReloadLeft = 0;
        return;
    }
    if (!((sController *)m_Link.m_pTarget)->target || !*(int *)&m_fChargesLeft || *m_pBoundDamage >= 0.6f) {
        running = false;
        return;
    }
    SKGunRec *r = &m_pRecs[*(int *)&m_fThrowRec];
    sObject *proto = r->m_pProto;
    if (proto) {
        r->m_nLeft--;
        CSimUnitBase *u = (CSimUnitBase *)m_Link.m_pTarget;
        sObject *parent = ((sObject *)u->target)->parent;
        sObject *o = (sObject *)proto->Clone();
        o->RecCloneSubHierarchy(proto);
        o->ChangeParent(parent, false);
        o->UpdateMatrix(1);
        o->local = ((sObject *)m_pBarrel)->world;
        o->local.flag = true;
        sObject *a = (sObject *)m_pBarrel;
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
        SimMulM3(dc->m_vSpin, *(SSimMat3 *)&((sObject *)target)->world, v);
        float s = m_fThrowSpeed * 0.070709996f;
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
        dc->m_fDetonateDepth = m_fDepth;
        dc->m_Link.Set(u);
        dc->m_bMaster = m_bMaster;
        if (SH3MOD_DLL_LISTENING(SH3EV_ROUND_LAUNCHED))
            SimModRoundLaunched(SH3WK_DEPTH_CHARGE_THROWER, dc, u);
        if (m_bMaster && m_pNet)
            m_pNet->Message(0x976, *(int *)&m_fThrowRec, (uintptr_t)dc);
    }
    STAB_DO(stab_nodc:) if (m_nFireEffect) {   // SIM-115
        sObject *fx = SimSpawn((sObject *)m_nFireEffect, (sObject *)m_pBarrel, 0);
        fx->ChangeParent((sObject *)target, true);
    }
    m_nReloadLeft = *(int *)&m_fReloadTime;
    SIMMOD_RELOAD(m_nReloadLeft, SH3RS_THROWER, SH3WK_DEPTH_CHARGE_THROWER, (CSimController *)m_Link.m_pTarget, 0,
                  *m_pCrewFactor)   // (the mod API, 5D D2: the float the field holds)
    (*(int *)&m_fChargesLeft)--;
}

// ---------------------------------------------------------------- CSimKGunNet
// Its members are TU 30's (SimNet.cpp range 0x1002ad90-0x1002b4af); written here, where the class
// is declared.

// FUNCTION: SH3SIM 0x1002ad90
int CSimKGunNet::SendNetMessage(int msg, uintptr_t p1, uintptr_t p2)
{
    if (msg == 0x976) {
        sKGunFireMsg *m = new sKGunFireMsg(false);
        *(char *)&m->m_nRec = (char)p1;     // the byte as passed (no bool conversion in the original)
        amun_DepthCharge *dc = (amun_DepthCharge *)p2;
        m->m_nDetonateDepth = *(int *)&dc->m_fDetonateDepth;
        m->m_vVel[0] = dc->m_vVel[0];
        m->m_vVel[1] = dc->m_vVel[1];
        m->m_vVel[2] = dc->m_vVel[2];
        SSimID id = m_ID;
        SIDNet &to = m->m_To;
        to.id = id.id;
        to.machine = id.machine;
        GetDefaultMessenger()->Post(m, 0, 0);
        return 1;
    }
    return CSimNetCtl::SendNetMessage(msg, p1, p2);
}

// SimRandom (Cannon.cpp) and SimMul (SimUnit.h) inline, as 1.4b has them in CSimKGunNet::OnNetMessage: the spin's
// v[2] goes into the product unrounded (docs/stability/FLOAT_RESTORE.md).
static inline float KGunNetRandom(float lo, float hi)
{
    if (lo >= hi)
        return hi;
    return (float)((Random32() * (1.0 / 4294967296.0)) * (hi - lo)) + lo;
}
static inline void KGunNetMul(float *out, SSimMat3 &m, float *v)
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
    STAB_RETV((signed char)f->m_nRec < 0 || (signed char)f->m_nRec >= k->m_nRecs, 1) SKGunRec *r = &k->m_pRecs[(signed char)f->m_nRec];   // SIM-107: record index from the peer
    if (r->m_pProto) {
        sObject *flash = (sObject *)k->m_nFireEffect;
        if (flash) {
            sObject *o = SimSpawn(flash, (sObject *)k->m_pBarrel, 0);
            o->ChangeParent((sObject *)k->target, true);
        }
        sObject *proto = r->m_pProto;
        sObject *world = ((sObject *)((CSimController *)k->m_Link.m_pTarget)->target)->parent;
        sObject *d = 0;
        if (proto) {
            d = (sObject *)proto->Clone();
            d->RecCloneSubHierarchy(proto);
            d->ChangeParent(world, false);
            d->UpdateMatrix(1);
        }
        d->local = ((sObject *)k->m_pBarrel)->world;
        d->local.flag = true;
        d->UpdateMatrix(1);
        sObject *arm = (sObject *)k->m_pBarrel;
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
        KGunNetMul(dc->m_vSpin, *(SSimMat3 *)&((sObject *)target)->world, v);
        dc->m_vVel[0] = f->m_vVel[0];
        dc->m_vVel[1] = f->m_vVel[1];
        dc->m_vVel[2] = f->m_vVel[2];
        *(int *)&dc->m_fDetonateDepth = f->m_nDetonateDepth;
        dc->m_Link.Set(k->m_Link.m_pTarget);
        dc->m_bMaster = false;
        dc->Action(0);
        float dt = GetDefaultMessenger()->GetTime() - f->m_TimePosted;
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
        SimSerIntI(s, &k->m_pRecs[i].m_nLeft);
    SimSerIntI(s, &k->m_fDepth);
    SimSerIntI(s, &k->m_fThrowSpeed);
    SimSerIntI(s, &k->m_fChargesLeft);
    SimSerIntI(s, &k->m_fThrowRec); STAB_DO(if (!s->writing && (*(int *)&k->m_fThrowRec < 0 || *(int *)&k->m_fThrowRec >= k->m_nRecs)) { *(int *)&k->m_fThrowRec = 0; if (!k->m_nRecs) *(int *)&k->m_fChargesLeft = 0; })   // SIM-107: record index from the stream
    SimSerIntI(s, &k->m_nReloadLeft);
}
