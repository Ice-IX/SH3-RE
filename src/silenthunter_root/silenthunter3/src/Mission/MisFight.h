// MisFight.h -- combat helpers of the mission layer: contact classification settings,
// crew AI ranges, weapon crews and the fight-task state machine.
#ifndef MISFIGHT_H
#define MISFIGHT_H

#include "MissionBase.h"

#include "ContactSettings.h"     // CContactSettings

// Crew AI ranges read from Data/Cfg/CrewAI.cfg.
class CCrewAIConfig {
public:
    CIniFile m_ini;
    static float ms_cannonRange[3];         // 0x53d0cc
    static float ms_aaGunsRange[3];         // 0x53d0d8
    static float ms_cannonSelectionRange;   // 0x53d0e4
    static float ms_aaGunsSelectionRange;   // 0x53d0e8
    static float ms_torpedoRange;           // 0x53d0ec
    static float ms_deckGunsRange;          // 0x53d0f0

    CCrewAIConfig();
    static float GetCannonSelectionRange();
    static float GetAAGunsSelectionRange();
};

// The boat's stations work its sensors: Sensors' CSensorsCtl (class 0x3b180ecd, CCrewAI::m_pWeapons,
// CRadarStation::m_pWeapons, CSonarStation::m_pRadarStation) and SH3Controllers' CSensorData (its m_sensors; the
// type mask: 2 radar, 4 sonar, 8 hydrophone).  These were the CWeaponCtl / SWeaponSystem / SWeaponArc views.
#include "../SH3Controllers/SensorData.h"   // CSensorData, SensorSector
#include "../Sensors/SensorsCtl.h"          // CSensorsCtl
inline CSensorData* StationSensor(CSensorsCtl* s, int i) { return (CSensorData*)s->m_sensors[i].Get(); }
inline bool IsStationManned(CSensorsCtl* s, int i)
{
    if (s->m_bSensorActive[i]) {
        CSensorData* w = StationSensor(s, i);
        if (w && w->m_b4C)
            return true;
    }
    return false;
}

#line 111
#include "RadarStation.h"      // CRadarStation

//////////////////////////////////////////////////////////////////////////////
// Crew AI: one CCrewAI per boat, made of small tasks that react to crew orders.
//////////////////////////////////////////////////////////////////////////////
// An order (a 16-bit command id, from the player's buttons/keys or from other tasks) reaches
// CCrewAI::Dispatch, which offers it to all six tasks; each frame CCrewAI::Update runs them:
//   CAttackTask    0xa8-0xab attack run (dive, speed up, turn 90/180 deg), 0x9d turn by n deg
//   CAlertTask     0xb4 follow the plotted course; latches the dive alarm (command 0x9c)
//   CGunCrewTask   0xf2-0x10a deck gun / AA gun orders: target choice, range, mode, cease fire;
//                  aims (with random errors scaled by the realism gun/AA accuracy) and fires
//   CTargetTask    0xe5-0xe8 pick the nearest sub / ship / either, or the best torpedo target
//   CManGunsTask   0x117-0x119 man / unman the gun stations
//   CSpeedTask     0x124-0x126 keep the stations trained on a tracked contact
// Tasks talk back to the boat with ForwardMessage (commands executed by the unit's handler).
// Ranges come from Data/Cfg/CrewAI.cfg (CCrewAIConfig, CrewAI.cpp).  Code: CrewAI.cpp.
class CCrewAI;

// Receiver of crew messages forwarded by the tasks (CCrewAI::m_pHandler): the boat's command object
class SubCmd;   // sh3commands/InOutCmd/SubCmd.h: ExecuteCmd (0x512570), m_sub (the unit_Submarine)
#line 134

class CCrewTask : public sVirtual {
public:
    CCrewAI* m_pOwner;                                     // +04

    enum { CLASS_ID = 0xf31bc0ca };
    CCrewTask() { m_pOwner = 0; }
    virtual ~CCrewTask() {}
    virtual unsigned int GetClassID() { return CLASS_ID; }
    virtual bool IsKindOf(unsigned int id) { return id == CLASS_ID; }
    virtual void Update(float dt) {}
    virtual void Start() {}
    virtual void Reset() {}
    virtual int OnMessage(unsigned int msg, int a, int b, int c) { return 0; }
    virtual void ForwardMessage(unsigned int msg, int a, int b, int c);
};

// Picks targets for the guns (class 0xf31bc0cd).
class CTargetTask : public CCrewTask {
public:
    enum { CLASS_ID = 0xf31bc0cd };
    virtual unsigned int GetClassID() { return CLASS_ID; }
    virtual bool IsKindOf(unsigned int id) { return id == CLASS_ID; }
    virtual int OnMessage(unsigned int msg, int a, int b, int c);
    void SelectNearestEnemy(bool (*filter)(int));
    void SelectAttackTarget();
};

// The five settings of one gun group (deck gun / AA guns), set by the crew orders 0xf6-0x109.
// FITTED (hA2): a struct with an inline ctor and Init() is what gives the original's store order in
// the CGunCrewTask ctor 0x4c2200 and Start 0x4c1700 ([0],[4],[1],[2],[3] per group, codegen-recipes item 40).
struct SGunSettings {
    int m_nMode;               // +00 deck: 0/1 (orders 0xf6/0xf7); AA: 0/1 (0x100/0x101)
    int m_nRange;              // +04 range index (ms_cannonRange / ms_aaGunsRange)
    int m_nTarget;             // +08 target selection
    int m_n0c;                 // +0c
    int m_n10;                 // +10
    SGunSettings() { Init(); }
    void Init() { m_nMode = 1; m_nRange = 2; m_nTarget = 0; m_n0c = 2; m_n10 = 1; }
};

// Deck/AA gun crews (class 0xf31bc0cc).
class CGunCrewTask : public CCrewTask {
public:
    int m_n08;                 // +08
    int m_n0c;                 // +0c
    SGunSettings m_deck;       // +10 deck gun
    SGunSettings m_aa;         // +24 AA guns
    float m_f38;               // +38
    float m_f3c;               // +3c
    float m_f40;               // +40
    float m_f44;               // +44
    float m_f48;               // +48
    float m_f4c;               // +4c
    sAutoPointer m_target;     // +50 (sizeof == 0x2c)
    sAutoPointer m_target2;    // +7c
    struct CZoneState* m_pTargetObj;   // +a8  the zone the rangefinder's sweep found
    int m_nac;                 // +ac
    float m_fb0;               // +b0
    float m_fb4;               // +b4

    enum { CLASS_ID = 0xf31bc0cc };
    CGunCrewTask();
    virtual ~CGunCrewTask() {}
    virtual unsigned int GetClassID() { return CLASS_ID; }
    virtual bool IsKindOf(unsigned int id) { return id == CLASS_ID; }
    virtual void Update(float dt);
    virtual void Start();
    virtual void Reset() { m_n08 = 0; m_n0c = 0; }
    virtual int OnMessage(unsigned int msg, int a, int b, int c);
    void FindRangefinder();
    void DeckGunAim();
    void DeckGunFire();
    void DeckGunStop();
    void AAGunAim();
    void AAGunFire();
    void AAGunStop();
    void RandomizeAimError(float range);
    void SelectNearestEnemyForGuns(bool (*filter)(int));   // 0x4c2a30
    void SelectTargetInSights();                           // 0x4c2ab0
    void ComputeDeckGunAim(float range);                   // 0x4c1990
};

// Torpedo attack (shares the class id 0xf31bc0cc).
class CAttackTask : public CCrewTask {
public:
    unsigned int m_n08;        // +08 current order (0xa8..0xab attack, 0x9d turn)
    float m_n0c;               // +0c heading when the attack turn started
    float m_n10;               // +10 heading to turn to
    int m_n14;                 // +14 attack phase 0..2
    float m_n18;               // +18 time in the attack
    float m_n1c;               // +1c ordered depth
    enum { CLASS_ID = 0xf31bc0cc };
    CAttackTask() { m_n08 = 0; m_n0c = 0; m_n10 = 0; m_n1c = 0; m_n14 = 0; m_n18 = 0; }
    virtual unsigned int GetClassID() { return CLASS_ID; }
    virtual bool IsKindOf(unsigned int id) { return id == CLASS_ID; }
    virtual void Update(float dt);
    virtual void Start() { Reset(); }
    virtual void Reset() { m_n08 = 0; m_n0c = 0; m_n10 = 0; m_n1c = 0; m_n14 = 0; m_n18 = 0; }
    virtual int OnMessage(unsigned int msg, int a, int b, int c);
    bool CanAttack();          // 0x4c1480
    void Attack(float dt);     // 0x4c2440
    void Turn(int);            // 0x4c2740
};

// Battle stations / alarm (class 0xf31bc0cb).
class CAlertTask : public CCrewTask {
public:
    bool m_b08;                // +08
    int m_n0c;                 // +0c
    enum { CLASS_ID = 0xf31bc0cb };
    CAlertTask() { m_n0c = 0; m_b08 = false; }
    virtual unsigned int GetClassID() { return CLASS_ID; }
    virtual bool IsKindOf(unsigned int id) { return id == CLASS_ID; }
    virtual void Update(float dt);
    virtual void Start() { Reset(); }
    virtual void Reset() { m_n0c = 0; m_b08 = false; }
    virtual int OnMessage(unsigned int msg, int a, int b, int c);
    void FollowCourse();
};

// Man/unman the guns (class 0xf31bc0ce).
class CManGunsTask : public CCrewTask {
public:
    int m_nOrder;              // +08
    float m_fTimer;            // +0c
    enum { CLASS_ID = 0xf31bc0ce };
    CManGunsTask() { m_nOrder = 0; m_fTimer = 0; }
    virtual unsigned int GetClassID() { return CLASS_ID; }
    virtual bool IsKindOf(unsigned int id) { return id == CLASS_ID; }
    virtual void Update(float dt);
    virtual void Start() { Reset(); }
    virtual void Reset() { m_nOrder = 0; m_fTimer = 0; }
    virtual int OnMessage(unsigned int msg, int a, int b, int c);
    void ManGuns();
    void UnmanGuns();
};

// Speed orders (class 0xf31bc0cf).
class CSpeedTask : public CCrewTask {
public:
    unsigned int m_nOrder;     // +08
    float m_n0c;               // +0c re-target timer
    enum { CLASS_ID = 0xf31bc0cf };
    CSpeedTask() { m_nOrder = 0; m_n0c = 0; }
    virtual unsigned int GetClassID() { return CLASS_ID; }
    virtual bool IsKindOf(unsigned int id) { return id == CLASS_ID; }
    virtual void Update(float dt);
    virtual void Start() { Reset(); }
    virtual void Reset() { m_nOrder = 0; }
    virtual int OnMessage(unsigned int msg, int a, int b, int c);
    void Execute(float dt, bool flank);
};

struct SCrewUnit;
class CCrewAI : public CCrewTask {
public:
    CAttackTask m_attack;          // +08
    CAlertTask m_alert;            // +28
    CGunCrewTask m_gunCrew;        // +38
    CTargetTask m_target;          // +f0
    CManGunsTask m_manGuns;        // +f8
    CSpeedTask m_speed;            // +108
    SubCmd* m_pHandler;            // +118 (unit)
    class CGameSim* m_pSim;        // +11c
    int m_n120;                    // +120
    int m_n124;                    // +124
    class CUnitInstance* m_p128;   // +128  the unit's instance (class 0x7c5c6cff)
    CSensorsCtl* m_pWeapons;       // +12c  the unit's sensors controller
    CEarthCoords m_pos;            // +130
    unsigned long m_time;          // +150

    enum { CLASS_ID = 0xf31bc0d0 };
    CCrewAI(class CGameSim* sim);
    virtual ~CCrewAI() {}
    virtual unsigned int GetClassID() { return CLASS_ID; }
    virtual bool IsKindOf(unsigned int id) { return id == CLASS_ID; }
    virtual void Update(float dt);
    virtual void Start();
    virtual int Dispatch(unsigned int msg, int a, int b, int c, SubCmd* handler);   // slot 9
};

#include "SubTargeting.h"   // CSubTargeting (m_pSonarStation: the CSonarStation)
#include "SonarStation.h"
extern struct _SYSTEMTIME g_StartDate;                            // 0x554a8c
#include "MisContacts.h"   // sUnitContact, CContactsManager, g_pContactsMgr, g_pContactList
unsigned long __cdecl SecondsBetween(SYSTEMTIME* from, SYSTEMTIME* to); // 0x4b83b0
class obj_Hydro; void __cdecl GetUnitPosition(void* sim, obj_Hydro* unit, CEarthCoords* out);   // 0x4b84f0 (Logging.cpp)

bool IsAAGunType(int type);
bool IsCannonType(int type);

float AngleDifference(float a, float b);
float MaxOf(float a, float b);
float Clamp(float v, float lo, float hi);
float AddAngles(float a, float b);                                  // 0x4bc400
float ElevationTo(CEarthCoords* from, float pitch, CEarthCoords* to);

extern CCrewAIConfig g_CrewAI;

// ---- air-strike planning views (MisFight.cpp; kept here so the air-strike
// functions of MisFight.cpp can sit on their original __LINE__s) ----
float AngleDifference(float a, float b);
float MaxOf(float a, float b);
float Clamp(float v, float lo, float hi);
float ElevationTo(CEarthCoords* from, float pitch, CEarthCoords* to);
class CGameSim;
extern CGameSim* g_pSim;         // 0x554a88 (MisUnitsConfig.cpp)

// Air groups, aircraft and loadouts are SimData's CAirGroup, CAir and CLoadout.  A group's squadrons
// (CAirGroup::m_squadrons) are SimData's CAirSquadron, which SimData keeps to itself (Equipment.cpp).
class CAir;
struct SAirSquadron {              // SimData CAirSquadron
    char _a[0x0c];
    int m_nPlanes;                  // +0c
    CAir* m_pDef;                   // +10 the aircraft platform
};
struct SStrikeBase {                // the CUnit the strike starts from (an airfield or carrier)
    char _a[0x4c];
    int m_eType;                    // +4c
    char* m_pszCountry;             // +50
    char _b[0x5c - 0x54];
    int m_nSide;                    // +5c
    char _c[0x98 - 0x60];
    int m_nCrewRating;              // +98
};
struct SStrikeTarget { char _a[0x4c]; int m_eType; };
#include "MisUnitsConfig.h"
inline float RandomUnit(double k)
{
    double r = ((double)Random32() * 2.3283064365386963e-10) * k;
    return (float)r;
}

// Air-strike planning views (CMisUnitsConfig / SimData data used by UpdateAirStrikes).
struct SAirStrikeState {            // CMisUnitsConfig
    char _a[4];
    MsgNet::SIDNet m_id;            // +04
    char _b[0x14 - 0x08];
    long m_nDate;                   // +14
    long m_nTime;                   // +18
    char _c[0x24 - 0x1c];
    int m_nAirTimer;                // +24 logic steps until the next air session
    char _d[0x5c - 0x28];
    float m_fEnemyOdds;             // +5c strike odds when the target is on the player's side
    float m_fFriendlyOdds;          // +60 strike odds against the other side
    char _e[0x2c2c - 0x64];
    bool m_bServer;                 // +2c2c
};
class CMisUnitsConfig;
// (the air logic's helpers: their argument is the CMisUnitsConfig)
int IsAirWatchDark(CMisUnitsConfig* w);     // 0x4bed20
int GetAirBaseSide(CMisUnitsConfig* l);     // 0x4bed70

inline double RandomDouble()
{
    return ((double)Random32() * 2.3283064365386963e-10);
}

inline bool InMissionWindow(SAirStrikeState* s, CUnit* u)
{
    int date = s->m_nDate, time = s->m_nTime, exitDate = u->m_nExitDate;
    if (date < u->m_nEntryDate || date > exitDate)
        return false;
    if (date == u->m_nEntryDate && time < u->m_nEntryTime) return false;
    if (date == exitDate && time > u->m_nExitTime)
        return false;
    return true;
}

inline bool IsAirBaseType(int t) { return t == 406 || t == 8 || t == 9; }
inline bool IsNoTargetType(int t)
{
    return t >= 300 && t <= 306 || t == 105 || t == 203 || t == 306 || t == 408;
}

#endif // MISFIGHT_H
