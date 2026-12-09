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
// Units: sim positions (SSubController::m_pos) and ranges are metres; scene-node coordinates
// (sObject::world.t, SUnitNode m_fX..m_fZ, bounding boxes) are in tens of metres, hence the many `* 10.0f`
// and `* 0.1f` conversions.  Bearings and arcs are degrees 0..360; dt is seconds of game time.
#include <float.h>
#include "Sensors.h"
extern const float g_sn532ec0 = -1000.0f; extern const float g_sn532ec4 = 0.0f;   // FITTED (fableL7): the object's plain .rdata is 8 bytes that no code reads, a -1000.0f at 0x532ec0 and a zero dword at 0x532ec4 in front of the controller's vftable 0x532ec8 (Mission/MisContacts.h's kContactUnknown by value; this TU has its own view of CContactsManager and cannot include that header yet)
class CGameSim;
struct SGameTime;
struct CContactsManager;
struct sUnitContact;
#include "../Stability/Stability.h"
STAB_SWITCH(FixSensorDivisions, 1)     // MP-25
STAB_SWITCH(FixSensorArcWrap, 1)       // MP-26 (agent B3)
extern CGameSim* g_pSim;                                         // 0x554a88
extern struct _SYSTEMTIME g_StartDate;                                // 0x554a8c
extern CContactsManager* g_pContactsMgr;                            // 0x5546a0
unsigned long __cdecl SecondsBetween(struct _SYSTEMTIME* from, struct _SYSTEMTIME* to);   // 0x4b83b0 (Mission Logging.cpp)
bool __cdecl IsUntrackedType(long type);                            // 0x4a5050
float __cdecl GetObjectHeading(sController* u);                  // 0x4b7f40 (Mission Logging.cpp)
float __cdecl GetValue318(struct SUnitSim* u);                     // 0x4b7fb0 (Mission Logging.cpp)

float __cdecl GetSpeedKnots(struct SUnitSim* u);                    // 0x4b7f90 (Mission/UnitUtils.cpp)
int __cdecl GetTargetClassGroup(int type);                          // 0x4a5080 0 ship .. 4 (Menu/NavMap.cpp)
float __cdecl BearingTo(CEarthCoords* from, float heading, CEarthCoords* to);  // 0x490a10 (Menu/RadioReports.cpp)
float __cdecl ElevationTo(CEarthCoords* from, float pitch, CEarthCoords* to);  // 0x4c0730 (Mission/CrewAI.cpp)
bool __cdecl IsAngleBetween(float a, float from, float to);         // 0x490890 (Menu/RadioReports.cpp)
bool __cdecl IsAngleOutside(float a, float from, float to);         // 0x490860 (Menu/RadioReports.cpp)
float __cdecl Clamp(float v, float lo, float hi);                   // 0x4c0700 (Mission/CrewAI.cpp)
float __cdecl AddAngles(float a, float b);                          // 0x4bc400 (Mission/MissionGenerator.cpp)
float __cdecl RandomFloat(float lo, float hi);                      // 0x417ee0
inline float Dot3(float* a, float* b); inline void Sub3(float* o, float* a, float* b); inline int RealisticSensors(); inline SGameTime* SimTime();   // fableL12: the four helpers are defined at the end of the file. sh3.exe has Detect, UpdateSensors, UpdateOmniscient and Action (their users) behind the constructor and its `scalar deleting destructor': the object's end phase, i.e. functions that stand in front of something they call (re/docs/cl-emission-order.md, fableL12)
inline void SensorsArr() { sAutoPointer a[10]; }   // FITTED (emission order, fableL12): never called. It requests the vector constructor / destructor iterators in front of the class's functions; without an earlier request ~CSensorsCtl and the constructor (m_sensors[10]) are deferred to the end phase, and sh3.exe has both in place (0x518140 behind IsKindOf, 0x518670 behind BeforeRender). Stands in for a header inline of the original with an sAutoPointer array
//
//
//
//
//

// Views of the contact (MisContacts' sUnitContact) and the target's scene entry.
struct SContactView {
    char _a[0x34];
    unsigned long m_time;            // +34 time of the last report
    char _b[0x100 - 0x38];
    unsigned int m_flags;            // +100 sensor flags of the last report
};
struct CSensorParams {
    char _a[0xd8];
    bool m_bOn;                      // +d8
};
struct CSensorsObj {
    virtual void _v00(); virtual void _v04();
    virtual bool IsKindOf(unsigned int id);                         // +08
    CSensorParams* GetSensor(int type);                             // 0x4a50f0
};
struct STerrainRay {                // Kernel sRayTracingParams (0x28 bytes; MisFight.cpp has the same view)
    void* m_pFilter; float m_org[3];   // +00 (left unset), +04
    float m_dir[3];                    // +10
    float m_tmin; float m_tmax;        // +1c, +20
    void* m_pHit;                      // +24 (left unset)
};
struct STerrain {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38();
    virtual int Intersect(float* from, float len, STerrainRay* ray);    // +3c
};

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

class CGameSim {
public:
    char _a[0x82c];
    SGameTime* _time;                // +82c (address taken)
};
// (SimTime: at the end of the file)

struct CContactsManager {
    sUnitContact* FindContact(struct SContactUnit* unit);           // 0x4b2a40
    sUnitContact* UpdateContact(struct SContactUnit* unit, unsigned long time, CEarthCoords* pos, float* dir, float speed,
                                float range, unsigned int flags, int type, int side, int groupSize);   // 0x4b3710
};

// Views of the game objects used here.
struct SWaterSurface {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40();
    virtual float GetHeight(float x, float z);                      // +44
};
struct SCrewState {
    char _a[0x6c];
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
    char _a[0x2a8];
    SWaterSurface m_water;           // +2a8
    char _b[0x7a8 - 0x2ac];
    float m_fSunLight;               // +7a8
    float m_fMoonLight;              // +7ac
    char _c[0x7c0 - 0x7b0];
    float m_fVisibility;             // +7c0
    char _d[0x818 - 0x7c4];
    STerrain* m_pTerrain;            // +818
    char _e[0x83c - 0x81c];
    SCrewState* m_pCrew;             // +83c
};
struct SRangeData {
    char _a[0x14];
    float m_fRange;                  // +14
};
struct SRangeInst : public sRuntimeInstance {
    virtual void _v24(); virtual void _v28();
    virtual void* IsActive();                                       // +2c
    char _a[0x38 - 0x18];
    SRangeData* m_pData;             // +38
};
struct SUnitHolder {
    char _a[0x84];
    char* m_pObjData;                // +84 (heading vector at +0xf4)
    char _b[0xa4 - 0x88];
    CUnit* m_pUnit;                  // +a4
};
struct SUnitEntry {
    void* _vt;
    SUnitEntry* m_pNext;             // +04
    char _a[0x0c - 0x08];
    SUnitHolder* m_pHolder;          // +0c
};
struct SGeomBox {
    char _a[0x74];
    float m_fBottom;                 // +74
    char _b[0x80 - 0x78];
    float m_fTop;                    // +80
};
// SSubController::m_pNode, Kernel's sObject (+0x28 geometry, +0x60 local.t[1], +0x90 world.t) with its geometry's
// bounding box (sGeometry +0x74 bboxMin[1], +0x80 bboxMax[1]): kept as flat members (cleanup C5) because Detect's
// LTCG code depends on them: the nested world.t[k] / bboxMax[k] of the real classes cost temporaries that turn the
// operand order of `g_fSensorWaves * m_fWavesFactor` (a NaN-only difference, not accepted: as vf42 / SetParameters).
struct SUnitNode {
    char _a[0x28];
    SGeomBox* m_pBox;                // +28
    char _b[0x60 - 0x2c];
    float m_fBaseY;                  // +60
    char _c[0x90 - 0x64];
    float m_fX;                      // +90
    float m_fY;                      // +94
    float m_fZ;                      // +98
};
struct SSmokeSource {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60(); virtual void _v64(); virtual void _v68(); virtual void _v6c();
    virtual float GetHeight(int a);                                 // +70
};
struct SPropeller {                  // a propeller of a submarine (0x20 bytes)
    char _a[0x0c];
    float m_fSpeed;                  // +0c
    char _b[0x20 - 0x10];
};
// A unit controller (the player's, and every detected unit's; class 0x2dd99997 for subs).
struct SSubController {
    virtual void _v00(); virtual void _v04();
    virtual bool IsKindOf(unsigned int id);                         // +08
    virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40();
    virtual SUnitEntry* GetAllUnits();                              // +44
    virtual void _v48(); virtual void _v4c();
    virtual SUnitEntry* GetUnits();                                 // +50
    virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60(); virtual void _v64(); virtual void _v68(); virtual void _v6c();
    virtual void _v70(); virtual void _v74(); virtual void _v78(); virtual void _v7c();
    virtual void _v80(); virtual void _v84(); virtual void _v88(); virtual void _v8c();
    virtual void _v90(); virtual void _v94();
    virtual float GetVisibility(float* dir);                        // +98
    char _a[0x2c - 4];
    SUnitNode* m_pNode;              // +2c
    char _b[0x94 - 0x30];
    float m_fVelX;                   // +94
    char _c[0xac - 0x98];
    float m_fVelZ;                   // +ac
    float m_pos[3];                  // +b0 (y = depth)
    char _d[0x124 - 0xbc];
    float m_fMinWidth;               // +124
    char _e[0x12c - 0x128];
    float m_fWidthScale;             // +12c
    CUnit* m_pUnit;                  // +130
    char _f[0x180 - 0x134];
    float m_fKeelDepth;              // +180
    char _g[0x188 - 0x184];
    float m_fOccluderWidthScale;     // +188
    float m_fOccluderMinWidth;       // +18c
    char _h[0x314 - 0x190];
    float m_fNoise;                  // +314
    char _i[0x320 - 0x318];
    SPropeller* m_pProps;            // +320
    int m_nProps;                    // +324
    char _j[0x4a0 - 0x328];
    SSmokeSource* m_pSmoke[6];       // +4a0
};
struct SAngleRange {
    float m_fFrom;
    float m_fTo;
};
struct SSensorCtl : public sController {
    virtual void _v38();
    virtual void _v3c();
    virtual void Activate(int a, float dt);                         // +40
    virtual void GetArc(float* from, float* to, bool* full);        // +44
    virtual void _v48(); virtual void _v4c();
    virtual bool CanSee(float bearing);                             // +50
    virtual void _v54();
    virtual void Deactivate(float dt);                              // +58
    virtual void Refresh();                                         // +5c
    char _a40[0x48 - 0x40];
    int m_nType;                     // +48 ESensorType
    bool m_bOn;                      // +4c
    char _a4d[0x50 - 0x4d];
    float m_fMinRange;               // +50 detection certain inside this range
    float m_fMaxRange;               // +54
    float m_fMinTargetHeight;        // +58
    float m_fMaxTargetHeight;        // +5c
    float m_fMinHeight;              // +60
    float m_fMaxHeight;              // +64
    float m_fAspectFactor;           // +68
    float m_fNoiseFactor;            // +6c
    float m_fSweepPeriod;            // +70
    float m_fPower;                  // +74
    float m_fSweepArc;               // +78
    char _a7c[0x80 - 0x7c];
    float m_fHeight;                 // +80 height above the sea, m
    char _a84[0x90 - 0x84];
    float m_fSweepSpeed;             // +90
    float m_fAboveWater;             // +94 1 when the sensor is out of the water
    unsigned int m_nFlags;           // +98 bit 0: wanted on (powered sensors follow it), bit 1: allowed to detect
    SAngleRange* m_pBearingArcs;     // +9c blind bearing arcs (deg): Detect needs the target outside at least one
    int m_nBearingArcs;              // +a0
    SAngleRange* m_pAspectArcs;      // +a4 the same for the target's elevation angle
    int m_nAspectArcs;               // +a8
};

#define SENSORS_MIN(a, b) ((a) > (b) ? (b) : (a))
#define SENSORS_MAX(a, b) ((a) > (b) ? (a) : (b))

// FUNCTION: SH3 0x00518100
unsigned int CSensorsCtl::GetClassID() { return CLASS_ID; }   // fableL12: out of line, the first function of the file (an in-class body is compiled on demand behind the destructor)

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
int CSensorsCtl::Message(int msg, unsigned int a, unsigned int b)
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
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_SENSORS_ACTIVE(i)                    true
#define CP_SENSORS_NIGHT_FOG(fogEnd)            fogEnd
#endif
#line 323
// Per-frame state of each collected sensor, ahead of the detection pass:
//  * its height above the sea (m) and whether it is above or below the local wave surface;
//    air sensors (visual, radar, RWR, DF) are off under water, sonar and hydrophone above it,
//    and any sensor outside its own [min, max] mounting height window is off;
//  * its crew efficiency: the radio operator's for radar/RWR/DF, the sonar operator's for
//    sonar/hydrophone, the best watch-crew value for visual; a manned station is at least 0.5;
//  * its damage level in m_fMaxRange[i] (the member name is historical): the value of a
//    controller 0x1d477b17 on the sensor's object, raised to the boat-equipment damage that
//    gameinfo keeps for the radar / RWR / sonar / hydrophone (the g_f*Range aliases below).
//    0.6 or more counts as destroyed: the sensor is not activated and Detect skips it;
//  * active (powered, m_fPower > 0) sensors are switched on or off following flag bit 0.
// FUNCTION: SH3 0x005181f0
void CSensorsCtl::UpdateSensorStates(float dt)
{
    for (int i = 0; i < 10; i++) {
        if (!m_sensors[i].Get())
            continue;
        SSensorCtl* s = (SSensorCtl*)m_sensors[i].Get();
        GetSensorParams(s->m_nType);
        sObject* node = (sObject*)s->target;
        s->m_fHeight = node->world.t[1] * 10.0f;
        if (m_pRootUnit->m_water.GetHeight(node->world.t[0], node->world.t[2]) * 10.0f <= s->m_fHeight)
            s->m_fAboveWater = 1.0f;
        else
            s->m_fAboveWater = 0.0f;
        m_bSensorActive[i] = CP_SENSORS_ACTIVE(i);
        if ((s->m_nType == SENSOR_RADIO_DF || s->m_nType == SENSOR_RADAR_WARNING || s->m_nType == SENSOR_VISUAL ||
             s->m_nType == SENSOR_RADAR) && s->m_fAboveWater == 0.0f)
            m_bSensorActive[i] = false;
        if ((s->m_nType == SENSOR_HYDROPHONE || s->m_nType == SENSOR_SONAR) && s->m_fAboveWater != 0.0f)
            m_bSensorActive[i] = false;
        if (s->m_fHeight < s->m_fMinHeight || s->m_fHeight > s->m_fMaxHeight)
            m_bSensorActive[i] = false;

        float* eff = &m_fEfficiency[i];
        switch (STAB_SEL(m_pRootUnit->m_pCrew ? s->m_nType : -1, s->m_nType)) {   // MP-24: no crew data: the efficiency stays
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

        float* range = &m_fMaxRange[i];
        *range = 0.0f;
        sObject* owner = (sObject*)s->target;
        if (s->m_nType == SENSOR_VISUAL && owner->parent)
            owner = owner->parent;
        if (owner && owner->subObjects) {
            SRangeInst* ri = (SRangeInst*)owner->subObjects->FindByID(0, 0x1d477b17, 0);
            if (ri && ri->IsActive())
                *range = ri->m_pData->m_fRange;
        }
        switch (s->m_nType) {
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

        if (s->m_fPower > 0.0f && (s->m_nFlags & 1) && s->m_bOn && *eff > 0.0f && *range < 0.6f) {
            s->Activate(0, dt);
            s->Refresh();
        }
        if (s->m_fPower > 0.0f && !(s->m_nFlags & 1)) {
            s->Deactivate(dt);
            s->Refresh();
        }
    }
}

// FUNCTION: SH3 0x00518660
bool CSensorsCtl::BeforeRender(sCamera* cam, Transform3D* tr, bool b) { return true; }   // fableL12: out of line, in front of the constructor as in sh3.exe

// FUNCTION: SH3 0x00518670
CSensorsCtl::CSensorsCtl(sRuntimeInstance** list, unsigned int id)
    : sRenderController(list)
{
    m_bInitialized = false;
    m_bNoSensors = false;
    m_fUnitHeading = 0;
    m_fCrewEfficiency = 0;
    m_fFatigue = 0;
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
// FUNCTION: SH3 0x00518700 -- fableX12: MATCH (4134 bytes) with the statements of its MATCH twin in Mission/CrewAI.cpp (the gun's line-of-sight test): the visible height in `top` again (frame 0xbc), `seen = 0` in front of the class call, the bounds wrapped in a scratch variable `a` that is also 1 / proj, a guard + do-while over the units with `sub` behind the guard, Sub3 + Dot3 for the projection, the terrain ray's statement order (x, z, y; aim array; tmin first), smoke declared behind targetTop, no `h` local in the waves term (hB8: target speed, terrain ray, m_pUnit bearings, NaN-exact compares; fableX11: the two arc loops)
void CSensorsCtl::Detect(SSubController* obj, sUnitContact* contact, CUnit* target, CSensorsObj* holder,
                         unsigned long now, float dt)
{
    SSubController* targetSub = obj->IsKindOf(0x2dd99997) ? obj : 0;
    float dir[3];
    Sub3(dir, obj->m_pos, m_pSub->m_pos);   // the second pointer is materialised (`add eax, 0xb0' behind the first fsub, 0x518745)
    float dist = Normalize(dir, dir);
    CUnit* own = m_pSub->m_pUnit;
    float bearing = BearingTo((CEarthCoords*)own, m_fUnitHeading, (CEarthCoords*)target);
    float aspect = ElevationTo((CEarthCoords*)own, m_fCrewEfficiency, (CEarthCoords*)target);
    SUnitNode* node = obj->m_pNode;
    float targetBottom = (node->m_pBox->m_fBottom + node->m_fBaseY) * 10.0f;
    float targetTop = (node->m_pBox->m_fTop + node->m_fBaseY) * 10.0f;
    float smoke = 0.0f;   // fableX12: declared behind targetTop (the younger symbol is the first operand of `smoke + targetTop`: `fld smoke` hoisted in front of both arms at 0x518e33, and 0x518f8a)
    if (obj->IsKindOf(0x2e7a6593)) {
        for (int k = 0; k < 6; k++) {
            if (obj->m_pSmoke[k]) {
                float h = obj->m_pSmoke[k]->GetHeight(0);
                if (h > smoke)
                    smoke = h;
            }
        }
    }
    float width = (float)fabs(dir[0] * obj->m_fVelZ - dir[2] * obj->m_fVelX) * obj->m_fWidthScale;
    if (width < obj->m_fMinWidth)
        width = obj->m_fMinWidth;

    // Target sub-only terms: GetValue318 (meaning unknown; it divides the enemy-speed factor),
    // the sub's own noise level, its speed in knots and the mean |speed| of its propellers.
    float subFatigue = 0.001f;
    float subNoise = 0.001f;
    float propNoise = 0.001f;
    float speed = 0.0f;                 // the target's speed (reported as the contact's speed)
    if (targetSub) {
        subFatigue = SENSORS_MAX(0.001f, GetValue318((SUnitSim*)targetSub));
        subNoise = SENSORS_MAX(0.001f, targetSub->m_fNoise);
        speed = GetSpeedKnots((SUnitSim*)targetSub);
        int n = targetSub->m_nProps;
        if (n) {

            for (int p = 0; p < n; p++)
                propNoise += (float)fabs(targetSub->m_pProps[p].m_fSpeed);
            propNoise = propNoise / n;
        }
    }

    // Friendly human players see each other.
    if (target->m_nCommander == 2 && target->m_nSide == ((CUnit*)m_pUnit)->m_nSide) {
        g_pContactsMgr->UpdateContact((SContactUnit*)target, now, target, (float*)((char*)obj + 0xf4), target->m_fHeading, speed, 1,
                                      target->m_eType, target->m_nSide, 1);
        return;
    }

    // Seconds since the existing contact was last reported by any sensor (0 for a new one).
    int age = 0;
    if (contact && (((SContactView*)contact)->m_flags & 0x3f))
        age = now - ((SContactView*)contact)->m_time;
    unsigned int seen = 0;   // in front of the call: sh3.exe stores the zero between the push and the call (0x518a04)
    int cls = GetTargetClassGroup(target->m_eType);
    float bestHeight = -FLT_MAX;
    for (int i = 0; i < 10; i++) {
        if (!m_sensors[i].Get() || !m_bSensorActive[i])
            continue;
        if (m_fEfficiency[i] == 0.0f || m_fMaxRange[i] >= 0.6f)
            continue;
        SSensorCtl* s = (SSensorCtl*)m_sensors[i].Get();
        SSensorParams* prm = GetSensorParams(s->m_nType);
        if (!s->m_bOn || !(s->m_nFlags & 2))
            continue;
        // Which sensor types can see which target class group (GetTargetClassGroup): groups 0/1
        // any; 3 all but sonar/hydrophone (0x33); 4 visual and RWR/DF only (0x31); 2 all but radar
        // (0x3d).  Radio DF never detects here; RWR needs a target whose radar is on.
        if ((cls == 0 || cls == 1) && !(s->m_nType & 0x3f))
            continue;
        if (cls == 3) {
            if (!(s->m_nType & 0x33))
                continue;
        } else if (cls == 4) {
            if (!(s->m_nType & 0x31))
                continue;
        } else if (cls == 2) {
            if (!(s->m_nType & 0x3d))
                continue;
        }
        if (s->m_nType == SENSOR_RADIO_DF)
            continue;
        if (s->m_nType == SENSOR_RADAR_WARNING && holder && holder->IsKindOf(0xe3515253)) {
            if (!holder->GetSensor(1) || !holder->GetSensor(1)->m_bOn)
                continue;
        }
        if (dist > s->m_fMaxRange)
            continue;
        if (s->m_fPower > 0.0f && RealisticSensors()) {
            bool full;
            float from, to;
            s->GetArc(&from, &to, &full);
            if (!full && !IsAngleBetween(bearing, from, to))
                continue;
            if (!s->CanSee(bearing))
                continue;
        }
        if (s->m_fHeight < s->m_fMinTargetHeight || s->m_fHeight > s->m_fMaxTargetHeight)
            continue;
        // sh3.exe 0x518c04: the count is read once, the arc pointer only behind the empty test, and the
        // pointer is walked (`inc ebp / add edi, 8 / cmp ebp, ebx`): one test, so a do-while behind a guard
        int k;
        int nAspect = s->m_nAspectArcs;
        k = 0;
        if (nAspect <= 0)
            continue;
        SAngleRange* rAspect = s->m_pAspectArcs;
        do {
            if (STAB_FIX(FixSensorArcWrap) ? IsAngleBetween(aspect, rAspect->m_fFrom, rAspect->m_fTo)   // MP-26
                                           : IsAngleOutside(aspect, rAspect->m_fFrom, rAspect->m_fTo))
                goto aspectOk;
            k++;
            rAspect++;
        } while (k < nAspect);
        continue;
    aspectOk:
        int nBearing = s->m_nBearingArcs;
        k = 0;
        if (nBearing <= 0)
            continue;
        SAngleRange* rBearing = s->m_pBearingArcs;
        do {
            // MP-26 (B, FixSensorArcWrap): an arc written from > to (e.g. 340..20) is read round the dial, as the
            // sweep arc test above does; for from <= to IsAngleBetween is the same test (end points included)
            if (STAB_FIX(FixSensorArcWrap) ? IsAngleBetween(bearing, rBearing->m_fFrom, rBearing->m_fTo)
                                           : IsAngleOutside(bearing, rBearing->m_fFrom, rBearing->m_fTo))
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
            if (targetTop <= s->m_fMinTargetHeight) {
                w = 0.1f;
                top = smoke + targetTop;
            } else
                top = smoke * 0.2f + targetTop;

        }
        float hi = Clamp(top, s->m_fMinTargetHeight, s->m_fMaxTargetHeight);
        top = hi - Clamp(targetBottom, s->m_fMinTargetHeight, s->m_fMaxTargetHeight);   // fableX12: the visible height is the same variable (one frame slot for both in sh3.exe, 0x44; frame 0xbc)
        if (top <= 0.001f)
            continue;

        // Base rate: one look per sweep period; an active sensor scales it by sweep speed * arc /
        // (power * period).  A contact already held keeps a tracking bonus that fades linearly
        // over the type's decay time: f = (decay - age) * trackingModifier / decay.
        float prob = 1.0f / s->m_fSweepPeriod;
        if (s->m_fPower > 0.0f)
            prob = s->m_fSweepSpeed * s->m_fSweepArc / (s->m_fPower * s->m_fSweepPeriod);
        if (contact && (((SContactView*)contact)->m_flags & 0x3f)) {
            float f = 1.0f;
            float t = (float)age;
            if (prm->m_fDecayTime > t)
                f = (prm->m_fDecayTime - t) * prm->m_fTrackingModifier / prm->m_fDecayTime;
            if (s->m_fPower > 0.0f)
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
            prob = prob * (obj->GetVisibility(dir) / prm->m_fLightFactor);
            if (prob <= 0.0f)
                continue;
        }
        if (prm->m_fWavesFactor != 0.0f && RealisticSensors()) {
            // fableX12: the sum written at both uses, no local (the operand order of the product follows the temp numbers: 0x518f9c)
            if (smoke + targetTop > 0.0f) {
                prob *= 1.0f - g_fSensorWaves * prm->m_fWavesFactor / (smoke + targetTop);
                if (prob <= 0.0f)
                    continue;
            }
        }
        if (prm->m_fRangeFactor != 0.0f && RealisticSensors() && dist > s->m_fMinRange) {
            prob *= 1.0f - (dist - s->m_fMinRange) * prm->m_fRangeFactor / (s->m_fMaxRange - s->m_fMinRange);
            if (prob <= 0.0f)
                continue;
        }
        if (prm->m_fAspect != 0.0f && RealisticSensors()) {
            // MP-25 (B, FixSensorDivisions): a zero width (a hull box of width 0) divides by zero below; the fix
            // clamps it to 1 mm, which keeps the result (a very thin target stays unseen) without the infinity.
            float area = (STAB_FIX(FixSensorDivisions) && !(w > 0.001f) ? 0.001f : w) * top * 0.5f;
            float d = dist / s->m_fMaxRange;
            float need = d * s->m_fAspectFactor * d;
            if (area < need) {
                prob *= 1.0f - prm->m_fAspect / area * need;
                if (prob <= 0.0f)
                    continue;
            }
        }
        if (prm->m_fSpeedFactor != 0.0f && RealisticSensors()) {
            prob *= 1.0f - GetSpeedKnots((SUnitSim*)m_pSub) * (prm->m_fSpeedFactor / m_fFatigue);
            if (prob <= 0.0f)
                continue;
        }
        if (prm->m_fEnemySpeed != 0.0f && RealisticSensors()) {
            prob *= 1.0f - prm->m_fEnemySpeed / subFatigue * speed;
            if (prob <= 0.0f)
                continue;
        }
        if (prm->m_fNoiseFactor != 0.0f && RealisticSensors()) {
            prob *= (propNoise / (subNoise * s->m_fNoiseFactor) - 1.0f) * prm->m_fNoiseFactor;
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
        if (chance >= RandomFloat(0.0f, 1.0f)) {
            seen |= s->m_nType;
            if ((s->m_nType & 0xf) && !(bestHeight > s->m_fHeight))
                bestHeight = s->m_fHeight;
        }
    }
    if (!seen)
        return;

    // Angular extent of the target, and occlusion by the other units between us and it.
    float brg = (float)atan2(target->m_dX - ((CUnit*)m_pUnit)->m_dX, target->m_dZ - ((CUnit*)m_pUnit)->m_dZ) * 57.2957763671875f;
    if (brg < 0.0f)
        brg += 360.0f;
    float invDist = 1.0f / dist;
    float half = (float)atan(invDist * width * 0.5f) * 57.295784f;
    float a = brg - half;   // fableX12: each bound is wrapped in a scratch variable and stored once behind its loops (sh3.exe 0x51921e .. 0x519263: `fstp [left]` / `faddp` / .. / `fstp [right]`)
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
        // fableX12: sh3.exe loads m_pSub into a frame slot BEHIND the empty test (0x5192a3) and tests once: a guard and a do-while (item 197 C)
        SUnitEntry* e = m_pSub->GetAllUnits(); if (e) { SSubController* sub = m_pSub; do {
            SSubController* o = (SSubController*)e->m_pHolder;
            if (o == sub || obj == o)
                continue;
            CUnit* ou = o->m_pUnit;
            if (!ou || (ou->m_eType >= 300 && ou->m_eType <= 306))
                continue;
            float rel[3]; Sub3(rel, o->m_pos, sub->m_pos); float proj = Dot3(rel, dir);   // the three differences first (0x5192d1)
            if (proj <= 1.0f || proj >= dist)
                continue;
            float ow = (float)fabs(dir[0] * o->m_fVelZ - dir[2] * o->m_fVelX) * o->m_fOccluderWidthScale;
            if (ow < o->m_fOccluderMinWidth)
                ow = o->m_fOccluderMinWidth;
            a = 1.0f / proj;          // fableX12: the scratch variable again (as `t` in the CrewAI twin): the older symbol is stored and read back, `fstp [a] / fmul [a]` (0x519340)
            ow = ow * a * dist;
            float ob = (float)atan2(ou->m_dX - ((CUnit*)m_pUnit)->m_dX, ou->m_dZ - ((CUnit*)m_pUnit)->m_dZ) * 57.2957763671875f;
            if (ob < 0.0f)
                ob += 360.0f;
            float oh = (float)atan(ow * invDist * 0.5f) * 57.295784f;
            float oleft = AddAngles(ob, -oh);
            float oright = AddAngles(ob, oh);
            bool coversLeft = IsAngleBetween(left, oleft, oright);
            bool coversRight = IsAngleBetween(right, oleft, oright);
            if (!(seen & 0xf))
                continue;
            SUnitNode* on = o->m_pNode;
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
        } while ((e = e->m_pNext) != 0); }
    }
    if (seen & 0xf) {
        // Line of sight against the terrain.
        // fableX12: the statements of the MATCH twin in Mission/CrewAI.cpp (its terrain test): x, z, then y; the aim point in an array; tmin first; the length behind the direction; no node local (m_pSub->m_pNode walked per coordinate, 0x51947b)
        float from[3];
        from[0] = m_pSub->m_pNode->m_fX;
        from[2] = m_pSub->m_pNode->m_fZ;
        from[1] = bestHeight * 0.1f;
        SUnitNode* tn = obj->m_pNode; float ray[3]; float aim[3];
        aim[0] = tn->m_fX;
        aim[2] = tn->m_fZ;
        aim[1] = (tn->m_pBox->m_fTop - tn->m_pBox->m_fBottom) * 0.3f + tn->m_fY;
        ray[0] = aim[0] - from[0];
        ray[1] = aim[1] - from[1];
        ray[2] = aim[2] - from[2];
        Normalize(ray, ray);
        STerrainRay r;   // filter and hit are left unset, as in sh3.exe
        r.m_tmin = 0.0f;
        r.m_org[0] = from[0]; r.m_org[1] = from[1]; r.m_org[2] = from[2];
        r.m_dir[0] = ray[0]; r.m_dir[1] = ray[1]; r.m_dir[2] = ray[2];
        float len = (dist + 5.0f) * 0.1f;
        r.m_tmax = len;
        if (m_pRootUnit->m_pTerrain->Intersect(from, len, &r))
            return;
    }
    // A contact seen visually in the last 2 s is not downgraded by a non-visual report.
    if (!(seen & 1) && contact && (((SContactView*)contact)->m_flags & 1) &&
        now - ((SContactView*)contact)->m_time <= 2)
        return;
    g_pContactsMgr->UpdateContact((SContactUnit*)target, now, target, (float*)((char*)obj + 0xf4), target->m_fHeading,
                                  speed, seen, target->m_eType, target->m_nSide, 1);
    if (target->m_pGroup && target->IsGroupCmdr())
        g_pContactsMgr->UpdateContact((SContactUnit*)target->m_pGroup, now, target, (float*)((char*)obj + 0xf4),
                                      target->m_fHeading, speed, seen, target->m_eType, target->m_nSide,
                                      ((TVector<CUnit*>*)((char*)target->m_pGroup + 0x24))->m_size);
}

// The normal detection pass: every other unit of the scene (except types 105, 203, 306, 408 and
// units without class/name/country, or with the "NULL" placeholder) goes through Detect.
// FUNCTION: SH3 0x00519730
void CSensorsCtl::UpdateSensors(float dt)
{
    unsigned long now = SecondsBetween((_SYSTEMTIME*)&g_StartDate, (_SYSTEMTIME*)SimTime());
    UpdateSensorStates(dt);
    for (SUnitEntry* e = m_pSub->GetUnits(); e; e = e->m_pNext) {
        SUnitHolder* h = e->m_pHolder;
        CUnit* u = h->m_pUnit; STAB_DO(if (!u || !h->m_pObjData) continue)   // MP-23: a unit controller without its CUnit
        if (u == (CUnit*)m_pUnit)
            continue;
        if (u->m_eType == 105 || u->m_eType == 203 || u->m_eType == 306 || u->m_eType == 408)
            continue;
        if (!u->m_pszClass || !u->m_pszName || !u->m_pszCountry || *(int*)u->m_pszClass == 'LLUN' ||
            *(int*)u->m_pszName == 'LLUN' || *(int*)u->m_pszCountry == 'LLUN')
            continue;
        char* data = h->m_pObjData;
        sUnitContact* contact = g_pContactsMgr->FindContact((SContactUnit*)u);
        Detect((SSubController*)data, contact, u, (CSensorsObj*)h, now, dt);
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
    float depth = m_pSub->m_pos[1] - m_pSub->m_fKeelDepth;
    for (SUnitEntry* e = m_pSub->GetUnits(); e; e = e->m_pNext) {
        SUnitHolder* h = e->m_pHolder;
        CUnit* u = h->m_pUnit;
        if (!u || !u->m_pszClass || !u->m_pszName || !u->m_pszCountry || *(int*)u->m_pszClass == 'LLUN' ||
            *(int*)u->m_pszName == 'LLUN' || *(int*)u->m_pszCountry == 'LLUN')
            continue;
        char* data = h->m_pObjData;
        if (!((sObject*)u->m_pObject)->subObjects->FindByID(0xa667529f, 0x7c5c6cff, 0))
            continue;
        long type = u->m_eType;
        if (IsUntrackedType(type) || u == (CUnit*)self->m_pUnit)
            continue;
        CUnit* own = (CUnit*)self->m_pUnit;
        if (u->m_nCommander == 2 && u->m_nSide == own->m_nSide) {
            g_pContactsMgr->UpdateContact((SContactUnit*)u, now, u, (float*)(data + 0xf4), u->m_fHeading, u->m_fSpeed, 1, type,
                                          u->m_nSide, 1);
        } else if (!(own->DistanceTo(*u) > 15000.0)) {
            unsigned int flags = 8;
            if (depth > -14.0f)
                flags = 9;
            g_pContactsMgr->UpdateContact((SContactUnit*)u, now, u, (float*)(data + 0xf4), u->m_fHeading, u->m_fSpeed, flags,
                                          type, u->m_nSide, 1);
            if (u->m_pGroup && u->IsGroupCmdr())
                g_pContactsMgr->UpdateContact((SContactUnit*)u->m_pGroup, now, u, (float*)(data + 0xf4), u->m_fHeading,
                                              u->m_fSpeed, flags, u->m_eType, u->m_nSide,
                                              ((TVector<CUnit*>*)((char*)u->m_pGroup + 0x24))->m_size);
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
            m_fMaxRange[i] = 0.0f;
        }
        sObject* root = (sObject*)target;
        while (root->parent)
            root = root->parent;
        m_pRootUnit = ((sVirtual*)root)->IsKindOf(0x775abc28) ? (SUnitObject*)root : 0;
        m_pSub = (SSubController*)utl::FindCtl((sObject*)target, 0x2dd99997, true);
        STAB_RET(!m_pSub || !m_pRootUnit) m_pUnit = (struct SContactUnit*)m_pSub->m_pUnit;   // MP-24: no unit controller / no unit root: stay uninitialised
        if (m_pUnit) {
            utl::FullHSweep::Sweep(((CUnit*)m_pUnit)->m_pObject, this, 0xab9c88fd, 0x19);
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
    g_fSensorMoon = m_pRootUnit->m_fVisibility * CP_SENSORS_NIGHT_FOG(m_pRootUnit->m_fMoonLight) * 10.0f;
    float waves = (float)fabs(m_pRootUnit->m_water.GetHeight(0, 0)) * 10.0f;
    float t = dt < 10.0f ? dt : 10.0f;
    g_fSensorWaves = (waves - g_fSensorWaves) * t * 0.1f + g_fSensorWaves;
    if (!(g_fSensorWaves > 0.0001f))
        g_fSensorWaves = 0.0001f;
    m_fUnitHeading = m_pSub->m_pUnit->m_fHeading;
    m_fCrewEfficiency = GetObjectHeading((sController*)m_pSub);
    m_fFatigue = GetValue318((SUnitSim*)m_pSub) < 0.001f ? 0.001f : GetValue318((SUnitSim*)m_pSub);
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

// The helpers of Detect / UpdateSensors / UpdateOmniscient (fableL12: behind their users, see the declarations at the head).
inline float Dot3(float* a, float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }   // fableX12: Detect's occlusion loop (three differences first, then the products: 0x5192d1)
inline void Sub3(float* o, float* a, float* b) { o[0] = a[0] - b[0]; o[1] = a[1] - b[1]; o[2] = a[2] - b[2]; }
// The realism option "realistic sensors" (GameplaySettings +0x24).
inline int RealisticSensors()
{
    return *(int*)((char*)GetGameplaySettings() + 0x24);
}
inline SGameTime* SimTime() { return (SGameTime*)((char*)g_pSim + 0x82c); }
inline void CSensorsCtl::operator delete(void* p) { EngFree(p); }   // FITTED (emission order, fableL12): the class operator delete, defined behind the class's functions, makes `scalar deleting destructor' 0x5186e0 wait for the end phase, whose head it is (sh3.exe: behind the constructor 0x518670, not behind the destructor 0x518140 that is compiled first). Same code: ??_G calls EngFree as with Kernel.h's operator delete
