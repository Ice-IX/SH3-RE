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
#include "../Menu/RadioReports.h"
#include "../game/GameSim.h"          // CGameSim, g_pSim
extern CRadioReports* g_pRadioReports;                          // 0x55408c


// CSimData as seen from sh3.exe (the game's +0x7e8).

struct sObject;

// Log of the mission (Logging.cpp): owns a list of entries.
typedef CLogbook CMisLog;       // Logging.h: vtable 0x5237a4 (Load, Save; no destructor slot), Clear 0x4b7a50

// Units destroyed list: MisUnitsDestroyed.h's CDestroyedUnits (0x20 bytes; Clear 0x4c81c0, Add(unit) 0x4c8200,
// Add(name, ..) 0x4c83b0).

extern CGameSim* g_pSim;              // 0x554a88

// Base of the network-registered objects of the mission (vtable 0x52a158).
class CMisNetObject : public MsgNet::IBaseObject {
public:
    MsgNet::SIDNet m_id;            // +04
    virtual unsigned short GetObjectType();             // 0x4b9e30 (0x6e)
    virtual MsgNet::SIDNet& GetID() { return m_id; }    // 0x482590 (shared)
    virtual ~CMisNetObject();                           // 0x4b9f00 (scalar deleting)
};

#include "CampaignRadioMessages.h"   // CRadioMessageList (the scripted radio messages, m_pRadioMsgs)

class CZoneTrigger; class CZoneObjective; class CTimeTrigger; class CEvent;
class CMisUnitsConfig : public CMisNetObject, public MsgNet::ISaveLoad {
public:
    void SetupPlayerUnit();                         // 0x4b8de0
    void ApplyPlayerNames();                        // 0x4b90d0
    char* GetUnitTexture(CUnit* unit, char* key, int* index);  // 0x4b9260
    void RegisterUsedNames();                       // 0x4b95f0
    char* GetPlayerPlatformValue();                 // 0x4b8d60  the player platform's interior class name (0: none)
    int GetPlayerSlot(CUnit* unit);                 // 0x4b8d90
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
    void DiagAfterLoad();                           // [Debug] AIAfterLoadLog (AI-01 on x64; MisUnits.cpp): the end of an in-mission load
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
    void ResolveKillEvent(CDestroyedUnit* ev);                        // 0x4b9f90
    void SpawnRandomGroups();                                           // 0x4ba170
    // MisEvTrigObj.cpp
    void CheckZoneTrigger(CZoneTrigger* trig);                          // 0x4b54d0
    void DoMessageEvent(CEvent* ev, CGameSim* sim);                  // 0x4b5640
    void DoObjectiveEvent(CEvent* ev, CGameSim* sim);                // 0x4b56b0
    void CheckZoneObjective(CZoneObjective* obj);                       // 0x4b5970
    void CheckTimeTrigger(CTimeTrigger* trig);                          // 0x4b5a30
    void DoUnitEntryEvent(CEvent* ev, CGameSim* sim);                // 0x4b5bb0
    bool UpdateEventTriggers(CEvent* ev);                               // 0x4b5f50
    void UpdateTonnageObjective(CDestroyObjective* obj, CDestroyedUnit* ev);  // 0x4b5820
    void UpdateNamedObjective(CDestroyObjective* obj, CDestroyedUnit* ev);    // 0x4b5900
    void CheckGroupTrigger(CCountTrigger* trig, CDestroyedUnit* ev);   // 0x4b55e0
    void CheckNameTrigger(CCountTrigger* trig, CDestroyedUnit* ev);    // 0x4b5580
    void UpdateTonnageTrigger(CCountTrigger* trig, CDestroyedUnit* ev);  // 0x4b5af0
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
    bool IsInTimeWindow(class CRandomUnitGroup* group);    /* same test on a random group's window */ bool IsInTimeWindow(CUnitGroup* group);   // and on a group's leader, read through the group at each use
    void ReleaseDistantUnits();                                         // 0x4bb1e0
    void SpawnUnits(bool force);                                        // 0x4bb3b0
    void RegisterKill(CUnit* unit, int tonnage, CUnit* killer, int cause);  // 0x4baf60

    CMissionEngine* m_pEngine;      // +0c
    class _SimMan* m_pSimMan;       // +10 the sim manager (class 0x3880b761), found by IsAirWatchDark
    long m_nDate;                   // +14 mission date yyyymmdd (from the engine after each step)
    long m_nTime;                   // +18 mission time hhmm
    float m_fLogicTimer;            // +1c seconds since the last 91 s logic step
    int m_nRadioReportSteps;        // +20 logic steps until the next radio report pass (20, UpdateRadioReports)
    int m_nAirTimer;                // +24 logic steps until the next air-strike session (g_AirStrike)
    double m_dMinSpawnRadius;       // +28 minimum spawn radius in metres (console "minspawnradius")
    bool m_bObjectivesDone;         // +30 objectives complete (the orders log entry is written once)
    bool m_bGridReached;            // +31 the career patrol order's grid square reached (UpdatePatrolOrders)
    bool m_bGridDone;               // +32 24 hours spent in it
    long m_nReportTime;             // +34 last contact report hhmm (Menu/RadioReports.cpp)
    long m_nReportDate;             // +38 yyyymmdd
    int m_nReports;                 // +3c contact reports sent
    int m_nReportsAcked;            // +40 contact reports acknowledged by radio
    int m_nPatrolReports;           // +44 patrol reports sent
    int m_nPatrolReportsAcked;      // +48 patrol reports acknowledged by radio
    long m_nPatrolTime;             // +4c last patrol report hhmm
    long m_nPatrolDate;             // +50 yyyymmdd
    int m_nPatrolAnswer;            // +54 answer to the last patrol report (string 0x1065 + n)
    int m_unused_58;                // +58 cleared (Init, Reset) and carried by CMissLogicSaveMsg; nothing reads it
    float m_fEnemyOdds;             // +5c air-strike odds (UpdateAirStrikeOdds)
    float m_fFriendlyOdds;          // +60
    char* m_pszPatrolArea;          // +64
    float m_fTimeInGrid;            // +68 seconds spent in the patrol grid square (UpdatePatrolOrders)
    // +6c..+74: the crew counted by health (CountCrewGrades 0x440180: health 0 fit, 1 wounded, 2 lost), written by
    // Init (0x4bad8e), CGameSim::LoadScene (0x4d8227) and the barracks page; read by the final page (CPageFinal::
    // FormatStats, string 0x201) and gameinfo's crew check (fit - wounded - lost against the posts' quota)
    long m_nCrewFit;                // +6c
    long m_nCrewWounded;            // +70
    long m_nCrewLost;               // +74
    int m_nEndCrew[3];              // +78 the same three counts (fit, wounded, lost) at the patrol's end (CRadioReports::
                                    //     OnPatrolEnd 0x490db0, CPageFinal::ResetAlpha): the final page and the patrol report
    bool m_bShowAll;                // +84 console "showall": report every unit as a contact (ReportContacts)
    CUnit* m_pPlayerUnit;           // +88
    CIniFile m_settings;            // +8c PlayerSettings.cfg
    CUnit* m_pPlayers[32];          // +1b8 multiplayer: one unit per slot
    CIniFile m_playerSettings[32];  // +238 PlayerSettings%d.cfg
    CMisLog m_log0;                 // +27b8 saved as .clg (four separate members: sh3.exe unrolls them)
    CMisLog m_log1;                 // +27c8 saved as .rms
    CMisLog m_log2;                 // +27d8 the radio messages, saved as .rmr
    CMisLog m_log3;                 // +27e8 saved as .crp
    CDestroyedUnits m_destroyed;    // +27f8
    CDestroyedUnits m_playerDestroyed[32];     // +2818
    struct SNetSlots {              // +2c18
        int m_nMaxPlayers, m_nLocalSlot, m_nServerSlot, m_unused_2c24;   // +2c18 +2c1c +2c20 +2c24 (+2c24 only cleared: here, PageAcademy, PageMuseum)
        SNetSlots() { m_nMaxPlayers = 1; m_nLocalSlot = 0; m_unused_2c24 = 0; m_nServerSlot = 0; }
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
    void UpdatePatrolOrders();                                          // 0x4b5720 (the patrol grid order: m_bGridReached / m_bGridDone / m_fTimeInGrid)
    // MisFight.cpp
    void OnRadioMessageSent();                                          // 0x4bedb0 (MisFight.cpp): enemy odds up
    void OnContactReported();                                           // 0x4bede0 (MisFight.cpp): friendly odds up
    void UpdateAirStrikeOdds();                                         // 0x4bee10
    void UpdateAirStrikes();                                            // 0x4bf4d0
    void CreateAirStrike(CTypeID* base, int planes, int type, CTypeID* target, int side,
                         CEarthCoords from, CEarthCoords to);           // 0x4bee70
    // CampaignRadioMessages.cpp (address range)
    void ReportUnit(CUnit* unit, unsigned long time);                   // 0x4c9130
    void ReportGroup(CUnitGroup* group, unsigned long time);            // 0x4c91d0
    void ReportRandomGroup(class CRandomUnitGroup* group, int count, class CRandomUnitGroupInst* inst,
                           unsigned long time);                         // 0x4c9280
    void ReportContacts();                                              // 0x4c9330
    void UpdateRadioReports(float dt);                                  // 0x4c9550
};

void __cdecl ShowUnitObject(sObject* obj, bool show, bool server);     // 0x4b9e90

#endif // MISUNITSCONFIG_H
