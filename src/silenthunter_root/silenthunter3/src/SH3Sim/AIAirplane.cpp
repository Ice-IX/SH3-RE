// AIAirplane.cpp - cmdr_AIAirplane, the airplane AI commander (our file name; the runtime class
// name "cmdr_AIAirplane", its description and the property names are attested).  TU 15 of the
// map in re/docs/sh3sim.md: 0x10015710-0x1001631f.  It opens with the IsKindOf chain of its
// bases (cmdr_AIUnit, cmdr_AIFight, cmdr_AIShip), which this object references first.  Member
// names are ours (Sim/AICmdr.h).
//
// Image: SH3Sim.act.  In game terms: the AI pilot of an aircraft.  It is a ship commander (so it
// shares the detection, target choice and gunnery logic) with its own flying (vf37) and loss
// rule (vf39).  With a target and bombs aboard it manoeuvres in range (25 s of cruise flight):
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
    // P10: slot 32 is cmdr_AIFight's `return true` (0x10001020) in the original's table, not cmdr_AIShip's
    // submarine-contact orders (vf32 0x1001aae0): an airplane takes no group orders.
    virtual bool vf32(int) { return true; }                                // 32 (0x10001020)
    virtual void vf37(float dt);                                           // 37 0x10015a00
    virtual void vf38() {}                                                 // 38 (0x10026810)
    virtual void vf39();                                                   // 39 0x10016170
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
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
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

// The airplane (unit_Airplane, Airplane.cpp) as the commander sees it.   // our view
struct SSimAirplaneView
{
    char          _0[0x130];
    SAIGroup     *m_pGroup;                 // +0x130
    char          _134[0x2a8 - 0x134];
    float         m_f2A8;                   // +0x2A8  the speed
    char          _2ac[0x318 - 0x2ac];
    float         m_f318;                   // +0x318  the cruise speed
    char          _31c[0x340 - 0x31c];
    sVirtual     *m_p340;                   // +0x340  gets 0x177C9549 when diving
    char          _344[0x3d0 - 0x344];
    int           m_nBombs;                 // +0x3D0
    SSimAutoList *m_pBombs;                 // +0x3D4  the bomb bay (m_nC: an amun_Bomb)
    int           m_n3D8;
    float         m_fMinHeight;             // +0x3DC
};
#define AP(u) ((SSimAirplaneView *)(u))     // our view

// A bomb of the bay: slot 27 releases it after a delay (it leaves the bay).   // our view
class CSimBombView
{
public:
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3(); virtual void v4();
    virtual void v5(); virtual void v6(); virtual void v7(); virtual void v8(); virtual void v9();
    virtual void v10(); virtual void v11(); virtual void v12(); virtual void v13(); virtual void v14();
    virtual void v15(); virtual void v16(); virtual void v17(); virtual void v18(); virtual void v19();
    virtual void v20(); virtual void v21(); virtual void v22(); virtual void v23(); virtual void v24();
    virtual void v25(); virtual void v26();
    virtual void Release(float delay);                                     // 27
};

// The target's position relative to a point (as AIShip.cpp's).   // FITTED
inline void SimSub3(float *d, const float *a, const float *b)
{
    d[0] = a[0] - b[0];
    d[1] = a[1] - b[1];
    d[2] = a[2] - b[2];
}

// A fast square root through the float's exponent (as AIFight.cpp's).   // FITTED
__forceinline float SimFastSqrt(float x) { *(unsigned int *)&x = (*(unsigned int *)&x >> 1) + 0x1FBC4B00; return x; }

// An exponentially distributed random time (as AIFight.cpp's).   // FITTED
__forceinline float SimRandExp() { return 22.18071f - (float)log((float)Random32() + 1.1754944e-38f); }

// The airplane's attack: with a target point, the approach (climb away when behind and close, run
// in from range, dive on it), then the bomb release (a level bomber drops a stick over the target
// spaced by its speed, a dive bomber one bomb at the computed release point); without one, fly
// the group's waypoints.
// FUNCTION: SH3SIM 0x10015a00
void cmdr_AIAirplane::vf37(float dt)
{
    CAIPoint *t = (CAIPoint *)m_nFC;
    CSimUnit *u = (CSimUnit *)m_nF8;
    if (t && t->m_p14 && AP(u)->m_pBombs) {
        float range = AP(u)->m_f318 * 25.0f;
        CSimUnit *tu = (CSimUnit *)((CSimLinked *)t->m_Link.m_pTarget)->m_Link.m_pTarget;
        float hmax = (float)tan(0.26179937f) * range;
        float d[3];
        SimSub3(d, u->m_Frame.t, &t->m_f74);
        d[1] = 0;
        float dist = Normalize(*(float (*)[3])d, *(float (*)[3])d);
        float pos[3];
        float dot = d[0] * u->m_Frame.r.m[0][2] + d[2] * u->m_Frame.r.m[2][2];
        if (dot < 0 && dist < 200.0f) {
            pos[1] = u->m_Frame.t[1];
            pos[0] = u->m_Frame.r.m[0][2] * 100.0f + u->m_Frame.t[0];
            pos[2] = u->m_Frame.r.m[2][2] * 100.0f + u->m_Frame.t[2];
            if (AP(u)->m_p340)
                AP(u)->m_p340->Message(0x177C9549, 0, 0);
        } else if (dot > 0 && dist < range) {
            t = (CAIPoint *)m_nFC;
            pos[0] = d[0] * range * 1.1f + t->m_f74;
            pos[1] = hmax;
            pos[2] = d[2] * range * 1.1f + t->m_f7C;
        } else if (range * 0.5f > dist) {
            float k = AP(u)->m_pBombs ? u->m_Frame.t[1] * 0.025f : dist * 0.0033333334f;
            t = (CAIPoint *)m_nFC;
            k = (m_fSkill + 0.2f) * t->m_fSpeed * k;
            k = k + k;
            pos[0] = k * t->m_f8C + t->m_f74;
            pos[1] = t->m_f78 + tu->m_v118[1] - (float)tan(0.026179938f) * dist;
            pos[2] = k * t->m_f94 + t->m_f7C;
            if (AP(u)->m_p340)
                AP(u)->m_p340->Message(0x177C9549, 0, 0);
        } else {
            t = (CAIPoint *)m_nFC;
            pos[0] = t->m_f74;
            pos[1] = hmax;
            pos[2] = t->m_f7C;
        }
        if (m_bLevelBomber) {
            SAIGroup *g = AP(m_nF8)->m_pGroup;
            if (g->m_nWaypoint < g->m_nWaypoints)
                pos[1] = ((SSimPos *)AP(m_nF8)->m_pGroup->m_ppWaypoints[AP(m_nF8)->m_pGroup->m_nWaypoint])->y;
            else
                pos[1] = u->m_Frame.t[1];
        }
        float sp = AP(u)->m_f318 * 1.2f;
        u->Message(2, (unsigned int)pos, *(unsigned int *)&sp);
        AP(u)->m_fMinHeight = m_fMinHeight > 50.0f ? m_fMinHeight : 50.0f;
        t = (CAIPoint *)m_nFC;
        float ty = t->m_f78 > 0 ? t->m_f78 : 0;
        t = (CAIPoint *)m_nFC;
        d[0] = t->m_f74 - u->m_Frame.t[0];
        d[1] = ty - u->m_Frame.t[1];
        d[2] = t->m_f7C - u->m_Frame.t[2];
        float fwd = d[0] * u->m_Frame.r.m[0][2] + d[2] * u->m_Frame.r.m[2][2];
        if (fwd > 1.0f && d[1] < -20.0f) {
            bool level = m_bLevelBomber;
            if ((level || dist < SimMax(AP(u)->m_f2A8 * 3.0f, 250.0f)) && AP(u)->m_pBombs &&   // P10: the distance, as the original (not fwd)
                fabs(d[0] * u->m_Frame.r.m[0][0] + d[2] * u->m_Frame.r.m[2][0]) < 50.0f - (1.0f - m_fSkill) * d[1] * 0.1f) {
                float v = SimFastSqrt(u->m_vV[0] * u->m_vV[0] + u->m_vV[2] * u->m_vV[2]);
                float fall = (SimFastSqrt(u->m_vV[1] * u->m_vV[1] + u->m_Frame.t[1] * 19.62f) + u->m_vV[1]) * v * 0.101936795f;
                float tol = 500.0f - m_fSkill * 450.0f;
                if (level) {
                    if (AP(u)->m_nBombs > 1)
                        tol = (AP(u)->m_nBombs - 1) * 40.0f + tol;
                    if (fabs(fwd - fall) < tol && SimRandExp() < v / tol * 2.0f * dt) {
                        dt = 0;
                        float step = SimMax(40.0f / v, 0.25f);
                        while (AP(u)->m_pBombs) {
                            dt = SimMax(SimRandExp() * step, 0.25f) + dt;
                            ((CSimBombView *)AP(u)->m_pBombs->m_nC)->Release(dt);
                        }
                    }
                } else {
                    float k = (fwd - fall + tol) * 0.5f;
                    if (k > 0.1f && k < tol) {
                        float e = SimRandExp();
                        if (e < SimMin(v / k, 4.0f) * dt)
                            ((CSimBombView *)AP(u)->m_pBombs->m_nC)->Release(0);
                    }
                }
            }
        }
    } else {
        SAIGroup *g = AP(m_nF8)->m_pGroup;
        if (g->m_nWaypoint < g->m_nWaypoints) {
            AP(u)->m_fMinHeight = m_fMinHeight;
            g = AP(m_nF8)->m_pGroup;
            SSimPos *w = (SSimPos *)g->m_ppWaypoints[g->m_nWaypoint];
            float *o = (*(sObject **)((char *)m_pGame->m_pScene + 0x2240))->local.t;
            float p[3];
            p[0] = (float)(w->x - o[0] * 10.0f);
            p[1] = w->y - o[1] * 10.0f;
            p[2] = (float)(w->z - o[2] * 10.0f);
            float dx = p[0] - u->m_Frame.t[0];
            float dz = p[2] - u->m_Frame.t[2];
            if (dx * dx + dz * dz < 90000.0f) {
                g = AP(m_nF8)->m_pGroup;
                if (g->m_nWaypoint < g->m_nWaypoints)
                    NextWaypoint();
                else {
                    float sp = 0;
                    u->Message(2, 0, *(unsigned int *)&sp);
                }
            } else {
                float sp = *(float *)((char *)AP(m_nF8)->m_pGroup + 0x7c) * 0.51499933f;
                u->Message(2, (unsigned int)p, *(unsigned int *)&sp);
            }
        }
    }
}

// The airplane's damage state for vf39: the wings' parts (+0x34C, 0x2C bytes each; the part's
// damage at *m_pA4) and the hull records (unit_Ship's +0x320, 0x20 bytes: the record's damage
// slot in its owner's table and its part).   // our views
struct SSimWingPart
{
    char   _0[0xa4];
    float *m_pDamage;                       // +0xA4  (CSimAttached::m_pA4)
};
struct SSimPlaneWing
{
    SSimWingPart *m_pPart;                  // +0x00
    char          _4[0x10 - 0x4];
    float         m_f10;                    // +0x10
    char          _14[0x2c - 0x14];
};
struct SSimRecOwner
{
    char     _0[0xc];
    float  **m_ppDamage;                    // +0x0C
};
struct SSimPlaneRec
{
    int           m_n0;
    SSimRecOwner *m_pOwner;                 // +0x04
    int           m_n8, m_nC;
    SSimWingPart *m_pPart;                  // +0x10
    char          _14[0x20 - 0x14];
};
struct SSimPlaneState
{
    char           _0[0x320];
    SSimPlaneRec  *m_pRecs;                 // +0x320
    int            m_nRecs;                 // +0x324
    char           _328[0x34c - 0x328];
    SSimPlaneWing  m_Wings[3];              // +0x34C
};
#define PS(u) ((SSimPlaneState *)(u))       // our view

// unit_Ship's slot 41 with its two arguments (Hydro.h declares it without them).   // our view
class CSimShip41
{
public:
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3(); virtual void v4();
    virtual void v5(); virtual void v6(); virtual void v7(); virtual void v8(); virtual void v9();
    virtual void v10(); virtual void v11(); virtual void v12(); virtual void v13(); virtual void v14();
    virtual void v15(); virtual void v16(); virtual void v17(); virtual void v18(); virtual void v19();
    virtual void v20(); virtual void v21(); virtual void v22(); virtual void v23(); virtual void v24();
    virtual void v25(); virtual void v26(); virtual void v27(); virtual void v28(); virtual void v29();
    virtual void v30(); virtual void v31(); virtual void v32(); virtual void v33(); virtual void v34();
    virtual void v35(); virtual void v36(); virtual void v37(); virtual void v38(); virtual void v39();
    virtual void v40();
    virtual void vf41(int a, int b);                                       // 41
};

// The airplane is lost (too low, a wing part broken, or the hull half destroyed): engines and
// controls off, the commander leaves.
// FUNCTION: SH3SIM 0x10016170
void cmdr_AIAirplane::vf39()
{
    CSimUnit *u = (CSimUnit *)m_nF8;
    if (u->m_Frame.t[1] < 2.0f || *PS(u)->m_Wings[0].m_pPart->m_pDamage > 0.5f ||
        *PS(u)->m_Wings[1].m_pPart->m_pDamage > 0.5f || *PS(u)->m_Wings[2].m_pPart->m_pDamage > 0.5f) {
    } else {
        int n = PS(u)->m_nRecs;
        float sum = 0;
        for (int i = 0; i < PS(u)->m_nRecs; i++)
            sum += 1.0f - (1.0f - *PS(u)->m_pRecs[i].m_pOwner->m_ppDamage[i]) * (1.0f - *PS(u)->m_pRecs[i].m_pPart->m_pDamage);
        if (!(sum >= n * 0.5f))
            return;
    }
    AP(u)->m_fMinHeight = 0;
    ((CSimShip41 *)u)->vf41(0, -1);
    float f = 0;
    u->Message(0, *(unsigned int *)&f, 0);
    u->Message(1, 2, 0);
    f = -0.1f;
    u->Message(1, 0, *(unsigned int *)&f);
    f = -0.1f;
    u->Message(1, 1, *(unsigned int *)&f);
    f = 0;
    u->Message(2, 0, *(unsigned int *)&f);
    if (*PS(u)->m_Wings[2].m_pPart->m_pDamage > 0.9f)
        PS(u)->m_Wings[0].m_f10 = PS(u)->m_Wings[1].m_f10 = -0.5f;
    Leave(0);
}
