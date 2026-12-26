// Sensors.cpp -- the unit sensors render controller (class 0x3b180ecd) and the sensor
// parameters of Data/Cfg/Sensors.cfg.  Static-library piece C of sh3.exe.
//
// The controller sits on a unit.  On its first Action it collects the sensor controllers of
// the unit (class 0xdf28478d) through a hierarchy sweep; afterwards, every frame, it updates
// the environment factors (light, waves), each sensor's state, and feeds what the sensors see
// into the contacts manager (MisContacts).  Without sensors it reports every unit directly.
//
// Image: sh3.exe.  Game-side code (not the SH3Sim.act simulation plug-in): it decides which
// units the player's crew detects and with which sensor (visual, radar, sonar, hydrophone, radar
// warning), and writes the result into the contact list that the map, the crew reports and the
// AI read.  The mechanics are summarised in docs/mechanics/sensors.md.
//
// Units: sim positions (unit_Ship::m_Frame.t) and ranges are metres; scene-node coordinates
// (sObject::world.t, SUnitNode m_fX..m_fZ, bounding boxes) are in tens of metres, hence the many `* 10.0f`
// and `* 0.1f` conversions.  Bearings and arcs are degrees 0..360; dt is seconds of game time.
#include <float.h>
#include "Sensors.h"
#include "../game/GameSim.h"          // CGameSim, g_pSim
#include "../Mission/MisContacts.h"     // sUnitContact, CContactsManager, g_pContactsMgr
#include "../Stability/Stability.h"
STAB_SWITCH(FixSensorDivisions, 1)     // MP-25
STAB_SWITCH(FixSensorArcWrap, 1)       // MP-26
extern struct _SYSTEMTIME g_StartDate;                                // 0x554a8c
unsigned long __cdecl SecondsBetween(struct _SYSTEMTIME* from, struct _SYSTEMTIME* to);   // 0x4b83b0 (Mission Logging.cpp)
bool __cdecl IsUntrackedType(long type);                            // 0x4a5050
float __cdecl GetObjectHeading(sController* u);                  // 0x4b7f40 (Mission Logging.cpp)
float __cdecl GetDieselMaxSpeed(class unit_Ship* u);                     // 0x4b7fb0 (Mission Logging.cpp)

float __cdecl GetSpeedKnots(class unit_Ship* u);                    // 0x4b7f90 (Mission/UnitUtils.cpp)
int __cdecl GetTargetClassGroup(int type);                          // 0x4a5080 0 ship .. 4 (Menu/NavMap.cpp)
float __cdecl BearingTo(CEarthCoords* from, float heading, CEarthCoords* to);  // 0x490a10 (Menu/RadioReports.cpp)
float __cdecl ElevationTo(CEarthCoords* from, float pitch, CEarthCoords* to);  // 0x4c0730 (Mission/CrewAI.cpp)
bool __cdecl IsAngleBetween(float a, float from, float to);         // 0x490890 (Menu/RadioReports.cpp)
bool __cdecl IsAngleOutside(float a, float from, float to);         // 0x490860 (Menu/RadioReports.cpp)
float __cdecl Clamp(float v, float lo, float hi);                   // 0x4c0700 (Mission/CrewAI.cpp)
float __cdecl AddAngles(float a, float b);                          // 0x4bc400 (Mission/MissionGenerator.cpp)
float __cdecl RandomFloat(float lo, float hi);                      // 0x417ee0
inline float Dot3(float* a, float* b); inline void Sub3(float* o, float* a, float* b); inline int RealisticSensors(); inline SYSTEMTIME* SimTime();   // the four helpers are defined at the end of the file

#include "../Sim/Sensor.h"        // obj_Sensor (the target's sensors: cmdr_AIFight::GetSensor)
#include "../SH3Collisions/SH3ColManager.h"   // the terrain ray test (CGameSim +0x818)

extern float g_gaugeRecord2[0x2c];   // 0x5fd860 (game/gameinfo.cpp, .bss): the boat equipment damage; four of its elements are the sensors'
// The element values are equipment damage levels 0..1 (Menu/RadioReports.cpp reads the same
// array as boat damage; >= 0.6 means destroyed), not ranges: the names below are historical.
#define g_fHydrophoneRange   g_gaugeRecord2[4]    // 0x5fd870
#define g_fRadarRange        g_gaugeRecord2[6]    // 0x5fd878
#define g_fRadarWarningRange g_gaugeRecord2[40]   // 0x5fd900
#define g_fSonarRange        g_gaugeRecord2[41]   // 0x5fd904

// Environment shared with the sensors (this object's .bss, in front of SensorParams' g_SensorsConfig 0x631118).
// Set every frame by Action.  g_fSensorLight is, despite its name, a distance in metres: the
// scene visibility times the +7a8 light level times 10; beyond it the fog factor starts to
// lower the detection chance (it falls linearly up to g_fSensorMoon, see Detect).
float g_fSensorLight;                // 0x631110
float g_fSensorDt;                   // 0x631114

// (SimTime: at the end of the file)


// Views of the game objects used here (x86 offsets; x64 ENG_X64_OR_X86, checked by layout/run_views.py FOREIGN).
struct SWaterSurface {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40();
    virtual x87float GetHeight(float x, float z);                   // +44 (CWaterObject::GetHeight)
};
struct SCrewState {
    char _a[ENG_X64_OR_X86(0x84, 0x6c)];
    float m_fSonarOperator;          // +6c sonar/hydrophone operator
    float m_fRadioOperator;          // +70 radar/RWR/DF operator
    float m_fWatch74;                // +74 watch crew (visual)
    char _b[0x7c - 0x78];
    float m_fWatch7c;                // +7c
    char _c[0x98 - 0x80];
    float m_fWatch98;                // +98
    float m_fWatch9c;                // +9c
};
struct SUnitObject {                 // the root object of the unit (class 0x775abc28)
    char _a[ENG_X64_OR_X86(0x3b8, 0x2a8)];
    SWaterSurface m_water;           // +2a8
    char _b[ENG_X64_OR_X86(0x9c8 - 0x3c0, 0x7a8 - 0x2ac)];
    float m_fSunLight;               // +7a8
    float m_fMoonLight;              // +7ac
    char _c[0x7c0 - 0x7b0];
    float m_fVisibility;             // +7c0
    char _d[ENG_X64_OR_X86(0xa70 - 0x9e4, 0x818 - 0x7c4)];
    SH3ColManager* m_pTerrain;       // +818
    char _e[ENG_X64_OR_X86(0xaa0 - 0xa78, 0x83c - 0x81c)];
    SCrewState* m_pCrew;             // +83c
};
#include "../SH3Collisions/SH3ZonesCtrl.h"   // CZonesCtrl, CZoneState: an object's damage zones
#include "../Sim/Extensible.h"      // obj_Extensible (a submarine's masts)
#include "../Sim/Submarine.h"       // unit_Ship / unit_Submarine (the units' controllers), obj_Hydro, CSimUnit
#include "../Sim/AICmdr.h"          // cmdr_AIUnit: the commanders list (GetUnits; m_Link.m_pTarget the unit's controller, m_pRecord its CUnit)
struct SGeomBox {
    char _a[ENG_X64_OR_X86(0xdc, 0x74)];
    float m_fBottom;                 // +74
    char _b[0x80 - 0x78];
    float m_fTop;                    // +80
};
// CSimUnit::target, Kernel's sObject (+0x28 geometry, +0x60 local.t[1], +0x90 world.t) with its geometry's
// bounding box (sGeometry +0x74 bboxMin[1], +0x80 bboxMax[1]), as flat members.
struct SUnitNode {
    char _a[ENG_X64_OR_X86(0x58, 0x28)];
    SGeomBox* m_pBox;                // +28
    char _b[ENG_X64_OR_X86(0xa0 - 0x60, 0x60 - 0x2c)];
    float m_fBaseY;                  // +60
    char _c[ENG_X64_OR_X86(0xd0 - 0xa4, 0x90 - 0x64)];
    float m_fX;                      // +90
    float m_fY;                      // +94
    float m_fZ;                      // +98
};
#include "../SH3Controllers/SensorData.h"   // CSensorData: the unit's sensors (CSensorsCtl::m_sensors)

#define SENSORS_MIN(a, b) ((a) > (b) ? (b) : (a))
#define SENSORS_MAX(a, b) ((a) > (b) ? (a) : (b))

// FUNCTION: SH3 0x00518100
unsigned int CSensorsCtl::GetClassID() { return CLASS_ID; }

// FUNCTION: SH3 0x00518110
bool CSensorsCtl::IsKindOf(unsigned int id)
{
    return id == CLASS_ID || sRenderController::IsKindOf(id);
}

// FUNCTION: SH3 0x00518140
CSensorsCtl::~CSensorsCtl()
{
}

// Sweep callback: collects the sensor controllers of the unit.
// FUNCTION: SH3 0x00518180
intptr_t CSensorsCtl::Message(int msg, uintptr_t a, uintptr_t b)
{
    if (msg == 0xab9c88fd) {
        sVirtual* obj = (sVirtual*)a;
        if (obj->IsKindOf(0xdf28478d)) {
            for (int i = 0; i < 10; i++) {
                if (!m_sensors[i].Get()) {
                    m_sensors[i].Assign((sRefTarget*)obj, 0, 0, 0);
                    break;
                }
            }
        }
    }
    return 0;
}
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP5)
#include "../CommunityPatches/CPHsieSensors.h"
#else                                       // without the community patches: the vanilla behaviour
#define CP_SENSORS_ACTIVE(i)                    true
#define CP_SENSORS_NIGHT_FOG(fogEnd)            fogEnd
#endif
#include "../ModApi/ModFilterHooks.h"    // SH3F_SENSOR_RANGE (the mod API; the plain value without it)

// The mods' range of one of the player's sensors for one target (MOD_API_STEP2_WORKPLAN.md WP3).
static float ModSensorRange(int type, CUnit *own, CUnit *target, float dist, float range)
{
    int kind = type == SENSOR_VISUAL ? SH3SK_VISUAL : type == SENSOR_RADAR ? SH3SK_RADAR : type == SENSOR_SONAR
        ? SH3SK_SONAR : type == SENSOR_HYDROPHONE ? SH3SK_HYDROPHONE : type == SENSOR_RADAR_WARNING ? SH3SK_RADAR_WARNING : 0;
    SH3CtxSensor ctx = { sizeof(ctx), kind, 1, SH3MOD_UNIT_HANDLE(own), SH3MOD_UNIT_HANDLE(target), dist };
    return SH3MOD_FILTER_F32(SH3F_SENSOR_RANGE, &ctx, range);
}
// The mods' answer whether one of the player's sensors works where it is (SH3F_SENSOR_AVAILABLE,
// MOD_API_STEP5_WORKPLAN.md D1): `on` is the game's (in or out of the water, the mounting height window).
static bool ModSensorAvailable(int type, CUnit *own, int slot, float height, bool aboveWater, bool on)
{
    int kind = type == SENSOR_VISUAL ? SH3SK_VISUAL : type == SENSOR_RADAR ? SH3SK_RADAR : type == SENSOR_SONAR
        ? SH3SK_SONAR : type == SENSOR_HYDROPHONE ? SH3SK_HYDROPHONE : type == SENSOR_RADAR_WARNING ? SH3SK_RADAR_WARNING
        : type == SENSOR_RADIO_DF ? SH3SK_RADIO_DF : 0;
    SH3CtxSensorAvailable ctx = { sizeof(ctx), kind, 1, SH3MOD_UNIT_HANDLE(own), slot, height, aboveWater ? 1 : 0 };
    return SH3MOD_FILTER_I32(SH3F_SENSOR_AVAILABLE, &ctx, on ? 1 : 0) != 0;
}
#if defined(SH3MOD_ENABLED)
#define SENSORS_MOD
// The sensor model (SH3OV_SENSOR, MOD_API_STEP5_WORKPLAN.md D1): the owner's answer for one of the player's sensor
// checks, after the game's roll (`hit`; `chance`: the game's chance per second, 0 for a rejected check).
static bool ModSensorCheck(CUnit *own, CUnit *target, int type, float dist, float bearing, float elevation,
                           float maxRange, bool rejected, float chance, bool hit, bool held, float dt)
{
    int kind = type == SENSOR_VISUAL ? SH3SK_VISUAL : type == SENSOR_RADAR ? SH3SK_RADAR : type == SENSOR_SONAR
        ? SH3SK_SONAR : type == SENSOR_HYDROPHONE ? SH3SK_HYDROPHONE : type == SENSOR_RADAR_WARNING ? SH3SK_RADAR_WARNING : 0;
    if (!kind)
        return hit;
    SH3ModOverrideMatch m = { SH3SCOPE_SIDE | SH3SCOPE_CLASS | SH3SCOPE_UNITS | SH3SCOPE_SENSOR, own ? (sh3i32)own->m_nSide : 0,
                              own ? own->m_pszClass : 0, SH3MOD_UNIT_HANDLE(own), 0, kind };
    SH3SensorCheck c = { sizeof(c), kind, 1, SH3MOD_UNIT_HANDLE(own), SH3MOD_UNIT_HANDLE(target), dist, bearing, elevation,
                         maxRange, rejected ? SH3SG_REJECTED : SH3SG_PASSED, chance, hit ? 1 : 0, held ? 1 : 0, dt };
    SH3SensorResult r = { hit ? 1 : 0, chance };
    if (SH3MOD_OVERRIDE_AT(SH3OV_SENSOR, &m, SH3MOD_SENSOR_CHECK, &c, &r) != SH3MOD_OK)
        return hit;
    return r.detected != 0;
}
#endif
// Per-frame state of each collected sensor, ahead of the detection pass:
//  * its height above the sea (m) and whether it is above or below the local wave surface;
//    air sensors (visual, radar, RWR, DF) are off under water, sonar and hydrophone above it,
//    and any sensor outside its own [min, max] mounting height window is off;
//  * its crew efficiency: the radio operator's for radar/RWR/DF, the sonar operator's for
//    sonar/hydrophone, the best watch-crew value for visual; a manned station is at least 0.5;
//  * its damage level in m_fDamage[i] (the member name is historical): the value of a
//    controller 0x1d477b17 on the sensor's object, raised to the boat-equipment damage that
//    gameinfo keeps for the radar / RWR / sonar / hydrophone (the g_f*Range aliases below).
//    0.6 or more counts as destroyed: the sensor is not activated and Detect skips it;
//  * sweeping (m_fSweepArc > 0) sensors are switched on or off following flag bit 0.
// FUNCTION: SH3 0x005181f0
void CSensorsCtl::UpdateSensorStates(float dt)
{
    for (int i = 0; i < 10; i++) {
        if (!m_sensors[i].Get())
            continue;
        CSensorData* s = (CSensorData*)m_sensors[i].Get();
        GetSensorParams(s->m_nSensorType);
        sObject* node = (sObject*)s->target;
        s->m_fHeight = node->world.t[1] * 10.0f;
        if ((float)(m_pRootUnit->m_water.GetHeight(node->world.t[0], node->world.t[2]) * 10.0f) <= s->m_fHeight)
            s->m_fAboveWater = 1.0f;
        else
            s->m_fAboveWater = 0.0f;
        m_bSensorActive[i] = CP_SENSORS_ACTIVE(i);
        if ((s->m_nSensorType == SENSOR_RADIO_DF || s->m_nSensorType == SENSOR_RADAR_WARNING || s->m_nSensorType == SENSOR_VISUAL ||
             s->m_nSensorType == SENSOR_RADAR) && s->m_fAboveWater == 0.0f)
            m_bSensorActive[i] = false;
        if ((s->m_nSensorType == SENSOR_HYDROPHONE || s->m_nSensorType == SENSOR_SONAR) && s->m_fAboveWater != 0.0f)
            m_bSensorActive[i] = false;
        if (s->m_fHeight < s->m_fMinSensorHeight || s->m_fHeight > s->m_fMaxSensorHeight)
            m_bSensorActive[i] = false;
        if (SH3MOD_FILTERING(SH3F_SENSOR_AVAILABLE))    // the mod API (5D D1): SH3F_SENSOR_AVAILABLE
            m_bSensorActive[i] = ModSensorAvailable(s->m_nSensorType, m_pUnit, i, s->m_fHeight, s->m_fAboveWater != 0.0f,
                                                    m_bSensorActive[i]);

        float* eff = &m_fEfficiency[i];
        switch (STAB_SEL(m_pRootUnit->m_pCrew ? s->m_nSensorType : -1, s->m_nSensorType)) {   // MP-24: no crew data: the efficiency stays
        case SENSOR_RADAR:
        case SENSOR_RADAR_WARNING:
        case SENSOR_RADIO_DF:
            *eff = m_pRootUnit->m_pCrew->m_fRadioOperator;
            if (*eff > 0.0f)
                *eff = SENSORS_MAX(*eff, 0.5f);
            break;
        case SENSOR_SONAR:
        case SENSOR_HYDROPHONE:
            *eff = m_pRootUnit->m_pCrew->m_fSonarOperator;
            if (*eff > 0.0f)
                *eff = SENSORS_MAX(*eff, 0.5f);
            break;
        case SENSOR_VISUAL:
            *eff = m_pRootUnit->m_pCrew->m_fWatch7c * 0.5f;
            *eff = SENSORS_MAX(*eff, m_pRootUnit->m_pCrew->m_fWatch74);
            *eff = SENSORS_MAX(*eff, m_pRootUnit->m_pCrew->m_fWatch98);
            *eff = SENSORS_MAX(*eff, m_pRootUnit->m_pCrew->m_fWatch9c);
            if (*eff > 0.0f)
                *eff = SENSORS_MAX(*eff, 0.5f);
            break;
        }

        float* range = &m_fDamage[i];
        *range = 0.0f;
        sObject* owner = (sObject*)s->target;
        if (s->m_nSensorType == SENSOR_VISUAL && owner->parent)
            owner = owner->parent;
        if (owner && owner->subObjects) {
            CZonesCtrl* ri = (CZonesCtrl*)owner->subObjects->FindByID(0, ZONES_CLASSID, 0);   // the object's damage zones
            if (ri && ri->GetZoneCount())
                *range = ri->m_pStates->m_fLevel;   // the first zone's damage
        }
        switch (s->m_nSensorType) {
        case SENSOR_RADAR:
            *range = SENSORS_MAX(*range, g_fRadarRange);
            break;
        case SENSOR_RADAR_WARNING:
            *range = SENSORS_MAX(*range, g_fRadarWarningRange);
            break;
        case SENSOR_SONAR:
            *range = SENSORS_MAX(*range, g_fSonarRange);
            break;
        case SENSOR_HYDROPHONE:
            *range = SENSORS_MAX(*range, g_fHydrophoneRange);
            break;
        }

        if (s->m_fSweepArc > 0.0f && (s->m_nFlags & 1) && s->m_bManned && *eff > 0.0f && *range < 0.6f) {
            s->Rotate(0, dt);
            s->UpdateObject();
        }
        if (s->m_fSweepArc > 0.0f && !(s->m_nFlags & 1)) {
            s->RotateToTarget(dt);
            s->UpdateObject();
        }
    }
}

// FUNCTION: SH3 0x00518660
bool CSensorsCtl::BeforeRender(sCamera* cam, Transform3D* tr, bool b) { return true; }

// FUNCTION: SH3 0x00518670
CSensorsCtl::CSensorsCtl(sRuntimeInstance** list, unsigned int id)
    : sRenderController(list)
{
    m_bInitialized = false;
    m_bNoSensors = false;
    m_fUnitHeading = 0;
    m_fCrewEfficiency = 0;
    m_fOwnMaxSpeed = 0;
    m_pUnit = 0;
    m_pSub = 0;
}

// FUNCTION: SH3 0x005186e0
// CSensorsCtl `scalar deleting destructor'

// The detection model: decides whether any active sensor of the unit sees `target` this
// frame and reports it to the contacts manager.  `obj` is the target's unit controller,
// `holder` its scene entry, `contact` the existing contact (or 0).
// Outline: (1) geometry of the target (distance, bearing, elevation, visible width from its
// course across the line of sight, height of its hull box and funnel smoke, propeller noise);
// (2) per sensor: eligibility gates, then a detection rate (per second) built from the sweep
// rate and multiplied by the Sensors.cfg factors, and a random roll against rate * dt;
// (3) for the visual/radar/sonar/hydrophone bits (0xf): occlusion by nearer units and a terrain
// line-of-sight ray; (4) the contact update (and the group leader's group contact).
// FUNCTION: SH3 0x00518700
void CSensorsCtl::Detect(CSimUnit* obj, sUnitContact* contact, CUnit* target, cmdr_AIFight* holder,
                         unsigned long now, float dt)
{
    unit_Ship* targetSub = obj->IsKindOf(SHIP_CLASSID) ? (unit_Ship*)obj : 0;
    float dir[3];
    Sub3(dir, obj->m_Frame.t, m_pSub->m_Frame.t);
    float dist = Normalize(dir, dir);
    CUnit* own = m_pSub->m_p;
    float bearing = BearingTo((CEarthCoords*)own, m_fUnitHeading, (CEarthCoords*)target);
    float aspect = ElevationTo((CEarthCoords*)own, m_fCrewEfficiency, (CEarthCoords*)target);
    SUnitNode* node = ((SUnitNode*)obj->target);
    float targetBottom = (node->m_pBox->m_fBottom + node->m_fBaseY) * 10.0f;
    float targetTop = (node->m_pBox->m_fTop + node->m_fBaseY) * 10.0f;
    float smoke = 0.0f;
    if (obj->IsKindOf(SUBMARINE_CLASSID)) {
        for (int k = 0; k < 6; k++) {
            if (((unit_Submarine*)obj)->m_pParts[k]) {
                float h = ((unit_Submarine*)obj)->m_pParts[k]->GetHeight(false);
                if (h > smoke)
                    smoke = h;
            }
        }
    }
    float width = (float)fabs(dir[0] * obj->m_Frame.r.m[2][2] - dir[2] * obj->m_Frame.r.m[0][2]) * obj->m_vBoxSize[2];
    if (width < obj->m_vBoxSize[0])
        width = obj->m_vBoxSize[0];

    // Target sub-only terms: GetDieselMaxSpeed (its diesels' top speed; it divides the enemy-speed factor),
    // the sub's own noise level, its speed in knots and the mean |speed| of its propellers.
    float subMaxSpeed = 0.001f;
    float subNoise = 0.001f;
    float propNoise = 0.001f;
    float speed = 0.0f;                 // the target's speed (reported as the contact's speed)
    if (targetSub) {
        subMaxSpeed = SENSORS_MAX(0.001f, GetDieselMaxSpeed(targetSub));
        subNoise = SENSORS_MAX(0.001f, targetSub->m_Engine.m_fEngRpm);
        speed = GetSpeedKnots(targetSub);
        int n = targetSub->m_nRecs;
        if (n) {

            for (int p = 0; p < n; p++)
                propNoise += (float)fabs(targetSub->m_pRecs[p].m_fRate);
            propNoise = propNoise / n;
        }
    }

    // Friendly human players see each other.
    if (target->m_nCommander == 2 && target->m_nSide == m_pUnit->m_nSide) {
        g_pContactsMgr->UpdateContact((CTypeID*)target, now, target, obj->m_vV, target->m_fHeading, speed, 1,
                                      target->m_eType, target->m_nSide, 1);
        return;
    }

    // Seconds since the existing contact was last reported by any sensor (0 for a new one).
    int age = 0;
    if (contact && (contact->m_flags & 0x3f))
        age = now - contact->m_samples[0].m_time;
    unsigned int seen = 0;
    int cls = GetTargetClassGroup(target->m_eType);
    float bestHeight = -FLT_MAX;
#ifdef SENSORS_MOD
    unsigned modChecked = 0;                // the sensors whose check reached the roll (the rest: rejected, D1)
#endif
    for (int i = 0; i < 10; i++) {
        if (!m_sensors[i].Get() || !m_bSensorActive[i])
            continue;
        if (m_fEfficiency[i] == 0.0f || m_fDamage[i] >= 0.6f)
            continue;
        CSensorData* s = (CSensorData*)m_sensors[i].Get();
        SSensorParams* prm = GetSensorParams(s->m_nSensorType);
        if (!s->m_bManned || !(s->m_nFlags & 2))
            continue;
        // Which sensor types can see which target class group (GetTargetClassGroup): groups 0/1
        // any; 3 all but sonar/hydrophone (0x33); 4 visual and RWR/DF only (0x31); 2 all but radar
        // (0x3d).  Radio DF never detects here; RWR needs a target whose radar is on.
        if ((cls == 0 || cls == 1) && !(s->m_nSensorType & 0x3f))
            continue;
        if (cls == 3) {
            if (!(s->m_nSensorType & 0x33))
                continue;
        } else if (cls == 4) {
            if (!(s->m_nSensorType & 0x31))
                continue;
        } else if (cls == 2) {
            if (!(s->m_nSensorType & 0x3d))
                continue;
        }
        if (s->m_nSensorType == SENSOR_RADIO_DF)
            continue;
        if (s->m_nSensorType == SENSOR_RADAR_WARNING && holder && holder->IsKindOf(AIFIGHT_CLASSID)) {
            if (!holder->GetSensor(1) || !holder->GetSensor(1)->m_bSwitchedOn)
                continue;
        }
        float maxRange = s->m_fMaxRange;
        if (SH3MOD_FILTERING(SH3F_SENSOR_RANGE))
            maxRange = ModSensorRange(s->m_nSensorType, own, target, dist, maxRange);
        if (dist > maxRange)
            continue;
        if (s->m_fSweepArc > 0.0f && RealisticSensors()) {
            bool full;
            float from, to;
            s->GetSweep(&from, &to, &full);
            if (!full && !IsAngleBetween(bearing, from, to))
                continue;
            if (!s->InBearing(bearing))
                continue;
        }
        if (s->m_fHeight < s->m_fMinHeight || s->m_fHeight > s->m_fMaxHeight)
            continue;
        int k;
        int nAspect = s->m_nElevation;
        k = 0;
        if (nAspect <= 0)
            continue;
        SensorSector* rAspect = s->m_pElevation;
        do {
            if (STAB_FIX(FixSensorArcWrap) ? IsAngleBetween(aspect, rAspect->Min, rAspect->Max)   // MP-26
                                           : IsAngleOutside(aspect, rAspect->Min, rAspect->Max))
                goto aspectOk;
            k++;
            rAspect++;
        } while (k < nAspect);
        continue;
    aspectOk:
        int nBearing = s->m_nBearing;
        k = 0;
        if (nBearing <= 0)
            continue;
        SensorSector* rBearing = s->m_pBearing;
        do {
            // MP-26 (B, FixSensorArcWrap): an arc written from > to (e.g. 340..20) is read round the dial, as the
            // sweep arc test above does; for from <= to IsAngleBetween is the same test (end points included)
            if (STAB_FIX(FixSensorArcWrap) ? IsAngleBetween(bearing, rBearing->Min, rBearing->Max)
                                           : IsAngleOutside(bearing, rBearing->Min, rBearing->Max))
                goto bearingOk;
            k++;
            rBearing++;
        } while (k < nBearing);
        continue;
    bearingOk:

        // Visible height window: the target's hull box plus its funnel smoke (in full, with a
        // 0.1 m width, when the hull top is below the sensor's minimum target height; else 20%
        // of it), clipped to the sensor's [min, max] target height.
        float top = targetTop;
        float w = width;
        if (smoke != 0.0f) {
            if (targetTop <= s->m_fMinHeight) {
                w = 0.1f;
                top = smoke + targetTop;
            } else
                top = smoke * 0.2f + targetTop;

        }
        float hi = Clamp(top, s->m_fMinHeight, s->m_fMaxHeight);
        top = hi - Clamp(targetBottom, s->m_fMinHeight, s->m_fMaxHeight);
        if (top <= 0.001f)
            continue;

        // Base rate: one look per sweep period; an active sensor scales it by sweep speed * arc /
        // (power * period).  A contact already held keeps a tracking bonus that fades linearly
        // over the type's decay time: f = (decay - age) * trackingModifier / decay.
        float prob = 1.0f / s->m_fSweepPeriod;
        if (s->m_fSweepArc > 0.0f)
            prob = s->m_fTotalArc * s->m_fProbInsideArc / (s->m_fSweepArc * s->m_fSweepPeriod);
        if (contact && (contact->m_flags & 0x3f)) {
            float f = 1.0f;
            float t = (float)age;
            if (prm->m_fDecayTime > t)
                f = (prm->m_fDecayTime - t) * prm->m_fTrackingModifier / prm->m_fDecayTime;
            if (s->m_fSweepArc > 0.0f)
                prob *= f;
            else if (f > 1.0f)
                prob = f;
            else {
                prob = 1.0f;

            }
        }
        if (prob <= 0.0f)
            continue;

        // The Sensors.cfg factors, each a multiplier on the rate (most only with realistic sensors):
        // fog (beyond the clear distance), light (the target's visibility along the line of sight),
        // waves (wave height vs. the target's visible height), range (linear from min to max range),
        // aspect (visible area vs. a range-dependent need), own speed, enemy speed, noise, sensor
        // height (antenna/periscope height vs. waves) and the crew efficiency.
        if (prm->m_fFogFactor != 0.0f && dist > g_fSensorLight) {
            // MP-25 (B, FixSensorDivisions): with the full-fog distance at or below the clear distance (H.sie's
            // night vision with a factor below about 0.25) the original's term divides by zero or turns upside
            // down (the farther, the easier to see); the fix makes the clear distance a hard edge, the limit of
            // the formula as the two distances meet.
            if (STAB_FIX(FixSensorDivisions) && !(g_fSensorMoon > g_fSensorLight))
                continue;
            prob *= 1.0f -(dist - g_fSensorLight) * prm->m_fFogFactor / (g_fSensorMoon - g_fSensorLight);
            if (prob <= 0.0f)
                continue;
        }
        if (prm->m_fLightFactor > 0.0f) {
            prob = (float)(prob * ((x87float)obj->GetLight(dir) / prm->m_fLightFactor));
            if (prob <= 0.0f)
                continue;
        }
        if (prm->m_fWavesFactor != 0.0f && RealisticSensors()) {
            if (smoke + targetTop > 0.0f) {
                prob *= 1.0f - g_fSensorWaves * prm->m_fWavesFactor / (smoke + targetTop);
                if (prob <= 0.0f)
                    continue;
            }
        }
        if (prm->m_fRangeFactor != 0.0f && RealisticSensors() && dist > s->m_fPreciseRange) {
            prob *= 1.0f - (dist - s->m_fPreciseRange) * prm->m_fRangeFactor / (maxRange - s->m_fPreciseRange);
            if (prob <= 0.0f)
                continue;
        }
        if (prm->m_fAspect != 0.0f && RealisticSensors()) {
            // MP-25 (B, FixSensorDivisions): a zero width (a hull box of width 0) divides by zero below; the fix
            // clamps it to 1 mm, which keeps the result (a very thin target stays unseen) without the infinity.
            float area = (STAB_FIX(FixSensorDivisions) && !(w > 0.001f) ? 0.001f : w) * top * 0.5f;
            float d = dist / maxRange;
            float need = d * s->m_fSurface * d;
            if (area < need) {
                prob *= 1.0f - prm->m_fAspect / area * need;
                if (prob <= 0.0f)
                    continue;
            }
        }
        if (prm->m_fSpeedFactor != 0.0f && RealisticSensors()) {
            prob *= 1.0f - GetSpeedKnots(m_pSub) * (prm->m_fSpeedFactor / m_fOwnMaxSpeed);
            if (prob <= 0.0f)
                continue;
        }
        if (prm->m_fEnemySpeed != 0.0f && RealisticSensors()) {
            prob *= 1.0f - prm->m_fEnemySpeed / subMaxSpeed * speed;
            if (prob <= 0.0f)
                continue;
        }
        if (prm->m_fNoiseFactor != 0.0f && RealisticSensors()) {
            prob *= (propNoise / (subNoise * s->m_fRPMDetLevel) - 1.0f) * prm->m_fNoiseFactor;
            if (prob <= 0.0f)
                continue;
        }
        if (prm->m_fSensorHeightFactor != 0.0f && RealisticSensors()) {
            float f = 1.0f;
            if (g_fSensorWaves != 0.0f) {
                f = s->m_fHeight * (prm->m_fSensorHeightFactor / g_fSensorWaves);
                if (f > 1.0f)
                    f = 1.0f;
            }
            prob *= f;
            if (prob <= 0.0f)
                continue;
        }
        if (prm->m_bUsesCrewEfficiency)
            prob *= m_fEfficiency[i];
        // The roll.  bestHeight keeps the highest height among the successful visual/radar/
        // sonar/hydrophone sensors: the eye point of the occlusion and terrain tests below.
        float chance = prob * dt;
#ifdef SENSORS_MOD
        bool hit = chance >= RandomFloat(0.0f, 1.0f);
        modChecked |= 1u << i;
        if (SH3MOD_OWNED(SH3OV_SENSOR))
            hit = ModSensorCheck(own, target, s->m_nSensorType, dist, bearing, aspect, maxRange, false, prob, hit,
                                 contact && (contact->m_flags & s->m_nSensorType), dt);
        if (hit) {
#else
        if (chance >= RandomFloat(0.0f, 1.0f)) {
#endif
            seen |= s->m_nSensorType;
            if ((s->m_nSensorType & 0xf) && !(bestHeight > s->m_fHeight))
                bestHeight = s->m_fHeight;
        }
    }
#ifdef SENSORS_MOD
    if (SH3MOD_OWNED(SH3OV_SENSOR)) {       // the checks the game's gates rejected (the owner may ask for them too)
        for (int i = 0; i < 10; i++) {
            if ((modChecked & (1u << i)) || !m_sensors[i].Get() || !m_bSensorActive[i] || m_fEfficiency[i] == 0.0f
                || m_fDamage[i] >= 0.6f)
                continue;
            CSensorData* s = (CSensorData*)m_sensors[i].Get();
            if (!s->m_bManned || !(s->m_nFlags & 2) || s->m_nSensorType == SENSOR_RADIO_DF)
                continue;
            if (ModSensorCheck(own, target, s->m_nSensorType, dist, bearing, aspect, s->m_fMaxRange, true, 0.0f, false,
                               contact && (contact->m_flags & s->m_nSensorType), dt)) {
                seen |= s->m_nSensorType;
                if ((s->m_nSensorType & 0xf) && !(bestHeight > s->m_fHeight))
                    bestHeight = s->m_fHeight;
            }
        }
    }
#endif
    if (!seen)
        return;

    // Angular extent of the target, and occlusion by the other units between us and it.
    float brg = (float)atan2(target->m_dX - m_pUnit->m_dX, target->m_dZ - m_pUnit->m_dZ) * 57.2957763671875f;
    if (brg < 0.0f)
        brg += 360.0f;
    float invDist = 1.0f / dist;
    float half = (float)atan(invDist * width * 0.5f) * 57.295784f;
    float a = brg - half;
    while (a > 360.0f)
        a -= 360.0f;
    while (a < 0.0f)
        a += 360.0f;
    float left = a; a = brg + half;
    while (a > 360.0f)
        a -= 360.0f;
    while (a < 0.0f)
        a += 360.0f;
    float right = a;
    if (!(target->m_eType >= 300 && target->m_eType <= 306) && RealisticSensors()) {
        SSimAutoList* e = (SSimAutoList*)m_pSub->Get44980(); if (e) { unit_Ship* sub = m_pSub; do {
            obj_Hydro* o = (obj_Hydro*)e->m_nMember;
            if (o == sub || obj == o)
                continue;
            CUnit* ou = o->m_p;
            if (!ou || (ou->m_eType >= 300 && ou->m_eType <= 306))
                continue;
            float rel[3]; Sub3(rel, o->m_Frame.t, sub->m_Frame.t); float proj = Dot3(rel, dir);
            if (proj <= 1.0f || proj >= dist)
                continue;
            float ow = (float)fabs(dir[0] * o->m_Frame.r.m[2][2] - dir[2] * o->m_Frame.r.m[0][2]) * o->m_fLength;
            if (ow < o->m_fBeam)
                ow = o->m_fBeam;
            a = 1.0f / proj;
            ow = ow * a * dist;
            float ob = (float)atan2(ou->m_dX - m_pUnit->m_dX, ou->m_dZ - m_pUnit->m_dZ) * 57.2957763671875f;
            if (ob < 0.0f)
                ob += 360.0f;
            float oh = (float)atan(ow * invDist * 0.5f) * 57.295784f;
            float oleft = AddAngles(ob, -oh);
            float oright = AddAngles(ob, oh);
            bool coversLeft = IsAngleBetween(left, oleft, oright);
            bool coversRight = IsAngleBetween(right, oleft, oright);
            if (!(seen & 0xf))
                continue;
            SUnitNode* on = ((SUnitNode*)o->target);
            float tTop = (node->m_pBox->m_fTop + node->m_fBaseY) * 10.0f - bestHeight;
            float oTop = ((on->m_pBox->m_fTop + on->m_fBaseY) * 10.0f - bestHeight) * a * dist;
            if (tTop < oTop) {
                if (coversLeft) {
                    if (coversRight) {
                        seen &= 0x30;
                        if (!seen)
                            return;
                    }
                    left = oright;
                }
                if (coversRight)
                    right = oleft;
            }
        } while ((e = (SSimAutoList*)e->next) != 0); }
    }
    if (seen & 0xf) {
        // Line of sight against the terrain.
        float from[3];
        from[0] = ((SUnitNode*)m_pSub->target)->m_fX;
        from[2] = ((SUnitNode*)m_pSub->target)->m_fZ;
        from[1] = bestHeight * 0.1f;
        SUnitNode* tn = ((SUnitNode*)obj->target); float ray[3]; float aim[3];
        aim[0] = tn->m_fX;
        aim[2] = tn->m_fZ;
        aim[1] = (tn->m_pBox->m_fTop - tn->m_pBox->m_fBottom) * 0.3f + tn->m_fY;
        ray[0] = aim[0] - from[0];
        ray[1] = aim[1] - from[1];
        ray[2] = aim[2] - from[2];
        Normalize(ray, ray);
        sRayTracingParams r;   // filter and hit are left unset, as in sh3.exe
        r.tmin = 0.0f;
        r.org[0] = from[0]; r.org[1] = from[1]; r.org[2] = from[2];
        r.dir[0] = ray[0]; r.dir[1] = ray[1]; r.dir[2] = ray[2];
        float len = (dist + 5.0f) * 0.1f;
        r.tmax = len;
        if (m_pRootUnit->m_pTerrain->TerrainCollide(from, len, &r))
            return;
    }
    // A contact seen visually in the last 2 s is not downgraded by a non-visual report.
    if (!(seen & 1) && contact && (contact->m_flags & 1) &&
        now - contact->m_samples[0].m_time <= 2)
        return;
    g_pContactsMgr->UpdateContact((CTypeID*)target, now, target, obj->m_vV, target->m_fHeading,
                                  speed, seen, target->m_eType, target->m_nSide, 1);
    if (target->m_pGroup && target->IsGroupCmdr())
        g_pContactsMgr->UpdateContact((CTypeID*)target->m_pGroup, now, target, obj->m_vV,
                                      target->m_fHeading, speed, seen, target->m_eType, target->m_nSide,
                                      target->m_pGroup->m_units.m_size);
}

// The normal detection pass: every other unit of the scene (except types 105, 203, 306, 408 and
// units without class/name/country, or with the "NULL" placeholder) goes through Detect.
// FUNCTION: SH3 0x00519730
void CSensorsCtl::UpdateSensors(float dt)
{
    unsigned long now = SecondsBetween((_SYSTEMTIME*)&g_StartDate, (_SYSTEMTIME*)SimTime());
    UpdateSensorStates(dt);
    for (SSimAutoList* e = (SSimAutoList*)m_pSub->Get45988(); e; e = (SSimAutoList*)e->next) {
        cmdr_AIUnit* h = (cmdr_AIUnit*)e->m_nMember;
        CUnit* u = h->m_pRecord; STAB_DO(if (!u || !h->m_Link.m_pTarget) continue)   // MP-23: a unit controller without its CUnit
        if (u == m_pUnit)
            continue;
        if (u->m_eType == 105 || u->m_eType == 203 || u->m_eType == 306 || u->m_eType == 408)
            continue;
        if (!u->m_pszClass || !u->m_pszName || !u->m_pszCountry || *(int*)u->m_pszClass == 'LLUN' ||
            *(int*)u->m_pszName == 'LLUN' || *(int*)u->m_pszCountry == 'LLUN')
            continue;
        CSimUnit* data = (CSimUnit*)h->m_Link.m_pTarget;
        sUnitContact* contact = g_pContactsMgr->FindContact((CTypeID*)u);
        Detect(data, contact, u, (cmdr_AIFight*)h, now, dt);
    }
}

// Fallback for a unit without sensor controllers (unreachable in practice, see TU_MAP.md):
// every unit within 15000 m is reported as a hydrophone contact (flag 8), plus visual (9)
// while the own unit's keel is shallower than 14 m; friendly human players always visually.
// FUNCTION: SH3 0x00519820
void CSensorsCtl::UpdateOmniscient()
{
    CSensorsCtl* self = this;
    unsigned long now = SecondsBetween((_SYSTEMTIME*)&g_StartDate, (_SYSTEMTIME*)SimTime());
    float depth = m_pSub->m_Frame.t[1] - m_pSub->m_fGCHeight;
    for (SSimAutoList* e = (SSimAutoList*)m_pSub->Get45988(); e; e = (SSimAutoList*)e->next) {
        cmdr_AIUnit* h = (cmdr_AIUnit*)e->m_nMember;
        CUnit* u = h->m_pRecord;
        if (!u || !u->m_pszClass || !u->m_pszName || !u->m_pszCountry || *(int*)u->m_pszClass == 'LLUN' ||
            *(int*)u->m_pszName == 'LLUN' || *(int*)u->m_pszCountry == 'LLUN')
            continue;
        CSimUnit* data = (CSimUnit*)h->m_Link.m_pTarget;
        if (!((sObject*)u->m_pObject)->subObjects->FindByID(0xa667529f, 0x7c5c6cff, 0))
            continue;
        long type = u->m_eType;
        if (IsUntrackedType(type) || u == self->m_pUnit)
            continue;
        CUnit* own = self->m_pUnit;
        if (u->m_nCommander == 2 && u->m_nSide == own->m_nSide) {
            g_pContactsMgr->UpdateContact((CTypeID*)u, now, u, data->m_vV, u->m_fHeading, u->m_fSpeed, 1, type,
                                          u->m_nSide, 1);
        } else if (!(own->DistanceTo(*u) > 15000.0)) {
            unsigned int flags = 8;
            if (depth > -14.0f)
                flags = 9;
            g_pContactsMgr->UpdateContact((CTypeID*)u, now, u, data->m_vV, u->m_fHeading, u->m_fSpeed, flags,
                                          type, u->m_nSide, 1);
            if (u->m_pGroup && u->IsGroupCmdr())
                g_pContactsMgr->UpdateContact((CTypeID*)u->m_pGroup, now, u, data->m_vV, u->m_fHeading,
                                              u->m_fSpeed, flags, u->m_eType, u->m_nSide,
                                              u->m_pGroup->m_units.m_size);
        }
    }
}

// Per-frame entry (sRenderController::Action).  The first call only binds the controller: the
// unit's root object, its unit controller (class 0x2dd99997) and a hierarchy sweep that makes
// Message collect up to 10 sensors.  Later calls update the shared environment - clear-visibility
// distance (g_fSensorLight) and full-fog distance (g_fSensorMoon), and the wave height at the
// origin in metres, smoothed with a time constant of about 10 s - then run the detection pass.
// FUNCTION: SH3 0x00519a10
void CSensorsCtl::Action(float dt)
{
    g_fSensorDt = dt;
    if (!m_bInitialized) {
        int i;
        for (i = 0; i < 10; i++) {
            m_sensors[i].Assign(0, 0, 0, 0);
            m_bSensorActive[i] = false;
            m_fEfficiency[i] = 1.0f;
            m_fDamage[i] = 0.0f;
        }
        sObject* root = (sObject*)target;
        while (root->parent)
            root = root->parent;
        m_pRootUnit = ((sVirtual*)root)->IsKindOf(0x775abc28) ? (SUnitObject*)root : 0;
        m_pSub = (unit_Ship*)utl::FindCtl((sObject*)target, SHIP_CLASSID, true);
        STAB_RET(!m_pSub || !m_pRootUnit) m_pUnit = m_pSub->m_p;   // MP-24: no unit controller / no unit root: stay uninitialised
        if (m_pUnit) {
            utl::FullHSweep::Sweep(m_pUnit->m_pObject, this, 0xab9c88fd, 0x19);
            m_bNoSensors = true;
            for (i = 0; i < 10; i++) {
                if (m_sensors[i].Get()) {
                    m_bNoSensors = false;
                    break;
                }
            }
            m_bNoSensors = false;
            m_bInitialized = true;
        }
        return;
    }
    g_fSensorLight = m_pRootUnit->m_fVisibility * m_pRootUnit->m_fSunLight * 10.0f;
    g_fSensorMoon = (float)((x87float)m_pRootUnit->m_fVisibility * CP_SENSORS_NIGHT_FOG(m_pRootUnit->m_fMoonLight) * 10.0f);
    float waves = (float)fabs(m_pRootUnit->m_water.GetHeight(0, 0)) * 10.0f;
    float t = dt < 10.0f ? dt : 10.0f;
    g_fSensorWaves = (waves - g_fSensorWaves) * t * 0.1f + g_fSensorWaves;
    if (!(g_fSensorWaves > 0.0001f))
        g_fSensorWaves = 0.0001f;
    m_fUnitHeading = m_pSub->m_p->m_fHeading;
    m_fCrewEfficiency = GetObjectHeading((sController*)m_pSub);
    m_fOwnMaxSpeed = GetDieselMaxSpeed((unit_Ship*)m_pSub) < 0.001f ? 0.001f : GetDieselMaxSpeed((unit_Ship*)m_pSub);
    if (m_bNoSensors)
        UpdateOmniscient();
    else
        UpdateSensors(dt);
}

// Waves and moonlight levels shared with the detection code (.data).  Both are set by Action:
// g_fSensorMoon is the distance (m) at which the fog term reaches its full fog factor
// (visibility * the +7ac light level * 10), g_fSensorWaves the smoothed wave height (m).
float g_fSensorMoon = 10000.0f;      // 0x5439d4
float g_fSensorWaves = 1.0f;         // 0x5439d8

// The helpers of Detect / UpdateSensors / UpdateOmniscient (declared at the head).
inline float Dot3(float* a, float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline void Sub3(float* o, float* a, float* b) { o[0] = a[0] - b[0]; o[1] = a[1] - b[1]; o[2] = a[2] - b[2]; }
// The realism option "realistic sensors" (GameplaySettings +0x24).
inline int RealisticSensors()
{
    return GetGameplaySettings()->m_bSwitch[9];
}
inline SYSTEMTIME* SimTime() { return &g_pSim->m_time; }
inline void CSensorsCtl::operator delete(void* p) { EngFree(p); }   // the class operator delete (SensorsCtl.h)
