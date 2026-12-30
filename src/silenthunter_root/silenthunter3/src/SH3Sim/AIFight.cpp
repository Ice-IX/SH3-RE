// AIFight.cpp - cmdr_AIFight, the fighting AI commander (our file name; the runtime class name
// "cmdr_AIFight" and its description are attested).  TU 17 of the map in re/archive/docs/sh3sim.md:
// 0x10016600-0x10018d3f.  It opens with the class-definition inlines of the commanders' net
// classes and of CAIPoint.  Member names are ours (Sim/AICmdr.h).
//
// Image: SH3Sim.act.  In game terms: the AI's eyes and guns, shared by ships, coastal defenses and
// aircraft.  It holds:
// - detection (Detect, Scan): about once a second (every ~10 s when nothing is within any sensor's
//   range) each of the unit's sensors (obj_Sensor: lookout, radar, hydrophone, sonar) tests each
//   enemy unit against its coverage and the [Visual]/[Radar]/[Hydrophone]/[Sonar] model of
//   Data/Cfg/Sim.cfg (range fall-off, sensitivity, target height, fog, light, waves, target area,
//   target and own speed, target noise); a positive probability becomes a detection rate, and a
//   random exponential draw against rate * elapsed time decides the detection; other units on the
//   line of sight block lookouts.  Contacts (CAIPoint) keep position, heading and speed; a contact
//   no longer detected stays "lost" for [AI detection] "Lost contact time" and is dead-reckoned;
// - contact sharing (ShareContact) with idle friendly commanders of the formation or leaders within 20 km;
// - fire control (FireControl): each free gun takes the best visually seen contact by the priority table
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
#include "../Sim/SimScene.h"   // CGameSim::m_player
#include "Hydro.h"            // obj_Hydro: the hull's length and beam
#include "AIHumanSub.h"       // cmdr_AIHumanSub::m_Point (the player's warning contact)
STAB_SWITCH(FixStarShellFlareCheck, 0)
#include "../Sim/Cannon.h"        // wpn_Cannon: the unit's guns (SSimArmament::m_pWeapons, m_pUnits)
#include "../Sim/Searchlight.h"   // wpn_Searchlight: its searchlights (SSimArmament::m_pLights)
#define AIG_F(m) (*(float *)&(m))   // wpn_Cannon's float members kept in int fields

// The fire priorities of the gun classes (AA, main, secondary) per commander kind and target
// kind (negative: never), and the searchlights' per target kind.   // our names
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

// The game's player object.
inline sObject *SimPlayer(CGameSim *g) { return g->m_player; }

#include "../ModApi/ModFilterHooks.h"    // SH3F_SENSOR_RANGE (the mod API; the plain value without it)
#if defined(SH3MOD_DLL)
#include "../ModApi/ModTunableTable.h"   // the mod API (5E E2): the AI's tunables
#endif
// The AI's tunables (5E E2): a tunable's value as a float (the plain constant without the mod API)
#define AI_TUNED(index, def)    ((float)SH3MOD_TUNED(index, def))
#define AI_NIGHT                AI_TUNED(SH3TUN_AI_NIGHT_LIGHT, 0.21f)
#define AI_GUN_PRIORITY(t)     ((int)SH3MOD_TUNED(SH3TUN_AI_GUN_PRIORITY + (m_nKind * 3 + cls) * 7 + (t), prio[t]))
#define AI_LIGHT_PRIORITY(t)   ((int)SH3MOD_TUNED(SH3TUN_AI_LIGHT_PRIORITY + (t), g_aAILightPrio[t]))
#include "SimInline.h"   // SimFindNamed, SimFindCtlHere, SubFind, SimDupBlock, SimSerFloats, SimAngDist, SimSub3, SimMad3, SimFastSqrt, SimRandExp


// The point's state from its flags: 3 seen (radar/lookout), 2 heard, 1 lost, 0 none.
// (The flag bits are the sensor types of g_SimDetection: bit 0 visual, 1 radar, 2 hydrophone,
// 3 sonar; so state 3 is bits 0/3 and state 2 bits 1/2.)
inline int SimAIState(unsigned int f) { return (f & 9) ? 3 : (f & 6) ? 2 : (f >> 4) & 1; }

// u is an enemy: the other side, or a neutral turned hostile.
inline bool SimAIEnemy(cmdr_AIUnit *me, cmdr_AIUnit *u)
{
    CUnit *g = u->m_pRecord;
    if (!g || SimUnitCmdr(g) != u)
        return false;
    int side = me->m_pRecord->m_nSide;
    return (g->m_nSide ^ side) == 3 || (side == 0 && u->m_dHostile != 0);
}


#define SIM_MAX(a, b)   ((a) > (b) ? (a) : (b))

cmdr_AIFightClass::cmdr_AIFightClass()
{
    ExportClass("cmdr_AIFight", "Fight unit AI commander.", (RuntimeCategory)1001, 0);
}

static cmdr_AIFightClass s_AIFightClass;

cmdr_AIFight::cmdr_AIFight(sRuntimeInstance **list, sObject *owner) : cmdr_AIUnit(list, owner)
{
    m_pArmament = 0;
    m_bTargetInRange = false;
    m_nScanPeriodBits = m_nSinceScanBits = 0;
    m_pContacts = m_pFreePoints = 0;
    m_pUnits = 0;   // x64: the whole pointer (the int view cleared only its low half)
    m_fEngageWait = 0;
    m_bContactsScanned = true;
}

cmdr_AIFight::cmdr_AIFight(cmdr_AIFight &other) : cmdr_AIUnit(other)
{
    m_pArmament = 0;
    m_bTargetInRange = false;
    m_nScanPeriodBits = m_nSinceScanBits = 0;
    m_pContacts = m_pFreePoints = 0;
    m_pUnits = 0;   // x64: the whole pointer (the int view cleared only its low half)
    m_fEngageWait = 0;
    m_bContactsScanned = true;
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
    m_Link.m_ppNotify = &m_pNotify;
    m_fPosX = m_fPosY = m_fPosZ = 0;
    m_fDirX = m_fDirY = m_fDirZ = 0;
    m_fHeadX = m_fHeadY = m_fHeadZ = 0;
    m_nDistBits = m_nSpeedBits = 0;
    m_nRangeBits = 0;
    m_nAngleBits = 0;
}

// FUNCTION: SH3SIM 0x100169f0
void CAIPoint::Reset()
{
    m_nLevel = 0;
    m_nUnseenTimeBits = 0;
    m_pNotify = (void *)(intptr_t)(m_nLastFlags = 0);
    m_nKind = 0;
    SimUnlink(&m_Link);
    memset(&m_nRateBits0, 0, 16);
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
    p->m_nUnseenTimeBits = 0;
    p->Remove();
    p->Link((sAutoList **)&m_pContacts);
}

// Copy a contact (another commander's, ShareContact; the player's warning point, Detect).
// FUNCTION: SH3SIM 0x10016a50
CAIPoint &CAIPoint::CopyFrom(CAIPoint *src)
{
    m_nLevel = src->m_nLevel;
    m_pNotify = src->m_pNotify;
    m_nLastFlags = src->m_nLastFlags;
    m_nKind = src->m_nKind;
    m_Link.Set(src->m_Link.m_pTarget);
    memcpy(&m_nRateBits0, &src->m_nRateBits0, 16);
    m_fPosX = src->m_fPosX;
    m_fPosY = src->m_fPosY;
    m_fPosZ = src->m_fPosZ;
    m_fDirX = src->m_fDirX;
    m_fDirY = src->m_fDirY;
    m_fDirZ = src->m_fDirZ;
    m_fHeadX = src->m_fHeadX;
    m_fHeadY = src->m_fHeadY;
    m_fHeadZ = src->m_fHeadZ;
    m_nDistBits = src->m_nDistBits;
    m_nSpeedBits = src->m_nSpeedBits;
    m_nRangeBits = src->m_nRangeBits;
    m_nAngleBits = src->m_nAngleBits;
    m_nUnseenTimeBits = src->m_nUnseenTimeBits;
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
    m_pArmament = (SSimArmament *)m_Link.m_pTarget->Message(SIMMSG_QUERYKIND, SIMMSG_IID_178, 0);
    if (!m_pArmament)
        return 1;
    m_bTargetInRange = false;
    m_nScanPeriodBits = m_nSinceScanBits = 0;
    ClearPoints();
    ReleaseUnits();
    for (SSimAutoList *w = m_pArmament->m_pWeapons; w; w = (SSimAutoList *)w->next)
        ((CSimAttached *)w->m_nMember)->m_pCrewFactor = &m_fSkill;
    if (!m_pArmament->m_apSensors[0] && !IsKindOf(0x3924FC6B)) {
        obj_Sensor *s = new obj_Sensor((sRuntimeInstance **)&controllers, (sObject *)m_pGame);
        s->Assign(target, 0, 0);
        s->Reset();
        s->Action(0);
    }
    m_fEngageWait = 0;
    return 0;
}

// FUNCTION: SH3SIM 0x10016ca0
intptr_t cmdr_AIFight::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    if (msg == 0x4A342CBD) {
        float d[3];
        SimScale(d, (float *)p2, 10.0f);
        for (CAIPoint *p = m_pContacts; p; p = (CAIPoint *)p->next) {
            p->m_fPosX -= d[0];
            p->m_fPosY -= d[1];
            p->m_fPosZ -= d[2];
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
// The mods' range of an AI sensor for one target (MOD_API_STEP2_WORKPLAN.md WP3).  Types 0 lookout, 1 radar,
// 2 hydrophone, 3 sonar.
static float ModSensorRange(int type, CUnit *own, CUnit *target, float dist, float range)
{
    static const sh3i32 kKind[4] = { SH3SK_VISUAL, SH3SK_RADAR, SH3SK_HYDROPHONE, SH3SK_SONAR };
    SH3CtxSensor ctx = { sizeof(ctx), type >= 0 && type < 4 ? kKind[type] : 0, 0, SH3MOD_UNIT_HANDLE(own),
                         SH3MOD_UNIT_HANDLE(target), dist };
    return SH3MOD_FILTER_F32(SH3F_SENSOR_RANGE, &ctx, range);
}
#if defined(SH3MOD_DLL)
#define AIFIGHT_MOD
// The mods' answer whether an AI sensor can be used in this check (SH3F_SENSOR_AVAILABLE, MOD_API_STEP5_WORKPLAN.md
// D1; the game's: switched on).
static bool ModSensorAvailable(cmdr_AIFight *f, const obj_Sensor *s, int slot)
{
    static const sh3i32 kKind[4] = { SH3SK_VISUAL, SH3SK_RADAR, SH3SK_HYDROPHONE, SH3SK_SONAR };
    SH3CtxSensorAvailable ctx = { sizeof(ctx), s->m_nType >= 0 && s->m_nType < 4 ? kKind[s->m_nType] : 0, 0,
                                  SH3MOD_UNIT_HANDLE(f->m_pRecord), slot, 0.0f, 0 };
    return SH3MOD_FILTER_I32(SH3F_SENSOR_AVAILABLE, &ctx, s->m_bSwitchedOn ? 1 : 0) != 0;
}
// atan2 in degrees for the context (error below 0.001 degrees), without the maths library: the pass-through
// emulation has no model of the VS2022 library's atan2 (the B5 / B6 note in MOD_API_STEP5_WORKPLAN.md); inline, as
// the emulation takes a called function's float result from the x87 stack.
static __forceinline float AtanDeg(float y, float x)
{
    float ax = x < 0.0f ? -x : x, ay = y < 0.0f ? -y : y;
    if (ax == 0.0f && ay == 0.0f)
        return 0.0f;
    float z = ax > ay ? ay / ax : ax / ay, z2 = z * z;
    float r = z * (0.9998660f + z2 * (-0.3302995f + z2 * (0.1801410f + z2 * (-0.0851330f + z2 * 0.0208351f))));
    if (ay > ax)
        r = 1.5707964f - r;
    if (x < 0.0f)
        r = 3.1415927f - r;
    if (y < 0.0f)
        r = -r;
    return r * 57.29578f;
}
// The sensor model (SH3OV_SENSOR, MOD_API_STEP5_WORKPLAN.md D1): the owner's answer for one AI sensor check, after the
// game's (its rate and its roll are in the contact already; the point's flags gather a whole scan's checks, so a
// rejected check's own answer is "not detected").  `a`: the target's direction in the observer's frame, `d` in the
// world's.  Only what the owner changed is written back.  Returns true when the target counts as detected by this
// sensor now.
static bool ModSensorCheck(cmdr_AIFight *f, CAIPoint *p, cmdr_AIUnit *u, int type, float dist, const float *a,
                           const float *d, float maxRange, float t, bool rejected)
{
    static const sh3i32 kKind[4] = { SH3SK_VISUAL, SH3SK_RADAR, SH3SK_HYDROPHONE, SH3SK_SONAR };
    if (type < 0 || type > 3)
        return false;                       // (no sensor kind: the game's own answer stands)
    CUnit *own = f->m_pRecord;
    SH3ModOverrideMatch m = { SH3SCOPE_SIDE | SH3SCOPE_CLASS | SH3SCOPE_UNITS | SH3SCOPE_SENSOR, own ? (sh3i32)own->m_nSide : 0,
                              own ? own->m_pszClass : 0, SH3MOD_UNIT_HANDLE(own), 0, kKind[type] };
    float brg = AtanDeg(a[0], a[2]);
    if (brg < 0.0f)
        brg += 360.0f;
    float el = AtanDeg(d[1], SimFastSqrt(d[0] * d[0] + d[2] * d[2]));     // (no library sqrt either)
    bool hit = !rejected && (p->m_nFlags & (1 << type)) != 0;
    SH3SensorCheck c = { sizeof(c), kKind[type], 0, SH3MOD_UNIT_HANDLE(own), SH3MOD_UNIT_HANDLE(u->m_pRecord), dist, brg,
                         el, maxRange, rejected ? SH3SG_REJECTED : SH3SG_PASSED,
                         p->m_afRate[type], hit ? 1 : 0,
                         p->m_Link.m_pTarget == u && (p->m_nLastFlags & (1 << type)) ? 1 : 0, t };
    SH3SensorResult r = { hit ? 1 : 0, p->m_afRate[type] };
    if (SH3MOD_OVERRIDE_AT(SH3OV_SENSOR, &m, SH3MOD_SENSOR_CHECK, &c, &r) != SH3MOD_OK)
        return hit;
    if (r.rate != p->m_afRate[type])
        p->m_afRate[type] = r.rate;
    if (r.detected && !hit)
        p->m_nFlags |= 1 << type;
    else if (!r.detected && hit)
        p->m_nFlags &= ~(1 << type);
    return r.detected != 0;
}
// The mods' detection parameters for one AI sensor and target (SH3F_DETECTION_PARAMS, MOD_API_STEP8_WORKPLAN.md
// WP4): the table's row, or a copy with the mods' values (the table stays).
static __declspec(noinline) SSimDetection *ModDetection(SSimDetection *det, SSimDetection *copy, int type, CUnit *own,
                                                       CUnit *target, float dist)
{
    static const sh3i32 kKind[4] = { SH3SK_VISUAL, SH3SK_RADAR, SH3SK_HYDROPHONE, SH3SK_SONAR };
    SH3CtxSensor ctx = { sizeof(ctx), type >= 0 && type < 4 ? kKind[type] : 0, 0, SH3MOD_UNIT_HANDLE(own),
                         SH3MOD_UNIT_HANDLE(target), dist };
    SH3DetectionParams v;
    memcpy(&v, det, sizeof(v));
    SH3MOD_FILTER_VALUE(SH3F_DETECTION_PARAMS, &ctx, &v, sizeof(v));
    if (!memcmp(&v, det, sizeof(v)))
        return det;
    float k = 0.0f;
    const float *f = (const float *)&v;
    for (int i = 0; i < 11; i++)
        k += f[i];
    if (!(k - k == 0.0f))
        return det;
    memcpy(copy, &v, sizeof(v));
    return copy;
}
#define AIFIGHT_DET(det, type, own, target, dist) SSimDetection modDet_; if (SH3MOD_FILTERING(SH3F_DETECTION_PARAMS)) det = ModDetection(det, &modDet_, type, own, target, dist);
#else
#define AIFIGHT_DET(det, type, own, target, dist)
#endif
// A dot product.
inline float AIDot(const float *a, const float *b) { return a[2] * b[2] + a[1] * b[1] + a[0] * b[0]; }

// FUNCTION: SH3SIM 0x10016d40
void cmdr_AIFight::Detect(CAIPoint *p, cmdr_AIUnit *u, float t)
{
    CSimUnit *o = (CSimUnit *)u->m_Link.m_pTarget;
    CSimUnit *me = (CSimUnit *)m_Link.m_pTarget;
#define hp (&((cmdr_AIHumanSub *)u)->m_Point)          // the player's commander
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
#ifdef AIFIGHT_MOD
    unsigned modChecked = 0;                // the sensors whose check reached the roll (the rest: rejected, D1)
    unsigned modOn = 0;                     // the sensors SH3F_SENSOR_AVAILABLE leaves usable, while a mod filters it
    bool modAvail = SH3MOD_FILTERING(SH3F_SENSOR_AVAILABLE);
    if (modAvail)
        for (int k = 0; k < 4; k++)
            if (m_pArmament->m_apSensors[k] && ModSensorAvailable(this, m_pArmament->m_apSensors[k], k))
                modOn |= 1u << k;
#define AI_SENSOR_ON(s, i)  (modAvail ? (modOn >> (i) & 1) != 0 : (s)->m_bSwitchedOn)
#else
#define AI_SENSOR_ON(s, i)  ((s)->m_bSwitchedOn)
#endif
    for (int i = 0; i < 4; i++) {
        obj_Sensor *s = m_pArmament->m_apSensors[i];
        if (!s || !AI_SENSOR_ON(s, i))
            continue;
        p->m_afRate[s->m_nType] = 0;
        float maxRange = s->m_fMaxRange;
        if (SH3MOD_FILTERING(SH3F_SENSOR_RANGE))
            maxRange = ModSensorRange(s->m_nType, m_pRecord, u->m_pRecord, dist, maxRange);
        if (dist < s->m_fMinRange || dist > maxRange)
            continue;
        m_bTargetInRange = true;
        if (d[1] < s->m_fMinElevation || d[1] > s->m_fMaxElevation)
            continue;
        if (a[2] < s->m_fMinBearing || a[2] > s->m_fMaxBearing)
            continue;
        float vis = o->GetWetArea(b, s->m_fMinHeight, s->m_fMaxHeight) - s->m_fMinSurface;     // x64: double - float, converted here (x86: fsub, fstp)
        if (vis <= 0)
            continue;
        float h = me->m_vBoxMin[1] + me->m_Frame.t[1];
        h = (s->m_fMinHeight < 0 || s->m_fMaxHeight < 0) ? -h : h + me->m_vBoxSize[1];
        if (h <= 0.001f)
            continue;
        SSimDetection *det = &g_SimDetection[s->m_nType]; AIFIGHT_DET(det, s->m_nType, m_pRecord, u->m_pRecord, dist)
        float sens = s->m_fSensitivity != 0 ? s->m_fSensitivity : det->fSensitivity;
        float f = (dist - s->m_fMinRange) / (maxRange - s->m_fMinRange);
        float pr = 1.0f / ((1.0f / sens - 1.0f) * f * f + 1.0f);
#ifdef SH3SIM_CP     // hsie.wolfpack_sensor: the WP_Visual sensor's fixed rule (CPSim.cpp)
        if (g_cpSim)
            pr = CPSimWolfpack(pr, &s->m_fMaxRange, o, dist, this);
#endif
        if (det->fHeightFactor != 0) {
            int up = !(s->m_fMinHeight < 0) && s->m_fMaxHeight >= 0;
            float y = o->m_vBoxMin[up * 3 + 1] + o->m_Frame.t[1];
            float lim = (s->m_fMinHeight < 0 || s->m_fMaxHeight < 0) ? s->m_fMaxHeight : s->m_fMinHeight;
            float k = (SimClamp(y, s->m_fMinHeight, s->m_fMaxHeight) - lim) * det->fHeightFactor;
            pr = (1.0f - 1.0f / (k * k + 1.0f)) * pr;
        }
        if (det->fFogFactor != 0 && s_pSimMan->m_fFogRange < maxRange) {
            float q = s_pSimMan->m_fFogRange / maxRange;
            pr = SimMax(1.0f - (1.0f - sens) * (dist / s_pSimMan->m_fFogRange) * (1.0f - q * q), 0.0f) * pr;
        }
        if (det->fLightFactor != 0)
            pr = SimMin(o->GetLight(d) * det->fLightFactor, 1.0f) * pr;     // x64: the double product converted to the float parameter
        if (det->fWavesFactor != 0) {
            float w = s_pSimMan->m_fWaves * det->fWavesFactor;
            pr = pr / (w * w + 1.0f);
        }
        if (det->fEnemySurfaceFactor != 0)
            pr = SimMin(SimFastSqrt(vis * det->fEnemySurfaceFactor), 5.0f) * pr;
        if (det->fEnemySpeedFactor != 0) {
            double k = det->fEnemySpeedFactor;
            float x = (float)(AIDot(o->m_vV, o->m_vV) * k * k);
            pr = (2.0f - 1.0f / (x + 1.0f)) * pr;
        }
        if (det->fSpeedFactor != 0) {
            double k = det->fSpeedFactor;
            float x = (float)(AIDot(me->m_vV, me->m_vV) * k * k);
            pr = pr / (x + 1.0f);
        }
        if (det->fNoiseFactor != 0)
            pr = SimClamp(o->GetNoise() * det->fNoiseFactor, 0.0f, 1.0f) * pr;     // (as GetLight above)
        pr = (pr < 1.0f ? pr : 1.0f) - sens;
        if (!(pr <= 0)) {
            seen = true;
            pr /= 1.0f - sens;
            float r = det->fDetectionTime;
            if (p->m_Link.m_pTarget == u) {
                if (p->m_nLastFlags & (1 << s->m_nType)) {
                    if (det->fLoseTime == 0 || !(SimRandExp() < t * det->fLoseTime))
                        r = SimMax(r * 200.0f, 50.0f);
                } else if (p->m_nLastFlags & 0xF)
                    r *= 200.0f;
                else {
                    float ex = o->m_Frame.t[0] - p->m_fPosX;
                    float ey = o->m_Frame.t[1] - p->m_fPosY;
                    float ez = o->m_Frame.t[2] - p->m_fPosZ;
                    float q = ((ez * ez + ex * ex) + ey * ey) * 4.4444445e-05f;
                    if (q < 1.0f)
                        r = ((1.0f - q) * 10.0f / SimClamp(p->m_fUnseenTime * 0.005f, 1.0f, 10.0f) + q) * r;
                }
            } else if (p->m_nLastFlags) {
                float ex = o->m_Frame.t[0] - p->m_fPosX;
                float ey = o->m_Frame.t[1] - p->m_fPosY;
                float ez = o->m_Frame.t[2] - p->m_fPosZ;
                float q = ((ez * ez + ex * ex) + ey * ey) * 4.4444445e-05f;
                if (q < 1.0f)
                    r = ((1.0f - q) * 10.0f / SimClamp(p->m_fUnseenTime * 0.005f, 1.0f, 10.0f) + q) * r;
            }
            p->m_afRate[s->m_nType] = r * pr;
            if (SimRandExp() < t * p->m_afRate[s->m_nType])
                p->m_nFlags |= 1 << s->m_nType;
#ifdef AIFIGHT_MOD
            modChecked |= 1u << i;
            if (SH3MOD_OWNED(SH3OV_SENSOR))
                ModSensorCheck(this, p, u, s->m_nType, dist, a, d, maxRange, t, false);
#endif
        }
    }
#ifdef AIFIGHT_MOD
    if (SH3MOD_OWNED(SH3OV_SENSOR)) {       // the checks the game's gates rejected (the owner may ask for them too)
        for (int i = 0; i < 4; i++) {
            obj_Sensor *s = m_pArmament->m_apSensors[i];
            if (!s || !AI_SENSOR_ON(s, i) || (modChecked & (1u << i)))
                continue;
            if (ModSensorCheck(this, p, u, s->m_nType, dist, a, d, s->m_fMaxRange, t, true))   // (range unfiltered)
                seen = true;
        }
    }
#endif
    if (!seen)
        return;
    float w1 = (float)fabs(d[0] * me->m_Frame.r.m[2][2] - d[2] * me->m_Frame.r.m[0][2]) * me->m_vBoxSize[2] + 50.0f;
    if (w1 < me->m_vBoxSize[0])
        w1 = me->m_vBoxSize[0];
    float w1h = w1 * 0.5f;
    float w2 = (float)fabs(d[0] * o->m_Frame.r.m[2][2] - d[2] * o->m_Frame.r.m[0][2]) * o->m_vBoxSize[2];
    if (w2 < o->m_vBoxSize[0])
        w2 = o->m_vBoxSize[0];
    float w2h = w2 * 0.5f;
    float inv = 1.0f / dist;
    for (SSimAutoList *it = (SSimAutoList *)s_p44980; it; it = (SSimAutoList *)it->next) {
        CSimUnit *h = (CSimUnit *)it->m_nMember;
        sObject *obj;
        if (h == me || h == o || !(obj = (sObject *)h->target))
            continue;
        float ex = h->m_Frame.t[0] - me->m_Frame.t[0];
        float ey = h->m_Frame.t[1] - me->m_Frame.t[1];
        float ez = h->m_Frame.t[2] - me->m_Frame.t[2];
        float x = ey * d[1] + ez * d[2] + ex * d[0];
        if (x <= 1.0f || x >= dist)
            continue;
        float hw = (float)fabs(d[0] * h->m_Frame.r.m[2][2] - d[2] * h->m_Frame.r.m[0][2]) * ((obj_Hydro *)h)->m_fLength;
        if (hw < ((obj_Hydro *)h)->m_fBeam)
            hw = ((obj_Hydro *)h)->m_fBeam;
        float hwh = hw * 0.5f;
        float w = (w2h - w1h) * (x * inv) + w1h;
        if (hwh < w || hwh - (float)fabs(ez * d[0] - ex * d[2]) < w)
            continue;
        float y0 = me->m_vBoxMax[1] + me->m_Frame.t[1] + 2.0f;
        if ((o->m_vBoxMax[1] + o->m_Frame.t[1] - y0) * inv * x + y0
            < (obj->geometry->bboxMax[1] + obj->local.t[1]) * 10.0f) {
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
        p->m_nKind = u->m_nKind;
        if (u->m_dHostile != 0)
            u->m_dHostile = 86400.0;
        p->m_fPosX = o->m_Frame.t[0];
        p->m_fPosY = o->m_Frame.t[1];
        p->m_fPosZ = o->m_Frame.t[2];
        p->m_fDirX = d[0];
        p->m_fDirY = d[1];
        p->m_fDirZ = d[2];
        p->m_fHeadX = o->m_Frame.r.m[0][2];
        p->m_fHeadY = o->m_Frame.r.m[1][2];
        p->m_fHeadZ = o->m_Frame.r.m[2][2];
        p->m_fDist = dist;
        p->m_fSpeed = (p->m_fHeadZ * o->m_vV[2] + p->m_fHeadY * o->m_vV[1]) + o->m_vV[0] * p->m_fHeadX;
        p->m_fAngle = (float)atan2(a[0], a[2]);
        SimWrap(&p->m_fAngle, 0.0f, 6.283185f);
    }
}

// FUNCTION: SH3SIM 0x100179d0
void cmdr_AIFight::ClearPoints()
{
    while (m_pContacts)
        delete m_pContacts;
    while (m_pFreePoints)
        delete m_pFreePoints;
    m_bContactsScanned = true;
}

// The scan: every m_fScanPeriod seconds each contact is checked again (Detect) and kept, lost or freed,
// then every enemy unit not yet a contact is checked; between scans the contacts are moved by
// their speed (a lost contact slows down).
// Details: the scan period is random 0.7-1.3 s (x10 when no unit was within a sensor's range); a
// contact missed for less than 3 s keeps its flags, then it is "lost" (0x10) until
// g_fLostContactTime; a lost contact's speed decays by 0.1545 m/s per second.
// FUNCTION: SH3SIM 0x10017a30
void cmdr_AIFight::Scan(float dt)
{
    m_fSinceScan += dt;
    if (m_fSinceScan >= m_fScanPeriod) {
        CAIPoint *p = m_pContacts, *next;
        bool had = p != 0;                      // our name
        m_bTargetInRange = false;
        for (; p; p = next) {
            cmdr_AIUnit *u = (cmdr_AIUnit *)p->m_Link.m_pTarget;
            next = (CAIPoint *)p->next;
            if (u && SimAIEnemy(this, u)) {
                u->m_nScanMark = (intptr_t)this;
                p->m_nLastFlags = p->m_nFlags & 0xF;
                p->m_nFlags = 0;
                Detect(p, u, m_fSinceScan);
                if (p->m_nFlags & 0xF)
                    p->m_fUnseenTime = 0;
                else {
                    p->m_fUnseenTime = m_fSinceScan + p->m_fUnseenTime;
                    if (p->m_nLastFlags && p->m_fUnseenTime < 3.0f)
                        p->m_nFlags |= p->m_nLastFlags;
                    else if (p->m_fUnseenTime < g_fLostContactTime)
                        p->m_nFlags |= 0x10;
                }
                if ((p->m_nLevel = SimAIState(p->m_nFlags)) > 0)
                    continue;
            }
            p->Clear();
            p->Remove();
            p->Link((sAutoList **)&m_pFreePoints);
        }
        p = NewPoint();
        for (SSimAutoList *it = (SSimAutoList *)s_p45988; it; it = (SSimAutoList *)it->next) {
            cmdr_AIUnit *u = (cmdr_AIUnit *)it->m_nMember;
            if (!u || !SimAIEnemy(this, u))
                continue;
            if (u->m_nScanMark != (intptr_t)this) {
                Detect(p, u, m_fSinceScan);
                unsigned int f = p->m_nFlags;
                if (f & 0xF) {
                    p->m_nUnseenTimeBits = 0;
                    p->m_nLevel = SimAIState(f);
                    p->m_nFlags = f | 0x20;
                    Activate(p);
                    p = NewPoint();
                }
            } else
                u->m_nScanMark = 0;
        }
        float k = 1.0f;
        if (!m_bTargetInRange)
            k = 10.0f;
        m_fScanPeriod = SimRandom(0.7f, 1.3f) * k;
        m_fSinceScan = 0;
        m_bContactsScanned = had || m_pContacts;
    }
    CSimUnit *me = (CSimUnit *)m_Link.m_pTarget;
    for (CAIPoint *c = m_pContacts; c; c = (CAIPoint *)c->next) {
        if (m_fSinceScan != 0 || (c->m_nFlags & 0x10)) {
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
            float *pos = &c->m_fPosX;
            pos[0] += s * c->m_fHeadX;
            pos[1] += s * c->m_fHeadY;
            pos[2] += s * c->m_fHeadZ;
            float *dir = &c->m_fDirX;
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
void cmdr_AIFight::ShareContact()
{
    if (!m_bContactsScanned || !m_pContacts)
        return;
    cmdr_AIUnit *lead = Leader();
    for (SSimAutoList *it = (SSimAutoList *)s_p45988; it; it = (SSimAutoList *)it->next) {
        cmdr_AIFight *o = (cmdr_AIFight *)it->m_nMember;
        if (o == this || !o->m_pRecord || o->m_pRecord->m_nSide != m_pRecord->m_nSide
            || !o->IsKindOf(AIFIGHT_CLASSID))
            continue;
        cmdr_AIFight *t = o;
        if (o->m_pContacts)
            continue;
        cmdr_AIUnit *ol = o->Leader();
        if (ol != lead) {
            t = (cmdr_AIFight *)ol;
            if (!ol || ol->m_nKind == 3 || STAB_SEL(!ol->IsKindOf(AIFIGHT_CLASSID), false) || t->m_pContacts)   // SIM-16: a leader that is no fight commander
                continue;
            float *b = ((CSimUnit *)m_Link.m_pTarget)->m_Frame.t;
            float *a = ((CSimUnit *)ol->m_Link.m_pTarget)->m_Frame.t;
            float dx = a[0] - b[0];
            float dy = a[1] - b[1];
            float dz = a[2] - b[2];
            if (dy * dy + (dz * dz + dx * dx) > 4e8f)
                continue;
        }
        CAIPoint *p = t->NewPoint();
        t->Activate(p);
        p->CopyFrom(m_pContacts);
        p->m_nFlags = 0;
        if (ol != lead)
            ((cmdr_AIFight *)ol)->ReportContact((intptr_t)p);
        return;
    }
}

// Give every gun and searchlight back to the unit.
// FUNCTION: SH3SIM 0x10018010
void cmdr_AIFight::ReleaseUnits()
{
    SSimAutoList *it;
    for (it = m_pArmament->m_pWeapons; it; it = (SSimAutoList *)it->next)
        ((wpn_Cannon *)it->m_nMember)->SetMode(0);
    while (m_pUnits) {
        wpn_Cannon *g = (wpn_Cannon *)m_pUnits->m_nMember;
        g->m_bDropOutOfSector = true;
        g->m_List.Remove();
        g->m_List.Link((sAutoList **)&m_pArmament->m_pWeapons);
        g->SetMode(0);
    }
    for (it = m_pArmament->m_pLights; it; it = (SSimAutoList *)it->next) {
        wpn_Searchlight *l = (wpn_Searchlight *)it->m_nMember;
        SimLightSweep(l, 0, 0.0f, 0.0523598753f);
        l->SetOn(false);
    }
}

// Engage a gun: aim, range and fire order, then into the engaged list.
// FUNCTION: SH3SIM 0x100180d0
void cmdr_AIFight::Assign(wpn_Cannon *g, float yaw, float pitch, float range, float delay)
{
    g->m_bDropOutOfSector = false;
    g->SetMode(1);
    g->OrderYaw(yaw);
    g->OrderPitch(pitch);
    g->SetTargetPoint(0, 0);
    g->SetAimOffset(0);
    g->m_Pitch.m_fRest = 0;
    g->m_Yaw.m_fRest = 0;
    g->SetFuze(range);
    g->Fire(3, 1, delay, 0);
    g->m_List.Remove();
    g->m_List.Link((sAutoList **)&m_pUnits);
}

// Fire control: free the guns that are done; give each free gun the best contact it can bear on
// (g_aAIFirePrio, then the smallest turn, then the nearest), with the ammunition for the target,
// a lead, a spread by the commander's skill and a burst; at night point the searchlights.
// Guns only engage contacts seen by a lookout (flag bit 0).  Against target kind 5 (`sub` below is
// our local name; by the tables it is the aircraft kind) the AA rounds get a fuse distance:
// the range to the target's position led by dist * speed / 550 (about the shell's flight time),
// at least 200 m, +-30% * (1 - skill).  Aim error: +-"Max error angle" * (1 - skill) in yaw and
// pitch; fire delay: ((1 - skill) + 0.2) * U(0, "Max fire wait") plus the reload delay; bursts of
// at most 10 rounds.
#if defined(SH3MOD_DLL)
// UnitFireGuns (MOD_API_STEP5_WORKPLAN.md E2, SH3UC_GUNS): the one contact the guns may take, SH3_NO_UNIT for any.
SH3Unit SimModAIPointUnit(intptr_t point);  // AIShip.cpp
static SH3Unit ModGunTarget(cmdr_AIFight *f)
{
    SH3ModUnitControl mc;
    if (!SH3MOD_UNITS_CONTROLLED || !f->m_pRecord ||
        SH3MOD_UNIT_CONTROL(SH3MOD_UNIT_HANDLE(f->m_pRecord), &mc) != SH3MOD_OK || !(mc.flags & SH3UC_GUNS))
        return SH3_NO_UNIT;
    return mc.gunTarget;
}
#endif
// FUNCTION: SH3SIM 0x10018170
void cmdr_AIFight::FireControl()
{
    SSimAutoList *it, *next;
    for (it = m_pUnits; it; it = next) {
        wpn_Cannon *g = (wpn_Cannon *)it->m_nMember;
        next = (SSimAutoList *)it->next;
        if (!g->m_nRoundsOrdered && AIG_F(g->m_nRecoilBits) == 0) {
            g->m_bDropOutOfSector = true;
            g->m_List.Remove();
            g->m_List.Link((sAutoList **)&m_pArmament->m_pWeapons);
            g->SetMode(0);
        }
    }
    if (!m_bContactsScanned)
        return;
    CSimUnit *me = (CSimUnit *)m_Link.m_pTarget;
#if defined(SH3MOD_DLL)
    SH3Unit gunTarget = ModGunTarget(this);
#endif
    for (it = m_pArmament->m_pWeapons; it; it = (SSimAutoList *)it->next) {
        wpn_Cannon *g = (wpn_Cannon *)it->m_nMember;
        if (g->m_nMode & 2)
            continue;
        CAIPoint *best = 0;
        CAIPoint *p = m_pContacts;
        if (p) {
            int cls = g->m_nGunType == 1 ? 0 : (g->m_AmmoStore[2].m_nRounds == 0) + 1;
            int *prio = g_aAIFirePrio[m_nKind][cls];
            int bestPrio = -1;
            float bestTurn = 3.402823466e+38f;
            float bestDist = 3.402823466e+38f;
            for (; p; p = (CAIPoint *)p->next) {
                if (!(p->m_nFlags & 1) || AI_GUN_PRIORITY(p->m_nKind) < 0)
                    continue;
#if defined(SH3MOD_DLL)
                if (gunTarget != SH3_NO_UNIT && SimModAIPointUnit((intptr_t)p) != gunTarget)
                    continue;
#endif
                if (bestTurn == 0 && bestPrio > AI_GUN_PRIORITY(p->m_nKind))
                    continue;
                float a;
                if (g->CanBear(p->m_fAngle, g->m_Pitch.m_fStart))
                    a = 0;
                else {
                    a = g->m_Yaw.m_fStart - p->m_fAngle;
                    if (a < 0)
                        a = -a;
                    if (!(a <= 3.1415925f))
                        a = 6.283185f - a;
                }
                if (bestTurn < a)
                    continue;
                if (bestTurn == 0 && bestPrio == AI_GUN_PRIORITY(p->m_nKind) && bestDist < p->m_fDist)
                    continue;
                bestTurn = a;
                best = p;
                bestPrio = AI_GUN_PRIORITY(p->m_nKind);
                bestDist = p->m_fDist;
            }
        }
        if (!best) {
            g->SetMode(0);
            continue;
        }
        g->SetMode(1);
        float v[3];                             // one vector for the lead, the depth and the offset
        SimScale(v, &best->m_fHeadX, best->m_fSpeed);
        g->SetTargetPoint(&best->m_fPosX, v);
        bool sub = best->m_nKind == 5;
        int kind;
        if (!sub)
            kind = g->m_AmmoStore[0].m_nRounds ? 0 : (g->m_AmmoStore[1].m_nRounds == 0) + 1;
        else if (g->m_nGunType == 0)
            kind = 2;
        else if (g->m_AmmoStore[2].m_nRounds)
            kind = 2;
        else
            kind = g->m_AmmoStore[1].m_nRounds != 0;
        if (!g->m_AmmoStore[kind].m_nRounds)
            continue;
        if (g->m_nAmmoType != kind)
            g->SelectAmmo(kind);
        SSimAIWeapon *w = &g_SimAIWeapons[g->m_nGunType];
        if (best->m_fDist > w->fMaxFireRange) {
            g->m_nRoundsOrdered = 0;
            continue;
        }
        if (kind == 2 && sub) {
            float e = (1.0f - m_fSkill) * 0.3f;
            float k = best->m_fDist * best->m_fSpeed * 0.0018181818f;
            { float *vv = v; const float *a = &best->m_fHeadX, *b = &best->m_fPosX; vv[0] = a[0] * k + b[0]; vv[1] = a[1] * k + b[1]; vv[2] = a[2] * k + b[2];
              vv[0] = vv[0] - me->m_Frame.t[0]; vv[1] = vv[1] - me->m_Frame.t[1]; vv[2] = vv[2] - me->m_Frame.t[2]; }
            float r = SimFastSqrt(v[1] * v[1] + v[0] * v[0] + v[2] * v[2]);
            float depth = r > 200.0f ? r : 200.0f;
            g->SetFuze(SimRandom(1.0f - e, 1.0f + e) * depth);
        } else
            g->SetFuze(0);
        if (g->m_nRoundsOrdered && kind == g->m_nAmmoType)
            continue;
        CSimUnit *tu = (CSimUnit *)((cmdr_AIUnit *)best->m_Link.m_pTarget)->m_Link.m_pTarget;
        v[0] = tu->m_Frame.r.m[0][2];
        v[1] = tu->m_Frame.r.m[1][2];
        v[2] = tu->m_Frame.r.m[2][2];
        double r = SimRandom(tu->m_vBoxMin[2], tu->m_vBoxMax[2]) * 0.45f;
        v[0] = (float)(v[0] * r);
        v[1] = (float)(v[1] * r);
        v[2] = (float)(v[2] * r);
        float nl = -tu->m_Frame.t[1];
        float lo = !(nl > tu->m_vBoxMin[1]) ? tu->m_vBoxMin[1] : nl;

        v[1] = SimRandom(lo, tu->m_vBoxMax[1]);
        g->SetAimOffset(v);
        g->m_Yaw.m_fRest = (1.0f - m_fSkill) * SimRandom(-w->fMaxErrorAngle, w->fMaxErrorAngle);
        g->m_Pitch.m_fRest = (1.0f - m_fSkill) * SimRandom(-w->fMaxErrorAngle, w->fMaxErrorAngle);
        int n = g->m_nClipSize < 10 ? g->m_nClipSize : 10;
        float delay = g->m_nClipLeft ? 0.0f : g->m_fReloadTime;
        g->Fire(-1, n, ((1.0f - m_fSkill) + 0.2f) * SimRandom(0.0f, w->fMaxFireWait) + delay, 0);
    }
    if (!m_pArmament->m_pLights)
        return;
    if (!(s_pSimMan->m_fLight < AI_NIGHT)) {
        for (it = m_pArmament->m_pLights; it; it = (SSimAutoList *)it->next)
            ((wpn_Searchlight *)it->m_nMember)->SetOn(false);
        return;
    }
    for (it = m_pArmament->m_pLights; it; it = (SSimAutoList *)it->next) {
        wpn_Searchlight *l = (wpn_Searchlight *)it->m_nMember;
        CAIPoint *best = m_pContacts;
        if (best && best->next) {
            int bestPrio = -1;
            float bestTurn = 3.402823466e+38f;
            float bestDist = 3.402823466e+38f;
            for (CAIPoint *p = best; p; p = (CAIPoint *)p->next) {
                if (!(p->m_fDist < 2000.0f))
                    continue;
                if (bestTurn == 0 && bestPrio > AI_LIGHT_PRIORITY(p->m_nKind))
                    continue;
                float a;
                if (l->CanBear(p->m_fAngle, l->m_Pitch.m_fStart))
                    a = 0;
                else {
                    a = l->m_Yaw.m_fStart - p->m_fAngle;
                    if (a < 0)
                        a = -a;
                    if (!(a <= 3.1415925f))
                        a = 6.283185f - a;
                }
                if (bestTurn < a)
                    continue;
                if (bestTurn == 0 && bestPrio == AI_LIGHT_PRIORITY(p->m_nKind) && bestDist < p->m_fDist)
                    continue;
                bestTurn = a;
                best = p;
                bestPrio = AI_LIGHT_PRIORITY(p->m_nKind);
                bestDist = p->m_fDist;
            }
        }
        if (!best) {
            SimLightSweep(l, 0, 0.0f, 0.0523598753f);
            l->SetOn(false);
            continue;
        }
        float range = 0, speed = 0;
        if (best->m_nKind != 5 && !(best->m_nFlags & 1)) {
            range = 0.785398126f;
            speed = SimRandom(0.0f, 0.0523598753f) + 0.0261799377f;
            if (best->m_nFlags & 0xF) {
                range = 0.392699063f;
                speed *= 0.5f;
            }
        }
        SimLightSweep(l, &best->m_fPosX, range, speed);
        l->SetOn(best->m_fDist < 2000.0f);
    }
}


// Find a gun that bears on pos (world, metres) and engage it; not while a timer runs (+0xF4) or
// near a light source (a flare, class 0xF, within 100 m).
// In game terms a star shell (illumination round): the gun must have star shells (m_AmmoStore[3]), the
// burst height `range` is random 250-350 m when not given, and the fuse is the slant distance.
// FUNCTION: SH3SIM 0x10018af0
bool cmdr_AIFight::Engage(float *pos, float delay, float range)
{
    if (m_fEngageWait != 0)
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
            float x = l[0] - ((sObject *)t)->world.t[STAB_FIX_SEL(FixStarShellFlareCheck, 0, 2)];
            float z = l[2] - ((sObject *)t)->world.t[2];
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
    for (SSimAutoList *it = m_pArmament->m_pWeapons; it; it = (SSimAutoList *)it->next) {
        wpn_Cannon *g = (wpn_Cannon *)it->m_nMember;
        if (!(g->m_nMode & 2) && g->m_AmmoStore[3].m_nRounds) {
            float pitch = g->ElevationFor(dist, range);
            if (g->CanBear(yaw, pitch)) {
                Assign(g, yaw, pitch, SimFastSqrt(dist * dist + range * range), delay);
                return true;
            }
        }
    }
    return false;
}

// FUNCTION: SH3SIM 0x10018d00
void cmdr_AIFight::CountDownTimer(float dt)
{
    if (m_fEngageWait != 0.0f) {
        m_fEngageWait -= dt;
        if (!(m_fEngageWait > 0.0f))        // NaN too, as 1.4b
            m_fEngageWait = 0;
    }
}
// FUNCTION: SH3SIM 0x100246b0 ?Refresh@CSimAIFightNet@@
//   CSimAIFightNet::Refresh
// FUNCTION: SH3SIM 0x1001e360 ?Leader@cmdr_AIUnit@@
//   cmdr_AIUnit::Leader
