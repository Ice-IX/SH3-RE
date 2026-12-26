// Hedgehog.cpp - wpn_Hedgehog, the forward-throwing anti-submarine mortar (our file name; the
// runtime class name "wpn_Hedgehog" and its description are attested).  TU 10 of the map in
// re/archive/docs/sh3sim.md: 0x1000f440-0x1001021f.  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: the Hedgehog ahead-throwing mortar of late-war escorts.  The
// mount holds 24 bombs on 12 spigot pairs.  Each pair is aimed at one point of a circle of
// "diameter" metres (default 61) whose far edge lies at "max_range" (default 172 m) ahead; all bombs
// leave at the single launch speed that reaches max_range + 1 m at 45 degrees (sqrt(R g)), so
// each pair's elevation is solved from the vacuum ballistic equation.  A salvo is rippled: the
// pairs fire one after another over m_fRippleTime seconds (the flight-time difference between the near
// and far edge of the pattern, so the bombs land at about the same time).  "launches" is the
// number of salvos; after each salvo the spigots are reloaded in "reload_time" seconds (slower at
// a crew factor *m_pCrewFactor < 1).  The bombs are amun_DepthCharge objects kept aligned with their
// velocity (m_bAlignToVel).  Not under water, nor with the mount value *m_pBoundDamage >= 0.6 (by its use, damaged).
#include "SimAttached.h"
#include "SimUnit.h"
#include "Amun.h"
#include "SimMath.h"
#include "../property/property.h"
#include "SimSer.h"
#include <math.h>
#include "../Stability/Stability.h"
#include "Hydro.h"   // unit_Ship::m_pHedgehogs

// The net side (0x84 bytes, vftable 0x10035878).
SIM_WEAPON_NET(CSimHedgehogNet, 0x2DD7CB06)

#include "../Sim/Hedgehog.h"   // wpn_Hedgehog (moved there, cleanup C5)

class wpn_HedgehogClass : public CRuntimeProps
{
public:
    wpn_HedgehogClass();  // 0x1000f530
    virtual unsigned int GetClassID() { return HEDGEHOG_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    {
        return new wpn_Hedgehog(list, (sObject *)id0);
    }
};

static wpn_HedgehogClass s_HedgehogClass;

// FUNCTION: SH3SIM 0x1000f440 CSimHedgehogNet::GetClassID
// FUNCTION: SH3SIM 0x1000f450 CSimHedgehogNet::IsKindOf
// FUNCTION: SH3SIM 0x1000f480 wpn_Hedgehog::GetClassID
// FUNCTION: SH3SIM 0x1000f490 wpn_Hedgehog::IsKindOf
// FUNCTION: SH3SIM 0x1000f4d0 wpn_Hedgehog::Clone
// FUNCTION: SH3SIM 0x1000f500 wpn_HedgehogClass::CreateInstance
// FUNCTION: SH3SIM 0x1000f740 ??0wpn_Hedgehog@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x1000f800 ??_Gwpn_Hedgehog@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x1000f860 ??0wpn_Hedgehog@@QAE@AAV0@@Z

// FUNCTION: SH3SIM 0x1000f530
wpn_HedgehogClass::wpn_HedgehogClass()
{
    ExportClass("wpn_Hedgehog", "wpn_Hedgehog Render Controller.", (RuntimeCategory)1001,
        new CGroupProp("ammo_storage", "The hedgehog's ammo storage.", 0,
            new CInstanceProp("bomb", "object->amun_DepthCharge", "The bomb's type.", (void *)offsetof(wpn_Hedgehog, m_pBombProto),
                (sRuntimeInstance **)sObject::globallist, 0, 0,
            new CCopyProp("launches", "int", "The availabele number of launches", (void *)offsetof(wpn_Hedgehog, m_nLaunches), 4,0)),
        new CInstanceProp("fire_effect", "object", "The hedgehog's fire effect.", (void *)offsetof(wpn_Hedgehog, m_nFireEffect),
            (sRuntimeInstance **)sObject::globallist, 0, 0,
        new CCopyProp("max_range", "float", "The maximum range of launches", (void *)offsetof(wpn_Hedgehog, m_fMaxRange), 4,
        new CCopyProp("diameter", "float", "The circular pattern diameter", (void *)offsetof(wpn_Hedgehog, m_fDiameter), 4,
        new CCopyProp("reload_time", "float", "Time to reload a depth charge [s].", (void *)offsetof(wpn_Hedgehog, m_fReloadTime), 4,0))))));
}
ENG_ASSERT_OFFSET(wpn_Hedgehog, m_pBombProto, 0xac);
ENG_ASSERT_OFFSET(wpn_Hedgehog, m_nLaunches, 0xb4);
ENG_ASSERT_OFFSET(wpn_Hedgehog, m_nFireEffect, 0xb0);
ENG_ASSERT_OFFSET(wpn_Hedgehog, m_fMaxRange, 0xb8);
ENG_ASSERT_OFFSET(wpn_Hedgehog, m_fDiameter, 0xbc);
ENG_ASSERT_OFFSET(wpn_Hedgehog, m_fReloadTime, 0x130);
ENG_ASSERT_OFFSET(wpn_Hedgehog, m_pBombs, 0xd0);

// FUNCTION: SH3SIM 0x1000f920
sRuntimeClass *wpn_Hedgehog::GetRuntimeClass()
{
    return &s_HedgehogClass;
}

// FUNCTION: SH3SIM 0x1000f930
void wpn_Hedgehog::CreateNet()
{
    new CSimHedgehogNet(this);
}

// The launch speed for the maximum range m_fMaxRange (+1 m) and the spread of the pattern between the
// two ranges m_fMaxRange and m_fMaxRange - m_fDiameter; the mount's animation stopped and the spigots loaded.
// FUNCTION: SH3SIM 0x1000f970
int wpn_Hedgehog::Init()
{
    if (CSimController::Init())
        return 1;
    Bind();
    if (!FindController(0, 0x2DD99997, 0))
        return 1;
    m_List.m_nMember = (intptr_t)this;
    m_List.Link((sAutoList **)&((unit_Ship *)m_Link.m_pTarget)->m_pHedgehogs);
    float v = (float)sqrt((m_fMaxRange + 1.0f) * 9.8100004f);
    m_fLaunchSpeed = v;
    float inv = 1.0f / v;
    float a = 9.8100004f * inv;
    float b = a * inv;
    float hi = b * m_fMaxRange;
    float lo = (m_fMaxRange - m_fDiameter) * b;
    hi = (float)sqrt(1.0f - (float)sqrt(1.0f - hi * hi));
    lo = (float)sqrt(1.0f - (float)sqrt(1.0f - lo * lo));
    float s = (float)sqrt(2.0);
    m_fRippleTime = (hi - lo) / a * s;
    if (m_pBombProto && m_nLaunches > 0) {
        STAB_DO(if (m_pBombProto->geometry) m_pBombProto->geometry->minRenderDim = 1.0f) STAB_ORIG(m_pBombProto->geometry->minRenderDim = 1.0f)   // SIM-115: no geometry
        SimForAllCtls(m_pBombProto, SimStopCtls, 0, 0, true);
        LoadSpigots();
    }
    running = false;
    return 0;
}

// The two charges of a spigot pair, each a copy of the charge object m_pBombProto under the mount.
inline sObject *SimHedgeClone(sObject *a, sObject *parent)
{
    sObject *c;
    if (!a)
        c = 0;
    else {
        c = (sObject *)a->Clone();
        c->RecCloneSubHierarchy(a);
        c->ChangeParent(parent, false);
        c->UpdateMatrix(1);
    }
    return c;
}

#include "SimInline.h"   // SimFindNamed, SimFindCtlHere, SubFind, SimDupBlock, SimSerFloats, SimAngDist, SimSub3, SimMad3, SimFastSqrt, SimRandExp

// Load the empty spigot pairs: 12 pairs on an arc of the pattern's width m_fDiameter at range m_fMaxRange,
// each pair's two charges side by side, set to the elevation that reaches its point at the
// launch speed m_fLaunchSpeed (45 degrees when out of reach) and turned towards it.
// FUNCTION: SH3SIM 0x1000fab0
bool wpn_Hedgehog::LoadSpigots()
{
    if (!m_pBombProto || m_nLaunches <= 0)
        return false;
    if (m_bMaster && *m_pBoundDamage >= 0.6f)
        return false;
    float h = -m_pBombProto->geometry->bboxMin[2];
    amun_DepthCharge **slot = m_pBombs;
    for (int i = 0; i < 12; i++, slot += 2) {
        if (slot[0] || slot[1])
            continue;
        sObject *o[2];
        o[0] = SimHedgeClone(m_pBombProto, (sObject *)target);
        o[1] = SimHedgeClone(m_pBombProto, (sObject *)target);
        float zoff = ((i >> 1) - 2.5f) * 0.03f;
        float xoff = ((i & 1) + 0.5f) * 0.03f;
        float elev = 0.785398126f;          // 0x3f490fda, 1.4b's 45 deg
        float az = (i + 0.5f) * 0.26179937f;
        float y = (float)sin(az) * m_fDiameter * 0.5f;
        float x = ((float)cos(az) - 1.0f) * m_fDiameter * 0.5f + m_fMaxRange;
        float yaw = (float)atan2(y, x);
        float v2 = m_fLaunchSpeed * m_fLaunchSpeed;
        float d = (float)sqrt(x * x + y * y) * 9.8100004f;
        float disc = v2 * v2 - d * d;
        if (disc >= 0)
            elev = (float)atan((v2 - (float)sqrt(disc)) / d);
        float ty = (float)sin(elev) * h;
        float tz = (float)((x87float)(float)cos(elev) * h + zoff);
        amun_DepthCharge **q = slot;
        int n = 0;
        for (int k = -1; k < 3; k += 2, n++) {
            o[n]->local.t[0] = xoff * k;
            o[n]->local.t[1] = ty;
            o[n]->local.t[2] = tz;
            o[n]->local.SetRotation(elev, -(k * yaw), 0, (AxisMode)4);
            o[n]->local.flag = true;
            *q++ = (amun_DepthCharge *)SimFindCtlHere(o[n], 0x30022BA9);
        }
    }
    ((sObject *)target)->UpdateMatrix(1);
    return true;
}
// A salvo of up to n bombs (not under water, not with the mount damaged): Update fires them.
#include "SimModHooks.h"   // the mod API's weapon events (WP4; nothing without the API)
// FUNCTION: SH3SIM 0x1000fda0
void wpn_Hedgehog::Fire(int n, float a, float b)
{
    if (((sObject *)target)->world.t[1] < 0 || !m_pBombs[0])
        return;
    if (m_bMaster && *m_pBoundDamage >= 0.6f)
        return;
    int k = n < m_nLaunches ? n : m_nLaunches;
    if ((*(int *)&m_fSalvosOrdered = k) <= 0) {
        *(int *)&m_fSalvosOrdered = 0;
        return;
    }
    if (SH3MOD_DLL_LISTENING(SH3EV_WEAPON_FIRED))
        SimModWeaponFired(SH3WK_HEDGEHOG, (CSimUnitBase *)m_Link.m_pTarget, k, -1);
    m_fSalvoDelay = b;
    m_fSalvoWait = a;
    running = true;
}

bool SimNetMaster(CSimController *c);                                       // Cannon.cpp 0x1000c0b0

// The mount's cycle: after a reload (m_nReloadLeft as a float, at the crew's rate) the spigots are loaded again and
// the next salvo waits; a salvo (m_fSalvosOrdered bombs left, m_fSalvoWait its delay) fires the loaded spigots as
// the ripple timer m_fRippleTimer runs down over m_fRippleTime: each charge is released into the boat's frame with
// the mount's launch speed (m_fLaunchSpeed, +-1%) along its axis plus the mount's point velocity, its
// splash object (m_nFireEffect) left at the mount.  Not without a unit, nor with the mount damaged.
// FUNCTION: SH3SIM 0x1000fe20
void wpn_Hedgehog::Update(float dt)
{
    CSimUnitBase *u = (CSimUnitBase *)m_Link.m_pTarget;
    if (u->target && !(m_bMaster && *m_pBoundDamage >= 0.6f)) {
        if (*(float *)&m_nReloadLeft != 0) {
            *(float *)&m_nReloadLeft -= dt * *m_pCrewFactor;
            if (!(*(float *)&m_nReloadLeft <= 0))
                return;
            *(float *)&m_nReloadLeft = 0;
            if (LoadSpigots()) {
                m_fSalvoWait -= m_fReloadTime;
                return;
            }
        } else if (*(int *)&m_fSalvosOrdered > 0) {
            if (m_fSalvoWait != 0) {
                m_fSalvoWait -= dt;
                if (m_fSalvoWait > 0)
                    return;
                m_fSalvoWait = 0;
            }
            sObject *uo = (sObject *)u->target;
            float v[3];
            float *p = ((sObject *)target)->world.t;
            v[0] = p[0] * 10.0f;
            v[1] = p[1] * 10.0f;
            v[2] = p[2] * 10.0f;
            VectorInverseTransform(*(float (*)[3])v, u->m_Frame.T(), *(float (*)[3])v);
            u->GetPointVelocity(v, v);
            v[0] *= 0.1f;
            v[1] *= 0.1f;
            v[2] *= 0.1f;
            if (m_fRippleTimer == 0) {
                m_fRippleTimer = m_fRippleTime;
                if (SimNetMaster(this))
                    m_pNet->Message(0x977, 0, 0);
            }
            m_fRippleTimer -= dt;
            if (m_fRippleTimer < 0)
                m_fRippleTimer = 0;
            int n = 12;
            amun_DepthCharge **slot = m_pBombs;
            for (; n > 0 && n * m_fRippleTime >= m_fRippleTimer * 12.0f; n--, slot += 2) {
                if (!slot[0])
                    continue;
                amun_DepthCharge **q = slot;
                for (int k = 2; k; k--, q++) {
                    amun_DepthCharge *c = *q; STAB_DO(if (!c) continue)   // SIM-117: half a pair
                    SimForAllCtls((sObject *)c->target, SimRunCtls, 0, 0, true);
                    ((sObject *)c->target)->ChangeParent(uo->parent, true);
                    float (&m)[3][3] = ((sObject *)c->target)->local.m;
                    c->m_vVel[0] = m[0][2];
                    c->m_vVel[1] = m[1][2];
                    c->m_vVel[2] = m[2][2];
                    float sp = SimRandom(0.99f, 1.01f) * m_fLaunchSpeed * 0.1f;
                    float *vel = c->m_vVel;
                    vel[0] = sp * vel[0] + v[0];
                    vel[1] = sp * vel[1] + v[1];
                    vel[2] = sp * vel[2] + v[2];
                    c->m_bAlignToVel = true;
                    c->m_bMaster = m_bMaster;
                    c->m_Link.Set(m_Link.m_pTarget);
                    if (SH3MOD_DLL_LISTENING(SH3EV_ROUND_LAUNCHED))
                        SimModRoundLaunched(SH3WK_HEDGEHOG, c, u);
                    *q = 0;
                    sObject *a = (sObject *)m_nFireEffect;
                    if (a) {
                        sObject *ct = (sObject *)c->target;
                        sObject *o = (sObject *)a->Clone();
                        o->RecCloneSubHierarchy(a);
                        o->ChangeParent(ct, false);
                        o->local.t[0] = 0;
                        o->local.t[1] = 0;
                        o->local.t[2] = 0;
                        o->local.flag = true;
                        o->UpdateMatrix(1);
                        o->ChangeParent((sObject *)target, true);
                    }
                }
            }
            if (m_fRippleTimer != 0)
                return;
            if (--m_nLaunches < 0)
                m_nLaunches = 0;
            if (--*(int *)&m_fSalvosOrdered < 0)
                *(int *)&m_fSalvosOrdered = 0;
            if (m_nLaunches) {
                *(float *)&m_nReloadLeft = m_fReloadTime;
                SIMMOD_RELOAD(m_nReloadLeft, SH3RS_HEDGEHOG, SH3WK_HEDGEHOG, (CSimController *)m_Link.m_pTarget, 0,
                              *m_pCrewFactor)   // (the mod API, 5D D2)
            }
            if (*(int *)&m_fSalvosOrdered)
                m_fSalvoWait = m_fSalvoDelay;
            return;
        }
    }
    running = false;
}

// ---------------------------------------------------------------- CSimHedgehogNet
// Its members are TU 30's (SimNet.cpp range 0x1002b4b0-0x1002b76f); written here, where the class
// is declared.
bool SimWriteInt(CMsgStream *s, unsigned int x);                        // 0x100255b0 (SimNetEx.cpp)

// FUNCTION: SH3SIM 0x1002b4b0
int CSimHedgehogNet::SendNetMessage(int msg, uintptr_t p1, uintptr_t p2)
{
    if (msg == 0x977) {
        sHedgehogFireMsg *m = new sHedgehogFireMsg(false);
        SSimID id = m_ID;
        SIDNet &to = m->m_To;
        to.id = id.id;
        to.machine = id.machine;
        GetDefaultMessenger()->Post(m, 0, 0);
        return 1;
    }
    return CSimNetCtl::SendNetMessage(msg, p1, p2);
}

// The slave fires: the salvo state restarts, the pending update and the reload run once.
// FUNCTION: SH3SIM 0x1002b550
int CSimHedgehogNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == 0x977) {
        wpn_Hedgehog *w = (wpn_Hedgehog *)m_pCtl;
        w->m_fSalvoDelay = w->m_fSalvoWait = 0;
        if (w->m_fRippleTimer != 0.0f)
            w->Update(w->m_fRippleTimer);
        if (*(float *)&w->m_nReloadLeft != 0.0f) {
            w->m_nReloadLeft = 0;
            w->LoadSpigots();
        }
        *(int *)&w->m_fSalvosOrdered = 1;
        w->running = true;
        return 1;
    }
    return CSimNetCtl::OnNetMessage(msg);
}

// The salvo state, then the 24 charges as a bit mask (first charge highest): a slave removes the
// charges the master no longer has.
// FUNCTION: SH3SIM 0x1002b5e0
void CSimHedgehogNet::SerializeState(CMsgStream *s)
{
    wpn_Hedgehog *w = (wpn_Hedgehog *)m_pCtl;
    if (s->writing)
        SimWriteInt(s, w->m_nLaunches);
    else
        SimReadInt(s, &w->m_nLaunches);
    SimSerInt(s, &w->m_nReloadLeft);
    SimSerInt(s, &w->m_fSalvoWait);
    SimSerInt(s, &w->m_fRippleTimer);
    if (s->writing)
        SimWriteInt(s, *(unsigned int *)&w->m_fSalvosOrdered);
    else
        SimReadInt(s, &w->m_fSalvosOrdered);
    SimSerByte(s, (unsigned char *)&w->running);
    if (s->writing) {
        unsigned int bits = 0;
        for (int i = 0; i < 24; i++) {
            bits <<= 1;
            if (w->m_pBombs[i])
                bits |= 1;
        }
        SimPutInt(s, bits);
    } else {
        int bits;
        SimReadInt(s, &bits);
        for (int i = 23; i >= 0; i--) {
            if (!(bits & 1) && w->m_pBombs[i]) {
                sObject *o = (sObject *)w->m_pBombs[i]->target;
                if (o->parent)
                    o->parent->RemoveChild(o, false, true);
                else
                    o->DeleteMe();
                w->m_pBombs[i] = 0;
            }
            bits >>= 1;
        }
    }
}
