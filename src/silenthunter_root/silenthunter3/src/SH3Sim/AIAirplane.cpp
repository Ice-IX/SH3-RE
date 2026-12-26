// AIAirplane.cpp - cmdr_AIAirplane, the airplane AI commander (our file name; the runtime class
// name "cmdr_AIAirplane", its description and the property names are attested).  TU 15 of the
// map in re/archive/docs/sh3sim.md: 0x10015710-0x1001631f.  It opens with the IsKindOf chain of its
// bases (cmdr_AIUnit, cmdr_AIFight, cmdr_AIShip), which this object references first.  Member
// names are ours (Sim/AICmdr.h).
//
// Image: SH3Sim.act.  In game terms: the AI pilot of an aircraft.  It is a ship commander (so it
// shares the detection, target choice and gunnery logic) with its own flying (Navigate) and loss
// rule (CheckDamage).  With a target and bombs aboard it manoeuvres in range (25 s of cruise flight):
// climbing away when it has overflown the target, running in at a shallow height, diving on it,
// and releasing bombs when the target is ahead, at least 20 m below and nearly on the flight line
// (the allowed side error grows with height and lack of skill).  The release point uses the bomb's
// fall time from the current height and climb rate, (v_y + sqrt(v_y^2 + 2 g h)) / g, times the
// ground speed; the along-track tolerance is 500 - 450 * skill metres.  A "level_bomber" keeps its
// waypoint altitude and drops the whole stick (spaced at least 40 m or 0.25 s, +40 m tolerance per
// extra bomb); a dive bomber releases one bomb at a time.  "min_height" (at least 50 m) is the
// lowest altitude it flies at.  Without a target it flies the group's waypoints (300 m capture
// radius) at the waypoint speed.
#include "AICmdr.h"
#include "SimUnit.h"
#include "SimMath.h"
#include "Airplane.h"     // unit_Airplane
#include "Amun.h"         // amun_Bomb
#include <math.h>

#define AIAIRPLANE_CLASSID      0x393F8A7E

// vftable 0x10036538 (40 slots), 0x1a0 bytes.
class cmdr_AIAirplane : public cmdr_AIShip
{
public:
    float m_fMinHeight;                     // +0x198  "min_height"
    bool  m_bLevelBomber;                   // +0x19C  "level_bomber"

    cmdr_AIAirplane(sRuntimeInstance **list, sObject *owner) : cmdr_AIShip(list, owner)
    {
        m_fMinHeight = 50.0f;
        m_bLevelBomber = false;
    }
    cmdr_AIAirplane(cmdr_AIAirplane &other) : cmdr_AIShip(other)
    {
        m_fMinHeight = other.m_fMinHeight;
        m_bLevelBomber = other.m_bLevelBomber;
    }
    virtual ~cmdr_AIAirplane() {}
    virtual unsigned int GetClassID() { return AIAIRPLANE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == AIAIRPLANE_CLASSID || cmdr_AIShip::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new cmdr_AIAirplane(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x100159e0
    virtual int Init() { return cmdr_AIShip::Init(); }
    virtual void LeaveFormation() { cmdr_AIUnit::LeaveFormation(); }
    // slot 32 is cmdr_AIFight's `return true` (0x10001020) in 1.4b's table, not cmdr_AIShip's
    // submarine-contact orders (ReportContact 0x1001aae0): an airplane takes no group orders.
    virtual bool ReportContact(intptr_t) { return true; }                                // 32 (0x10001020)
    virtual void Navigate(float dt);                                           // 37 0x10015a00
    virtual void AvoidCollisions() {}                                                 // 38 (0x10026810)
    virtual void CheckDamage();                                                   // 39 0x10016170
};

class cmdr_AIAirplaneClass : public cmdr_AIShipClass
{
public:
    cmdr_AIAirplaneClass()
    {
        ExportClass("cmdr_AIAirplane", "Airplane unit AI commander.", (RuntimeCategory)1001,
            new CCopyProp("min_height", "float", "Airplane's min flight altitude.", (void *)offsetof(cmdr_AIAirplane, m_fMinHeight), 4,
            new CCopyProp("level_bomber", "bool", "Tells if the airplane is level bomber or not.", (void *)offsetof(cmdr_AIAirplane, m_bLevelBomber), 1, 0)));
    }
    virtual unsigned int GetClassID() { return AIAIRPLANE_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    {
        return new cmdr_AIAirplane(list, (sObject *)id0);
    }
};
ENG_ASSERT_OFFSET(cmdr_AIAirplane, m_fMinHeight, 0x198);
ENG_ASSERT_OFFSET(cmdr_AIAirplane, m_bLevelBomber, 0x19c);

static cmdr_AIAirplaneClass s_AIAirplaneClass;

// FUNCTION: SH3SIM 0x10015710 cmdr_AIUnit::IsKindOf
// FUNCTION: SH3SIM 0x10015750 cmdr_AIFight::IsKindOf
// FUNCTION: SH3SIM 0x100157a0 cmdr_AIShip::IsKindOf
// FUNCTION: SH3SIM 0x100157f0 cmdr_AIAirplane::LeaveFormation
// FUNCTION: SH3SIM 0x10015800 cmdr_AIAirplane::IsKindOf
// FUNCTION: SH3SIM 0x10015850 cmdr_AIAirplane::Clone
// FUNCTION: SH3SIM 0x100158a0 cmdr_AIAirplane::GetClassID
// FUNCTION: SH3SIM 0x100158b0 cmdr_AIAirplaneClass::CreateInstance
// FUNCTION: SH3SIM 0x10015900 ??0cmdr_AIAirplaneClass@@QAE@XZ
// FUNCTION: SH3SIM 0x100159b0 ??_Gcmdr_AIAirplane@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x100159f0 cmdr_AIAirplane::Init

// FUNCTION: SH3SIM 0x100159e0
sRuntimeClass *cmdr_AIAirplane::GetRuntimeClass()
{
    return &s_AIAirplaneClass;
}

#define AP(u) ((unit_Airplane *)(u))


#include "SimInline.h"   // SimFindNamed, SimFindCtlHere, SubFind, SimDupBlock, SimSerFloats, SimAngDist, SimSub3, SimMad3, SimFastSqrt, SimRandExp
#include "../Sim/SimScene.h"   // CGameSim (ours)

#if defined(SH3MOD_DLL)
// SH3OV_UNIT_AI (MOD_API_STEP5_WORKPLAN.md E1): the aircraft's decisions, asked only while a mod owns the role
// (AIShip.cpp's helpers); the VC7.1 build has none of it.
#include "SimModHooks.h"
int SimModAIDecide(cmdr_AIShip *me, int decision, int game, SH3Unit about, float damage, float flooding);
SH3Unit SimModAIPointUnit(intptr_t point);
static bool ModAirDecide(cmdr_AIAirplane *me, int decision)
{
    return !SH3MOD_OWNED(SH3OV_UNIT_AI) ||
           SimModAIDecide(me, decision, 1, SimModAIPointUnit(me->m_nTargetPoint), 0.0f, 0.0f) != 0;
}
#define MOD_DROP(c) ((c) && ModAirDecide(this, SH3AD_BOMB_RELEASE))    // (after the game's roll)
// UnitReleaseBombs (5E E2): count bombs (0: all), a quarter second apart, the first at once.
void SimModReleaseBombs(cmdr_AIShip *me, int count)
{
    CSimUnit *u = (CSimUnit *)me->m_nShip;
    float delay = 0;
    for (int n = 0; AP(u)->m_pBombs && (count <= 0 || n < count); n++, delay += 0.25f)
        ((amun_Bomb *)AP(u)->m_pBombs->m_nMember)->Release(delay);
}
// UnitFlyTo (5E E2, SH3UC_FLY): fly to the mod's point as to a waypoint (Navigate's own call), over the waypoints and
// the attack; within its radius the flight has arrived (the host ends it and tells the mod).
static bool ModFly(cmdr_AIAirplane *me)
{
    SH3ModUnitControl mc;
    if (!me->m_pRecord || SH3MOD_UNIT_CONTROL(SH3MOD_UNIT_HANDLE(me->m_pRecord), &mc) != SH3MOD_OK ||
        !(mc.flags & SH3UC_FLY))
        return false;
    CSimUnit *u = (CSimUnit *)me->m_nShip;
    float *o = (me->m_pGame->m_loader->World())->local.t;
    float p[3];
    p[0] = (float)(mc.orderX - o[0] * 10.0f);
    p[1] = mc.orderAltitude - o[1] * 10.0f;
    p[2] = (float)(mc.orderZ - o[2] * 10.0f);
    AP(u)->m_fMinHeight = me->m_fMinHeight;
    float sp = mc.orderSpeed * 0.51499933f;
    u->Message(2, (uintptr_t)p, *(unsigned int *)&sp);
    float dx = p[0] - u->m_Frame.t[0];
    float dz = p[2] - u->m_Frame.t[2];
    if (dx * dx + dz * dz < mc.orderRadius * mc.orderRadius)
        SH3MOD_UNIT_DONE(SH3MOD_UNIT_HANDLE(me->m_pRecord), SH3UC_FLY);
    return true;
}
#else
#define MOD_DROP(c) (c)
#endif

// The airplane's attack: with a target point, the approach (climb away when behind and close, run
// in from range, dive on it), then the bomb release (a level bomber drops a stick over the target
// spaced by its speed, a dive bomber one bomb at the computed release point); without one, fly
// the group's waypoints.
// FUNCTION: SH3SIM 0x10015a00
void cmdr_AIAirplane::Navigate(float dt)
{
#if defined(SH3MOD_DLL)
    if (SH3MOD_UNITS_CONTROLLED && ModFly(this))
        return;
#endif
    CAIPoint *t = (CAIPoint *)m_nTargetPoint;
    CSimUnit *u = (CSimUnit *)m_nShip;
#if defined(SH3MOD_DLL)
    if (t && t->m_pNotify && AP(u)->m_pBombs && ModAirDecide(this, SH3AD_AIR_ATTACK)) {   // (5E E1: SH3AD_AIR_ATTACK)
#else
    if (t && t->m_pNotify && AP(u)->m_pBombs) {
#endif
        float range = AP(u)->m_Engine.m_fMaxSpeed * 25.0f;
        CSimUnit *tu = (CSimUnit *)((CSimLinked *)t->m_Link.m_pTarget)->m_Link.m_pTarget;
        float hmax = (float)tan(0.26179937f) * range;
        float d[3];
        SimSub3(d, u->m_Frame.t, &t->m_fPosX);
        d[1] = 0;
        float dist = Normalize(*(float (*)[3])d, *(float (*)[3])d);
        float pos[3];
        float dot = d[0] * u->m_Frame.r.m[0][2] + d[2] * u->m_Frame.r.m[2][2];
        if (dot < 0 && dist < 200.0f) {
            pos[1] = u->m_Frame.t[1];
            pos[0] = u->m_Frame.r.m[0][2] * 100.0f + u->m_Frame.t[0];
            pos[2] = u->m_Frame.r.m[2][2] * 100.0f + u->m_Frame.t[2];
            if (AP(u)->m_nSoundCtl)
                ((sVirtual *)AP(u)->m_nSoundCtl)->Message(0x177C9549, 0, 0);
        } else if (dot > 0 && dist < range) {
            t = (CAIPoint *)m_nTargetPoint;
            pos[0] = d[0] * range * 1.1f + t->m_fPosX;
            pos[1] = hmax;
            pos[2] = d[2] * range * 1.1f + t->m_fPosZ;
        } else if (range * 0.5f > dist) {
            float k = AP(u)->m_pBombs ? u->m_Frame.t[1] * 0.025f : dist * 0.0033333334f;
            t = (CAIPoint *)m_nTargetPoint;
            k = (m_fSkill + 0.2f) * t->m_fSpeed * k;
            k = k + k;
            pos[0] = k * t->m_fHeadX + t->m_fPosX;
            pos[1] = (float)((t->m_fPosY + tu->m_vBoxMax[1]) - (x87float)(float)tan(0.026179938f) * dist);
            pos[2] = k * t->m_fHeadZ + t->m_fPosZ;
            if (AP(u)->m_nSoundCtl)
                ((sVirtual *)AP(u)->m_nSoundCtl)->Message(0x177C9549, 0, 0);
        } else {
            t = (CAIPoint *)m_nTargetPoint;
            pos[0] = t->m_fPosX;
            pos[1] = hmax;
            pos[2] = t->m_fPosZ;
        }
        if (m_bLevelBomber) {
            CUnit *g = AP(m_nShip)->m_p;
            if (g->m_nCurWaypoint < g->m_waypoints.m_size)
                pos[1] = AP(m_nShip)->m_p->m_waypoints.m_data[AP(m_nShip)->m_p->m_nCurWaypoint]->m_fY;
            else
                pos[1] = u->m_Frame.t[1];
        }
        float sp = AP(u)->m_Engine.m_fMaxSpeed * 1.2f;
        u->Message(2, (uintptr_t)pos, *(unsigned int *)&sp);
        AP(u)->m_fMinHeight = m_fMinHeight > 50.0f ? m_fMinHeight : 50.0f;
        t = (CAIPoint *)m_nTargetPoint;
        float ty = t->m_fPosY > 0 ? t->m_fPosY : 0;
        t = (CAIPoint *)m_nTargetPoint;
        d[0] = t->m_fPosX - u->m_Frame.t[0];
        d[1] = ty - u->m_Frame.t[1];
        d[2] = t->m_fPosZ - u->m_Frame.t[2];
        float fwd = d[0] * u->m_Frame.r.m[0][2] + d[2] * u->m_Frame.r.m[2][2];
        if (fwd > 1.0f && d[1] < -20.0f) {
            bool level = m_bLevelBomber;
            if ((level || dist < SimMax(AP(u)->m_vBodyVel.v[2] * 3.0f, 250.0f)) && AP(u)->m_pBombs &&   // the distance (not fwd), as 1.4b
                fabs(d[0] * u->m_Frame.r.m[0][0] + d[2] * u->m_Frame.r.m[2][0]) < 50.0f - (1.0f - m_fSkill) * d[1] * 0.1f) {
                float v = SimFastSqrt(u->m_vV[0] * u->m_vV[0] + u->m_vV[2] * u->m_vV[2]);
                float fall = (SimFastSqrt(u->m_vV[1] * u->m_vV[1] + u->m_Frame.t[1] * 19.62f) + u->m_vV[1]) * v * 0.101936795f;
                float tol = 500.0f - m_fSkill * 450.0f;
                if (level) {
                    if (AP(u)->m_nBombs > 1)
                        tol = (AP(u)->m_nBombs - 1) * 40.0f + tol;
                    if (MOD_DROP(fabs(fwd - fall) < tol && SimRandExp() < v / tol * 2.0f * dt)) {
                        dt = 0;
                        float step = SimMax(40.0f / v, 0.25f);
                        while (AP(u)->m_pBombs) {
                            dt = SimMax((float)(SimRandExpX87() * step), 0.25f) + dt;
                            ((amun_Bomb *)AP(u)->m_pBombs->m_nMember)->Release(dt);
                        }
                    }
                } else {
                    float k = (fwd - fall + tol) * 0.5f;
                    if (k > 0.1f && k < tol) {
                        float e = SimRandExp();
                        if (MOD_DROP(e < SimMin(v / k, 4.0f) * dt))
                            ((amun_Bomb *)AP(u)->m_pBombs->m_nMember)->Release(0);
                    }
                }
            }
        }
    } else {
        CUnit *g = AP(m_nShip)->m_p;
        if (g->m_nCurWaypoint < g->m_waypoints.m_size) {
            AP(u)->m_fMinHeight = m_fMinHeight;
            g = AP(m_nShip)->m_p;
            CWaypoint *w = g->m_waypoints.m_data[g->m_nCurWaypoint];
            float *o = (m_pGame->m_loader->World())->local.t;
            float p[3];
            p[0] = (float)(w->m_dX - o[0] * 10.0f);
            p[1] = w->m_fY - o[1] * 10.0f;
            p[2] = (float)(w->m_dZ - o[2] * 10.0f);
            float dx = p[0] - u->m_Frame.t[0];
            float dz = p[2] - u->m_Frame.t[2];
            if (dx * dx + dz * dz < 90000.0f) {
                g = AP(m_nShip)->m_p;
                if (g->m_nCurWaypoint < g->m_waypoints.m_size)
                    NextWaypoint();
                else {
                    float sp = 0;
                    u->Message(2, 0, *(unsigned int *)&sp);
                }
            } else {
                float sp = AP(m_nShip)->m_p->m_fSpeed * 0.51499933f;
                u->Message(2, (uintptr_t)p, *(unsigned int *)&sp);
            }
        }
    }
}

// The airplane's damage state for CheckDamage: the wings' parts (unit_Airplane::m_Wings, after Init each wing's
// m_pObjects[0] is its CSimAttached part, the damage at *m_pBoundDamage) and the propeller records (unit_Ship::m_pRecs:
// the engine's per-propeller damage table m_pPropDamage, the record's part m_pProp).
#include "SimAttached.h"   // CSimAttached::m_pBoundDamage
#define PS(u) ((unit_Airplane *)(u))
inline float SimPartDamage(void *part) { return *((CSimAttached *)part)->m_pBoundDamage; }

// The airplane is lost (too low, a wing part broken, or the hull half destroyed): engines and
// controls off, the commander leaves.
// FUNCTION: SH3SIM 0x10016170
void cmdr_AIAirplane::CheckDamage()
{
    CSimUnit *u = (CSimUnit *)m_nShip;
    if (u->m_Frame.t[1] < 2.0f || SimPartDamage(PS(u)->m_Wings[0].m_pObjects[0]) > 0.5f ||
        SimPartDamage(PS(u)->m_Wings[1].m_pObjects[0]) > 0.5f || SimPartDamage(PS(u)->m_Wings[2].m_pObjects[0]) > 0.5f) {
    } else {
        int n = PS(u)->m_nRecs;
        float sum = 0;
        for (int i = 0; i < PS(u)->m_nRecs; i++)
            sum += 1.0f - (1.0f - *((float **)PS(u)->m_pRecs[i].m_pOwner->m_pPropDamage)[i]) * (1.0f - SimPartDamage(PS(u)->m_pRecs[i].m_pProp));
        if (!(sum >= n * 0.5f))
            return;
    }
    AP(u)->m_fMinHeight = 0;
    ((unit_Ship *)u)->OrderPropeller(0, -1);
    float f = 0;
    u->Message(0, *(unsigned int *)&f, 0);
    u->Message(1, 2, 0);
    f = -0.1f;
    u->Message(1, 0, *(unsigned int *)&f);
    f = -0.1f;
    u->Message(1, 1, *(unsigned int *)&f);
    f = 0;
    u->Message(2, 0, *(unsigned int *)&f);
    if (SimPartDamage(PS(u)->m_Wings[2].m_pObjects[0]) > 0.9f)
        PS(u)->m_Wings[0].m_vPos[2] = PS(u)->m_Wings[1].m_vPos[2] = -0.5f;
    Leave(0);
}
