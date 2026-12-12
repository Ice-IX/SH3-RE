// MisNet.cpp -- multiplayer replication of mission logic (MessageNet messages).
// Template-generated members (creator factories, scalar deleting destructors, the
// TNetMessage destructors and the `this`-adjusting thunks) have no source line of their own: their annotations are collected in the table at the end of this file.
#include "MisNet.h"
#include "MisUnitsHelpers.h"   // MisUnitsConfig.h and its helpers
 // FITTED: empty late inlines (emission order, codegen-recipes item 108), defined on the last line
// FUNCTION: SH3 0x004c4d80  the 1-byte `ret` behind the last GetObjectType 0x4c4d70 (fableL19): sh3.exe's whole `ret` fold group survives there.  The binder takes the creator's vf03 (a referenced twin; the object has 18 such bodies).  (Below: SimData keeps its own id manager for units and groups.)

__forceinline CTypeID* FindSimObject(SIDNet id)  // FITTED: not static (item 95: an unreferenced static COMDAT would count in the object span)
{
    return (CTypeID*)CSimData::ms_pstSimData->m_pIDManager->FindObject(id);
}

enum {
    SIMTYPE_UNIT = 0x20001000,
    SIMTYPE_GROUP = 0x20001001,
    SIMTYPE_EVENT = 0x20001102,
};

template <> unsigned short TMisNetMsg<0x6f>::GetObjectType/**/(); template <> unsigned short TMisNetMsg<0x70>::GetObjectType/**/(); template <> unsigned short TMisNetMsg<0x71>::GetObjectType/**/(); template <> unsigned short TMisNetMsg<0x72>::GetObjectType/**/(); template <> unsigned short TMisNetMsg<0x73>::GetObjectType/**/(); template <> unsigned short TMisNetMsg<0x74>::GetObjectType/**/(); template <> unsigned short TMisNetMsg<0x75>::GetObjectType/**/(); template <> unsigned short TMisNetMsg<0x76>::GetObjectType/**/(); template <> unsigned short TMisNetMsg<0x77>::GetObjectType/**/(); template <> unsigned short TMisNetMsg<0x78>::GetObjectType/**/(); template <> unsigned short TMisNetMsg<0x79>::GetObjectType/**/(); template <> unsigned short TMisNetMsg<0x7a>::GetObjectType/**/(); template <> unsigned short TMisNetMsg<0x7b>::GetObjectType/**/(); template <> unsigned short TMisNetMsg<0x7c>::GetObjectType/**/(); template <> unsigned short TMisNetMsg<0x7d>::GetObjectType/**/();  // FITTED: declared before use, defined below (emission order)
class CUnitGroupRT {
public:
    void SetSecondsUntilReport(double s);        // SimData CUnitGroup::SetSecondsUntilReport
};
namespace MsgNet { template <> inline IObjectCreator *TObjectCreator<CUpdateLogicMsg, 0x6f>::GetCreator/**/() { return &CUpdateLogicMsg::s_creator; } template <> inline char const *TObjectCreator<CUpdateLogicMsg, 0x6f>::GetName/**/() { return "CUpdateLogicMsg"; } template <> inline IObjectCreator *TObjectCreator<CCreateRndGrpInstMsg, 0x70>::GetCreator/**/() { return &CCreateRndGrpInstMsg::s_creator; } template <> inline char const *TObjectCreator<CCreateRndGrpInstMsg, 0x70>::GetName/**/() { return "CCreateRndGrpInstMsg"; } template <> inline IObjectCreator *TObjectCreator<CRemove3DInstMsg, 0x71>::GetCreator/**/() { return &CRemove3DInstMsg::s_creator; } template <> inline char const *TObjectCreator<CRemove3DInstMsg, 0x71>::GetName/**/() { return "CRemove3DInstMsg"; } template <> inline IObjectCreator *TObjectCreator<CCreate3DInstMsg, 0x72>::GetCreator/**/() { return &CCreate3DInstMsg::s_creator; } template <> inline char const *TObjectCreator<CCreate3DInstMsg, 0x72>::GetName/**/() { return "CCreate3DInstMsg"; } template <> inline IObjectCreator *TObjectCreator<CDisbandGroupMsg, 0x73>::GetCreator/**/() { return &CDisbandGroupMsg::s_creator; } template <> inline char const *TObjectCreator<CDisbandGroupMsg, 0x73>::GetName/**/() { return "CDisbandGroupMsg"; } template <> inline IObjectCreator *TObjectCreator<CDetachFromGroupMsg, 0x74>::GetCreator/**/() { return &CDetachFromGroupMsg::s_creator; } template <> inline char const *TObjectCreator<CDetachFromGroupMsg, 0x74>::GetName/**/() { return "CDetachFromGroupMsg"; } template <> inline IObjectCreator *TObjectCreator<CSetGroupLeaderMsg, 0x75>::GetCreator/**/() { return &CSetGroupLeaderMsg::s_creator; } template <> inline char const *TObjectCreator<CSetGroupLeaderMsg, 0x75>::GetName/**/() { return "CSetGroupLeaderMsg"; } template <> inline IObjectCreator *TObjectCreator<CWPReachedMsg, 0x76>::GetCreator/**/() { return &CWPReachedMsg::s_creator; } template <> inline char const *TObjectCreator<CWPReachedMsg, 0x76>::GetName/**/() { return "CWPReachedMsg"; } template <> inline IObjectCreator *TObjectCreator<CUnitDestroyedMsg, 0x77>::GetCreator/**/() { return &CUnitDestroyedMsg::s_creator; } template <> inline char const *TObjectCreator<CUnitDestroyedMsg, 0x77>::GetName/**/() { return "CUnitDestroyedMsg"; } template <> inline IObjectCreator *TObjectCreator<CLocationReachedMsg, 0x78>::GetCreator/**/() { return &CLocationReachedMsg::s_creator; } template <> inline char const *TObjectCreator<CLocationReachedMsg, 0x78>::GetName/**/() { return "CLocationReachedMsg"; } template <> inline IObjectCreator *TObjectCreator<CCreateAirStrikeMsg, 0x79>::GetCreator/**/() { return &CCreateAirStrikeMsg::s_creator; } template <> inline char const *TObjectCreator<CCreateAirStrikeMsg, 0x79>::GetName/**/() { return "CCreateAirStrikeMsg"; } template <> inline IObjectCreator *TObjectCreator<CMissLogicSaveMsg, 0x7a>::GetCreator/**/() { return &CMissLogicSaveMsg::s_creator; } template <> inline char const *TObjectCreator<CMissLogicSaveMsg, 0x7a>::GetName/**/() { return "CMissLogicSaveMsg"; } template <> inline IObjectCreator *TObjectCreator<CUnitsReportTimeISMsg, 0x7b>::GetCreator/**/() { return &CUnitsReportTimeISMsg::s_creator; } template <> inline char const *TObjectCreator<CUnitsReportTimeISMsg, 0x7b>::GetName/**/() { return "CUnitsReportTimeISMsg"; } template <> inline IObjectCreator *TObjectCreator<CEventsStateISMsg, 0x7c>::GetCreator/**/() { return &CEventsStateISMsg::s_creator; } template <> inline char const *TObjectCreator<CEventsStateISMsg, 0x7c>::GetName/**/() { return "CEventsStateISMsg"; } template <> inline IObjectCreator *TObjectCreator<C3DUnitsDataMsg, 0x7d>::GetCreator/**/() { return &C3DUnitsDataMsg::s_creator; } template <> inline char const *TObjectCreator<C3DUnitsDataMsg, 0x7d>::GetName/**/() { return "C3DUnitsDataMsg"; } }  // FITTED (emission order, codegen-recipes item 107): bodies as IMessageNet.h; /**/: sh3match binds by the first `Name(`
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
{   CUpdateLogicMsg::s_creator.GetCreator/**/(); CUpdateLogicMsg::s_creator.GetName/**/(); CCreateRndGrpInstMsg::s_creator.GetCreator/**/(); CCreateRndGrpInstMsg::s_creator.GetName/**/(); CRemove3DInstMsg::s_creator.GetCreator/**/(); CRemove3DInstMsg::s_creator.GetName/**/(); CCreate3DInstMsg::s_creator.GetCreator/**/(); CCreate3DInstMsg::s_creator.GetName/**/(); CDisbandGroupMsg::s_creator.GetCreator/**/(); CDisbandGroupMsg::s_creator.GetName/**/(); CDetachFromGroupMsg::s_creator.GetCreator/**/(); CDetachFromGroupMsg::s_creator.GetName/**/(); CSetGroupLeaderMsg::s_creator.GetCreator/**/(); CSetGroupLeaderMsg::s_creator.GetName/**/(); CWPReachedMsg::s_creator.GetCreator/**/(); CWPReachedMsg::s_creator.GetName/**/(); CUnitDestroyedMsg::s_creator.GetCreator/**/(); CUnitDestroyedMsg::s_creator.GetName/**/(); CLocationReachedMsg::s_creator.GetCreator/**/(); CLocationReachedMsg::s_creator.GetName/**/(); CCreateAirStrikeMsg::s_creator.GetCreator/**/(); CCreateAirStrikeMsg::s_creator.GetName/**/(); CMissLogicSaveMsg::s_creator.GetCreator/**/(); CMissLogicSaveMsg::s_creator.GetName/**/(); CUnitsReportTimeISMsg::s_creator.GetCreator/**/(); CUnitsReportTimeISMsg::s_creator.GetName/**/(); CEventsStateISMsg::s_creator.GetCreator/**/(); CEventsStateISMsg::s_creator.GetName/**/(); C3DUnitsDataMsg::s_creator.GetCreator/**/(); C3DUnitsDataMsg::s_creator.GetName/**/();  // FITTED: late inline (item 108) + dead direct references (item 107), no code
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
} template <> inline unsigned short TMisNetMsg<0x71>::GetObjectType/**/() { return 0x71; } template <> inline unsigned short TMisNetMsg<0x72>::GetObjectType/**/() { return 0x72; } template <> inline unsigned short TMisNetMsg<0x73>::GetObjectType/**/() { return 0x73; } template <> inline unsigned short TMisNetMsg<0x74>::GetObjectType/**/() { return 0x74; } template <> inline unsigned short TMisNetMsg<0x75>::GetObjectType/**/() { return 0x75; }  // FITTED (emission order)
// FUNCTION: SH3 0x004c4c90 (the eight bytes of the parameter read through its address, as CNetStream::WriteInt does for four: the per-byte reloads are the natural code; fableS14, the former `volatile' view is gone)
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
template <> inline unsigned short TMisNetMsg<0x76>::GetObjectType/**/() { return 0x76; } template <> inline unsigned short TMisNetMsg<0x77>::GetObjectType/**/() { return 0x77; } template <> inline unsigned short TMisNetMsg<0x78>::GetObjectType/**/() { return 0x78; } template <> inline unsigned short TMisNetMsg<0x79>::GetObjectType/**/() { return 0x79; } template <> inline unsigned short TMisNetMsg<0x7a>::GetObjectType/**/() { return 0x7a; } template <> inline unsigned short TMisNetMsg<0x7b>::GetObjectType/**/() { return 0x7b; } template <> inline unsigned short TMisNetMsg<0x7c>::GetObjectType/**/() { return 0x7c; } template <> inline unsigned short TMisNetMsg<0x7d>::GetObjectType/**/() { return 0x7d; } template <> inline unsigned short TMisNetMsg<0x6f>::GetObjectType/**/() { return 0x6f; } template <> inline unsigned short TMisNetMsg<0x70>::GetObjectType/**/() { return 0x70; }  // FITTED (emission order)
// FUNCTION: SH3 0x004c5690
void CUpdateLogicMsg::Serialize(CMsgStream* s)
{
    CNetArchive* ar = (CNetArchive*)s; ((CUpdateLogicMsg*)this)->TMisNetMsg<0x6f>::GetObjectType/**/(); ((CCreateRndGrpInstMsg*)this)->TMisNetMsg<0x70>::GetObjectType/**/(); ((CRemove3DInstMsg*)this)->TMisNetMsg<0x71>::GetObjectType/**/(); ((CCreate3DInstMsg*)this)->TMisNetMsg<0x72>::GetObjectType/**/(); ((CDisbandGroupMsg*)this)->TMisNetMsg<0x73>::GetObjectType/**/(); ((CDetachFromGroupMsg*)this)->TMisNetMsg<0x74>::GetObjectType/**/(); ((CSetGroupLeaderMsg*)this)->TMisNetMsg<0x75>::GetObjectType/**/(); ((CWPReachedMsg*)this)->TMisNetMsg<0x76>::GetObjectType/**/(); ((CUnitDestroyedMsg*)this)->TMisNetMsg<0x77>::GetObjectType/**/(); ((CLocationReachedMsg*)this)->TMisNetMsg<0x78>::GetObjectType/**/(); ((CCreateAirStrikeMsg*)this)->TMisNetMsg<0x79>::GetObjectType/**/(); ((CMissLogicSaveMsg*)this)->TMisNetMsg<0x7a>::GetObjectType/**/(); ((CUnitsReportTimeISMsg*)this)->TMisNetMsg<0x7b>::GetObjectType/**/(); ((CEventsStateISMsg*)this)->TMisNetMsg<0x7c>::GetObjectType/**/(); ((C3DUnitsDataMsg*)this)->TMisNetMsg<0x7d>::GetObjectType/**/();  // FITTED: dead direct references (emission order), no code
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
{    // FITTED: late inline (emission order, codegen-recipes item 108)
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_group);
}

void CDetachFromGroupMsg::Serialize(CMsgStream* s)
{    // FITTED: late inline (emission order, codegen-recipes item 108)
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_unit);
}

void CSetGroupLeaderMsg::Serialize(CMsgStream* s)
{    // FITTED: late inline (emission order, codegen-recipes item 108)
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_unit);
}

void CLocationReachedMsg::Serialize(CMsgStream* s)
{    // FITTED: late inline (emission order, codegen-recipes item 108)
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
    logic->m_b30 = m_b30;
    logic->m_bGridReached = m_bGridReached;
    logic->m_bGridDone = m_bGridDone;
    logic->m_fTimeInGrid = m_fTimeInGrid;
    logic->m_fLogicTimer = m_fLogicTimer;
    logic->m_n20 = m_n20;
    logic->m_d28 = m_d28;
    logic->m_nReportTime = m_nReportTime;
    logic->m_nReportDate = m_nReportDate;
    logic->m_nReports = m_nReports;
    logic->m_nReportsAcked = m_nReportsAcked;
    logic->m_nPatrolReports = m_nPatrolReports;
    logic->m_nPatrolReportsAcked = m_nPatrolReportsAcked;
    logic->m_nPatrolTime = m_nPatrolTime;
    logic->m_nPatrolDate = m_nPatrolDate;
    logic->m_nPatrolAnswer = m_nPatrolAnswer;
    logic->m_n58 = m_n58;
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
    m_b30 = logic->m_b30;
    m_bGridReached = logic->m_bGridReached;
    m_bGridDone = logic->m_bGridDone;
    m_fTimeInGrid = logic->m_fTimeInGrid;
    m_fLogicTimer = logic->m_fLogicTimer;
    m_n20 = logic->m_n20;
    m_d28 = logic->m_d28;
    m_nReportTime = logic->m_nReportTime;
    m_nReportDate = logic->m_nReportDate;
    m_nReports = logic->m_nReports;
    m_nReportsAcked = logic->m_nReportsAcked;
    m_nPatrolReports = logic->m_nPatrolReports;
    m_nPatrolReportsAcked = logic->m_nPatrolReportsAcked;
    m_nPatrolTime = logic->m_nPatrolTime;
    m_nPatrolDate = logic->m_nPatrolDate;
    m_nPatrolAnswer = logic->m_nPatrolAnswer;
    m_n58 = logic->m_n58;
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
        ((CUnitGroup*)obj)->SetSecondsUntilReport(m_dReportTime);   // SimData's own class (fableL19): its members are not dllimport for clients, the call binds the import library's thunk 0x4d6862 by the real name.  The view CUnitGroupRT above is unused now and left in place (a declaration less redraws the heap-tied thunk batch).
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
    if ((unit->m_nCommander == 1 || unit->m_nCommander == 0 && m_net.m_n2c20 == m_net.m_nLocalSlot)
        && (STAB_SEL(!GetMultiplayerMaster(), false) || (GetMultiplayerMaster()->GetMode() != 2 && GetMultiplayerMaster()->GetMode() != 3)))   // SH3A-15: no Multiplayer.Master (act not loaded): as single player (local)
        local = true;
    else
        local = false;
    unsigned char world;
    if (unit->m_nCommander == 0)
        world = g_pSim->m_idManager->SetCrtWorld((unsigned char)m_net.m_n2c20);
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
    ar->SerializeInt(m_n50);
    ar->SerializeInt(m_n54);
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
    ar->SerializeUChar((unsigned char*)&m_b30);
    ar->SerializeUChar((unsigned char*)&m_bGridReached);
    ar->SerializeUChar((unsigned char*)&m_bGridDone);
    ar->SerializeInt(m_n2c);
    ar->SerializeInt(m_n30);
    ar->SerializeInt(m_n20);
    ar->SerializeDouble(m_d28);
    ar->SerializeInt(m_n40[0]);
    ar->SerializeInt(m_n40[1]);
    ar->SerializeInt(m_n40[2]);
    ar->SerializeInt(m_n40[3]);
    ar->SerializeInt(m_n40[4]);
    ar->SerializeInt(m_n40[5]);
    ar->SerializeInt(m_n40[6]);
    ar->SerializeInt(m_n40[7]);
    ar->SerializeInt(m_n40[8]);
    ar->SerializeInt(m_n40[9]);
    ar->SerializeInt(m_n40[10]);
    ar->SerializeInt(m_n40[11]);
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
{    // FITTED: late inline (emission order, codegen-recipes item 108)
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
        CUnitsReportTimeISMsg* msg = new(__FILE__, __LINE__) CUnitsReportTimeISMsg(); /*@845*/
        msg->Init(m_id, unit->m_ID, unit->m_dReportTimer);
        MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
        if (unit->m_bPersistent) {



            C3DUnitsDataMsg* data = new(__FILE__, __LINE__) C3DUnitsDataMsg(); /*@852*/
            data->Init(m_id, unit->m_ID, unit->m_nCurWaypoint);
            MsgNet::GetDefaultMessenger()->Post(data, 0, 0);
        }
    }
    for (i = 0; i < g_pSim->m_mission->m_groups.m_size; i++) {
        CUnitGroup* group = g_pSim->m_mission->m_groups.m_data[i]; STAB_DO(if (!group->m_pLeader) continue)   // MIS-08: no report-time / 3D messages for a leaderless group


        CUnitsReportTimeISMsg* msg = new(__FILE__, __LINE__) CUnitsReportTimeISMsg(); /*@861*/
        msg->Init(m_id, group->m_ID, group->m_pLeader->m_dReportTimer);
        MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
        if (group->m_pLeader->m_bPersistent) {



            C3DUnitsDataMsg* data = new(__FILE__, __LINE__) C3DUnitsDataMsg(); /*@868*/
            data->Init(m_id, group->m_ID, group->m_pLeader->m_nCurWaypoint);
            MsgNet::GetDefaultMessenger()->Post(data, 0, 0);
        }
    }
    for (int g = 0; g < g_pSim->m_mission->m_randomGroups.m_size; g++) {
        CRandomUnitGroup* group = g_pSim->m_mission->m_randomGroups.m_data[g];
        for (int j = 0; j < group->m_instances.m_size; j++) {
            CRandomUnitGroupInst* inst = group->m_instances.m_data[j];


            CUnitsReportTimeISMsg* msg = new(__FILE__, __LINE__) CUnitsReportTimeISMsg(); /*@879*/
            msg->Init(m_id, inst->m_ID, inst->m_dReportTimer);
            MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
        }
    }
    for (i = 0; i < g_pSim->m_mission->m_events.m_size; i++) {
        CEvent* ev = g_pSim->m_mission->m_events.m_data[i];



        CEventsStateISMsg* msg = new(__FILE__, __LINE__) CEventsStateISMsg(); /*@889*/
        msg->Init(m_id, ev);
        MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
    }


    CMissLogicSaveMsg* state = new(__FILE__, __LINE__) CMissLogicSaveMsg(); /*@895*/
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
} extern const float g_mn52ab7c = -1000.0f;  // FITTED: late inlines, MN_Lk is k levels deep (emission order).  g_mn52ab7c: FITTED stand-in for the object's plain .rdata head 0x52ab7c, MisContacts.h's kContactUnknown (as in MisContacts / MisEvTrigObj / MisUnitsConfig / MisUnits); the include itself, and the same definition at the head of the file, flip the heap-tied thunk batch (13 / 14 bindings, fableL8)
