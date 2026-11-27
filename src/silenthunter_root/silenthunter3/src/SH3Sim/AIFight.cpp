// AIFight.cpp - cmdr_AIFight, the fighting AI commander (FITTED file name; the runtime class name
// "cmdr_AIFight" and its description are attested).  TU 17 of the map in re/docs/sh3sim.md:
// 0x10016600-0x10018d3f.  It opens with the class-definition inlines of the commanders' net
// classes and of CAIPoint.  Member names FITTED (Sim/AICmdr.h).
//
// Image: SH3Sim.act.  In game terms: the AI's eyes and guns, shared by ships, coastal defenses and
// aircraft.  It holds:
// - detection (Detect, vf30): about once a second (every ~10 s when nothing is within any sensor's
//   range) each of the unit's sensors (obj_Sensor: lookout, radar, hydrophone, sonar) tests each
//   enemy unit against its coverage and the [Visual]/[Radar]/[Hydrophone]/[Sonar] model of
//   Data/Cfg/Sim.cfg (range fall-off, sensitivity, target height, fog, light, waves, target area,
//   target and own speed, target noise); a positive probability becomes a detection rate, and a
//   random exponential draw against rate * elapsed time decides the detection; other units on the
//   line of sight block lookouts.  Contacts (CAIPoint) keep position, heading and speed; a contact
//   no longer detected stays "lost" for [AI detection] "Lost contact time" and is dead-reckoned;
// - contact sharing (vf31) with idle friendly commanders of the formation or leaders within 20 km;
// - fire control (vf33): each free gun takes the best visually seen contact by the priority table
//   g_aAIFirePrio, then the smallest turn, then the nearest; it picks the ammunition (AA rounds
//   with a time fuse against aircraft), adds a random aim point on the target's hull, an aim error
//   and a fire delay that shrink with the crew skill, and fires bursts within [AI Cannons] /
//   [AI AA guns] "Max fire range";
// - searchlights at night (light below 0.21): the best contact within 2 km, swept +-45 deg while it
//   is not seen (+-22.5 deg when another sensor has it);
// - star shells (Engage): one illumination round over a position, 250-350 m up, not within 100 m
//   of a burning flare.
#include "AICmdr.h"
#include "SimUnit.h"
#include "Turret.h"
#include "Sensor.h"
#include <math.h>
#include "CPSim.h"
#include "../Stability/Stability.h"
STAB_SWITCH(FixStarShellFlareCheck, 0)
class wpn_Searchlight;
void __stdcall SimLightSweep(wpn_Searchlight *l, float *aim, float range, float speed);   // 0x10011160 (Searchlight.cpp)

// A gun of the unit's armament: wpn_Cannon's layout from +0x11C and its slots 28-37 (the
// searchlights share slot 28).   // FITTED view
class CSimAIGun : public obj_Turret
{
public:
    SSimAutoList m_List;                    // +0x11C  in SSimArmament::m_pWeapons or cmdr_AIFight::m_pUnits
    int      m_n12C;
    unsigned int m_nFlags;                  // +0x130  bit 1: not under AI control
    int      m_nClass;                      // +0x134  g_SimAIWeapons index
    int      m_n138;
    struct { int m_nCount, m_n4; } m_aAmmo[3];  // +0x13C  by ammunition kind
    int      m_n154;                        // +0x154
    char     _158[0x16C - 0x158];
    float    m_f16C;                        // +0x16C  the reload time left
    char     _170[0x178 - 0x170];
    int      m_nBurst;                      // +0x178
    int      m_n17C;                        // +0x17C
    float    m_f180;                        // +0x180
    char     _184[0x199 - 0x184];
    bool     m_bFree;                       // +0x199  not engaged by a commander
    int      m_n19C;                        // +0x19C  firing
    int      m_nAmmo;                       // +0x1A0  the loaded kind

    virtual void Enable(bool on);                                          // 28
    virtual void Aim(float *pos, float *vel);                              // 29
    virtual void Offset(float *v);                                         // 30
    virtual void SetYaw(float a);                                          // 31
    virtual void SetPitch(float a);                                        // 32
    virtual float Elevation(float dist, float range);                      // 33
    virtual void vf34();
    virtual void SetAmmo(int kind);                                        // 35
    virtual void SetRange(float r);                                        // 36
    virtual void Fire(int n, int burst, float delay, int p);               // 37
};

// The fire priorities of the gun classes (AA, main, secondary) per commander kind and target
// kind (negative: never), and the searchlights' per target kind.   // FITTED names
// Indices: [own unit kind 0..6][0 = AA gun, 1 = cannon with AA rounds, 2 = cannon without][target
// kind 0..6]; the kinds come from SimAIKind (AIUnit.cpp) - kind 5 (unit types 300-306) is, by these
// tables and the time-fused AA fire, the aircraft.  Higher is preferred.
int g_aAIFirePrio[7][3][7] = {
    { { 0, 3, 3, 2, 1, 4, 0 }, { 0, 3, 3, 1, 4, 2, 0 }, { 0, 3, 3, 2, 4, -5, 0 } },
    { { 0, 3, 3, 2, 1, 4, 0 }, { 0, 4, 4, 3, 1, 2, 0 }, { 0, 4, 4, 3, 2, -5, 0 } },
    { { 0, 3, 3, 2, 1, 4, 0 }, { 0, 4, 4, 3, 1, 2, 0 }, { 0, 4, 4, 3, 2, -5, 0 } },
    { { 0, 3, 3, 2, 1, 4, 0 }, { 0, 4, 4, 3, 1, 2, 0 }, { 0, 4, 4, 3, 2, -5, 0 } },
    { { 0, 3, 3, 2, 1, 4, 1 }, { 0, 3, 3, 1, 4, 2, 1 }, { 0, 3, 3, 2, 4, -5, 1 } },
    { { 0, 4, 4, 4, 4, 3, 0 }, { 0, 4, 4, 4, 4, 3, 0 }, { 0, 4, 4, 4, 4, -5, 0 } },
    { { 0, 3, 3, 2, 1, 4, 1 }, { 0, 3, 3, 1, 4, 2, 1 }, { 0, 2, 3, 2, 4, -5, 1 } },
};
int g_aAILightPrio[7] = { 0, 3, 3, 1, 3, 5, 0 };

// The game's player object (CGameSim +0x7F8).   // FITTED view
inline sObject *SimPlayer(CGameSim *g) { return *(sObject **)((char *)g + 0x7F8); }

// An exponentially distributed random time (log of a uniform 32-bit value).   // FITTED
__forceinline float SimRandExp() { return 22.18071f - (float)log((float)Random32() + 1.1754944e-38f); }

// A fast square root through the float's exponent.   // FITTED
__forceinline float SimFastSqrt(float x) { *(unsigned int *)&x = (*(unsigned int *)&x >> 1) + 0x1FBC4B00; return x; }

// The point's state from its flags: 3 seen (radar/lookout), 2 heard, 1 lost, 0 none.   // FITTED
// (The flag bits are the sensor types of g_SimDetection: bit 0 visual, 1 radar, 2 hydrophone,
// 3 sonar; so state 3 is bits 0/3 and state 2 bits 1/2.)
__forceinline int SimAIState(unsigned int f) { return (f & 9) ? 3 : (f & 6) ? 2 : (f >> 4) & 1; }

// u is an enemy: the other side, or a neutral turned hostile.   // FITTED
__forceinline bool SimAIEnemy(cmdr_AIUnit *me, cmdr_AIUnit *u)
{
    SAIGroup *g = u->m_pGroup;
    if (!g || g->m_pCmdr != u)
        return false;
    int side = me->m_pGroup->m_nSide;
    return (g->m_nSide ^ side) == 3 || (side == 0 && u->m_dHostile != 0);
}

// The vector helpers of AIShip.cpp (FITTED names).
inline void SimSub3(float *d, const float *a, const float *b)
{
    d[0] = a[0] - b[0];
    d[1] = a[1] - b[1];
    d[2] = a[2] - b[2];
}
inline void SimMad3(float *d, const float *a, float k, const float *b)
{
    d[0] = a[0] * k + b[0];
    d[1] = a[1] * k + b[1];
    d[2] = a[2] * k + b[2];
}

#define SIM_MAX(a, b)   ((a) > (b) ? (a) : (b))     // FITTED

cmdr_AIFightClass::cmdr_AIFightClass()
{
    ExportClass("cmdr_AIFight", "Fight unit AI commander.", (RuntimeCategory)1001, 0);
}

static cmdr_AIFightClass s_AIFightClass;

cmdr_AIFight::cmdr_AIFight(sRuntimeInstance **list, sObject *owner) : cmdr_AIUnit(list, owner)
{
    m_pD8 = 0;
    m_bDC = false;
    m_nE0 = m_nE4 = 0;
    m_pE8 = m_pEC = 0;
    m_nF0 = 0;
    m_fF4 = 0;
    m_bDD = true;
}

cmdr_AIFight::cmdr_AIFight(cmdr_AIFight &other) : cmdr_AIUnit(other)
{
    m_pD8 = 0;
    m_bDC = false;
    m_nE0 = m_nE4 = 0;
    m_pE8 = m_pEC = 0;
    m_nF0 = 0;
    m_fF4 = 0;
    m_bDD = true;
}

cmdr_AIFight::~cmdr_AIFight()
{
    if (m_bStarted) {
        cmdr_AIFight::ClearPoints();
        ReleaseUnits();
    }
}

// FUNCTION: SH3SIM 0x10016600 CSimAIUnitNet::GetClassID
// FUNCTION: SH3SIM 0x10016610 CSimAIUnitNet::IsKindOf
// FUNCTION: SH3SIM 0x10016640 ??0CSimAIFightNet@@QAE@PAVCSimController@@@Z
// FUNCTION: SH3SIM 0x100166c0 CSimAIFightNet::GetClassID
// FUNCTION: SH3SIM 0x100166d0 CSimAIFightNet::IsKindOf
// FUNCTION: SH3SIM 0x100167e0 ??_GCAIPoint@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10016820 cmdr_AIFight::Clone
// FUNCTION: SH3SIM 0x100168c0 cmdr_AIFight::GetClassID
// FUNCTION: SH3SIM 0x100168d0 cmdr_AIFightClass::CreateInstance

// FUNCTION: SH3SIM 0x10016950
CAIPoint::CAIPoint(sAutoList **list) : sAutoList(list)
{
    Reset();
    m_Link.m_ppNotify = &m_p14;
    m_f74 = m_f78 = m_f7C = 0;
    m_f80 = m_f84 = m_f88 = 0;
    m_f8C = m_f90 = m_f94 = 0;
    m_n98 = m_n9C = 0;
    m_nA0 = 0;
    m_nA4 = 0;
}

// FUNCTION: SH3SIM 0x100169f0
void CAIPoint::Reset()
{
    m_nC = 0;
    m_n10 = 0;
    m_p14 = (void *)(m_n18 = 0);
    m_n1C = 0;
    SimUnlink(&m_Link);
    memset(&m_n64, 0, 16);
}

// The highest detection rate of the four sensor types.
// FUNCTION: SH3SIM 0x10016710
float CAIPoint::MaxRate()
{
    return SIM_MAX(SIM_MAX(m_afRate[0], m_afRate[1]), SIM_MAX(m_afRate[2], m_afRate[3]));
}

// The point's unit (its link retargeted; CSimLink::Set inlined).
// FUNCTION: SH3SIM 0x10016780
void CAIPoint::SetUnit(sRefTarget *unit)
{
    m_Link.Set(unit);
}

// Put a point (free or new) into the list of contacts.
// FUNCTION: SH3SIM 0x10016890
void cmdr_AIFight::Activate(CAIPoint *p)
{
    p->m_n10 = 0;
    p->Remove();
    p->Link((sAutoList **)&m_pE8);
}

// Copy a contact (another commander's, vf31; the player's warning point, Detect).
// FUNCTION: SH3SIM 0x10016a50
CAIPoint &CAIPoint::CopyFrom(CAIPoint *src)
{
    m_nC = src->m_nC;
    m_p14 = src->m_p14;
    m_n18 = src->m_n18;
    m_n1C = src->m_n1C;
    m_Link.Set(src->m_Link.m_pTarget);
    memcpy(&m_n64, &src->m_n64, 16);
    m_f74 = src->m_f74;
    m_f78 = src->m_f78;
    m_f7C = src->m_f7C;
    m_f80 = src->m_f80;
    m_f84 = src->m_f84;
    m_f88 = src->m_f88;
    m_f8C = src->m_f8C;
    m_f90 = src->m_f90;
    m_f94 = src->m_f94;
    m_n98 = src->m_n98;
    m_n9C = src->m_n9C;
    m_nA0 = src->m_nA0;
    m_nA4 = src->m_nA4;
    m_n10 = src->m_n10;
    return *this;
}

// FUNCTION: SH3SIM 0x10016b70
sRuntimeClass *cmdr_AIFight::GetRuntimeClass()
{
    return &s_AIFightClass;
}

// FUNCTION: SH3SIM 0x10016b80
void cmdr_AIFight::CreateNet()
{
    new CSimAIFightNet(this);
}

// Binds the armament (the unit's guns, searchlights, sensors); every gun's crew factor points at
// the commander's skill; a unit without sensors gets a default obj_Sensor (not the player's boat:
// 0x3924FC6B is cmdr_AIHumanSub's class id).
// FUNCTION: SH3SIM 0x10016bb0
int cmdr_AIFight::Init()
{
    int r = cmdr_AIUnit::Init();
    if (r)
        return r;
    m_pD8 = (SSimArmament *)m_Link.m_pTarget->Message(SIMMSG_QUERYKIND, SIMMSG_IID_178, 0);
    if (!m_pD8)
        return 1;
    m_bDC = false;
    m_nE0 = m_nE4 = 0;
    ClearPoints();
    ReleaseUnits();
    for (SSimAutoList *w = m_pD8->m_pWeapons; w; w = (SSimAutoList *)w->next)
        ((CSimAttached *)w->m_nC)->m_pA8 = &m_fSkill;
    if (!m_pD8->m_apSensors[0] && !IsKindOf(0x3924FC6B)) {
        obj_Sensor *s = new obj_Sensor((sRuntimeInstance **)&controllers, (sObject *)m_pGame);
        s->Assign(target, 0, 0);
        s->Reset();
        s->Action(0);
    }
    m_fF4 = 0;
    return 0;
}

// FUNCTION: SH3SIM 0x10016ca0
int cmdr_AIFight::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0x4A342CBD) {
        float d[3];
        SimScale(d, (float *)p2, 10.0f);
        for (CAIPoint *p = m_pE8; p; p = (CAIPoint *)p->next) {
            p->m_f74 -= d[0];
            p->m_f78 -= d[1];
            p->m_f7C -= d[2];
        }
    }
    return cmdr_AIUnit::Message(msg, p1, p2);
}

// FUNCTION: SH3SIM 0x10016d20
void cmdr_AIFight::Leave(int p)
{
    cmdr_AIUnit::Leave(0);
    ClearPoints();
    ReleaseUnits();
}

// One sensor pass of the unit u against the contact p: per sensor in range and arc, the chance to
// see u (Sim.cfg's detection factors); a sighting sets the sensor type's bit in the flags and the
// contact's position, direction and speed.  Units between the two (s_p44980) hide u from the
// lookouts.  The player's warning point (cmdr_AIHumanSub +0x198) gets the strongest contact.
// The probability chain per sensor (f: the range fraction between MinRange and MaxRange, sens: the
// sensitivity): pr = 1 / ((1/sens - 1) f^2 + 1), times the height, fog, light, waves, target area
// (at most x5), target speed (up to x2) and noise terms, divided by the own-speed term; then
// (min(pr, 1) - sens) / (1 - sens) > 0 means detectable, and the rate is that times 1/"Detection
// time" - x200 (at least 50) for a contact this sensor already holds unless the "Lose time" draw
// drops it, x200 if another sensor holds it, and up to x10 near the contact's last known position
// (within 150 m, fading with the time since it was last seen).
// FITTED: a dot product (the original reads both operands from memory: no CSE of a[k]*b[k]).
inline float AIDot(const float *a, const float *b) { return a[2] * b[2] + a[1] * b[1] + a[0] * b[0]; }

// FUNCTION: SH3SIM 0x10016d40
void cmdr_AIFight::Detect(CAIPoint *p, cmdr_AIUnit *u, float t)
{
    CSimUnit *o = (CSimUnit *)u->m_Link.m_pTarget;
    CSimUnit *me = (CSimUnit *)m_Link.m_pTarget;
#define hp ((CAIPoint *)((char *)u + 0x198))           // FITTED view of cmdr_AIHumanSub (no local: the original re-derives it)
    if (o->target == SimPlayer(m_pGame) && hp->m_Link.m_pTarget == this)
        SimUnlink(&hp->m_Link);
    float d[3];
    d[0] = o->m_Frame.t[0] - me->m_Frame.t[0];
    d[1] = o->m_Frame.t[1] - me->m_Frame.t[1];
    d[2] = o->m_Frame.t[2] - me->m_Frame.t[2];
    float dist = Normalize(d, d);
    if (dist < 0.1f)
        return;
    p->m_fRange = dist;
    float a[3], b[3];
    VectorInverseRotate(a, me->m_Frame.r.m, d);
    VectorInverseRotate(b, o->m_Frame.r.m, d);
    bool seen = false;
    for (int i = 0; i < 4; i++) {
        obj_Sensor *s = m_pD8->m_apSensors[i];
        if (!s || !s->m_bD8)
            continue;
        p->m_afRate[s->m_nType] = 0;
        if (dist < s->m_fMinRange || dist > s->m_fMaxRange)
            continue;
        m_bDC = true;
        if (d[1] < s->m_fMinElevation || d[1] > s->m_fMaxElevation)
            continue;
        if (a[2] < s->m_fMinBearing || a[2] > s->m_fMaxBearing)
            continue;
        float vis = o->GetWetArea(b, s->m_fMinHeight, s->m_fMaxHeight) - s->m_fMinSurface;
        if (vis <= 0)
            continue;
        float h = me->m_v10C[1] + me->m_Frame.t[1];
        h = (s->m_fMinHeight < 0 || s->m_fMaxHeight < 0) ? -h : h + me->m_v124[1];
        if (h <= 0.001f)
            continue;
        SSimDetection *det = &g_SimDetection[s->m_nType];
        float sens = s->m_fSensitivity != 0 ? s->m_fSensitivity : det->fSensitivity;
        float f = (dist - s->m_fMinRange) / (s->m_fMaxRange - s->m_fMinRange);
        float pr = 1.0f / ((1.0f / sens - 1.0f) * f * f + 1.0f);
#ifdef SH3SIM_CP     // hsie.wolfpack_sensor: the WP_Visual sensor's fixed rule (CPSim.cpp)
        if (g_cpSim)
            pr = CPSimWolfpack(pr, &s->m_fMaxRange, o, dist, this);
#endif
        if (det->fHeightFactor != 0) {
            int up = !(s->m_fMinHeight < 0) && s->m_fMaxHeight >= 0;
            float y = o->m_v10C[up * 3 + 1] + o->m_Frame.t[1];
            float lim = (s->m_fMinHeight < 0 || s->m_fMaxHeight < 0) ? s->m_fMaxHeight : s->m_fMinHeight;
            float k = (SimClamp(y, s->m_fMinHeight, s->m_fMaxHeight) - lim) * det->fHeightFactor;
            pr = (1.0f - 1.0f / (k * k + 1.0f)) * pr;
        }
        if (det->fFogFactor != 0 && (*(_SimMan * volatile *)&s_pSimMan)->m_fDB4 < s->m_fMaxRange) {   // P10: read after the
            float q = (*(_SimMan * volatile *)&s_pSimMan)->m_fDB4 / s->m_fMaxRange;                   // factor test, as the original
            pr = SimMax(1.0f - (1.0f - sens) * (dist / s_pSimMan->m_fDB4) * (1.0f - q * q), 0.0f) * pr;
        }
        if (det->fLightFactor != 0)
            pr = SimMin(o->GetLight(d) * det->fLightFactor, 1.0f) * pr;
        if (det->fWavesFactor != 0) {
            float w = s_pSimMan->m_fWaves * det->fWavesFactor;
            pr = pr / (w * w + 1.0f);
        }
        if (det->fEnemySurfaceFactor != 0)
            pr = SimMin(SimFastSqrt(vis * det->fEnemySurfaceFactor), 5.0f) * pr;
        if (det->fEnemySpeedFactor != 0) {
            double k = det->fEnemySpeedFactor;
            float x = AIDot(o->m_vV, o->m_vV) * k * k;
            pr = (2.0f - 1.0f / (x + 1.0f)) * pr;
        }
        if (det->fSpeedFactor != 0) {
            double k = det->fSpeedFactor;
            float x = AIDot(me->m_vV, me->m_vV) * k * k;
            pr = pr / (x + 1.0f);
        }
        if (det->fNoiseFactor != 0)
            pr = SimClamp(o->vf39() * det->fNoiseFactor, 0.0f, 1.0f) * pr;
        pr = (pr < 1.0f ? pr : 1.0f) - sens;
        if (!(pr <= 0)) {
            seen = true;
            pr /= 1.0f - sens;
            float r = det->fDetectionTime;
            if (p->m_Link.m_pTarget == u) {
                if (p->m_n18 & (1 << s->m_nType)) {
                    if (det->fLoseTime == 0 || !(SimRandExp() < t * det->fLoseTime))
                        r = SimMax(r * 200.0f, 50.0f);
                } else if (p->m_n18 & 0xF)
                    r *= 200.0f;
                else {
                    float ex = o->m_Frame.t[0] - p->m_f74;
                    float ey = o->m_Frame.t[1] - p->m_f78;
                    float ez = o->m_Frame.t[2] - p->m_f7C;
                    float q = ((ez * ez + ex * ex) + ey * ey) * 4.4444445e-05f;
                    if (q < 1.0f)
                        r = ((1.0f - q) * 10.0f / SimClamp(p->m_f10 * 0.005f, 1.0f, 10.0f) + q) * r;
                }
            } else if (p->m_n18) {
                float ex = o->m_Frame.t[0] - p->m_f74;
                float ey = o->m_Frame.t[1] - p->m_f78;
                float ez = o->m_Frame.t[2] - p->m_f7C;
                float q = ((ez * ez + ex * ex) + ey * ey) * 4.4444445e-05f;
                if (q < 1.0f)
                    r = ((1.0f - q) * 10.0f / SimClamp(p->m_f10 * 0.005f, 1.0f, 10.0f) + q) * r;
            }
            p->m_afRate[s->m_nType] = r * pr;
            if (SimRandExp() < t * p->m_afRate[s->m_nType])
                p->m_nFlags |= 1 << s->m_nType;
        }
    }
    if (!seen)
        return;
    float w1 = (float)fabs(d[0] * me->m_Frame.r.m[2][2] - d[2] * me->m_Frame.r.m[0][2]) * me->m_v124[2] + 50.0f;
    if (w1 < me->m_v124[0])
        w1 = me->m_v124[0];
    float w1h = w1 * 0.5f;
    float w2 = (float)fabs(d[0] * o->m_Frame.r.m[2][2] - d[2] * o->m_Frame.r.m[0][2]) * o->m_v124[2];
    if (w2 < o->m_v124[0])
        w2 = o->m_v124[0];
    float w2h = w2 * 0.5f;
    float inv = 1.0f / dist;
    for (SSimAutoList *it = (SSimAutoList *)s_p44980; it; it = (SSimAutoList *)it->next) {
        CSimUnit *h = (CSimUnit *)it->m_nC;
        sObject *obj;
        if (h == me || h == o || !(obj = (sObject *)h->target))
            continue;
        float ex = h->m_Frame.t[0] - me->m_Frame.t[0];
        float ey = h->m_Frame.t[1] - me->m_Frame.t[1];
        float ez = h->m_Frame.t[2] - me->m_Frame.t[2];
        float x = ey * d[1] + ez * d[2] + ex * d[0];
        if (x <= 1.0f || x >= dist)
            continue;
        float hw = (float)fabs(d[0] * h->m_Frame.r.m[2][2] - d[2] * h->m_Frame.r.m[0][2]) * *(float *)((char *)h + 0x188);
        if (hw < *(float *)((char *)h + 0x18C))
            hw = *(float *)((char *)h + 0x18C);
        float hwh = hw * 0.5f;
        float w = (w2h - w1h) * (x * inv) + w1h;
        if (hwh < w || hwh - (float)fabs(ez * d[0] - ex * d[2]) < w)
            continue;
        float y0 = me->m_v118[1] + me->m_Frame.t[1] + 2.0f;
        if ((o->m_v118[1] + o->m_Frame.t[1] - y0) * inv * x + y0
            < (*(float *)((char *)obj->geometry + 0x80) + obj->local.t[1]) * 10.0f) {
            p->m_afRate[0] = 0;
            p->m_nFlags &= ~1;
            break;
        }
    }
    if (o->target == SimPlayer(m_pGame)) {
        float best = SIM_MAX(SIM_MAX(p->m_afRate[0], p->m_afRate[1]), SIM_MAX(p->m_afRate[2], p->m_afRate[3]));
        if (best != 0 && (!hp->m_Link.m_pTarget || hp->MaxRate() < best)) {
            hp->CopyFrom(p);
            hp->m_Link.Set(this);
        }
    }
#undef hp
    if (p->m_nFlags) {
        p->m_Link.Set(u);
        p->m_n1C = u->m_nKind;
        if (u->m_dHostile != 0)
            u->m_dHostile = 86400.0;
        p->m_f74 = o->m_Frame.t[0];
        p->m_f78 = o->m_Frame.t[1];
        p->m_f7C = o->m_Frame.t[2];
        p->m_f80 = d[0];
        p->m_f84 = d[1];
        p->m_f88 = d[2];
        p->m_f8C = o->m_Frame.r.m[0][2];
        p->m_f90 = o->m_Frame.r.m[1][2];
        p->m_f94 = o->m_Frame.r.m[2][2];
        p->m_fDist = dist;
        p->m_fSpeed = (p->m_f94 * o->m_vV[2] + p->m_f90 * o->m_vV[1]) + o->m_vV[0] * p->m_f8C;
        p->m_fAngle = (float)atan2(a[0], a[2]);
        SimWrap(&p->m_fAngle, 0.0f, 6.283185f);
    }
}

// FUNCTION: SH3SIM 0x100179d0
void cmdr_AIFight::ClearPoints()
{
    while (m_pE8)
        delete m_pE8;
    while (m_pEC)
        delete m_pEC;
    m_bDD = true;
}

// The scan: every m_fE0 seconds each contact is checked again (Detect) and kept, lost or freed,
// then every enemy unit not yet a contact is checked; between scans the contacts are moved by
// their speed (a lost contact slows down).
// Details: the scan period is random 0.7-1.3 s (x10 when no unit was within a sensor's range); a
// contact missed for less than 3 s keeps its flags, then it is "lost" (0x10) until
// g_fLostContactTime; a lost contact's speed decays by 0.1545 m/s per second.
// FUNCTION: SH3SIM 0x10017a30
void cmdr_AIFight::vf30(float dt)
{
    m_fE4 += dt;
    if (m_fE4 >= m_fE0) {
        CAIPoint *p = m_pE8, *next;
        bool had = p != 0;                      // FITTED name
        m_bDC = false;
        for (; p; p = next) {
            cmdr_AIUnit *u = (cmdr_AIUnit *)p->m_Link.m_pTarget;
            next = (CAIPoint *)p->next;
            if (u && SimAIEnemy(this, u)) {
                u->m_nA0 = (int)this;
                p->m_n18 = p->m_nFlags & 0xF;
                p->m_nFlags = 0;
                Detect(p, u, m_fE4);
                if (p->m_nFlags & 0xF)
                    p->m_f10 = 0;
                else {
                    p->m_f10 = m_fE4 + p->m_f10;
                    if (p->m_n18 && p->m_f10 < 3.0f)
                        p->m_nFlags |= p->m_n18;
                    else if (p->m_f10 < g_fLostContactTime)
                        p->m_nFlags |= 0x10;
                }
                if ((p->m_nC = SimAIState(p->m_nFlags)) > 0)
                    continue;
            }
            p->Clear();
            p->Remove();
            p->Link((sAutoList **)&m_pEC);
        }
        p = NewPoint();
        for (SSimAutoList *it = (SSimAutoList *)s_p45988; it; it = (SSimAutoList *)it->next) {
            cmdr_AIUnit *u = (cmdr_AIUnit *)it->m_nC;
            if (!u || !SimAIEnemy(this, u))
                continue;
            if (u->m_nA0 != (int)this) {
                Detect(p, u, m_fE4);
                unsigned int f = p->m_nFlags;
                if (f & 0xF) {
                    p->m_n10 = 0;
                    p->m_nC = SimAIState(f);
                    p->m_nFlags = f | 0x20;
                    Activate(p);
                    p = NewPoint();
                }
            } else
                u->m_nA0 = 0;
        }
        float k = 1.0f;
        if (!m_bDC)
            k = 10.0f;
        m_fE0 = SimRandom(0.7f, 1.3f) * k;
        m_fE4 = 0;
        m_bDD = had || m_pE8;
    }
    CSimUnit *me = (CSimUnit *)m_Link.m_pTarget;
    for (CAIPoint *c = m_pE8; c; c = (CAIPoint *)c->next) {
        if (m_fE4 != 0 || (c->m_nFlags & 0x10)) {
            if (c->m_nFlags & 0x10) {
                float v = -c->m_fSpeed;
                if (v != 0) {
                    float m = dt * 0.154499814f;
                    if (v < 0)
                        c->m_fSpeed -= m < -v ? m : -v;
                    else
                        c->m_fSpeed += m < v ? m : v;
                }
            }
            float s = dt * c->m_fSpeed;
            float *pos = &c->m_f74;              // FITTED: the position through a pointer (the original reloads it)
            pos[0] += s * c->m_f8C;
            pos[1] += s * c->m_f90;
            pos[2] += s * c->m_f94;
            float *dir = &c->m_f80;
            dir[0] = pos[0] - me->m_Frame.t[0];
            dir[1] = pos[1] - me->m_Frame.t[1];
            dir[2] = pos[2] - me->m_Frame.t[2];
            c->m_fDist = Normalize(*(float (*)[3])dir, *(float (*)[3])dir);
        }
    }
}

// Share the first contact with an idle fight commander of the side: the formation's (same
// leader), or a leader within 20 km, which is told through slot 32.
// FUNCTION: SH3SIM 0x10017e80
void cmdr_AIFight::vf31()
{
    if (!m_bDD || !m_pE8)
        return;
    cmdr_AIUnit *lead = Leader();
    for (SSimAutoList *it = (SSimAutoList *)s_p45988; it; it = (SSimAutoList *)it->next) {
        cmdr_AIFight *o = (cmdr_AIFight *)it->m_nC;
        if (o == this || !o->m_pGroup || o->m_pGroup->m_nSide != m_pGroup->m_nSide
            || !o->IsKindOf(AIFIGHT_CLASSID))
            continue;
        cmdr_AIFight *t = o;                // FITTED: the target set before the m_pE8 test
        if (o->m_pE8)
            continue;
        cmdr_AIUnit *ol = o->Leader();
        if (ol != lead) {
            t = (cmdr_AIFight *)ol;
            if (!ol || ol->m_nKind == 3 || STAB_SEL(!ol->IsKindOf(AIFIGHT_CLASSID), false) || t->m_pE8)   // SIM-16: a leader that is no fight commander
                continue;
            float *b = ((CSimUnit *)m_Link.m_pTarget)->m_Frame.t;
            float *a = ((CSimUnit *)ol->m_Link.m_pTarget)->m_Frame.t;
            float dx = a[0] - b[0];
            float dy = a[1] - b[1];
            float dz = a[2] - b[2];
            if (dy * dy + (dz * dz + dx * dx) > 4e8f)    // FITTED: the parentheses give the original term order
                continue;
        }
        CAIPoint *p = t->NewPoint();
        t->Activate(p);
        p->CopyFrom(m_pE8);
        p->m_nFlags = 0;
        if (ol != lead)
            ((cmdr_AIFight *)ol)->vf32((int)p);
        return;
    }
}

// Give every gun and searchlight back to the unit.
// FUNCTION: SH3SIM 0x10018010
void cmdr_AIFight::ReleaseUnits()
{
    SSimAutoList *it;
    for (it = m_pD8->m_pWeapons; it; it = (SSimAutoList *)it->next)
        ((CSimAIGun *)it->m_nC)->Enable(false);
    while (m_pUnits) {
        CSimAIGun *g = (CSimAIGun *)m_pUnits->m_nC;
        g->m_bFree = true;
        g->m_List.Remove();
        g->m_List.Link((sAutoList **)&m_pD8->m_pWeapons);
        g->Enable(false);
    }
    for (it = m_pD8->m_pLights; it; it = (SSimAutoList *)it->next) {
        CSimAIGun *l = (CSimAIGun *)it->m_nC;
        SimLightSweep((wpn_Searchlight *)l, 0, 0.0f, 0.0523598753f);
        l->Enable(false);
    }
}

// Engage a gun: aim, range and fire order, then into the engaged list.
// FUNCTION: SH3SIM 0x100180d0
void cmdr_AIFight::Assign(CSimAIGun *g, float yaw, float pitch, float range, float delay)
{
    g->m_bFree = false;
    g->Enable(true);
    g->SetYaw(yaw);
    g->SetPitch(pitch);
    g->Aim(0, 0);
    g->Offset(0);
    g->m_Pitch.m_f8 = 0;
    g->m_Yaw.m_f8 = 0;
    g->SetRange(range);
    g->Fire(3, 1, delay, 0);
    g->m_List.Remove();
    g->m_List.Link((sAutoList **)&m_pUnits);
}

// Fire control: free the guns that are done; give each free gun the best contact it can bear on
// (g_aAIFirePrio, then the smallest turn, then the nearest), with the ammunition for the target,
// a lead, a spread by the commander's skill and a burst; at night point the searchlights.
// Guns only engage contacts seen by a lookout (flag bit 0).  Against target kind 5 (`sub` below is
// the FITTED local name; by the tables it is the aircraft kind) the AA rounds get a fuse distance:
// the range to the target's position led by dist * speed / 550 (about the shell's flight time),
// at least 200 m, +-30% * (1 - skill).  Aim error: +-"Max error angle" * (1 - skill) in yaw and
// pitch; fire delay: ((1 - skill) + 0.2) * U(0, "Max fire wait") plus the reload delay; bursts of
// at most 10 rounds.
// (Twenty-second pass: enabled; Detect now has the original size.)
// FUNCTION: SH3SIM 0x10018170
void cmdr_AIFight::vf33()
{
    SSimAutoList *it, *next;
    for (it = m_pUnits; it; it = next) {
        CSimAIGun *g = (CSimAIGun *)it->m_nC;
        next = (SSimAutoList *)it->next;
        if (!g->m_n19C && g->m_f16C == 0) {
            g->m_bFree = true;
            g->m_List.Remove();
            g->m_List.Link((sAutoList **)&m_pD8->m_pWeapons);
            g->Enable(false);
        }
    }
    if (!m_bDD)
        return;
    CSimUnit *me = (CSimUnit *)m_Link.m_pTarget;
    for (it = m_pD8->m_pWeapons; it; it = (SSimAutoList *)it->next) {
        CSimAIGun *g = (CSimAIGun *)it->m_nC;
        if (g->m_nFlags & 2)
            continue;
        CAIPoint *best = 0;
        CAIPoint *p = m_pE8;
        if (p) {
            int cls = g->m_nClass == 1 ? 0 : (g->m_aAmmo[2].m_nCount == 0) + 1;
            int *prio = g_aAIFirePrio[m_nKind][cls];
            int bestPrio = -1;
            float bestTurn = 3.402823466e+38f;
            float bestDist = 3.402823466e+38f;
            for (; p; p = (CAIPoint *)p->next) {
                if (!(p->m_nFlags & 1) || prio[p->m_n1C] < 0)
                    continue;
                if (bestTurn == 0 && bestPrio > prio[p->m_n1C])
                    continue;
                float a;
                if (g->vf26(p->m_fAngle, g->m_Pitch.m_f0))
                    a = 0;
                else {
                    a = g->m_Yaw.m_f0 - p->m_fAngle;
                    if (a < 0)
                        a = -a;
                    if (!(a <= 3.1415925f))
                        a = 6.283185f - a;
                }
                if (bestTurn < a)
                    continue;
                if (bestTurn == 0 && bestPrio == prio[p->m_n1C] && bestDist < p->m_fDist)
                    continue;
                bestTurn = a;
                best = p;
                bestPrio = prio[p->m_n1C];
                bestDist = p->m_fDist;
            }
        }
        if (!best) {
            g->Enable(false);
            continue;
        }
        g->Enable(true);
        float v[3];                             // FITTED: one vector for the lead, the depth and the offset
        SimScale(v, &best->m_f8C, best->m_fSpeed);
        g->Aim(&best->m_f74, v);
        bool sub = best->m_n1C == 5;
        int kind;
        if (!sub)
            kind = g->m_aAmmo[0].m_nCount ? 0 : (g->m_aAmmo[1].m_nCount == 0) + 1;
        else if (g->m_nClass == 0)
            kind = 2;
        else if (g->m_aAmmo[2].m_nCount)        // FITTED: two kind = 2 tails, as the original
            kind = 2;
        else
            kind = g->m_aAmmo[1].m_nCount != 0;
        if (!g->m_aAmmo[kind].m_nCount)
            continue;
        if (g->m_nAmmo != kind)
            g->SetAmmo(kind);
        SSimAIWeapon *w = &g_SimAIWeapons[g->m_nClass];
        if (best->m_fDist > w->fMaxFireRange) {
            g->m_n19C = 0;
            continue;
        }
        if (kind == 2 && sub) {
            float e = (1.0f - m_fSkill) * 0.3f;
            float k = best->m_fDist * best->m_fSpeed * 0.0018181818f;
            { volatile float *vv = v; const float *a = &best->m_f8C, *b = &best->m_f74; vv[0] = a[0] * k + b[0]; vv[1] = a[1] * k + b[1]; vv[2] = a[2] * k + b[2];
              vv[0] = vv[0] - me->m_Frame.t[0]; vv[1] = vv[1] - me->m_Frame.t[1]; vv[2] = vv[2] - me->m_Frame.t[2]; }   // P10: each step stored, as the original
            float r = SimFastSqrt(v[1] * v[1] + v[0] * v[0] + v[2] * v[2]);   // P10: written so, compiled as the original's (v2 v2 + v0 v0) + v1 v1
            float depth = r > 200.0f ? r : 200.0f;
            g->SetRange(SimRandom(1.0f - e, 1.0f + e) * depth);
        } else
            g->SetRange(0);
        if (g->m_n19C && kind == g->m_nAmmo)
            continue;
        CSimUnit *tu = (CSimUnit *)((cmdr_AIUnit *)best->m_Link.m_pTarget)->m_Link.m_pTarget;
        v[0] = tu->m_Frame.r.m[0][2];
        v[1] = tu->m_Frame.r.m[1][2];
        v[2] = tu->m_Frame.r.m[2][2];
        double r = SimRandom(tu->m_v10C[2], tu->m_v118[2]) * 0.45f;     // a double (codegen-recipes item 32)
        v[0] *= r;
        v[1] *= r;
        v[2] *= r;
        float nl = -tu->m_Frame.t[1];       // P10: chosen in the register, as the original
        float lo = !(nl > tu->m_v10C[1]) ? tu->m_v10C[1] : nl;

        v[1] = SimRandom(lo, tu->m_v118[1]);
        g->Offset(v);
        g->m_Yaw.m_f8 = (1.0f - m_fSkill) * SimRandom(-w->fMaxErrorAngle, w->fMaxErrorAngle);
        g->m_Pitch.m_f8 = (1.0f - m_fSkill) * SimRandom(-w->fMaxErrorAngle, w->fMaxErrorAngle);
        int n = g->m_nBurst < 10 ? g->m_nBurst : 10;
        float delay = g->m_n17C ? 0.0f : g->m_f180;
        g->Fire(-1, n, ((1.0f - m_fSkill) + 0.2f) * SimRandom(0.0f, w->fMaxFireWait) + delay, 0);
    }
    if (!m_pD8->m_pLights)
        return;
    if (!(s_pSimMan->m_fLight < 0.21f)) {
        for (it = m_pD8->m_pLights; it; it = (SSimAutoList *)it->next)
            ((CSimAIGun *)it->m_nC)->Enable(false);
        return;
    }
    for (it = m_pD8->m_pLights; it; it = (SSimAutoList *)it->next) {
        CSimAIGun *l = (CSimAIGun *)it->m_nC;
        CAIPoint *best = m_pE8;
        if (best && best->next) {
            int bestPrio = -1;
            float bestTurn = 3.402823466e+38f;
            float bestDist = 3.402823466e+38f;
            for (CAIPoint *p = best; p; p = (CAIPoint *)p->next) {
                if (!(p->m_fDist < 2000.0f))
                    continue;
                if (bestTurn == 0 && bestPrio > g_aAILightPrio[p->m_n1C])
                    continue;
                float a;
                if (l->vf26(p->m_fAngle, l->m_Pitch.m_f0))
                    a = 0;
                else {
                    a = l->m_Yaw.m_f0 - p->m_fAngle;
                    if (a < 0)
                        a = -a;
                    if (!(a <= 3.1415925f))
                        a = 6.283185f - a;
                }
                if (bestTurn < a)
                    continue;
                if (bestTurn == 0 && bestPrio == g_aAILightPrio[p->m_n1C] && bestDist < p->m_fDist)
                    continue;
                bestTurn = a;
                best = p;
                bestPrio = g_aAILightPrio[p->m_n1C];
                bestDist = p->m_fDist;
            }
        }
        if (!best) {
            SimLightSweep((wpn_Searchlight *)l, 0, 0.0f, 0.0523598753f);
            l->Enable(false);
            continue;
        }
        float range = 0, speed = 0;
        if (best->m_n1C != 5 && !(best->m_nFlags & 1)) {
            range = 0.785398126f;
            speed = SimRandom(0.0f, 0.0523598753f) + 0.0261799377f;
            if (best->m_nFlags & 0xF) {
                range = 0.392699063f;
                speed *= 0.5f;
            }
        }
        SimLightSweep((wpn_Searchlight *)l, &best->m_f74, range, speed);
        l->Enable(best->m_fDist < 2000.0f);
    }
}


// Find a gun that bears on pos (world, metres) and engage it; not while a timer runs (+0xF4) or
// near a light source (a flare, class 0xF, within 100 m).
// In game terms a star shell (illumination round): the gun must have star shells (m_n154), the
// burst height `range` is random 250-350 m when not given, and the fuse is the slant distance.
// FUNCTION: SH3SIM 0x10018af0
bool cmdr_AIFight::Engage(float *pos, float delay, float range)
{
    if (m_fF4 != 0)
        return false;
    float l[3];
    l[0] = pos[0] * 0.1f;
    l[1] = pos[1] * 0.1f;
    l[2] = pos[2] * 0.1f;
    for (int i = 0; i < s_pSimMan->m_nLights; i++) {
        sRefTarget *t = s_pSimMan->m_aLights[i].m_pTarget;
        if (t && t->GetClassID() == 0xF) {
            // SIM-07 (B, FixStarShellFlareCheck): the original subtracts the light's world z (+0x98) from the aim
            // point's x as well; the fix uses its world x (sObject::world.t[0], +0x90), so the 100-unit radius
            // (about 1 km) around a burning flare really holds back the next star shell.
            float x = l[0] - *(float *)((char *)t + STAB_FIX_SEL(FixStarShellFlareCheck, 0x90, 0x98));
            float z = l[2] - *(float *)((char *)t + 0x98);
            if (x * x + z * z < 10000.0f)
                return false;
        }
    }
    VectorInverseTransform(l, ((CSimUnit *)m_Link.m_pTarget)->m_Frame.T(), *(float (*)[3])pos);
    l[1] = 0;
    float dist = Normalize(l, l);
    float yaw = (float)atan2(l[0], l[2]);
    SimWrap(&yaw, 0.0f, 6.283185f);
    if (range == 0)
        range = SimRandom(250.0f, 350.0f);
    for (SSimAutoList *it = m_pD8->m_pWeapons; it; it = (SSimAutoList *)it->next) {
        CSimAIGun *g = (CSimAIGun *)it->m_nC;
        if (!(g->m_nFlags & 2) && g->m_n154) {
            float pitch = g->Elevation(dist, range);
            if (g->vf26(yaw, pitch)) {
                Assign(g, yaw, pitch, SimFastSqrt(dist * dist + range * range), delay);
                return true;
            }
        }
    }
    return false;
}

// FUNCTION: SH3SIM 0x10018d00
void cmdr_AIFight::vf34(float dt)
{
    if (m_fF4 != 0.0f) {
        m_fF4 -= dt;
        if (!(m_fF4 > 0.0f))        // P10: NaN too, as the original
            m_fF4 = 0;
    }
}
// FUNCTION: SH3SIM 0x100246b0 ?Refresh@CSimAIFightNet@@
//   CSimAIFightNet::Refresh (gap2)
// FUNCTION: SH3SIM 0x1001e360 ?Leader@cmdr_AIUnit@@
//   cmdr_AIUnit::Leader (gap2)
