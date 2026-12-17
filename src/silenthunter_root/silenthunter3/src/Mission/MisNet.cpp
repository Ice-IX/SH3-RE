// MisNet.cpp -- multiplayer replication of mission logic (MessageNet messages).
// Template-generated members (creator factories, scalar deleting destructors, the
// TNetMessage destructors and the `this`-adjusting thunks) have no source line of their own.
#include "MisNet.h"
#include "MisUnitsHelpers.h"   // MisUnitsConfig.h and its helpers
// FUNCTION: SH3 0x004c4d80 -- a 1-byte `ret` (folded body)
// SimData keeps its own id manager for units and groups.

inline CTypeID* FindSimObject(SIDNet id)
{
    return (CTypeID*)CSimData::ms_pstSimData->m_pIDManager->FindObject(id);
}

enum {
    SIMTYPE_UNIT = 0x20001000,
    SIMTYPE_GROUP = 0x20001001,
    SIMTYPE_EVENT = 0x20001102,
};

MsgNet::TObjectCreator<CUpdateLogicMsg, 0x6f> CUpdateLogicMsg::s_creator;
MsgNet::TObjectCreator<CCreateRndGrpInstMsg, 0x70> CCreateRndGrpInstMsg::s_creator;
MsgNet::TObjectCreator<CRemove3DInstMsg, 0x71> CRemove3DInstMsg::s_creator;
MsgNet::TObjectCreator<CCreate3DInstMsg, 0x72> CCreate3DInstMsg::s_creator;
MsgNet::TObjectCreator<CDisbandGroupMsg, 0x73> CDisbandGroupMsg::s_creator;
MsgNet::TObjectCreator<CDetachFromGroupMsg, 0x74> CDetachFromGroupMsg::s_creator;
MsgNet::TObjectCreator<CSetGroupLeaderMsg, 0x75> CSetGroupLeaderMsg::s_creator;
MsgNet::TObjectCreator<CWPReachedMsg, 0x76> CWPReachedMsg::s_creator;
MsgNet::TObjectCreator<CUnitDestroyedMsg, 0x77> CUnitDestroyedMsg::s_creator;
MsgNet::TObjectCreator<CLocationReachedMsg, 0x78> CLocationReachedMsg::s_creator;
MsgNet::TObjectCreator<CCreateAirStrikeMsg, 0x79> CCreateAirStrikeMsg::s_creator;
MsgNet::TObjectCreator<CMissLogicSaveMsg, 0x7a> CMissLogicSaveMsg::s_creator;
MsgNet::TObjectCreator<CUnitsReportTimeISMsg, 0x7b> CUnitsReportTimeISMsg::s_creator;
MsgNet::TObjectCreator<CEventsStateISMsg, 0x7c> CEventsStateISMsg::s_creator;
MsgNet::TObjectCreator<C3DUnitsDataMsg, 0x7d> C3DUnitsDataMsg::s_creator;
#include "../Stability/Stability.h"     // ---------------------------------------------------------------------------
// CMisUnitsConfig members placed in this TU

// FUNCTION: SH3 0x004c4c00
void* CMisUnitsConfig::GetInterface(unsigned int iid, unsigned short cls)
{
    if (iid == 0xdc4d7b64)
        return static_cast<MsgNet::ISaveLoad*>(this);
    return 0;
}

// FUNCTION: SH3 0x004c4c20
void CMisUnitsConfig::ConfigObject(unsigned int cfg)
{
    switch (cfg) {
    case 0:
        m_bServer = true;
        break;
    case 1:
        m_bServer = false;
        break;
    }
}

// FUNCTION: SH3 0x004c4ab0
void CCreateRndGrpInstMsg::Init(SIDNet to, CRandomUnitGroup* group, CRandomUnitGroupInst* inst, int count)
{
    m_To = to;
    m_group = group->m_ID;
    m_inst = inst->m_ID;
    m_count = count;
}

// FUNCTION: SH3 0x004c4af0
void CCreate3DInstMsg::Init(SIDNet to, CUnit* unit)
{
    m_To = to;
    m_obj = unit->m_ID;
}

// FUNCTION: SH3 0x004c4b20
void CDisbandGroupMsg::Init(SIDNet to, CUnitGroup* group)
{
    m_To = to;
    m_group = group->m_ID;
}

// FUNCTION: SH3 0x004c4b50
void CWPReachedMsg::Init(SIDNet to, CUnit* unit, int wp)
{
    m_To = to;
    m_unit = unit->m_ID;
    m_nWaypoint = wp;
}

// FUNCTION: SH3 0x004c4b80
void CUnitDestroyedMsg::Init(SIDNet to, CUnit* unit, SIDNet killer, int cause, int tonnage)
{
    m_To = to;
    m_unit = unit->m_ID;
    m_killer = killer;
    m_nCause = cause;
    m_nTonnage = tonnage;
}

// FUNCTION: SH3 0x004c4bd0
void CLocationReachedMsg::Init(SIDNet to, SIDNet unit)
{
    m_To = to;
    m_unit = unit;
}
// FUNCTION: SH3 0x004c4c90 -- byte-swaps a 64-bit value into out (network order)
void __cdecl NetSwap64(unsigned __int64 v, unsigned char* out)
{

    out[0] = ((unsigned char*)&v)[7];
    out[1] = ((unsigned char*)&v)[6];
    out[2] = ((unsigned char*)&v)[5];
    out[3] = ((unsigned char*)&v)[4];
    out[4] = ((unsigned char*)&v)[3];
    out[5] = ((unsigned char*)&v)[2];
    out[6] = ((unsigned char*)&v)[1];
    out[7] = ((unsigned char*)&v)[0];
}
// FUNCTION: SH3 0x004c5690
void CUpdateLogicMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->SerializeInt(m_nTick);
}

// FUNCTION: SH3 0x004c56d0
void CCreateRndGrpInstMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_group);
    ar->Serialize(&m_inst);
    ar->SerializeInt(m_count);
}

// FUNCTION: SH3 0x004c5720
void CCreate3DInstMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_obj);
}

// Identical code, folded with 0x4c5720 by the linker.
void CDisbandGroupMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_group);
}

void CDetachFromGroupMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_unit);
}

void CSetGroupLeaderMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_unit);
}

void CLocationReachedMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_unit);
}

// FUNCTION: SH3 0x004c5750
void CCreateAirStrikeMsg::Init(SIDNet to, CUnit* base, int planes, int type, CUnit* target,
                               int side, CEarthCoords from, CEarthCoords dest)
{
    m_To = to;
    m_base = base->m_ID;
    m_nPlanes = planes;
    m_nType = type;
    m_target = target->m_ID;
    m_nSide = side;
    m_from = from;
    m_to = dest;
}

// FUNCTION: SH3 0x004c57e0
bool CMissLogicSaveMsg::OnReceive(IMessenger* m)
{
    char file[512];
    char base[512];
    SIDNet id = m_To;
    CMisUnitsConfig* logic = (CMisUnitsConfig*)MsgNet::GetDefaultIDManager()->FindObject(id); STAB_DO(if (!logic) return true)   // MIS-26
    logic->m_bObjectivesDone = m_bObjectivesDone;
    logic->m_bGridReached = m_bGridReached;
    logic->m_bGridDone = m_bGridDone;
    logic->m_fTimeInGrid = m_fTimeInGrid;
    logic->m_fLogicTimer = m_fLogicTimer;
    logic->m_nRadioReportSteps = m_nRadioReportSteps;
    logic->m_dMinSpawnRadius = m_dMinSpawnRadius;
    logic->m_nReportTime = m_nReportTime;
    logic->m_nReportDate = m_nReportDate;
    logic->m_nReports = m_nReports;
    logic->m_nReportsAcked = m_nReportsAcked;
    logic->m_nPatrolReports = m_nPatrolReports;
    logic->m_nPatrolReportsAcked = m_nPatrolReportsAcked;
    logic->m_nPatrolTime = m_nPatrolTime;
    logic->m_nPatrolDate = m_nPatrolDate;
    logic->m_nPatrolAnswer = m_nPatrolAnswer;
    logic->m_unused_58 = m_unused_58;
    logic->m_fEnemyOdds = m_fEnemyOdds;
    logic->m_fFriendlyOdds = m_fFriendlyOdds;
    sprintf(base, "%s\\%s", GetSaveLoadPath(), GetSaveLoadFile());
    sprintf(file, "%s.rms", base);
    logic->m_log1.Clear();
    logic->m_log1.Load(file, true);
    sprintf(file, "%s.rmr", base);
    logic->m_log2.Clear();
    logic->m_log2.Load(file, true);
    sprintf(file, "%s.clg", base);
    logic->m_log0.Clear();
    logic->m_log0.Load(file, true);
    sprintf(file, "%s.crp", base);
    logic->m_log3.Clear();
    logic->m_log3.Load(file, true);
    return true;
}

// FUNCTION: SH3 0x004c5970
bool CMissLogicSaveMsg::OnSend(IMessenger* m)
{
    char file[512];
    char base[512];
    SIDNet id = m_To;
    CMisUnitsConfig* logic = (CMisUnitsConfig*)MsgNet::GetDefaultIDManager()->FindObject(id); STAB_DO(if (!logic) return true)   // MIS-26 (the result is not used by the messenger)
    m_bObjectivesDone = logic->m_bObjectivesDone;
    m_bGridReached = logic->m_bGridReached;
    m_bGridDone = logic->m_bGridDone;
    m_fTimeInGrid = logic->m_fTimeInGrid;
    m_fLogicTimer = logic->m_fLogicTimer;
    m_nRadioReportSteps = logic->m_nRadioReportSteps;
    m_dMinSpawnRadius = logic->m_dMinSpawnRadius;
    m_nReportTime = logic->m_nReportTime;
    m_nReportDate = logic->m_nReportDate;
    m_nReports = logic->m_nReports;
    m_nReportsAcked = logic->m_nReportsAcked;
    m_nPatrolReports = logic->m_nPatrolReports;
    m_nPatrolReportsAcked = logic->m_nPatrolReportsAcked;
    m_nPatrolTime = logic->m_nPatrolTime;
    m_nPatrolDate = logic->m_nPatrolDate;
    m_nPatrolAnswer = logic->m_nPatrolAnswer;
    m_unused_58 = logic->m_unused_58;
    m_fEnemyOdds = logic->m_fEnemyOdds;
    m_fFriendlyOdds = logic->m_fFriendlyOdds;
    sprintf(base, "%s\\%s", GetSaveLoadPath(), GetSaveLoadFile());
    sprintf(file, "%s.rms", base);
    logic->m_log1.Save(file);
    sprintf(file, "%s.rmr", base);
    logic->m_log2.Save(file);
    sprintf(file, "%s.clg", base);
    logic->m_log0.Save(file);
    sprintf(file, "%s.crp", base);
    logic->m_log3.Save(file);
    return true;
}

// FUNCTION: SH3 0x004c5ae0
bool CUnitsReportTimeISMsg::OnReceive(IMessenger* m)
{
    CTypeID* obj = FindSimObject(m_unit); STAB_DO(if (!obj) return true)   // MIS-26: unknown ID: the message is consumed
    switch (obj->GetTypeID()) {
    case SIMTYPE_EVENT:
        ((CRandomUnitGroupInst*)obj)->m_dReportTimer = m_dReportTime;
        break;
    case SIMTYPE_GROUP:
        ((CUnitGroup*)obj)->SetSecondsUntilReport(m_dReportTime);   // SimData's own class
        break;
    case SIMTYPE_UNIT:
        ((CUnit*)obj)->m_dReportTimer = m_dReportTime;
        break;
    }
    return true;
}

// FUNCTION: SH3 0x004c5b50
bool CEventsStateISMsg::OnReceive(IMessenger* m)
{
    CEvent* ev = (CEvent*)FindSimObject(m_event); STAB_DO(if (!ev) return true)   // MIS-26
    ev->m_bFired = m_bFired;
    ev->m_bDone = m_bDone;
    return true;
}

// FUNCTION: SH3 0x004c5b80
bool C3DUnitsDataMsg::OnReceive(IMessenger* m)
{
    CTypeID* obj = FindSimObject(m_unit); STAB_DO(if (!obj) return true)   // MIS-26
    switch (obj->GetTypeID()) {
    case SIMTYPE_GROUP:
        STAB_DO(if (!((CUnitGroup*)obj)->m_pLeader) break) ((CUnitGroup*)obj)->m_pLeader->m_nCurWaypoint = m_data;   // MIS-26/MIS-08: leaderless group
        break;
    case SIMTYPE_UNIT:
        ((CUnit*)obj)->m_nCurWaypoint = m_data;
        break;
    }
    return true;
}

// Shows the 3D object of a freshly created unit; the machine owning the unit simulates it.
// FUNCTION: SH3 0x004c5bd0
int CMisUnitsConfig::OnUnitSpawned(CUnit* unit, sObject* obj)
{
    bool local;
    if ((unit->m_nCommander == 1 || unit->m_nCommander == 0 && m_net.m_nServerSlot == m_net.m_nLocalSlot)
        && (STAB_SEL(!GetMultiplayerMaster(), false) || (GetMultiplayerMaster()->GetMode() != 2 && GetMultiplayerMaster()->GetMode() != 3)))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player (local)
        local = true;
    else
        local = false;
    unsigned char world;
    if (unit->m_nCommander == 0)
        world = g_pSim->m_idManager->SetCrtWorld((unsigned char)m_net.m_nServerSlot);
    else
        world = g_pSim->m_idManager->SetCrtWorld((unsigned char)unit->m_nPlayer);
    ShowUnitObject(obj, true, local);
    g_pSim->m_idManager->SetCrtWorld(world);
    return 1;
}

// FUNCTION: SH3 0x004c6680
CUpdateLogicMsg::CUpdateLogicMsg(bool owned) : Base(owned)
{
    m_Flags = 0x104;
}

// FUNCTION: SH3 0x004c66c0
CCreateRndGrpInstMsg::CCreateRndGrpInstMsg(bool owned) : Base(owned)
{
    m_group.machine = 0;
    m_inst.machine = 0;
    m_Flags = 0x100;
}

// FUNCTION: SH3 0x004c6760
CRemove3DInstMsg::CRemove3DInstMsg(bool owned) : Base(owned)
{
    m_inst.machine = 0;
    m_Flags = 0x100;
}

// FUNCTION: SH3 0x004c6820
void CRemove3DInstMsg::Init(SIDNet to, CUnit* inst)
{
    m_To = to;
    m_inst = inst->m_ID;
    m_fHeading = inst->m_fHeading;
    m_fSpeed = inst->m_fSpeed;
    m_nWaypoint = inst->m_nCurWaypoint;
    CEarthCoords pos(*inst);
    m_pos.m_lTypeID = pos.m_lTypeID;
    m_pos.m_dX = pos.m_dX;
    m_pos.m_dZ = pos.m_dZ;
    m_pos.m_fY = pos.m_fY;
}

// FUNCTION: SH3 0x004c6880
void CRemove3DInstMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_inst);
    ar->SerializeDouble(m_pos.m_dX);
    ar->SerializeDouble(m_pos.m_dZ);
    ar->SerializeFloat(m_pos.m_fY);
    ar->SerializeInt(m_headingBits);
    ar->SerializeInt(m_speedBits);
    ar->SerializeInt(m_nWaypoint);
}

// FUNCTION: SH3 0x004c6960
CCreate3DInstMsg::CCreate3DInstMsg(bool owned) : Base(owned)
{
    m_Flags = 0x100;
    m_obj.machine = 0;
}

// FUNCTION: SH3 0x004c69f0
CDisbandGroupMsg::CDisbandGroupMsg(bool owned) : Base(owned)
{
    m_Flags = 0x100;
    m_group.machine = 0;
}

// FUNCTION: SH3 0x004c6a80
CDetachFromGroupMsg::CDetachFromGroupMsg(bool owned) : Base(owned)
{
    m_Flags = 0x100;
    m_unit.machine = 0;
}

// FUNCTION: SH3 0x004c6b10
CWPReachedMsg::CWPReachedMsg(bool owned) : Base(owned)
{
    m_Flags = 0x100;
    m_unit.machine = 0;
}

// FUNCTION: SH3 0x004c6ba0
CSetGroupLeaderMsg::CSetGroupLeaderMsg(bool owned) : Base(owned)
{
    m_Flags = 0x100;
    m_unit.machine = 0;
}

// FUNCTION: SH3 0x004c6c30
CUnitDestroyedMsg::CUnitDestroyedMsg(bool owned) : Base(owned)
{
    m_unit.machine = 0;
    m_killer.machine = 0;
    m_Flags = 0x100;
}

// FUNCTION: SH3 0x004c6cd0
void CUnitDestroyedMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_unit);
    ar->Serialize(&m_killer);
    ar->SerializeInt(m_nCause);
    ar->SerializeInt(m_nTonnage);
}

// FUNCTION: SH3 0x004c6d40
CLocationReachedMsg::CLocationReachedMsg(bool owned) : Base(owned)
{
    m_Flags = 0x100;
    m_unit.machine = 0;
}

// FUNCTION: SH3 0x004c6dd0
CCreateAirStrikeMsg::CCreateAirStrikeMsg(bool owned) : Base(owned)
{
    m_base.machine = 0;
    m_target.machine = 0;
    m_Flags = 0x100;
}

// FUNCTION: SH3 0x004c6ec0
void CCreateAirStrikeMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_base);
    ar->SerializeInt(m_nPlanes);
    ar->SerializeInt(m_nType);
    ar->Serialize(&m_target);
    ar->SerializeInt(m_nSide);
    ar->SerializeDouble(m_from.m_dX);
    ar->SerializeDouble(m_from.m_dZ);
    ar->SerializeFloat(m_from.m_fY);
    ar->SerializeDouble(m_to.m_dX);
    ar->SerializeDouble(m_to.m_dZ);
    ar->SerializeFloat(m_to.m_fY);
}

// FUNCTION: SH3 0x004c7010
CMissLogicSaveMsg::CMissLogicSaveMsg(bool owned) : Base(owned)
{
    m_Flags = 0;
}

// FUNCTION: SH3 0x004c7090
void CMissLogicSaveMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->SerializeUChar((unsigned char*)&m_bObjectivesDone);
    ar->SerializeUChar((unsigned char*)&m_bGridReached);
    ar->SerializeUChar((unsigned char*)&m_bGridDone);
    ar->SerializeInt(m_timeInGridBits);
    ar->SerializeInt(m_logicTimerBits);
    ar->SerializeInt(m_nRadioReportSteps);
    ar->SerializeDouble(m_dMinSpawnRadius);
    ar->SerializeInt(m_reportInts[0]);
    ar->SerializeInt(m_reportInts[1]);
    ar->SerializeInt(m_reportInts[2]);
    ar->SerializeInt(m_reportInts[3]);
    ar->SerializeInt(m_reportInts[4]);
    ar->SerializeInt(m_reportInts[5]);
    ar->SerializeInt(m_reportInts[6]);
    ar->SerializeInt(m_reportInts[7]);
    ar->SerializeInt(m_reportInts[8]);
    ar->SerializeInt(m_reportInts[9]);
    ar->SerializeInt(m_reportInts[10]);
    ar->SerializeInt(m_reportInts[11]);
}

// FUNCTION: SH3 0x004c72a0
CUnitsReportTimeISMsg::CUnitsReportTimeISMsg(bool owned) : Base(owned)
{
    m_Flags = 0;
    m_unit.machine = 0;
}

// FUNCTION: SH3 0x004c7330
void CUnitsReportTimeISMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_unit);
    ar->SerializeDouble(m_dReportTime);
}

// FUNCTION: SH3 0x004c7380
CEventsStateISMsg::CEventsStateISMsg(bool owned) : Base(owned)
{
    m_Flags = 0;
    m_event.machine = 0;
}

// FUNCTION: SH3 0x004c7410
void CEventsStateISMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_event);
    ar->SerializeUChar((unsigned char*)&m_bFired);
    ar->SerializeUChar((unsigned char*)&m_bDone);
}

// FUNCTION: SH3 0x004c7450
C3DUnitsDataMsg::C3DUnitsDataMsg(bool owned) : Base(owned)
{
    m_Flags = 0;
    m_unit.machine = 0;
}

// FUNCTION: SH3 0x004c74e0
void C3DUnitsDataMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_unit);
    ar->SerializeInt(m_data);
}

// Identical code, folded with 0x4c74e0 by the linker.
void CWPReachedMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_unit);
    ar->SerializeInt(m_nWaypoint);
}

// Instant save: replicate the unit report times, 3D unit data, event states and the
// mission-logic state to the messenger.
// FUNCTION: SH3 0x004c78e0
int CMisUnitsConfig::InstantSave(MsgNet::IMessenger* m, const char* const file, const char* const name)
{
    int i;
    for (i = 0; i < g_pSim->m_mission->m_units.m_size; i++) {
        CUnit* unit = g_pSim->m_mission->m_units.m_data[i];
        CUnitsReportTimeISMsg* msg = new(__FILE__, __LINE__) CUnitsReportTimeISMsg();
        msg->Init(m_id, unit->m_ID, unit->m_dReportTimer);
        MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
        if (unit->m_bPersistent) {

            C3DUnitsDataMsg* data = new(__FILE__, __LINE__) C3DUnitsDataMsg();
            data->Init(m_id, unit->m_ID, unit->m_nCurWaypoint);
            MsgNet::GetDefaultMessenger()->Post(data, 0, 0);
        }
    }
    for (i = 0; i < g_pSim->m_mission->m_groups.m_size; i++) {
        CUnitGroup* group = g_pSim->m_mission->m_groups.m_data[i]; STAB_DO(if (!group->m_pLeader) continue)   // MIS-08: no report-time / 3D messages for a leaderless group


        CUnitsReportTimeISMsg* msg = new(__FILE__, __LINE__) CUnitsReportTimeISMsg();
        msg->Init(m_id, group->m_ID, group->m_pLeader->m_dReportTimer);
        MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
        if (group->m_pLeader->m_bPersistent) {

            C3DUnitsDataMsg* data = new(__FILE__, __LINE__) C3DUnitsDataMsg();
            data->Init(m_id, group->m_ID, group->m_pLeader->m_nCurWaypoint);
            MsgNet::GetDefaultMessenger()->Post(data, 0, 0);
        }
    }
    for (int g = 0; g < g_pSim->m_mission->m_randomGroups.m_size; g++) {
        CRandomUnitGroup* group = g_pSim->m_mission->m_randomGroups.m_data[g];
        for (int j = 0; j < group->m_instances.m_size; j++) {
            CRandomUnitGroupInst* inst = group->m_instances.m_data[j];


            CUnitsReportTimeISMsg* msg = new(__FILE__, __LINE__) CUnitsReportTimeISMsg();
            msg->Init(m_id, inst->m_ID, inst->m_dReportTimer);
            MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
        }
    }
    for (i = 0; i < g_pSim->m_mission->m_events.m_size; i++) {
        CEvent* ev = g_pSim->m_mission->m_events.m_data[i];

        CEventsStateISMsg* msg = new(__FILE__, __LINE__) CEventsStateISMsg();
        msg->Init(m_id, ev);
        MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
    }


    CMissLogicSaveMsg* state = new(__FILE__, __LINE__) CMissLogicSaveMsg();
    state->Init(m_id);
    MsgNet::GetDefaultMessenger()->Post(state, 0, 0);
    PostLastAttackers();    // AI-03 (FixSaveLastAttacker; MisUnits.cpp): the ships' last attackers, behind the original messages
    return 1;
}

// Replicated mission-logic events (server -> clients), dispatched by message type.
// FUNCTION: SH3 0x004c7530
bool CMisUnitsConfig::HandleMessage(MsgNet::IBaseObject* from)
{
    switch (from->GetObjectType()) {
    case 0x6f: {
        unsigned int seed = Random32();
        RandomSeed(m_logicMsg.m_nTick);
        ApplyLogicUpdate(91.0f);
        RandomSeed(seed);
        return true;
    }
    case 0x70: {
        CCreateRndGrpInstMsg* msg = (CCreateRndGrpInstMsg*)from;
        unsigned int seed = Random32();
        RandomSeed(msg->m_count);
        CRandomUnitGroup* group = (CRandomUnitGroup*)FindSimObject(msg->m_group);
        CRandomUnitGroupInst* inst = (CRandomUnitGroupInst*)FindSimObject(msg->m_inst);
        if (!group || !inst)
            break;
        g_pContactsMgr->ForgetUnit((CTypeID*)inst);
        g_pSim->m_mission->CreateGroupFromRndGroupInst(group, inst);
        RandomSeed(seed);
        return true;
    }
    case 0x71: {
        CRemove3DInstMsg* msg = (CRemove3DInstMsg*)from;
        CUnit* unit = (CUnit*)FindSimObject(msg->m_inst);
        if (!unit)
            break;
        unit->m_fHeading = msg->m_fHeading;
        unit->m_fSpeed = msg->m_fSpeed;
        unit->m_nCurWaypoint = msg->m_nWaypoint;
        unit->m_dX = msg->m_pos.m_dX;
        unit->m_dZ = msg->m_pos.m_dZ;
        unit->m_fY = msg->m_pos.m_fY;
        if (((CUnit*)unit)->m_pGroup)
            ReleaseGroup(((CUnit*)unit)->m_pGroup);
        else
            ReleaseUnit((CUnit*)unit);
        return true;
    }
    case 0x72: {
        CUnit* unit = (CUnit*)FindSimObject(((CCreate3DInstMsg*)from)->m_obj);
        if (!unit)
            break;
        if (unit->m_pGroup)
            SetupGroup(unit->m_pGroup);
        else
            SetupUnit(unit);
        return true;
    }
    case 0x73: {
        CUnitGroup* group = (CUnitGroup*)FindSimObject(((CDisbandGroupMsg*)from)->m_group);
        if (group)
            RemoveGroup(group);
        return true;
    }
    case 0x74: {
        CUnit* unit = (CUnit*)FindSimObject(((CDetachFromGroupMsg*)from)->m_unit);
        if (STAB_SEL(unit && unit->m_pGroup ? unit : 0, unit))   // MIS-26: a unit no longer in a group
            RemoveUnitFromGroup(unit, unit->m_pGroup);
        return true;
    }
    case 0x75: {
        CUnit* unit = (CUnit*)FindSimObject(((CSetGroupLeaderMsg*)from)->m_unit);
        if (STAB_SEL(unit && unit->m_pGroup ? unit : 0, unit))   // MIS-26 (ApplyGroupLeader is unit->m_pGroup->SetLeader(unit))
            ApplyGroupLeader(unit);
        return true;
    }
    case 0x76: {
        CWPReachedMsg* msg = (CWPReachedMsg*)from;
        CUnit* unit = (CUnit*)FindSimObject(msg->m_unit);
        if (unit)
            CheckLastWaypoint(unit, msg->m_nWaypoint);
        return true;
    }
    case 0x77: {
        CUnitDestroyedMsg* msg = (CUnitDestroyedMsg*)from;
        CUnit* unit = (CUnit*)FindSimObject(msg->m_unit);
        CUnit* killer = 0;
        if (!unit)
            break;
        SIDNet& killerID = msg->m_killer;
        if (!killerID.IsNil())
            killer = (CUnit*)FindSimObject(killerID);
        RegisterKill(unit, msg->m_nTonnage, killer, msg->m_nCause);
        return true;
    }
    case 0x78: {
        CTypeID* obj = FindSimObject(((CLocationReachedMsg*)from)->m_unit);
        if (!obj)
            break;
        if (obj->IsType(0x20002002))
            ((CObjective*)obj)->m_nState = 1;
        else if (obj->IsType(0x20003002))
            ((CTrigger*)obj)->m_bTriggered = true;
        return true;
    }
    case 0x79: {
        CCreateAirStrikeMsg* msg = (CCreateAirStrikeMsg*)from;
        CTypeID* base = FindSimObject(msg->m_base);
        CTypeID* target = FindSimObject(msg->m_target);
        if (!base || !target)
            break;
        CreateAirStrike(base, msg->m_nPlanes, msg->m_nType, target, msg->m_nSide, msg->m_from, msg->m_to);
        break;
    }
    default:
        return false;
    }
    return true;
}
