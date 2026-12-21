// MisUnits.cpp -- sh3.exe, Mission subsystem: most of CMisUnitsConfig (MisUnitsConfig.h), the
// object that runs a mission on top of the CMissionEngine.  It decides which mission units exist
// as 3D objects (spawned within 34 km of a player boat, released beyond 36 km, random groups
// instantiated within 45 km), books kills, runs the mission logic step every 91 s of game time
// and, as server of a network game, broadcasts every unit/group change as a MisNet message.
// Also CSonarStation, the deck gun / AA gun helper of the player's boat.
// Name is ours (no __FILE__); split from MisUnitsConfig.cpp.
#include "MisContacts.h"
#include "MisUnitsHelpers.h"   // MisUnitsConfig.h and its helpers
#include "../SH3Sound/SonarCtl.h"   // SonarCtl (the boat's hydrophone, 0x387fddf8): the gun targeting's targets
#include "../Sim/Hydro.h"          // unit_Ship: a target's ship controller (ReportTarget)
#include "MisNet.h"
#include "../Stability/Stability.h"
#include "../SH3/Timer.h"          // CGameSim::m_timer
#include "../game/Terrain.h"        // CGameSim::m_terrain
#include "../game/TerUtils.h"       // its height tiles
STAB_SWITCH(FixAIAfterLoad, 1)            // AI-01
STAB_SWITCH(FixSunkShipsReturn, 1)        // AI-02
STAB_SWITCH(FixSaveLastAttacker, 0)       // AI-03

// Definitions in sh3.exe's address order.
inline void DeleteEngine(CMissionEngine* e) { delete e; }   // name is ours; same code in ~CMisUnitsConfig
inline double ZoneDistance(CMapZone* a, CUnit* b)
{
    double d[3];
    d[0] = a->m_dX - b->m_dX;
    d[1] = a->m_dZ - b->m_dZ;
    d[2] = a->m_fY - b->m_fY;
    return sqrt(d[2] * d[2] + d[1] * d[1] + d[0] * d[0]);
}

// Distance between two units in metres (scalar form; sh3.exe re-evaluates it at each use).
inline double UnitRange(CUnit* a, CUnit* b)
{
    double dx = a->m_dX - b->m_dX;
    double dz = a->m_dZ - b->m_dZ;
    float dy = a->m_fY - b->m_fY;
    return sqrt(dy * dy + dz * dz + dx * dx);
}

// Sweep callback (vtable 0x52122c) telling the subobjects of a unit to show / hide: PageGame's CMessageFinder.
#include "../SH3/MessageFinder.h"

void __cdecl AddOrdersLogEntry(CGameSim* sim);   // 0x4769e0 (PageMissionOrder.cpp)
void __cdecl CountCrewGrades(int* a, int* b, int* c);   // 0x440180 (SH3 CareerUtils.cpp)
extern const double g_dDespawnRange;      // 0x52a330
extern const double g_dSpawnRange;        // 0x52a338
// ColisionableObject: SH3Collisions/ColisionableObject.h
unsigned long __cdecl SecondsBetween(SYSTEMTIME* from, SYSTEMTIME* to);   // 0x4b83b0 (Logging.cpp)
float __cdecl GetSpeedKnots(class unit_Ship* unit);                       // 0x4b7f90 (Logging.cpp)

// .bss of this TU (0x554a88/0x554a8c)
CGameSim* g_pSim;                         // 0x554a88 the game (set by the CMisUnitsConfig ctor)
SYSTEMTIME g_StartDate;               // 0x554a8c mission start time

// Callback of the mission engine when it removes a unit: the contact list forgets it.
// FUNCTION: SH3 0x004b9a50
void __cdecl OnEngineUnitRemoved(CUnit* unit)
{
    if (g_pContactsMgr)
        g_pContactsMgr->ForgetUnit((CTypeID*)unit);
}

// Back to the empty state between missions: engine, players, logs, kill lists, settings files,
// network IDs and the radio message list.
// FUNCTION: SH3 0x004b9a70
void CMisUnitsConfig::Reset()
{
    m_pEngine->Clear();
    m_pSimMan = 0;
    m_fLogicTimer = 0;
    m_nRadioReportSteps = 20;
    m_nAirTimer = g_AirStrike.m_nStepsBetweenSessions;   // 0x554c7c
    m_pPlayerUnit = 0;
    memset(m_pPlayers, 0, sizeof(m_pPlayers));
    m_dMinSpawnRadius = 0.0;
    m_bObjectivesDone = false;
    m_bShowAll = false;
    m_bGridReached = false;
    m_bGridDone = false;
    if (m_pszPatrolArea) {
        EngFree(m_pszPatrolArea);
        m_pszPatrolArea = 0;
    }
    m_fTimeInGrid = 0;
    m_nReportTime = 0;
    m_nReportDate = 0;
    m_nReports = 0;
    m_nReportsAcked = 0;
    m_nPatrolReports = 0;
    m_nPatrolReportsAcked = 0;
    m_nPatrolTime = 0;
    m_nPatrolDate = 0;
    m_nPatrolAnswer = 0;
    m_unused_58 = 0;
    m_fEnemyOdds = 0;
    m_fFriendlyOdds = 0;
    memset(&g_StartDate, 0, sizeof(g_StartDate));
    m_nCrewFit = 0;
    m_nCrewWounded = 0;
    m_nCrewLost = 0;
    m_nEndCrew[0] = 0;
    m_nEndCrew[1] = 0;
    m_nEndCrew[2] = 0;
    m_log0.Clear();
    m_log1.Clear();
    m_log2.Clear();
    m_log3.Clear();
    m_destroyed.Clear();
    for (int k = 0; k < 32; k++)
        m_playerDestroyed[k].Clear();
    m_settings.Empty();
    for (int n = 0; n < 32; n++)
        m_playerSettings[n].Empty();
    if (g_pSim && g_pSim->m_mission) {
        if (!m_id.IsNil()) {
            MsgNet::GetDefaultIDManager()->ReleaseID(m_id);
            m_id.SetNil();
        }
        if (!m_logicMsg.m_netID.IsNil()) {
            MsgNet::GetDefaultIDManager()->ReleaseID(m_logicMsg.m_netID);
            m_logicMsg.m_netID.SetNil();
        }
        if (m_pRadio)
            delete m_pRadio;
    }
}
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP5)
#include "../CommunityPatches/CPHsieSensors.h"
#else                                       // community patches off: the vanilla behaviour
#define CP_MISUNITS_MARKER(i, unit, player)
#define CP_MISUNITS_HYDRO_SENSOR(sensor)
#endif
// Distance (m) from a unit to the nearest player boat (FLT_MAX without one); the spawn and
// despawn decisions use it.
// FUNCTION: SH3 0x004b9c20
double CMisUnitsConfig::DistanceToPlayer(CUnit* unit)
{
    double d = 3.4028234663852886e+38;
    if (m_pPlayerUnit)
        d = UnitRange(unit, m_pPlayerUnit);
    if (g_pSim->m_mission->m_bMultiplayer == 1) {
        for (int i = 0; i < 32; i++) {
            if (m_pPlayers[i] && !(d < UnitRange(unit, m_pPlayers[i])))
                d = UnitRange(unit, m_pPlayers[i]);
        }
    }
    return d;
}

// A player boat inside a map zone: within its radius (km) and between its min/max depth.
// FUNCTION: SH3 0x004b9d00
bool CMisUnitsConfig::IsInPlayerRange(CMapZone* zone)
{
    if (g_pSim->m_mission->m_bMultiplayer == 0) {
        CUnit* p = m_pPlayerUnit;
        if (p && ZoneDistance(zone, p) <= zone->m_fRadius * 1000.0f &&
            p->m_fY >= zone->m_fMinDepth && p->m_fY <= zone->m_fMaxDepth)
            return true;
    } else if (g_pSim->m_mission->m_bMultiplayer == 1) {
        for (int i = 0; i < 32; i++) {
            CUnit* p = m_pPlayers[i];
            if (p && ZoneDistance(zone, p) <= zone->m_fRadius * 1000.0f &&
                p->m_fY >= zone->m_fMinDepth && p->m_fY <= zone->m_fMaxDepth)
                return true;
        }
        return false;
    }
    return false;
}

// FUNCTION: SH3 0x004b9e20
void CMisUnitsConfig::ApplyGroupLeader(CUnit* unit)
{
    unit->m_pGroup->SetLeader(unit);
}
// MessageNet object type of the mission objects (0x6e).
// FUNCTION: SH3 0x004b9e30
unsigned short CMisNetObject::GetObjectType()
{
    return 0x6e;
}

// Show or hide a unit's 3D object by sending message 0xf2127783 to all of its sub-objects.
// FUNCTION: SH3 0x004b9e90
void __cdecl ShowUnitObject(sObject* obj, bool show, bool server)
{
    if (!obj)
        return;
    struct { bool server; bool show; } args;
    args.server = server;
    args.show = show;
    CMessageFinder cb(0xf2127783, (uintptr_t)&args, 0, false);
    utl::FullHSweep::Sweep(obj, &cb, 0, 0x1d);
}

// FUNCTION: SH3 0x004b9f00
CMisNetObject::~CMisNetObject()
{
    if (!m_id.IsNil())
        MsgNet::GetDefaultIDManager()->ReleaseID(m_id);
}

// A unit flagged to vanish at the end of its route (m_bDeleteOnLastWaypoint) loses its 3D object at its last waypoint.
// FUNCTION: SH3 0x004b9f60
void CMisUnitsConfig::CheckLastWaypoint(CUnit* unit, int wp)
{
    if (wp == GetWaypointCount(unit) - 1 && unit->m_bDeleteOnLastWaypoint)
        ResetUnitObject(unit);
}

// Lets every kill-related objective and trigger look at a unit-destroyed event.
// FUNCTION: SH3 0x004b9f90
void CMisUnitsConfig::ResolveKillEvent(CDestroyedUnit* ev)
{
    int i;
    for (i = 0; i < g_pSim->m_mission->m_objectives.m_size; i++) {
        CObjective* obj = g_pSim->m_mission->m_objectives.m_data[i];
        switch (obj->GetTypeID()) {
        case 0x20002001: UpdateNamedObjective((CDestroyObjective*)obj, ev); break;
        case 0x20002004: UpdateTonnageObjective((CDestroyObjective*)obj, ev); break;
        }
    }
    for (i = 0; i < g_pSim->m_mission->m_triggers.m_size; i++) {
        CTrigger* trig = g_pSim->m_mission->m_triggers.m_data[i];
        switch (trig->GetTypeID()) {
        case 0x20003006: CheckGroupTrigger((CCountTrigger*)trig, ev); break;
        case 0x20003007: CheckNameTrigger((CCountTrigger*)trig, ev); break;
        case 0x20003008: UpdateTonnageTrigger((CCountTrigger*)trig, ev); break;
        }
    }
}

// Multiplayer: the human-commanded units (commander 1) get player slots 0, 1, ... in mission
// order; all but the local slot become remote players (commander 2), units beyond the
// session's player count are deleted.  Then m_pPlayerUnit / m_pPlayers are filled.
// FUNCTION: SH3 0x004ba070
void CMisUnitsConfig::AssignPlayerSlots()
{
    int slot = 0;
    for (int i = 0; i < g_pSim->m_mission->m_units.m_size; ) {
        CMission* m = g_pSim->m_mission;
        CUnit* unit = m->m_units[i];
        if (unit->m_nCommander == 1 && m->m_bMultiplayer == 1) {
            unit->m_nPlayer = slot;
            bool local = false;
            if (slot == m_net.m_nLocalSlot)
                local = true;
            slot++;
            if (slot <= m_net.m_nMaxPlayers && !local)
                unit->m_nCommander = 2;
            if (slot > m_net.m_nMaxPlayers) {
                g_pSim->m_mission->DeleteUnit(0, unit);
                continue;
            }
        }
        i++;
    }
    for (int j = 0; j < g_pSim->m_mission->m_units.m_size; j++) {
        CUnit* unit = g_pSim->m_mission->m_units[j];
        if (unit->m_nCommander == 1)
            m_pPlayerUnit = unit;
        if (unit->m_nCommander == 1 || unit->m_nCommander == 2)
            m_pPlayers[unit->m_nPlayer] = unit;
    }
}

// Instantiates the random groups the player has come close to (server only): every instance
// within 45 km of a player becomes a real group; the clients get a CCreateRndGrpInstMsg with the
// random seed so that they build the same group.
// FUNCTION: SH3 0x004ba170
void CMisUnitsConfig::SpawnRandomGroups()
{
    if (!m_bServer)
        return;
    for (int i = 0; i < g_pSim->m_mission->m_randomGroups.m_size; i++) {
        CRandomUnitGroup* group = g_pSim->m_mission->m_randomGroups.m_data[i];
        for (int j = 0; j < group->m_instances.m_size; ) {
            CRandomUnitGroupInst* inst = group->m_instances.m_data[j];
            if (DistanceToPlayer((CUnit*)inst) <= 45000.0) {
                unsigned int seed = Random32();
                CCreateRndGrpInstMsg* msg = new CCreateRndGrpInstMsg(false);
                msg->Init(m_id, group, inst, seed);
                g_pContactsMgr->ForgetUnit((CTypeID*)inst);
                g_pSim->m_mission->CreateGroupFromRndGroupInst(group, inst);
                MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
            } else {
                j++;
            }
        }
    }
}

// Dissolve a group: its units become loose mission units (their contacts change kind to 2).
// FUNCTION: SH3 0x004ba2b0
void CMisUnitsConfig::RemoveGroup(CUnitGroup* group)
{
    for (int i = 0; i < group->m_units.m_size; i++) {
        CUnit* unit = group->m_units[i];
        unit->m_pGroup = 0;
        g_pSim->m_mission->AddUnit(unit);
        sUnitContact* c = g_pContactsMgr->FindContact((CTypeID*)unit);
        if (c)
            c->m_kind = CONTACT_REPORTED;
    }
    if (group->m_units.m_data)
        EngFree(group->m_units.m_data);
    group->m_units.m_data = 0;
    group->m_units.m_capacity = 0;
    group->m_units.m_size = 0;
    g_pContactsMgr->RemoveContact(group);
    g_pSim->m_mission->DeleteGroup(group);
}

// FUNCTION: SH3 0x004ba340
void CMisUnitsConfig::RemoveUnitFromGroup(CUnit* unit, CUnitGroup* group)
{
    g_pSim->m_mission->RemoveUnit(group, unit);
    unit->m_pGroup = 0;
    g_pSim->m_mission->AddUnit(unit);
    if (group->m_pLeader == unit) {
        group->m_pLeader = 0;
        if (group->m_pWaypoints)
            EngFree(group->m_pWaypoints);
        group->m_pWaypoints = 0;
    }
    sUnitContact* c = g_pContactsMgr->FindContact((CTypeID*)unit);
    if (c)
        c->m_kind = CONTACT_REPORTED;
    if (group->m_units.m_size == 0) {
        g_pContactsMgr->RemoveContact(group);
        g_pSim->m_mission->DeleteGroup(group);
    }
}

// FUNCTION: SH3 0x004ba3e0
void CMisUnitsConfig::SetGroupLeader(CUnit* unit)
{
    if (unit && unit->m_pGroup && m_bServer) {
        CSetGroupLeaderMsg* msg = new CSetGroupLeaderMsg(false);
        ((CCreate3DInstMsg*)msg)->Init(m_id, unit);     // Init folded with 0x4c4af0
        MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
        unit->m_pGroup->SetLeader(unit);
    }
}

// FUNCTION: SH3 0x004ba460
void CMisUnitsConfig::OnUnitRemoved(CUnit* unit)
{
    if (unit->m_pGroup)
        RemoveUnitFromGroup(unit, unit->m_pGroup);
    g_pContactsMgr->ForgetUnit((CTypeID*)unit);
    if (m_pPlayerUnit == unit)
        m_pPlayerUnit = 0;
    for (int i = 0; i < 32; i++) {
        if (m_pPlayers[i] == unit)
            m_pPlayers[i] = 0;
    }
    g_pSim->m_mission->DeleteUnit(0, unit);
}

// FUNCTION: SH3 0x004ba4d0
void CMisUnitsConfig::ResetUnitObject(CUnit* unit)
{
    if (unit->m_pObject) {
        ShowUnitObject(unit->m_pObject, false, m_bServer);
        sObject* obj = unit->m_pObject;
        obj->parent->RemoveChild(obj, m_bServer, true);
        if (m_bServer)
            unit->m_pObject = 0;
    }
}

// Spawn: create the unit's 3D object.  Bases (types 400-408) are put on the terrain height;
// on a network client (mode 3) every object but the own boat is created inactive.
// sObject's vtable up to slot 9 Action, its dt taken as int: the call passes a literal 0 (0.0f's bits). Declared
// float, the 0.0f argument is stored by another instruction sequence (VS2022, V1), so SetupUnit keeps this view.
struct SObjectActionInt {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c(); virtual void _v20();
    virtual void Action(int dt);                                    // +24 sObject::Action(float)
};
// FUNCTION: SH3 0x004ba530
void CMisUnitsConfig::SetupUnit(CUnit* unit)
{
    if (unit->m_eType >= 400 && unit->m_eType <= 408)
        unit->m_fY = g_pSim->m_terrain->m_tiles->GetHeight(unit->m_dX, unit->m_dZ);
    g_pSim->m_simData->m_platforms.FindPlatform(unit);
    unit->m_pObject = g_pSim->CreateUnitObject(unit, unit->m_pszClass);
    if (unit != m_pPlayerUnit && STAB_SEL(GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 3, GetMultiplayerMaster()->GetMode() == 3))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
        ENG_X64_OR_X86(unit->m_pObject->Action(0.0f), ((SObjectActionInt*)unit->m_pObject)->Action(0));   // x64: the int view passed 0 in rdx, sObject::Action reads its float dt from xmm1 (X64_VIEW_STRUCTS.tsv)
    unit->m_bSpawned = false;
    unit->m_bPersistent = true;
}

// FUNCTION: SH3 0x004ba610
void CMisUnitsConfig::SetupGroup(CUnitGroup* group)
{
    for (int i = 0; i < group->m_units.m_size; i++)
        SetupUnit(group->m_units[i]);
    group->CopyWPOnAllUnits();
    // AI-01: while a save loads (mode 3) SetupUnit has already run each unit's controllers once, so the ship
    // commanders shifted their waypoints sideways (cmdr_AIShip::Init) before the copy above replaced them.
    // Ask them to shift the copies (SH3Sim, SIMMSG_AI_RESHIFT 0xA1F7E501; other controllers ignore it).
    if (STAB_FIX(FixAIAfterLoad) && GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 3) {   // SH3A-15
        for (int k = 0; k < group->m_units.m_size; k++) {
            CUnit* u = group->m_units[k];
            if (u != group->m_pLeader && u != m_pPlayerUnit && u->m_pObject) {
                CMessageFinder cb(0xA1F7E501, 0, 0, false);
                utl::FullHSweep::Sweep(u->m_pObject, &cb, 0, 0x1d);
            }
        }
    }
}

// Despawn: destroy the 3D object and clear the references to it; the unit stays in the
// mission and the engine keeps moving it.
// FUNCTION: SH3 0x004ba650
void CMisUnitsConfig::ReleaseUnit(CUnit* unit)
{
    unit->m_bPersistent = false;
    unit->m_bSpawned = true;
    if (unit->m_pObject) {
        if (g_pContactsMgr) {
            sUnitContact* c = g_pContactsMgr->FindContact((CTypeID*)unit);
            if (c)
                c->m_pSubObj = 0;
        }
        CUnitInstance* t = (CUnitInstance*)FindDamageController(unit->m_pObject);
        if (t)
            t->m_unit = 0;
        ShowUnitObject(unit->m_pObject, false, m_bServer);
        sObject* obj = unit->m_pObject;
        obj->parent->RemoveChild(obj, false, true);
        unit->m_pObject = 0;
    }
}

// FUNCTION: SH3 0x004ba6e0
void CMisUnitsConfig::ReleaseGroup(CUnitGroup* group)
{
    for (int i = 0; i < group->m_units.m_size; i++)
        ReleaseUnit(group->m_units[i]);
    group->AutoArrangeGroupUnits();
}
// Created once by the game (g_pSim is set here); owns the mission engine.
// FUNCTION: SH3 0x004ba830
CMisUnitsConfig::CMisUnitsConfig(CGameSim* sim)
    : m_settings(0, false), m_logicMsg(true)
{
    g_pSim = sim;
    m_pSimMan = 0;
    m_pEngine = new CMissionEngine;
    m_pEngine->m_pfnUnitRemoved = OnEngineUnitRemoved;
    m_pPlayerUnit = 0;
    memset(m_pPlayers, 0, sizeof(m_pPlayers));
    m_fLogicTimer = 0;
    m_nRadioReportSteps = 20;
    m_nAirTimer = g_AirStrike.m_nStepsBetweenSessions;   // 0x554c7c
    m_bObjectivesDone = false;
    m_bShowAll = false;
    m_dMinSpawnRadius = 0.0;
    m_bGridReached = false;
    m_bGridDone = false;
    m_pszPatrolArea = 0;
    m_fTimeInGrid = 0;
    m_nReportTime = 0;
    m_nReportDate = 0;
    m_nReports = 0;
    m_nReportsAcked = 0;
    m_nPatrolReports = 0;
    m_nPatrolReportsAcked = 0;
    m_nPatrolTime = 0;
    m_nPatrolDate = 0;
    m_nPatrolAnswer = 0;
    m_unused_58 = 0;
    m_fEnemyOdds = 0;
    m_fFriendlyOdds = 0;
    memset(&g_StartDate, 0, sizeof(g_StartDate));
    m_pRadio = 0;
    m_bServer = true;
}

// FUNCTION: SH3 0x004baa40
// CMisUnitsConfig `scalar deleting destructor' adjustor (ISaveLoad, this-8)

// FUNCTION: SH3 0x004baa50
CMisUnitsConfig::~CMisUnitsConfig()
{
    Reset();
    g_pSim = 0;
    if (m_pEngine)
        DeleteEngine(m_pEngine);
}

// Starts the mission: network ids, mission engine, player settings files and radio messages.
// This machine is the server unless the Multiplayer.Master plugin reports mode 2 or 3 (its own
// two IDs are registered in the server slot's world); the campaign radio messages come from
// Data/Campaigns/Campaign/messages_de.txt or messages_en.txt by the game language.
// FUNCTION: SH3 0x004bac10
void CMisUnitsConfig::Init(unsigned int flags)
{
    char messages[MAX_PATH];
    char playerPath[0x100];
    char path[0x400];
    if (!g_pSim || !g_pSim->m_mission)
        return;
    m_bServer = m_net.m_nServerSlot == m_net.m_nLocalSlot && (STAB_SEL(!GetMultiplayerMaster(), false) || (GetMultiplayerMaster()->GetMode() != 2
             && GetMultiplayerMaster()->GetMode() != 3));   // SH3A-15: no Multiplayer.Master (act not loaded): as single player (the server)
    unsigned char world = MsgNet::GetDefaultIDManager()->SetCrtWorld((unsigned char)m_net.m_nServerSlot);
    {
        MsgNet::SIDNet id = MsgNet::GetDefaultIDManager()->RegisterObject(this);
        m_id = id;
    }
    {
        MsgNet::SIDNet id = MsgNet::GetDefaultIDManager()->RegisterObject(&m_logicMsg);
        m_logicMsg.m_netID = id;
    }
    m_logicMsg.Set_TimeToDispatch(0.0f);
    MsgNet::GetDefaultIDManager()->SetCrtWorld(world);
    m_pEngine->Init(g_pSim->m_mission, flags);
    m_nDate = m_pEngine->m_nDate;
    m_nTime = m_pEngine->m_nTime;
    AssignPlayerSlots();
    CountCrewGrades((int*)&m_nCrewFit, (int*)&m_nCrewWounded, (int*)&m_nCrewLost);
    m_nRadioReportSteps = 20;
    m_nAirTimer = g_AirStrike.m_nStepsBetweenSessions;   // 0x554c7c
    g_StartDate.wYear = (WORD)g_pSim->m_mission->m_nStartYear;
    g_StartDate.wMonth = (WORD)g_pSim->m_mission->m_nStartMonth;
    g_StartDate.wDay = (WORD)g_pSim->m_mission->m_nStartDay;
    g_StartDate.wHour = (WORD)g_pSim->m_mission->m_nStartHour;
    g_StartDate.wMinute = (WORD)g_pSim->m_mission->m_nStartMinute;
    g_StartDate.wSecond = 0;
    g_StartDate.wMilliseconds = 0;
    g_StartDate.wDayOfWeek = 0;
    g_pRadioReports->OnMissionStart(g_pSim);
    m_settings.Empty();
    sprintf(path, "%s/Data/Cfg/PlayerSettings.cfg", GetUserPath());
    m_settings.CreateIniData(path);
    for (int i = 0; i < 32; i++) {
        m_playerSettings[i].Empty();
        if (m_pPlayers[i]) {
            sprintf(playerPath, "%s/Data/Cfg/PlayerSettings%d.cfg", GetUserPath(), GetPlayerSlot(m_pPlayers[i]));
            m_playerSettings[i].CreateIniData(playerPath);
        }
    }
    m_pRadio = new CRadioMessageList;
    switch (GetLanguage(0)) {
    case 1:
        sprintf(messages, "Data/Campaigns/Campaign/messages_de.txt");
        break;
    default:
        sprintf(messages, "Data/Campaigns/Campaign/messages_en.txt");
        break;
    }
    m_pRadio->Load(messages);
    m_pRadio->Seek(m_nDate, m_nTime);
}

// Books a kill: names map, contacts, the killer's tally and (for the player) the objectives.
// A type 100-104 victim's tonnage gets a name-seeded extra of up to 5%.  Kills by the local
// player also go to the radio reports and the patrol's destroyed-units list.
// FUNCTION: SH3 0x004baf60
void CMisUnitsConfig::RegisterKill(CUnit* unit, int tonnage, CUnit* killer, int cause)
{
    unit->m_nFlags |= 1;
    if (unit->m_eType >= 100 && unit->m_eType <= 104)
        tonnage += PseudoRandom(unit->m_pszName, (unsigned int)(tonnage * 0.05f));
    CClassRoster* roster = CSimData::ms_pstSimData->m_roster.FindUnitRoster(unit);
    g_pSim->m_mission->m_destroyedNames.AddUnit(unit->m_pszName, unit->m_pszClass, roster,
                                                                      (EUnitType)unit->m_eType, 0);
    g_pSim->m_mission->m_usedNames.AddUnit(unit->m_pszName, unit->m_pszClass, roster,
                                                               (EUnitType)unit->m_eType, 0);
    g_pContactsMgr->RemoveContact(unit);
    if (!killer)
        return;
    float pos[3];
    pos[0] = (float)unit->m_dX;
    pos[1] = unit->m_fY;
    pos[2] = (float)unit->m_dZ;
    for (int slot = 0; slot < 32; slot++) {
        if (m_pPlayers[slot] == killer) {
            m_playerDestroyed[slot].Add(unit->m_pszName, unit->m_pszClass, tonnage, unit->m_eType, unit->m_nSide,
                                        pos, g_pSim->m_time);
            break;
        }
    }
    if (killer == m_pPlayerUnit) {
        CDestroyedUnit* d = new CDestroyedUnit(unit->m_pszName, unit->m_pszClass, tonnage, unit->m_eType,
                                               unit->m_nSide, pos, g_pSim->m_time);
        ResolveKillEvent(d);
        g_pRadioReports->OnUnitKilled(g_pSim, g_pSim->m_mission, d);
        m_destroyed.Add(d);
    }
}

// Engine callback (server): tell the clients, then the end-of-route check.
// FUNCTION: SH3 0x004bb150
void CMisUnitsConfig::OnWaypointReached(CUnit* unit, int wp)
{
    if (m_bServer) {
        CWPReachedMsg* msg = new CWPReachedMsg(false);
        msg->Init(m_id, unit, wp);
        MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
        CheckLastWaypoint(unit, wp);
    }
}

// AI-02 (FixSunkShipsReturn): a unit booked as sunk (the kill bit of RegisterKill) that the spawner must not
// clone again.  A human player's boat is left to the original code (it is spawned at any distance).
inline bool MisUnitIsSunk(CUnit* unit)
{
    return (unit->m_nFlags & 1) && unit->m_nCommander != 1 && unit->m_nCommander != 2;
}

// AI-02 (FixSunkShipsReturn), server, a group that is about to be spawned: its sunk members are taken out
// first, the way a sinking ship's commander does it (cmdr_AIShip::LeaveFormation / cmdr_AIUnit::Leave: a new
// leader 0x75 when the leader goes, then the detach 0x74), so the create message that follows clones only
// the living ships, here, on a client and in the replay of a save (also in the original game: both messages
// are the original's).  The detached units are loose units with the kill bit, which UpdateUnits skips.  A
// sunk leader hands over to the first living member; when no member is left alive every one is detached and
// RemoveUnitFromGroup deletes the group with the last.  Returns true when the group changed (it may be gone).
// In a normal game no group holds a sunk unit (Leave detaches before it books), so this is a guard only.
bool CMisUnitsConfig::DetachSunkMembers(CUnitGroup* group)
{
    if (!m_bServer)
        return false;
    int k, sunk = 0;
    CUnit* heir = 0;
    for (k = 0; k < group->m_units.m_size; k++) {
        CUnit* u = group->m_units.m_data[k];
        if (MisUnitIsSunk(u) && u->m_pGroup == group)      // (m_pGroup: what DetachFromGroup needs, so every pass makes the group smaller)
            sunk++;
        else if (!heir && u->m_pGroup == group && !MisUnitIsSunk(u))   // (a member that really belongs to this group)
            heir = u;
    }
    if (!sunk)
        return false;
    if (heir && group->m_pLeader && MisUnitIsSunk(group->m_pLeader))
        SetGroupLeader(heir);
    for (k = group->m_units.m_size - 1; k >= 0; k--) {
        CUnit* u = group->m_units.m_data[k];
        if (!MisUnitIsSunk(u) || u->m_pGroup != group)
            continue;
        bool last = group->m_units.m_size == 1;     // the group is deleted with its last unit
        DetachFromGroup(u);
        if (last)
            break;
    }
    return true;
}

// AI-02 (FixSunkShipsReturn): the leave message (the one obj_Hydro::Destroy sends: 0x2DD7AA02, p1 0) to the
// commander of a spawned unit that is booked as sunk.  The commander is the unit record's +0x04 (SH3Sim's
// SimUnitCmdr, Sim/AICmdr.h; set by cmdr_AIUnit::Init, cleared by Leave and by the commander's destructor).
static void ReleaseSunkCommander(CUnit* unit, CUnit* player)
{
    if (unit == player || !unit->m_pObject || !MisUnitIsSunk(unit))
        return;
    sVirtual* cmdr = (sVirtual*)unit->m_lTypeID;
    if (cmdr)
        cmdr->Message(0x2DD7AA02, 0, 0);
}

// AI-02 (FixSunkShipsReturn): the end of an in-mission load (CPageGame::ResetAlpha, after request 0xCB: the
// replay, the .isf and the ConfigObject(0) loop with AI-01's SimAIAfterLoadRefresh are done, no frame has
// run).  "The commander has left" is not in a save, so every ship that is a 3D object has a commander again;
// one that is booked as sunk gets the leave message: cmdr_AIUnit::Leave unlinks the commander and stops the
// ship (OnUnitDestroyed returns at the kill bit: nothing is booked twice; a loose unit has no formation to
// hand over and nothing to detach).  A ship booked on the 60-degree test that is upright again would
// otherwise keep its new commander and steam on.  After Leave the unit record has no commander, so a later
// SimAIAfterLoadRefresh does not restart it.
void CMisUnitsConfig::ReleaseSunkCommanders()
{
    if (!STAB_FIX(FixSunkShipsReturn) || !m_bServer || !g_pSim || !g_pSim->m_mission)
        return;
    int i;
    for (i = g_pSim->m_mission->m_units.m_size - 1; i >= 0; i--)
        if (i < g_pSim->m_mission->m_units.m_size)
            ReleaseSunkCommander(g_pSim->m_mission->m_units.m_data[i], m_pPlayerUnit);
    // (a guard, see DetachSunkMembers: Leave takes such a unit out of its group, which may delete the group)
    for (i = g_pSim->m_mission->m_groups.m_size - 1; i >= 0; i--) {
        if (i >= g_pSim->m_mission->m_groups.m_size)
            continue;
        CUnitGroup* group = g_pSim->m_mission->m_groups.m_data[i];
        for (int k = group->m_units.m_size - 1; k >= 0; k--) {
            if (i >= g_pSim->m_mission->m_groups.m_size || g_pSim->m_mission->m_groups.m_data[i] != group)
                break;
            if (k < group->m_units.m_size)
                ReleaseSunkCommander(group->m_units.m_data[k], m_pPlayerUnit);
        }
    }
    // a booked leader's Leave can disband its group, which makes the other booked members loose units that the
    // first loop did not visit; a commander already released has no pointer left (Leave clears it), so the
    // second pass releases only those
    for (i = g_pSim->m_mission->m_units.m_size - 1; i >= 0; i--)
        if (i < g_pSim->m_mission->m_units.m_size)
            ReleaseSunkCommander(g_pSim->m_mission->m_units.m_data[i], m_pPlayerUnit);
}

// [Debug] AIAfterLoadLog (the diagnostic of AI-01 on x64, 2026-12-20): at the end of an in-mission load, after
// ReleaseSunkCommanders, every unit that is a 3D object: its commander logs its own and its unit's flags (SH3Sim,
// SIMMSG_AI_DIAG, AIAfterLoad.log); a unit without a commander is logged here, appended to the same file.
void CMisUnitsConfig::DiagAfterLoad()
{
    char path[MAX_PATH + 32];
    DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
    char *slash = n && n < MAX_PATH ? strrchr(path, '\\') : 0;
    if (!slash || !g_pSim || !g_pSim->m_mission)
        return;
    strcpy(slash + 1, "communitypatches.ini");
    char v[16];
    GetPrivateProfileStringA("Debug", "AIAfterLoadLog", "", v, sizeof(v), path);
    if (!StabSwitchValue(v, 0))
        return;
    strcpy(slash + 1, "AIAfterLoad.log");
    int index = 0, total = 0, none = 0;
    for (int pass = 0; pass < 2; pass++) {     // 0: the loose units, 1: the groups' members
        int groups = pass ? g_pSim->m_mission->m_groups.m_size : 1;
        for (int gi = 0; gi < groups; gi++) {
            TVector<CUnit*>& list = pass ? g_pSim->m_mission->m_groups.m_data[gi]->m_units : g_pSim->m_mission->m_units;
            for (int i = 0; i < list.m_size; i++) {
                CUnit* unit = list.m_data[i];
                if (!unit->m_pObject)
                    continue;
                total++;
                sVirtual* cmdr = (sVirtual*)unit->m_lTypeID;
                if (cmdr) {
                    cmdr->Message(0xA1F7E502, index++, (uintptr_t)unit);   // SIMMSG_AI_DIAG (Sim/AICmdr.h)
                    continue;
                }
                none++;
                FILE* f = fopen(path, "ab");
                if (f) {
                    fprintf(f, "end of load: NO COMMANDER unit '%s' '%s' record=%p object=%p sunk=%d player=%d\r\n",
                            unit->m_pszClass ? unit->m_pszClass : "?", unit->m_pszName ? unit->m_pszName : "?", unit,
                            unit->m_pObject, (int)(unit->m_nFlags & 1), unit == m_pPlayerUnit);
                    fclose(f);
                }
            }
        }
    }
    FILE* f = fopen(path, "ab");
    if (f) {
        fprintf(f, "end of load: %d 3D units, %d without a commander, mode %d, server %d\r\n", total, none,
                GetMultiplayerMaster() ? GetMultiplayerMaster()->GetMode() : -1, (int)m_bServer);
        fclose(f);
    }
}

// --- AI-03 ([Stability] FixSaveLastAttacker, default 0): a ship's last attacker in the save -----------------
// docs/stability/audit4/KILL_CREDIT.md D1; the entry's format is in LastAttacker.h.  The switch decides only
// whether a save gets the entries; an entry that is in a save is put back whenever [Stability] Enabled=1.
#include "LastAttacker.h"

// The entry: message 0x7e of the save's .isf.  Posted by CMisUnitsConfig::InstantSave (PostLastAttackers) with
// the switch on, one per ship that has an attacker; read back by OnReceive into a list that
// RestoreLastAttackers applies at the end of the load.  Destination 2: the save file only.  The original game
// has no creator for the type and skips the message.  The class is written out (the members of MisNet.h's
// TMisNetMsg / TNetMessage).
class CUnitAttackerISMsg : public CMessage {
public:
    SIDNet m_netID;
    SLastAttackerRec m_rec;
    bool m_bValid;                               // reading: the body was a valid record
    static const char* GetStaticName() { return "CUnitAttackerISMsg"; }
    static MsgNet::TObjectCreator<CUnitAttackerISMsg, LASTATTACKER_NETTYPE> s_creator;
    CUnitAttackerISMsg(bool owned);
    virtual ~CUnitAttackerISMsg();
    static void operator delete(void* p) { EngFree(p); } static void operator delete(void *p, char const *, int) { EngFree(p); }
    virtual unsigned short GetObjectType() { return LASTATTACKER_NETTYPE; }
    virtual SIDNet& GetID() { return m_netID; }
    virtual void* GetInterface(unsigned int iid, unsigned short cls)
    {
        if (iid == 0xef92d140 && cls == 0)
            return static_cast<IMessage*>(this);
        return 0;
    }
    virtual unsigned short GetRole() { return 0; }
    virtual unsigned int GetPhysicalDest() { return 2; }
    virtual void Serialize(CMsgStream* s);
    virtual bool OnReceive(IMessenger* m);
    void Init(SIDNet to, const SLastAttackerRec& rec) { m_To = to; m_rec = rec; m_bValid = true; }
};
MsgNet::TObjectCreator<CUnitAttackerISMsg, LASTATTACKER_NETTYPE> CUnitAttackerISMsg::s_creator;

// the records of the .isf that is being loaded, until RestoreLastAttackers applies them
static SLastAttackerRec* s_pLastAttackers;
static int s_nLastAttackers, s_nLastAttackersCap;

CUnitAttackerISMsg::CUnitAttackerISMsg(bool owned) : CMessage(owned)
{
    m_Flags = 0;
    m_bValid = false;
    memset(&m_rec, 0, sizeof m_rec);
}

// (as ~TNetMessage and ~TMisNetMsg)
CUnitAttackerISMsg::~CUnitAttackerISMsg()
{
    if (m_bStatic && (m_Flags & 0x84))
        MsgNet::GetDefaultMessenger()->CancelMessage(this);
    if (!m_netID.IsNil())
        MsgNet::GetDefaultIDManager()->ReleaseID(m_netID);
}

void CUnitAttackerISMsg::Serialize(CMsgStream* s)
{
    bool ok = LastAttackerMessage(s, m_To.id, m_rec);
    if (!s->writing)
        m_bValid = ok;
}

// Read from a save (the .isf is dispatched by CPageModeB::Run, request 0xCB, while the master's mode is 3).
// Nothing is touched here: the record waits for RestoreLastAttackers.  A message of this type that arrives in
// any other way (it is never sent to the network) is dropped.
bool CUnitAttackerISMsg::OnReceive(IMessenger* m)
{
    if (!StabOn() || !m_bValid)
        return true;
    IMultiplayerSession* master = GetMultiplayerMaster();
    if (!master || master->GetMode() != 3)
        return true;
    if (s_nLastAttackers == s_nLastAttackersCap) {
        int cap = s_nLastAttackersCap ? s_nLastAttackersCap * 2 : 64;
        if (cap > 0x8000)                   // SimData's id manager has 0x8000 ids
            return true;
        SLastAttackerRec* p = (SLastAttackerRec*)realloc(s_pLastAttackers, cap * sizeof(SLastAttackerRec));
        if (!p)
            return true;
        s_pLastAttackers = p;
        s_nLastAttackersCap = cap;
    }
    s_pLastAttackers[s_nLastAttackers++] = m_rec;
    return true;
}

// The mission unit that has this id now (SimData's id manager, as OnUnitDestroyed looks the killer up), 0 when
// the id is free or names something else (a group, an event ...).
static CUnit* LastAttackerUnit(unsigned short id)
{
    if (id == LASTATTACKER_NONE)
        return 0;
    MsgNet::SIDNet sid;
    sid.id = id;
    sid.machine = 0;
    CUnit* unit = (CUnit*)CSimData::ms_pstSimData->m_pIDManager->FindObject(sid);
    return unit && ((CTypeID*)(void*)unit)->GetTypeID() == 0x20001000 ? unit : 0;
}

// The unit's ColisionableObject (SH3Collisions, class 0x3420f55b) seen as OnUnitDestroyed sees it: m_nAttacker.
static ColisionableObject* LastAttackerCtl(CUnit* unit)
{
    return unit && unit->m_pObject ? (ColisionableObject*)utl::FindCtl(unit->m_pObject, COLOBJECT_CLASSID, false) : 0;
}

static void PostLastAttacker(MsgNet::SIDNet to, CUnit* unit, CUnit* player)
{
    if (!unit || (unit->m_nFlags & 1))      // booked: OnUnitDestroyed never reads its attacker again
        return;
    ColisionableObject* ctl = LastAttackerCtl(unit);
    if (!ctl || ctl->m_nAttacker == LASTATTACKER_NONE)
        return;
    CUnit* attacker = LastAttackerUnit(ctl->m_nAttacker);
    SLastAttackerRec rec;
    rec.m_nVictim = unit->m_ID.id;
    rec.m_nAttacker = ctl->m_nAttacker;
    rec.m_nKind = LastAttackerKindOf(ctl->m_nAttacker, player ? player->m_ID.id : LASTATTACKER_NONE,
                                     attacker != 0);
    if (!rec.m_nKind || rec.m_nVictim == LASTATTACKER_NONE)
        return;                             // the attacker is gone: nobody, as in a game that was never loaded
    rec.m_nVictimCheck = LastAttackerCheck(unit->m_pszClass, unit->m_eType);
    rec.m_nAttackerCheck = attacker ? LastAttackerCheck(attacker->m_pszClass, attacker->m_eType) : 0;
    CUnitAttackerISMsg* msg = new CUnitAttackerISMsg(false);
    msg->Init(to, rec);
    MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
}

// Save (CMisUnitsConfig::InstantSave in MisNet.cpp; single player, the switch on): one message per spawned,
// unbooked ship that has an attacker.
void CMisUnitsConfig::PostLastAttackers()
{
    if (!g_pSim || !g_pSim->m_mission
        || !LastAttackerWrites(STAB_FIX(FixSaveLastAttacker), m_bServer, g_pSim->m_mission->m_bMultiplayer))
        return;
    int i;
    for (i = 0; i < g_pSim->m_mission->m_units.m_size; i++)
        PostLastAttacker(m_id, g_pSim->m_mission->m_units.m_data[i], m_pPlayerUnit);
    for (i = 0; i < g_pSim->m_mission->m_groups.m_size; i++) {
        CUnitGroup* group = g_pSim->m_mission->m_groups.m_data[i];
        for (int k = 0; k < group->m_units.m_size; k++)
            if (group->m_units.m_data[k]->m_pGroup == group)    // (a loose unit is the first loop's)
                PostLastAttacker(m_id, group->m_units.m_data[k], m_pPlayerUnit);
    }
}

// Load, before request 0xCB: nothing of an earlier (failed) load is left.
void CMisUnitsConfig::ClearLastAttackers()
{
    s_nLastAttackers = 0;
}

// Load, after request 0xCB (CPageGame::ResetAlpha): the replay and the .isf are done, every object is master
// again and AI-01 has restarted the commanders, but no frame has run, so no commander has looked at its ship
// yet.  Each record's attacker goes back into the ship's ColisionableObject: the player's own boat by what it
// is now, another unit only when its id still names a unit of the same class (LastAttackerResolve).  A ship
// that is booked, has no 3D object, or already has an attacker is left alone.  Single player only.
void CMisUnitsConfig::RestoreLastAttackers()
{
    int n = s_nLastAttackers;
    s_nLastAttackers = 0;
    if (!StabOn() || !g_pSim || !g_pSim->m_mission || g_pSim->m_mission->m_bMultiplayer != 0)
        return;
    unsigned short player = m_pPlayerUnit ? m_pPlayerUnit->m_ID.id : LASTATTACKER_NONE;
    for (int i = 0; i < n; i++) {
        const SLastAttackerRec& rec = s_pLastAttackers[i];
        CUnit* victim = LastAttackerUnit(rec.m_nVictim);
        if (!victim || (victim->m_nFlags & 1))
            continue;
        ColisionableObject* ctl = LastAttackerCtl(victim);
        if (!ctl || ctl->m_nAttacker != LASTATTACKER_NONE)
            continue;
        CUnit* attacker = LastAttackerUnit(rec.m_nAttacker);
        unsigned short id = LastAttackerResolve(rec, LastAttackerCheck(victim->m_pszClass, victim->m_eType), player,
                                                attacker != 0,
                                                attacker ? LastAttackerCheck(attacker->m_pszClass, attacker->m_eType) : 0);
        if (id != LASTATTACKER_NONE)
            ctl->m_nAttacker = id;
    }
}

// Server: despawn every spawned unit / group (by its leader) farther than 36 km from all players.
// FUNCTION: SH3 0x004bb1e0
void CMisUnitsConfig::ReleaseDistantUnits()
{
    if (!m_bServer)
        return;
    int i;
    for (i = 0; i < g_pSim->m_mission->m_units.m_size; i++) {
        CUnit* unit = g_pSim->m_mission->m_units.m_data[i];
        if (unit->m_bPersistent && DistanceToPlayer(unit) > 36000.0) {
            CRemove3DInstMsg* msg = new CRemove3DInstMsg(false);
            msg->Init(m_id, unit);
            MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
            ReleaseUnit(unit);
        }
    }
    for (i = 0; i < g_pSim->m_mission->m_groups.m_size; i++) {
        CUnitGroup* group = g_pSim->m_mission->m_groups.m_data[i];
        CUnit* leader = group->m_pLeader;
        if (leader && leader->m_bPersistent && DistanceToPlayer(leader) > 36000.0) {
            CRemove3DInstMsg* msg = new CRemove3DInstMsg(false);
            msg->Init(m_id, group->m_pLeader);
            MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
            for (int k = 0; k < group->m_units.m_size; k++)
                ReleaseUnit(group->m_units.m_data[k]);
            group->AutoArrangeGroupUnits();
        }
    }
}

// Spawn the units inside their time window that are closer than 34 km to a player and farther
// than the minimum spawn radius m_dMinSpawnRadius (console "minspawnradius"); player boats always.  The
// distance tests of loose units and groups are written differently (inclusive bounds for groups).
// force: also on a client, without the network message (used at mission start, presumably).
// FUNCTION: SH3 0x004bb3b0
void CMisUnitsConfig::SpawnUnits(bool force)
{
    if (!m_bServer && !force)
        return;
    int i;
    for (i = 0; i < g_pSim->m_mission->m_units.m_size; i++) {
        CUnit* unit = g_pSim->m_mission->m_units.m_data[i];
        if (unit->m_bPersistent || !IsInTimeWindow(unit))
            continue;
        bool human = false;
        if (unit->m_nCommander == 1 || unit->m_nCommander == 2)
            human = true;
        if (STAB_FIX(FixSunkShipsReturn) && !force && MisUnitIsSunk(unit))   // AI-02: a sunk unit is not cloned again (the server's decision only: no 0x72 for it)
            continue;
        double d = DistanceToPlayer(unit);
        if ((d < 34000.0 && d > m_dMinSpawnRadius) || human) {
            if (!force) {
                CCreate3DInstMsg* msg = new CCreate3DInstMsg(false);
                msg->Init(m_id, unit);
                MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
            }
            SetupUnit(unit);
        }
    }
    for (i = 0; i < g_pSim->m_mission->m_groups.m_size; i++) {
        CUnitGroup* group = g_pSim->m_mission->m_groups.m_data[i];
        CUnit* leader = group->m_pLeader;
        if (!leader || leader->m_bPersistent || !IsInTimeWindow(leader))
            continue;
        double d = DistanceToPlayer(leader);
        if (!(d > 34000.0) && !(d < m_dMinSpawnRadius)) {
            if (STAB_FIX(FixSunkShipsReturn) && !force && DetachSunkMembers(group)) {   // AI-02: look at this index again (the group without its sunk units, or the next group)
                i--;
                continue;
            }
            if (!force) {
                CCreate3DInstMsg* msg = new CCreate3DInstMsg(false);
                msg->Init(m_id, group->m_pLeader);
                MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
            }
            SetupGroup(group);
        }
    }
}

// FUNCTION: SH3 0x004bb630
void CMisUnitsConfig::DisbandGroup(CUnitGroup* group)
{
    if (group && m_bServer) {
        CDisbandGroupMsg* msg = new CDisbandGroupMsg(false);
        msg->Init(m_id, group);
        MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
        RemoveGroup(group);
    }
}

// FUNCTION: SH3 0x004bb6a0
void CMisUnitsConfig::DetachFromGroup(CUnit* unit)
{
    if (unit && unit->m_pGroup && m_bServer) {
        CDetachFromGroupMsg* msg = new CDetachFromGroupMsg(false);
        ((CCreate3DInstMsg*)msg)->Init(m_id, unit);     // Init folded with 0x4c4af0
        MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
        RemoveUnitFromGroup(unit, unit->m_pGroup);
    }
}

// FUNCTION: SH3 0x004bb720
// CMisUnitsConfig `scalar deleting destructor'

// Engine callback when a unit is sunk/destroyed: tonnage from its platform, the killer from the
// net ID kept by the killer object's controller 0x3420f55b; broadcast and booked (RegisterKill).
// FUNCTION: SH3 0x004bb740
void CMisUnitsConfig::OnUnitDestroyed(CUnit* unit, sObject* killer, int cause)
{
    if (unit->m_nFlags & 1)
        return;
    int tonnage = (int)CSimData::ms_pstSimData->m_platforms.FindPlatform(unit)->m_fDisplacement;
    ColisionableObject* ctl = (ColisionableObject*)utl::FindCtl(killer, COLOBJECT_CLASSID, false);
    if (!ctl)
        return;
    MsgNet::SIDNet sid;
    sid.id = ctl->m_nAttacker;
    sid.machine = 0;
    CUnitDestroyedMsg* msg = new CUnitDestroyedMsg(false);
    msg->Init(m_id, unit, sid, cause, tonnage);
    MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
    CUnit* killerUnit = 0;
    if (!sid.IsNil())
        killerUnit = (CUnit*)CSimData::ms_pstSimData->m_pIDManager->FindObject(sid);
    RegisterKill(unit, tonnage, killerUnit, cause);
}

// Per-step unit housekeeping: random groups, despawning, spawning (server only).
// FUNCTION: SH3 0x004bb850
void CMisUnitsConfig::UpdateUnits()
{
    SpawnRandomGroups();
    ReleaseDistantUnits();
    if (!m_bServer)
        return;
    int i;
    for (i = 0; i < g_pSim->m_mission->m_units.m_size; i++) {
        CUnit* unit = g_pSim->m_mission->m_units.m_data[i];
        if (unit->m_bPersistent || !IsInTimeWindow(unit))
            continue;
        bool human = false;
        if (unit->m_nCommander == 1 || unit->m_nCommander == 2)
            human = true;
        CP_MISUNITS_MARKER(i, unit, m_pPlayerUnit)     // (before the distance: no call while d is live, docs/stability/FLOAT_RESTORE.md)
        if (STAB_FIX(FixSunkShipsReturn) && MisUnitIsSunk(unit))   // AI-02: a sunk unit is not cloned again (the server's decision only: no 0x72 for it); behind H.sie's marker hook, which must see every unit (it ends its pass at index 0; audit4)
            continue;
        double d = DistanceToPlayer(unit);      // (DistanceToPlayer only reads)
        if ((d < 34000.0 && d > m_dMinSpawnRadius) || human) {
            CCreate3DInstMsg* msg = new CCreate3DInstMsg(false);
            msg->Init(m_id, unit);
            MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
            SetupUnit(unit);
        }
    }
    for (i = 0; i < g_pSim->m_mission->m_groups.m_size; i++) {
        CUnitGroup* group = g_pSim->m_mission->m_groups.m_data[i];
        CUnit* leader = group->m_pLeader;
        if (!leader || leader->m_bPersistent || !IsInTimeWindow(leader))
            continue;
        double d = DistanceToPlayer(leader);
        if (!(d > 34000.0) && !(d < m_dMinSpawnRadius)) {
            if (STAB_FIX(FixSunkShipsReturn) && DetachSunkMembers(group)) {   // AI-02: look at this index again (the group without its sunk units, or the next group)
                i--;
                continue;
            }
            CCreate3DInstMsg* msg = new CCreate3DInstMsg(false);
            msg->Init(m_id, group->m_pLeader);
            MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
            SetupGroup(group);
        }
    }
}

// One step of the mission logic: evolves the mission engine and runs all the mission rules
// with the same random seed, so that every machine computes the same result.
// Order: engine Evolve (sim flag 0x1000), then (sim flag 0x2000) objectives/triggers/events or,
// in a patrol (CMission+0x08), the patrol orders; campaign radio messages; units; air strikes;
// radio contact reports; the radio report display.  The seed is re-applied before each block.
// FUNCTION: SH3 0x004bbac0
void CMisUnitsConfig::ApplyLogicUpdate(float dt)
{
    unsigned int seed = Random32();
    Random32();
    if (g_pSim)
        g_pSim->m_timer->Update(g_pSim->m_timer->m_running | 0x1000);
    if (m_pEngine) {
        m_pEngine->m_nSeed = seed;
        m_pEngine->Evolve(dt);
    }
    if (g_pSim)
        g_pSim->m_timer->Update(g_pSim->m_timer->m_running & ~0x1000);
    m_nDate = m_pEngine->m_nDate;
    m_nTime = m_pEngine->m_nTime;
    if (g_pSim)
        g_pSim->m_timer->Update(g_pSim->m_timer->m_running | 0x2000);
    RandomSeed(seed);
    if (!g_pSim->m_mission->m_nMissionDataType) {
        UpdateObjectives();
        UpdateTriggers();
        ResolveEventTriggers();
        UpdateEvents();
    } else {
        UpdatePatrolOrders();
    }
    m_pRadio->Update((intptr_t)g_pSim, (intptr_t)&m_log2, m_nDate, m_nTime);
    if (AreObjectivesComplete() && !m_bObjectivesDone) {
        m_bObjectivesDone = true;
        if (g_pSim->m_mission->m_objectives.m_size > 0)
            AddOrdersLogEntry(g_pSim);
    }
    RandomSeed(seed);
    UpdateUnits();
    RandomSeed(seed);
    UpdateAirStrikeOdds();
    UpdateAirStrikes();
    RandomSeed(seed);
    if (m_bShowAll)
        ReportContacts();
    UpdateRadioReports(dt);
    RandomSeed(seed);
    g_pRadioReports->Update(g_pSim);
    if (g_pSim)
        g_pSim->m_timer->Update(g_pSim->m_timer->m_running & ~0x2000);
}

// Sends the periodic logic update every 91 seconds of game time (server only).  The message
// carries a fresh random tick; clients run ApplyLogicUpdate when it arrives (MisNet.cpp).
// FUNCTION: SH3 0x004bbc70
void CMisUnitsConfig::UpdateLogic(float dt)
{
    m_fLogicTimer += dt;
    while (m_fLogicTimer >= 91.0f) {
        m_fLogicTimer -= 91.0f;
        if (m_bServer) {
            m_logicMsg.m_To = m_id;
            m_logicMsg.m_nTick = Random32();
            MsgNet::GetDefaultMessenger()->Post(&m_logicMsg, 0, 0);
            ApplyLogicUpdate(91.0f);
        }
    }
}

// CSonarStation: the player's deck gun and AA gun as driven from the gun sight (sub-object
// 0x387fddf8 of the boat) and the weapon stations controller (0x3b180ecd).  Guns are found by
// flag (8 deck gun, 4 AA gun) among the ten stations.
// FUNCTION: SH3 0x004bbd20
CSonarStation::CSonarStation(sRuntimeInstance* boat)
{
    m_pSonar = (SonarCtl*)boat->FindSubObjectByID(0, 0x387fddf8, 0);
    m_pSensors = (CSensorsCtl*)((sRuntimeInstance*)((sObject*)boat)->renderControllers)->FindByID(0, 0x3b180ecd, 3);
    m_nHydrophone = -1;
    m_nSonar = -1;
    m_bActive = false;
    m_pTarget = 0;
    m_pContact = 0;
    m_pReportContact = 0;
    m_nClass = 0;
    m_fTurn = 0.0f;
    m_fSweepPeriod = 0.0f;
    m_fHydrophoneVolume = 1.0f;
}

// FUNCTION: SH3 0x004bbd80
bool CSonarStation::IsActive()
{
    return m_bActive;
}

// Active: the deck gun runs in mode 0 at a third of its normal rate value; inactive: mode 3, normal rate.
// FUNCTION: SH3 0x004bbd90
void CSonarStation::SetActive(bool active)
{
    m_bActive = active;
    CSensorData* g = GetSensor(m_nHydrophone);
    if (g) {
        int mode = 0;
        g->m_fSweepPeriod = m_fSweepPeriod * 0.33333334f;
        if (!m_bActive) {
            mode = 3;
            g->m_fSweepPeriod = m_fSweepPeriod;
        }
        g->SetFlags(mode);
    }
}

// FUNCTION: SH3 0x004bbdf0
float CSonarStation::GetHydrophoneBearing(bool* busy)
{
    *busy = false;
    CSensorData* g = GetSensor(m_nHydrophone);
    if (!g)
        return 0.0f;
    *busy = g->m_nFlags & 1;
    return g->GetAngle();
}

// FUNCTION: SH3 0x004bbe40
void CSonarStation::SetHydrophoneTarget(float cmd)
{
    CSensorData* g = GetSensor(m_nHydrophone);
    if (g)
        g->SetTarget(cmd);
}

// FUNCTION: SH3 0x004bbe70
void CSonarStation::SetHydrophoneTurn(float e)
{
    m_fTurn = e;
}

// FUNCTION: SH3 0x004bbe80
void CSonarStation::TurnHydrophone(float arg)
{
    CSensorData* g = GetSensor(m_nHydrophone);
    if (g && m_pSonar) {
        m_pSonar->Turn(g->GetAngle(), false);
        if (m_fTurn != 0.0f && !(g->m_nFlags & 1))
            g->Rotate(m_fTurn > 0.0f ? 0 : 1, arg);
        m_fTurn = 0.0f;
    }
}

// Cycle the assumed target class: 0 unknown, 1 submarine (types 100-104), 2 surface ship (0-13).
// FUNCTION: SH3 0x004bbf10
void CSonarStation::NextClass()
{
    if (++m_nClass == 3)
        m_nClass = 0;
}

// Report the target in the sight as a contact (sensor kind 8) to the contacts manager.
// FUNCTION: SH3 0x004bbf30
void CSonarStation::ReportTarget()
{
    if (!m_pTarget)
        return;
    unsigned long now = SecondsBetween(&g_StartDate, &g_pSim->m_time);
    int type = -1;
    int side;
    if (m_pContact) {
        side = m_pContact->m_side;
        type = m_pContact->m_type;
    } else {
        side = m_pTarget->m_nSide;
        switch (m_nClass) {
        case 0: type = -1; break;
        case 1: type = 100; break;
        case 2: type = 0; break;
        }
    }
    sController* sensor = utl::FindCtl(m_pTarget->m_pObject, 0x2dd99997, true);
    if (sensor) {
        CUnit* t = m_pTarget;
        m_pContact = g_pContactsMgr->UpdateContact((CTypeID*)t, now, t, ((unit_Ship*)sensor)->m_vV, t->m_fHeading,
                                                   GetSpeedKnots((unit_Ship*)sensor), 8, type, side, 1);
    }
}

// FUNCTION: SH3 0x004bc000
int CSonarStation::IsHydrophoneDamaged()
{
    if (m_nHydrophone != -1 && m_pSensors->m_fDamage[m_nHydrophone] == 0.0f)
        return 0;
    return 1;
}

// FUNCTION: SH3 0x004bc030
bool CSonarStation::IsSonarOn()
{
    return m_nSonar >= 0 && m_nSonar < 10 && m_pSensors->m_bSensorActive[m_nSonar];

}

// FUNCTION: SH3 0x004bc060
bool CSonarStation::IsHydrophoneOn()
{ CP_MISUNITS_HYDRO_SENSOR(m_nHydrophone)
    return m_nHydrophone >= 0 && m_nHydrophone < 10 && m_pSensors->m_bSensorActive[m_nHydrophone];

}

// FUNCTION: SH3 0x004bc090
void CSonarStation::FindSensors()
{
    m_fHydrophoneVolume = 0.9f;
    SetActive(false);
    for (int i = 0; i < 10; i++) {
        CSensorData* g = GetSensor(i);
        if (!g)
            continue;
        if (m_nHydrophone == -1 && (g->m_nSensorType & 8))
            m_nHydrophone = i;
        if (m_nSonar == -1 && (g->m_nSensorType & 4))
            m_nSonar = i;
    }
    if (m_nHydrophone != -1) {
        CSensorData* g = GetSensor(m_nHydrophone);
        if (g)
            m_fSweepPeriod = g->m_fSweepPeriod;
    }
    m_pReportContact = 0;
}

// While the deck gun is manned, refresh the contacts of everything the sight sees and follow
// the sight's locked target; a new target resets the class guess from its contact type.
// FUNCTION: SH3 0x004bc120
void CSonarStation::UpdateTarget()
{
    m_pSonar->m_bOn = IsHydrophoneOn();
    CUnit* locked = 0;
    m_pContact = 0;
    if (!m_bActive || !m_pSonar || !m_pSonar->GetTargets() || !g_pContactsMgr)
        return;
    if (m_pSonar->m_bOn) {
        unsigned long now = SecondsBetween(&g_StartDate, &g_pSim->m_time);
        SonarTarget* best = m_pSonar->m_pBest;
        // MIS-79: m_pBest is reset only by SonarCtl::Action; a target freed later in the same frame (a ship
        // starting to sink, the 30 s removal, an effect ending) was read here.  A live one is in the list
        // (~SonarTarget unlinks itself).
        STAB_DO(bool live = false; for (sAutoList* q = m_pSonar->GetTargets(); q; q = q->next) if ((SonarTarget*)((CListLink*)q)->m_pOwner == best) { live = true; break; } if (!live) best = 0)
        for (sAutoList* n = m_pSonar->GetTargets(); n; n = n->next) {
            sObject* h = (sObject*)((SonarTarget*)((CListLink*)n)->m_pOwner)->target;
            CUnitInstance* obj = (CUnitInstance*)h->subObjects->FindByID(0xa667529f, 0x7c5c6cff, 0);
            sUnitContact* c = obj ? g_pContactsMgr->FindContact((CTypeID*)obj->m_unit) : 0;
            if (best && obj
                && best->target == obj->m_unit->m_pObject) {
                locked = obj->m_unit;
                m_pContact = c;
            }
            if (c)
                g_pContactsMgr->UpdateContact((CTypeID*)obj->m_unit, now, obj->m_unit, c->m_samples[0].m_dir, c->m_samples[0].m_fHeading,
                                              c->m_samples[0].m_fSpeed, 8, c->m_type, c->m_side, 1);
        }
    }
    if (locked != m_pTarget) {
        m_nClass = 0;
        if (m_pContact) {
            if (m_pContact->m_type >= 100 && m_pContact->m_type <= 104)
                m_nClass = 1;
            if (m_pContact->m_type >= 0 && m_pContact->m_type <= 13)
                m_nClass = 2;
        }
    }
    m_pTarget = locked;
}

// FUNCTION: SH3 0x004bc2b0
void CSonarStation::Update(float arg)
{
    if (m_nHydrophone == -1) {
        if (m_pSensors)
            FindSensors();
        return;
    }
    UpdateTarget();
    TurnHydrophone(arg);
}
