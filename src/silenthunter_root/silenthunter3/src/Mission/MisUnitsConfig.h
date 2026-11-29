// MisUnitsConfig.h -- the mission units configuration: the mission manager object that owns
// the CMissionEngine, the player's own unit(s) and their PlayerSettings*.cfg files.
// Methods of this class are spread over MisUnitsConfig.cpp (construction, units setup),
// MisNet.cpp (network handlers) and others; views of foreign classes are minimal.
#ifndef MISUNITSCONFIG_H
#define MISUNITSCONFIG_H

#include "MissionBase.h"
#include "MisNet.h"
#include "MisUnitsDestroyed.h"

struct SUnitKilledEvent; class CDestroyObjective; class CCountTrigger;   // MisEvTrigObj.h
class CGameSim; class CLogbook;
class CRadioReports {      // 0x55408c (radio reports / message display; SH3 PageNetClassament.cpp)
public:
    void OnMissionStart(CGameSim* sim);                                          // 0x490b90
    void OnUnitKilled(CGameSim* sim, CMission* mission, CDestroyedUnit* unit);  // 0x4915d0
    void Update(CGameSim* sim);                                                  // 0x491a60
    bool AreRadioReportsOn(); void ShowRadioMessage(CGameSim* sim, CLogbook* log, char* text, bool sound, char* from, char* title);  // 0x491980, 0x4917d0
};
extern CRadioReports* g_pRadioReports;                          // 0x55408c


// CSimData as seen from sh3.exe (the game's +0x7e8).
struct SSimData {
    void* _vt;                          // +00
    MsgNet::IIDManager* m_pIDs;         // +04 net id -> object
    CDefaultSideList m_sides;           // +08
    void* _cargoVt;                     // +2c CCargoList: its TVector holds the flotillas
    long _cargoGrow;                    // +30
    struct SFlotilla** m_ppFlotillas;   // +34
    int m_nFlotillas;                   // +38
    long _cargoCapacity;                // +3c
    CPlatformsLibrary m_platforms;      // +40
    CUnitsRoster m_roster;              // +94 (m_countries: the nation rosters)
};

struct SFlotilla {
    char _f00[0x08];
    const char* m_pszName;      // +08
    char _f0c[0x18 - 0x0c];
    int m_nId;                  // +18
};

struct SPlatformInfo {          // CPlatform
    char _p00[0x10];
    const char* m_pszTexture;   // +10
    char _p14[0x24 - 0x14];
    float m_fTonnage;           // +24 (GRT, credited on a kill)
    char _p28[0x30 - 0x28];
    int m_n30;                  // +30
    char _p34[0x64 - 0x34];
    unsigned int m_nTextures;   // +64
};

struct SConfigItem {            // CSensorCfg / CEquipment
    char _c00[0x08];
    char* m_pszValue;           // +08
};

struct SSimState {              // CGameSim+0x92c: flags of the running simulation
    virtual void SetFlags(unsigned int flags);  // +00
    char _s04[0x0c - 0x04];
    unsigned int m_nFlags;          // +0c 0x1000: engine evolving, 0x2000: mission logic
};

class CGameSim {
public:
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40();
    virtual sObject* CreateUnitObject(CUnit* unit, char* cls);     // +44
    // Adds the names of a class to the used-names map (0x4d7a90, not virtual; scene.cpp).
    void LoadUnit(char* cls, char* names, int type, int side);
    char _g04[0x79c - 0x04];
    struct STerrain* m_pTerrain;    // +79c
    char _g7a0[0x7e4 - 0x7a0];
    CMission* m_pMission;           // +7e4
    SSimData* m_pSimData;           // +7e8
    char _g7ec[0x82c - 0x7ec];
    SYSTEMTIME m_time;              // +82c current game time
    char _g83c[0x840 - 0x83c];
    MsgNet::IIDManager* m_pIDManager;   // +840 id manager of the simulation objects
    char _g844[0x92c - 0x844];
    struct SSimState* m_pState;     // +92c
};

struct sObject;
struct SObjectInfo {            // sObject view: the subobject at +0x2c answers 0xab0220ba
    virtual void _v00(); virtual void _v04(); virtual void _v08();
    virtual SObjectInfo* Find(unsigned int id, int a, int b);   // +0c
    virtual void _v10();
    virtual SObjectInfo* Instance(int a, int b, int c);         // +14
};

// Log of the mission (Logging.cpp): owns a list of entries.
typedef CLogbook CMisLog;       // Logging.h: vtable 0x5237a4 (Load, Save; no destructor slot), Clear 0x4b7a50

// Units destroyed list: MisUnitsDestroyed.h's CDestroyedUnits (0x20 bytes; Clear 0x4c81c0, Add(unit) 0x4c8200,
// Add(name, ..) 0x4c83b0).
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

extern CGameSim* g_pSim;              // 0x554a88

// Base of the network-registered objects of the mission (vtable 0x52a158).
class CMisNetObject : public MsgNet::IBaseObject {
public:
    MsgNet::SIDNet m_id;            // +04
    virtual unsigned short GetObjectType();             // 0x4b9e30 (0x6e)
    virtual MsgNet::SIDNet& GetID() { return m_id; }    // 0x482590 (shared)
    virtual ~CMisNetObject();                           // 0x4b9f00 (scalar deleting)
};

#ifndef CAMPAIGNRADIOMESSAGES_H     // the radio message list: CampaignRadioMessages.h's class when that header is not included
struct CRadioMessageList {
    CRadioMessageList();                                                // 0x4c8710
    virtual ~CRadioMessageList();                                       // 0x4c8780
    void Update(int x, int y, long date, long time);                    // 0x4c8e10 (the definer's types: sim and log as int)
    void Load(char* file);                                              // 0x4c8940
    void Seek(int year, int month);                                     // 0x4c87d0
    char _r04[0x28 - 0x04];
};
#endif

class CMisUnitsConfig : public CMisNetObject, public MsgNet::ISaveLoad {
public:
    void SetupPlayerUnit();                         // 0x4b8de0
    void ApplyPlayerNames();                        // 0x4b90d0
    char* GetUnitTexture(CUnit* unit, char* key, int* index);  // 0x4b9260
    void RegisterUsedNames();                       // 0x4b95f0
    int GetPlayerPlatformValue();                   // 0x4b8d60
    __declspec(noinline) int GetPlayerSlot(CUnit* unit);                 // 0x4b8d90
    CIniFile* GetPlayerSettings(CUnit* unit);       // 0x4b8da0 (MisUnitsConfig.cpp, after GetPlayerSlot)
    void Reset();                                   // 0x4b9a70
    double DistanceToPlayer(CUnit* unit);           // 0x4b9c20
    bool IsInPlayerRange(CMapZone* zone);           // 0x4b9d00 (player inside a trigger zone)
    void AssignPlayerSlots();                       // 0x4ba070
    void RemoveGroup(CUnitGroup* group);            // 0x4ba2b0
    void RemoveUnitFromGroup(CUnit* unit, CUnitGroup* group);  // 0x4ba340
    void SetupUnit(CUnit* unit);                    // 0x4ba530
    void SetupGroup(CUnitGroup* group);             // 0x4ba610
    void ReleaseUnit(CUnit* unit);                  // 0x4ba650
    void ReleaseGroup(CUnitGroup* group);           // 0x4ba6e0
    bool DetachSunkMembers(CUnitGroup* group);      // AI-02 (FixSunkShipsReturn; MisUnits.cpp)
    void ReleaseSunkCommanders();                   // AI-02 (FixSunkShipsReturn; MisUnits.cpp): the end of an in-mission load
    void PostLastAttackers();                       // AI-03 (FixSaveLastAttacker; MisUnits.cpp): InstantSave
    void ClearLastAttackers();                      // AI-03: before the .isf of a load is read
    void RestoreLastAttackers();                    // AI-03: the end of an in-mission load, before ReleaseSunkCommanders
    // IBaseObject (GetInterface 0x4c4c00 / HandleMessage 0x4c7530 are in MisNet.cpp)
    virtual void* GetInterface(unsigned int iid, unsigned short cls);
    virtual bool HandleMessage(MsgNet::IBaseObject* from);
    virtual ~CMisUnitsConfig();                                         // 0x4baa50
    virtual void OnWaypointReached(CUnit* unit, int wp);                // [5] 0x4bb150
    virtual void OnUnitDestroyed(CUnit* unit, sObject* killer, int cause);  // [6] 0x4bb740
    virtual void DisbandGroup(CUnitGroup* group);                       // [7] 0x4bb630
    virtual void DetachFromGroup(CUnit* unit);                          // [8] 0x4bb6a0
    virtual void SetGroupLeader(CUnit* unit);                           // [9] 0x4ba3e0
    virtual void OnUnitRemoved(CUnit* unit);                            // [10] 0x4ba460
    virtual void ResetUnitObject(CUnit* unit);                          // [11] 0x4ba4d0
    virtual int OnUnitSpawned(CUnit* unit, sObject* obj);               // [12] 0x4c5bd0 (MisNet.cpp)
    // ISaveLoad (MisNet.cpp)
    virtual void ConfigObject(unsigned int cfg);                        // 0x4c4c20
    virtual int InstantSave(MsgNet::IMessenger* m, const char* const file, const char* const name);  // 0x4c78e0
    void CheckLastWaypoint(CUnit* unit, int wp);                        // 0x4b9f60
    void ApplyGroupLeader(CUnit* unit);                                 // 0x4b9e20
    void RegisterNationNames();                                         // 0x4b9970
    void ResolveKillEvent(SUnitKilledEvent* ev);                        // 0x4b9f90
    void SpawnRandomGroups();                                           // 0x4ba170
    // MisEvTrigObj.cpp
    void UpdateTonnageObjective(CDestroyObjective* obj, SUnitKilledEvent* ev);  // 0x4b5820
    void UpdateNamedObjective(CDestroyObjective* obj, SUnitKilledEvent* ev);    // 0x4b5900
    void CheckGroupTrigger(CCountTrigger* trig, SUnitKilledEvent* ev);   // 0x4b55e0
    void CheckNameTrigger(CCountTrigger* trig, SUnitKilledEvent* ev);    // 0x4b5580
    void UpdateTonnageTrigger(CCountTrigger* trig, SUnitKilledEvent* ev);  // 0x4b5af0
    bool IsInTimeWindow(CUnit* unit)    // the unit's [entry, exit] date/time contains now
    {
        long date = m_nDate, time = m_nTime;
        long first = unit->m_nEntryDate, last = unit->m_nExitDate;
        if (date < first || date > last)
            return false;
        if (date == first && time < unit->m_nEntryTime)
            return false;
        if (date == last && time > unit->m_nExitTime)
            return false;
        return true;
    }
    bool IsInTimeWindow(struct SRandomGroupView* group);    /* same test on a random group's window */ bool IsInTimeWindow(CUnitGroup* group);   // and on a group's leader, read through the group at each use
    void ReleaseDistantUnits();                                         // 0x4bb1e0
    void SpawnUnits(bool force);                                        // 0x4bb3b0
    void RegisterKill(CUnit* unit, int tonnage, CUnit* killer, int cause);  // 0x4baf60

    CMissionEngine* m_pEngine;      // +0c
    int m_n10;                      // +10
    long m_nDate;                   // +14 mission date yyyymmdd (from the engine after each step)
    long m_nTime;                   // +18 mission time hhmm
    float m_fLogicTimer;            // +1c seconds since the last 91 s logic step
    int m_n20;                      // +20 logic steps until the next radio report pass (20, UpdateRadioReports)
    int m_n24;                      // +24 steps until the next air-strike session (g_AirStrike)
    double m_d28;                   // +28 minimum spawn radius in metres (console "minspawnradius")
    bool m_b30;                     // +30 objectives complete (the orders log entry is written once)
    bool m_b31;                     // +31
    bool m_b32;                     // +32
    int m_n34[12];                  // +34
    char* m_pszPatrolArea;          // +64
    int m_n68;                      // +68
    long m_nCampaignDay;            // +6c
    long m_nCampaignMonth;          // +70
    long m_nCampaignYear;           // +74
    int m_n78[3];                   // +78
    bool m_b84;                     // +84 console "showall": report every unit as a contact (ReportContacts)
    CUnit* m_pPlayerUnit;           // +88
    CIniFile m_settings;            // +8c PlayerSettings.cfg
    CUnit* m_pPlayers[32];          // +1b8 multiplayer: one unit per slot
    CIniFile m_playerSettings[32];  // +238 PlayerSettings%d.cfg
    CMisLog m_log0;                 // +27b8 (four separate members: sh3.exe unrolls them)
    CMisLog m_log1;                 // +27c8
    CMisLog m_log2;                 // +27d8
    CMisLog m_log3;                 // +27e8
    CDestroyedUnits m_destroyed;    // +27f8
    CDestroyedUnits m_playerDestroyed[32];     // +2818
    struct SNetSlots {              // +2c18: one subobject; its inline ctor gives sh3.exe's store order (0x4ba94b-0x4ba961)
        int m_nMaxPlayers, m_nLocalSlot, m_n2c20, m_n2c24;   // +2c18 +2c1c +2c20 (server slot) +2c24
        SNetSlots() { m_nMaxPlayers = 1; m_nLocalSlot = 0; m_n2c24 = 0; m_n2c20 = 0; }
    } m_net;
    CRadioMessageList* m_pRadio;    // +2c28
    bool m_bServer;                 // +2c2c
    char _p2c2d[3];
    CUpdateLogicMsg m_logicMsg;     // +2c30 periodic logic update (net id at +2c54)

    CMisUnitsConfig(CGameSim* sim);                                  // 0x4ba830
    void UpdateLogic(float dt);                                         // 0x4bbc70
    void ApplyLogicUpdate(float dt);                                    // 0x4bbac0
    void UpdateUnits();                                                 // 0x4bb850
    void Init(unsigned int flags);                                      // 0x4bac10
    // MisEvTrigObj.cpp
    bool AreObjectivesComplete();                                       // 0x4b5d20
    void UpdateTriggers();                                              // 0x4b5d80
    void UpdateObjectives();                                            // 0x4b5e50
    void UpdateEvents();                                                // 0x4b5eb0
    void ResolveEventTriggers();                                        // 0x4b6000
    void UpdatePatrolOrders();                                          // 0x4b5720 (m_b31/m_b32/m_pszPatrolArea/m_n68 (a float there)/m_pPlayerUnit)
    // MisFight.cpp
    void UpdateAirStrikeOdds();                                         // 0x4bee10
    void UpdateAirStrikes();                                            // 0x4bf4d0
    void CreateAirStrike(CTypeID* base, int planes, int type, CTypeID* target, int side,
                         CEarthCoords from, CEarthCoords to);           // 0x4bee70
    // CampaignRadioMessages.cpp (address range)
    void ReportUnit(CUnit* unit, unsigned long time);                   // 0x4c9130
    void ReportGroup(CUnitGroup* group, unsigned long time);            // 0x4c91d0
    void ReportRandomGroup(struct SRandomGroupView* group, int count, struct SRandomInstView* inst,
                           unsigned long time);                         // 0x4c9280
    void ReportContacts();                                              // 0x4c9330
    void UpdateRadioReports(float dt);                                  // 0x4c9550
};

void __cdecl ShowUnitObject(sObject* obj, bool show, bool server);     // 0x4b9e90

// ---- helpers / views used by MisUnitsConfig.cpp
struct SRandomUnitDef {         // one unit definition of a random group
    char _d00[0x08];
    int m_nType;                // +08 EUnitType
    char* m_pszCountry;         // +0c
    char* m_pszClass;           // +10 0 = any class of the country
    int m_nSide;                // +14
};
struct SRandomInstView;
struct SRandomGroupView {       // CRandomUnitGroup
    char _r00[0x58];
    SRandomUnitDef** m_ppDefs;  // +58
    char _r5c[0x68 - 0x5c];
    SRandomInstView** m_ppInstances;    // +68 (CRandomUnitGroup::m_instances data)
    int m_nInstances;           // +6c
    char _r70[0x74 - 0x70];
    int m_nLeaderDef;           // +74
    char _r78[0xa8 - 0x78];
    long m_nEntryDate;          // +a8
    long m_nEntryTime;          // +ac
    long m_nExitDate;           // +b0
    long m_nExitTime;           // +b4
};
inline bool CMisUnitsConfig::IsInTimeWindow(SRandomGroupView* group)
{
    long date = m_nDate, time = m_nTime;
    long first = group->m_nEntryDate, last = group->m_nExitDate;
    if (date < first || date > last)
        return false;
    if (date == first && time < group->m_nEntryTime)
        return false;
    if (date == last && time > group->m_nExitTime)
        return false;
    return true;
} inline bool CMisUnitsConfig::IsInTimeWindow(CUnitGroup* group) { long date = m_nDate, time = m_nTime; long last = group->m_pLeader->m_nExitDate, first = group->m_pLeader->m_nEntryDate; if (date < first || date > last) return false; if (date == first && time < group->m_pLeader->m_nEntryTime) return false; if (date == last && time > group->m_pLeader->m_nExitTime) return false; return true; }
struct SRandomInstView : public CEarthCoords {   // CRandomUnitGroupInst: position first
    char _i20[0x50 - 0x20];
    float m_fSpeed;             // +50
    float m_fHeading;           // +54
    long m_nReportInterval;     // +58 minutes between radio reports, <0 = never
    long m_nReportChance;       // +5c percent
    double m_dReportTimer;      // +60 seconds until the next report
};
struct SNameEntry {             // names of one class of a nation roster
    char _n00[0x08];
    char* m_pszCountry;         // +08
    char* m_pszClass;           // +0c
    char* m_pszNames;           // +10
};
struct SRosterUnit {
    char _r00[0x0c];
    int m_nType;                // +0c EUnitType
    char _r10[0x1c - 0x10];
    SNameEntry* m_pNames;       // +1c
};
struct SNationRoster {
    char _a00[0x08];
    char* m_pszName;                    // +08 country name
    char _a0c[0x10 - 0x0c];
    TVector<SRosterUnit*> m_lists[4];   // +10 ships, subs, aircraft, land
};

// Number of waypoints of a unit (CWaypointList::m_waypoints, CUnit+0x2c).
inline int GetWaypointCount(CUnit* unit) { return unit->m_waypoints.m_size; }
struct SRadioContact;
// StrDup (0x403e00): SimExternalData.h's inline, called out of line (Game.cpp's copy is the one kept)
struct SContact { char _c00[0x11c]; int m_nKind; };          // sUnitContact view
#ifndef MISCONTACTS_H   // (a TU that includes MisContacts.h first sees the real class; the view is for the others)
struct CContactsManager {                                      // MisContacts.cpp
    void ForgetUnit(struct SContactUnit* unit);             // 0x4b2ad0
    struct sUnitContact* FindContact(SContactUnit* unit);   // 0x4b2a40
    void RemoveContact(void* unit);                         // 0x4b3120
    sUnitContact* UpdateContact(SContactUnit* unit, unsigned long time, CEarthCoords* pos, float* dir, float speed,
                                float range, unsigned int flags, int type, int side, int sound);   // 0x4b3710 (callers cast to SRadioContact)
}; extern CContactsManager* g_pContactsMgr;                       // 0x5546a0
#endif
struct SContactSub { char _c00[0xf8]; void* m_pSubObj; };   // sUnitContact view
struct SLogTarget { char _l00[0x28]; void* m_pObject; };
struct SObjRef; sRuntimeInstance* __cdecl FindDamageController(SObjRef* r);   // 0x4b82a0 (Logging.cpp)

struct SHeightMap {
    virtual void _v00();
    virtual float GetHeight(double x, double z);
};
struct STerrain {
    char _t00[0x08];
    SHeightMap* m_pHeight;      // +08
};

struct SMultiplayer {                                       // Multiplayer.Master instance
    virtual void _v00(); virtual void _v04(); virtual void _v08();
    virtual SMultiplayer* Find(unsigned int id, int a, int b);     // +0c
    virtual void _v10();
    virtual SMultiplayer* Instance(int a, int b, int c);           // +14
    virtual void _v18(); virtual void _v1c(); virtual void _v20(); virtual void _v24();
    virtual void _v28(); virtual void _v2c(); virtual void _v30(); virtual void _v34();
    virtual void _v38(); virtual void _v3c(); virtual void _v40(); virtual void _v44();
    virtual void _v48(); virtual void _v4c(); virtual void _v50(); virtual void _v54();
    virtual void _v58(); virtual void _v5c(); virtual void _v60(); virtual void _v64();
    virtual void _v68(); virtual void _v6c(); virtual void _v70(); virtual void _v74();
    virtual void _v78();
    virtual int GetMode();                                         // +7c 2 server, 3 client
};

__forceinline SMultiplayer* GetMultiplayerMaster()
{
    SMultiplayer* rc = (SMultiplayer*)sRuntimeClass::GetRuntimeClass("Multiplayer.Master");
    SMultiplayer* inst = rc ? rc->Instance(0, 0, 0) : 0;
    if (!inst)
        return 0;
    return inst->Find(0xab0220ba, 0, 0);
}

struct SUnitObject {                                        // sObject of a unit
    char _o00[0x2c];
    struct SObjectClass* m_pClass;                          // +2c
};
struct SObjectClass {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20();
    virtual void SetActive(int a);                                  // +24
    virtual void _v28(); virtual void _v2c();
    virtual void Destroy(SUnitObject* obj, bool keep, int b);           // +30
};


// ---- deck gun / AA targeting of the player's boat (0x30 bytes, created by CSubTargeting)
struct SGunCtl {                // weapon controller returned by the stations' sAutoPointers
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void Fire(int stop, float arg);     // +40
    virtual void _v44();
    virtual float GetElevation();               // +48
    virtual void _v4c(); virtual void _v50(); virtual void _v54(); virtual void _v58();
    virtual void _v5c();
    virtual void Order(float cmd);              // +60
    virtual void SetMode(int mode);             // +64
    char _g04[0x48 - 0x04];
    unsigned int m_nFlags;      // +48 4: AA gun, 8: deck gun
    char _g4c[0x70 - 0x4c];
    float m_fRate;              // +70
    char _g74[0x98 - 0x74];
    unsigned char m_nState;     // +98 bit 0: busy
};

struct SWeaponStations {        // the boat's weapon stations controller
    char _w00[0x40];
    sAutoPointer m_guns[10];    // +40
    bool m_bManned[10];         // +1f8
    char _w202[0x22c - 0x202];
    float m_fReload[10];        // +22c
};

struct SGunSight {              // the sub-object answering 0x387fddf8
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40();
    virtual void SetElevation(float e, int a);  // +44
    virtual sAutoList* GetTargets();            // +48
    char _s04[0x74 - 0x04];
    struct SGunTarget* m_pLocked;               // +74
    bool m_bManned;                             // +78
};
struct SGunTarget { char _t00[0x2c]; void* m_pObject; };   // +2c compared with CUnit::m_pObject

struct SRadioContact {          // sUnitContact view
    char _c00[0x58];
    float m_dir[3];             // +58
    float m_fSpeed;             // +64
    float m_fRange;             // +68
    char _c6c[0xfc - 0x6c];
    int m_type;                 // +fc
    char _c100[0x108 - 0x100];
    int m_side;                 // +108
};

class CGunTargeting {
public:
    SGunSight* m_pSight;        // +00
    SWeaponStations* m_pStations;   // +04
    int m_nGun;                 // +08 deck gun index or -1
    int m_nAAGun;               // +0c AA gun index or -1
    bool m_bActive;             // +10
    CUnit* m_pTarget;           // +14
    SRadioContact* m_pContact;  // +18
    int m_n1c;                  // +1c
    int m_nClass;               // +20 0 unknown, 1 submarine, 2 surface ship
    float m_fElevate;           // +24
    float m_fRate;              // +28
    float m_fRateScale;         // +2c

    CGunTargeting(sRuntimeInstance* boat);
    SGunCtl* GetGun(int i)
    {
        if (i == -1)
            return 0;
        return (SGunCtl*)m_pStations->m_guns[i].Get();
    }
    bool IsActive();
    void SetActive(bool active);
    float GetElevation(bool* busy);
    void Order(float cmd);
    void SetElevate(float e);
    void Aim(float arg);
    void NextClass();
    void ReportTarget();
    int IsReloaded();
    bool IsAAGunManned();
    bool IsGunManned();
    void SelectGuns();
    void UpdateTarget();
    void Update(float arg);
};

#endif // MISUNITSCONFIG_H
