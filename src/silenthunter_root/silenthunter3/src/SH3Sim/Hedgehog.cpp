// Hedgehog.cpp - wpn_Hedgehog, the forward-throwing anti-submarine mortar (our file name; the
// runtime class name "wpn_Hedgehog" and its description are attested).  TU 10 of the map in
// re/docs/sh3sim.md: 0x1000f440-0x1001021f.  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: the Hedgehog ahead-throwing mortar of late-war escorts.  The
// mount holds 24 bombs on 12 spigot pairs.  Each pair is aimed at one point of a circle of
// "diameter" metres (default 61) whose far edge lies at "max_range" (default 172 m) ahead; all bombs
// leave at the single launch speed that reaches max_range + 1 m at 45 degrees (sqrt(R g)), so
// each pair's elevation is solved from the vacuum ballistic equation.  A salvo is rippled: the
// pairs fire one after another over m_f140 seconds (the flight-time difference between the near
// and far edge of the pattern, so the bombs land at about the same time).  "launches" is the
// number of salvos; after each salvo the spigots are reloaded in "reload_time" seconds (slower at
// a crew factor *m_pA8 < 1).  The bombs are amun_DepthCharge objects kept aligned with their
// velocity (m_bEC).  Not under water, nor with the mount value *m_pA4 >= 0.6 (by its use, damaged).
#include "SimAttached.h"
#include "SimUnit.h"
#include "Amun.h"
#include "SimMath.h"
#include "../property/property.h"
#include "SimSer.h"
#include <math.h>
#include "../Stability/Stability.h"
#define HEDGEHOG_CLASSID        0x3EBEA788

// The net side (0x84 bytes, vftable 0x10035878).
SIM_WEAPON_NET(CSimHedgehogNet, 0x2DD7CB06)

// vftable 0x10035778 (28 slots), 0x150 bytes.
class wpn_Hedgehog : public CSimAttached
{
public:
    int      m_nAC, m_nB0, m_nB4;           // +0xAC  "bomb" prototype, "fire_effect" prototype, "launches" (salvos left)
    float    m_fB8, m_fBC;                  // +0xB8  172, 61: "max_range", "diameter" (m)
    SSimAutoList m_List;                    // +0xC0  in the ship's list of hedgehogs (unit + 0x338)
    int      m_nD0[24];                     // +0xD0  the loaded bombs (amun_DepthCharge controllers), two per spigot pair
    float    m_f130;                        // +0x130  180: "reload_time" (s)
    int      m_n134;                        // +0x134  (float) the reload countdown
    float    m_f138, m_f13C, m_f140, m_f144, m_f148, m_f14C;   // +0x138  delay between salvos, delay to the next salvo, ripple duration, ripple timer, launch speed (m/s), (int) salvos ordered

    __declspec(noinline) wpn_Hedgehog(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)   // FITTED noinline (out of line in the original: this in esi)
    {
        m_nAC = 0;
        m_nB0 = 0;
        m_nB4 = 0;
        m_fB8 = 172.0f;
        m_fBC = 61.0f;
        memset(m_nD0, 0, sizeof(m_nD0));
        m_n134 = 0;
        m_f138 = m_f13C = 0;
        m_f140 = m_f144 = 0;
        m_f148 = m_f14C = 0;
        m_f130 = 180.0f;
    }
    wpn_Hedgehog(wpn_Hedgehog &other) : CSimAttached(other)
    {
        m_nAC = other.m_nAC;
        m_nB0 = other.m_nB0;
        m_nB4 = other.m_nB4;
        m_fB8 = other.m_fB8;
        m_fBC = other.m_fBC;
        memset(m_nD0, 0, sizeof(m_nD0));
        m_f130 = other.m_f130;
        m_n134 = 0;
        m_f138 = m_f13C = 0;
        m_f140 = m_f144 = 0;
        m_f148 = m_f14C = 0;
    }
    virtual ~wpn_Hedgehog() {}   // declared: the original's ??_G stores this class's vptr first
    virtual unsigned int GetClassID() { return HEDGEHOG_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == HEDGEHOG_CLASSID || CSimAttached::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new wpn_Hedgehog(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1000f920
    virtual int Init();                                                    // 0x1000f970
    virtual void Update(float dt);                                         // 0x1000fe20
    virtual void CreateNet();                                              // 0x1000f930
    virtual bool vf26();                                                   // 26 0x1000fab0  load the spigots
    virtual void Fire(int n, float a, float b);                                     // 27 0x1000fda0
};

class wpn_HedgehogClass : public CRuntimeProps
{
public:
    __declspec(noinline) wpn_HedgehogClass();  // 0x1000f530 (FITTED noinline: out of line in the original)
    virtual unsigned int GetClassID() { return HEDGEHOG_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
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

// FITTED placement: the class ctor (0x206 bytes in the original: the property table), kept four lines below the
// annotation list above: ltcgmatch binds a definition within four lines of an annotation to it,
// and this one used to take 0x1000f800 (the ??_G), leaving its own STUB to an adjustor thunk.
// FUNCTION: SH3SIM 0x1000f530
wpn_HedgehogClass::wpn_HedgehogClass()
{
    ExportClass("wpn_Hedgehog", "wpn_Hedgehog Render Controller.", (RuntimeCategory)1001,
        new CGroupProp("ammo_storage", "The hedgehog's ammo storage.", 0,
            new CInstanceProp("bomb", "object->amun_DepthCharge", "The bomb's type.", (void *)0xAC,
                (sRuntimeInstance **)sObject::globallist, 0, 0,
            new CCopyProp("launches", "int", "The availabele number of launches", (void *)0xB4, 4,0)),
        new CInstanceProp("fire_effect", "object", "The hedgehog's fire effect.", (void *)offsetof(wpn_Hedgehog, m_nB0),
            (sRuntimeInstance **)sObject::globallist, 0, 0,
        new CCopyProp("max_range", "float", "The maximum range of launches", (void *)offsetof(wpn_Hedgehog, m_fB8), 4,
        new CCopyProp("diameter", "float", "The circular pattern diameter", (void *)offsetof(wpn_Hedgehog, m_fBC), 4,
        new CCopyProp("reload_time", "float", "Time to reload a depth charge [s].", (void *)offsetof(wpn_Hedgehog, m_f130), 4,0))))));
}
ENG_ASSERT_OFFSET(wpn_Hedgehog, m_nB0, 0xb0);
ENG_ASSERT_OFFSET(wpn_Hedgehog, m_fB8, 0xb8);
ENG_ASSERT_OFFSET(wpn_Hedgehog, m_fBC, 0xbc);
ENG_ASSERT_OFFSET(wpn_Hedgehog, m_f130, 0x130);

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

// The launch speed for the maximum range m_fB8 (+1 m) and the spread of the pattern between the
// two ranges m_fB8 and m_fB8 - m_fBC; the mount's animation stopped and the spigots loaded.
// FUNCTION: SH3SIM 0x1000f970
int wpn_Hedgehog::Init()
{
    if (CSimController::Init())
        return 1;
    Bind();
    if (!FindController(0, 0x2DD99997, 0))
        return 1;
    m_List.m_nC = (int)this;
    m_List.Link((sAutoList **)((char *)m_Link.m_pTarget + 0x338));
    float v = (float)sqrt((m_fB8 + 1.0f) * 9.8100004f);
    m_f148 = v;
    float inv = 1.0f / v;
    float a = 9.8100004f * inv;
    float b = a * inv;
    float hi = b * m_fB8;
    float lo = (m_fB8 - m_fBC) * b;
    hi = (float)sqrt(1.0f - (float)sqrt(1.0f - hi * hi));
    lo = (float)sqrt(1.0f - (float)sqrt(1.0f - lo * lo));
    float s = (float)sqrt(2.0);
    m_f140 = (hi - lo) / a * s;
    if (m_nAC && m_nB4 > 0) {
        STAB_DO(if (*(char **)((char *)m_nAC + 0x28)) *(float *)(*(char **)((char *)m_nAC + 0x28) + 0xA8) = 1.0f) STAB_ORIG(*(float *)(*(char **)((char *)m_nAC + 0x28) + 0xA8) = 1.0f)   // our view; SIM-115: no geometry
        SimForAllCtls((sObject *)m_nAC, SimStopCtls, 0, 0, true);
        vf26();
    }
    running = false;
    return 0;
}

// The two charges of a spigot pair, each a copy of the charge object m_nAC under the mount.   // FITTED
__forceinline sObject *SimHedgeClone(sObject *a, sObject *parent)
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

// SimFindCtl without the recursion, inlined here (Sim.cpp keeps its out-of-line copy).   // FITTED
__forceinline sRuntimeInstance *SimFindCtlHere(sObject *obj, unsigned int id)
{
    if (obj) {
        sRuntimeInstance *c;
        for (c = (sRuntimeInstance *)obj->_unk_0xa0; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
    }
    return 0;
}

// Load the empty spigot pairs: 12 pairs on an arc of the pattern's width m_fBC at range m_fB8,
// each pair's two charges side by side, set to the elevation that reaches its point at the
// launch speed m_f148 (45 degrees when out of reach) and turned towards it.
// FUNCTION: SH3SIM 0x1000fab0
bool wpn_Hedgehog::vf26()
{
    if (!m_nAC || m_nB4 <= 0)
        return false;
    if (m_bMaster && *m_pA4 >= 0.6f)
        return false;
    float h = -*(float *)(*(char **)((char *)m_nAC + 0x28) + 0x78);   // our view
    int *slot = m_nD0;
    for (int i = 0; i < 12; i++, slot += 2) {
        if (slot[0] || slot[1])
            continue;
        sObject *o[2];
        o[0] = SimHedgeClone((sObject *)m_nAC, (sObject *)target);
        o[1] = SimHedgeClone((sObject *)m_nAC, (sObject *)target);
        float zoff = ((i >> 1) - 2.5f) * 0.03f;
        float xoff = ((i & 1) + 0.5f) * 0.03f;
        float elev = 0.785398126f;          // P9: 0x3f490fda, the original's 45 deg (0.78539819f gave 0x3f490fdb)
        float az = (i + 0.5f) * 0.26179937f;
        float y = (float)sin(az) * m_fBC * 0.5f;
        float x = ((float)cos(az) - 1.0f) * m_fBC * 0.5f + m_fB8;
        float yaw = (float)atan2(y, x);
        float v2 = m_f148 * m_f148;
        float d = (float)sqrt(x * x + y * y) * 9.8100004f;
        float disc = v2 * v2 - d * d;
        if (disc >= 0)
            elev = (float)atan((v2 - (float)sqrt(disc)) / d);
        float ty = (float)sin(elev) * h;
        float tz = (float)cos(elev) * h + zoff;
        // o[n] in index form: the array is re-read after SetRotation (and SimFindCtlHere keeps its null
        // test), and the slot pointer q stays its own induction variable, as in the original.
        int *q = slot;
        int n = 0;
        for (int k = -1; k < 3; k += 2, n++) {
            o[n]->local.t[0] = xoff * k;
            o[n]->local.t[1] = ty;
            o[n]->local.t[2] = tz;
            o[n]->local.SetRotation(elev, -(k * yaw), 0, (AxisMode)4);
            o[n]->local.flag = true;
            *q++ = (int)SimFindCtlHere(o[n], 0x30022BA9);
        }
    }
    ((sObject *)target)->UpdateMatrix(1);
    return true;
}
// A salvo of up to n bombs (not under water, not with the mount damaged): Update fires them.
// FUNCTION: SH3SIM 0x1000fda0
void wpn_Hedgehog::Fire(int n, float a, float b)
{
    if (((sObject *)target)->world.t[1] < 0 || !m_nD0[0])
        return;
    if (m_bMaster && *m_pA4 >= 0.6f)
        return;
    int k = n < m_nB4 ? n : m_nB4;
    if ((*(int *)&m_f14C = k) <= 0) {
        *(int *)&m_f14C = 0;
        return;
    }
    m_f138 = b;
    m_f13C = a;
    running = true;
}

bool SimNetMaster(CSimController *c);                                       // Cannon.cpp 0x1000c0b0

// The mount's cycle: after a reload (m_n134 as a float, at the crew's rate) the spigots are loaded again and
// the next salvo waits; a salvo (m_f14C bombs left, m_f13C its delay) fires the loaded spigots as
// the ripple timer m_f144 runs down over m_f140: each charge is released into the boat's frame with
// the mount's launch speed (m_f148, +-1%) along its axis plus the mount's point velocity, its
// splash object (m_nB0) left at the mount.  Not without a unit, nor with the mount damaged.
// Written in the twenty-second pass, enabled in the twenty-third (vf26 no longer longer than the original).
// FUNCTION: SH3SIM 0x1000fe20
void wpn_Hedgehog::Update(float dt)
{
    CSimUnitBase *u = (CSimUnitBase *)m_Link.m_pTarget;
    if (u->target && !(m_bMaster && *m_pA4 >= 0.6f)) {
        if (*(float *)&m_n134 != 0) {
            *(float *)&m_n134 -= dt * *m_pA8;
            if (!(*(float *)&m_n134 <= 0))
                return;
            *(float *)&m_n134 = 0;
            if (vf26()) {
                m_f13C -= m_f130;
                return;
            }
        } else if (*(int *)&m_f14C > 0) {
            if (m_f13C != 0) {
                m_f13C -= dt;
                if (m_f13C > 0)
                    return;
                m_f13C = 0;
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
            if (m_f144 == 0) {
                m_f144 = m_f140;
                if (SimNetMaster(this))
                    m_pNet->Message(0x977, 0, 0);
            }
            m_f144 -= dt;
            if (m_f144 < 0)
                m_f144 = 0;
            int n = 12;
            int *slot = m_nD0;
            for (; n > 0 && n * m_f140 >= m_f144 * 12.0f; n--, slot += 2) {
                if (!slot[0])
                    continue;
                int *q = slot;
                for (int k = 2; k; k--, q++) {
                    amun_DepthCharge *c = (amun_DepthCharge *)*q; STAB_DO(if (!c) continue)   // SIM-117: half a pair
                    SimForAllCtls((sObject *)c->target, SimRunCtls, 0, 0, true);
                    ((sObject *)c->target)->ChangeParent(uo->parent, true);
                    float (&m)[3][3] = ((sObject *)c->target)->local.m;
                    c->m_vVel[0] = m[0][2];
                    c->m_vVel[1] = m[1][2];
                    c->m_vVel[2] = m[2][2];
                    float sp = SimRandom(0.99f, 1.01f) * m_f148 * 0.1f;
                    float *vel = c->m_vVel;   // FITTED (the original's last store stays before m_bEC's)
                    vel[0] = sp * vel[0] + v[0];
                    vel[1] = sp * vel[1] + v[1];
                    vel[2] = sp * vel[2] + v[2];
                    c->m_bEC = true;
                    c->m_bMaster = m_bMaster;
                    c->m_Link.Set(m_Link.m_pTarget);
                    *q = 0;
                    sObject *a = (sObject *)m_nB0;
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
            if (m_f144 != 0)
                return;
            if (--m_nB4 < 0)
                m_nB4 = 0;
            if (--*(int *)&m_f14C < 0)
                *(int *)&m_f14C = 0;
            if (m_nB4)
                *(float *)&m_n134 = m_f130;
            if (*(int *)&m_f14C)
                m_f13C = m_f138;
            return;
        }
    }
    running = false;
}

// ---------------------------------------------------------------- CSimHedgehogNet
// Its members are TU 30's (SimNet.cpp range 0x1002b4b0-0x1002b76f); written here, where the class
// is declared (FITTED placement).
bool SimWriteInt(CMsgStream *s, unsigned int x);                        // 0x100255b0 (SimNetEx.cpp)

// FUNCTION: SH3SIM 0x1002b4b0
int CSimHedgehogNet::SendNetMessage(int msg, unsigned int p1, unsigned int p2)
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
        w->m_f138 = w->m_f13C = 0;
        if (w->m_f144 != 0.0f)
            w->Update(w->m_f144);
        if (*(float *)&w->m_n134 != 0.0f) {
            w->m_n134 = 0;
            w->vf26();
        }
        *(int *)&w->m_f14C = 1;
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
        SimWriteInt(s, w->m_nB4);
    else
        SimReadInt(s, &w->m_nB4);
    SimSerInt(s, &w->m_n134);
    SimSerInt(s, &w->m_f13C);
    SimSerInt(s, &w->m_f144);
    if (s->writing)
        SimWriteInt(s, *(unsigned int *)&w->m_f14C);
    else
        SimReadInt(s, &w->m_f14C);
    SimSerByte(s, (unsigned char *)&w->running);
    if (s->writing) {
        unsigned int bits = 0;
        for (int i = 0; i < 24; i++) {
            bits <<= 1;
            if (w->m_nD0[i])
                bits |= 1;
        }
        SimPutInt(s, bits);
    } else {
        int bits;
        SimReadInt(s, &bits);
        for (int i = 23; i >= 0; i--) {
            if (!(bits & 1) && w->m_nD0[i]) {
                sObject *o = (sObject *)((CSimController *)w->m_nD0[i])->target;
                if (o->parent)
                    o->parent->RemoveChild(o, false, true);
                else
                    o->DeleteMe();
                w->m_nD0[i] = 0;
            }
            bits >>= 1;
        }
    }
}
