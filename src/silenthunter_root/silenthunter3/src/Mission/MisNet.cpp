// MisNet.cpp -- multiplayer replication of mission logic (MessageNet messages).
#define MSGNET_CREATOR_GETCREATOR_FIRST  // FITTED: IMessageNet.h opt-in (emission order only)
#define MISNET_ORDER(x) x  // FITTED: MisNet.h opt-in (emission order only).  Template-generated members (creator factories, scalar deleting destructors, the
// TNetMessage destructors and the `this`-adjusting thunks) have no source line of their own: their annotations are collected in the table at the end of this file.
inline void MN_L4(); inline void MN_L5();  // FITTED: late inlines (MN_L4 used by MisNet.h's opt-in), defined on the last line
#include "MisNet.h"
#include "MisUnitsConfig.h"
inline void MN_L1(); inline void MN_L2(); inline void MN_L2_2(); inline void MN_L3(); inline void MN_L3_2(); inline void MN_L3_3(); inline void MN_L4_2(); inline void MN_L4_3(); inline void MN_L4_4(); inline void MN_L5_2(); inline void MN_L5_3(); inline void MN_L5_4(); inline void MN_L5_5();  // FITTED: empty late inlines (emission order, codegen-recipes item 108), defined on the last line
// FUNCTION: SH3 0x004c4d80  the 1-byte `ret` behind the last GetObjectType 0x4c4d70 (fableL19): sh3.exe's whole `ret` fold group survives there.  The binder takes the creator's vf03 (a referenced twin; the object has 18 such bodies); the copy that stands at that place in our object is the empty late inline MN_L1 of line 8, which nothing references.  (Below: SimData keeps its own id manager for units and groups.)
struct SSimDataIDs {
    void* _vt;
    MsgNet::TIDManager<IBaseObject>* m_pIDs;     // +04
};

__forceinline CTypeID* FindSimObject(SIDNet id)  // FITTED: not static (item 95: an unreferenced static COMDAT would count in the object span)
{
    return (CTypeID*)((SSimDataIDs*)CSimData::ms_pstSimData)->m_pIDs->FindObject(id);
}

enum {
    SIMTYPE_UNIT = 0x20001000,
    SIMTYPE_GROUP = 0x20001001,
    SIMTYPE_EVENT = 0x20001102,
};

struct SSimUnit : public CTypeID {
    char _a[0x34 - 0x08];
    SSimUnit* m_pLeader;                         // +34 group: leader unit / unit: 3D data
    char _b[0x60 - 0x38];
    double m_dEventTime;                         // +60 (events)
    char _c[0x90 - 0x68];
    double m_dReportTime;                        // +90 (units)
};

struct SSimEvent {
    char _a[0x2c];
    unsigned char m_bActive;                     // +2c
    unsigned char m_bDone;                       // +2d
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
#ifdef STAB_ENABLED                     // stage-2 fixes (Stability.h); the reference build defines the macros itself: an include takes a $L number
#include "../Stability/Stability.h"     // ---------------------------------------------------------------------------
#else                                   // Compiler/template-generated functions (generated by re/tools/mission_tailbind.py from the
#define STAB_DO(stmt)                   // object's symbol order; ties between identical bodies are bound in that order).
// BEGIN GENERATED ANNOTATIONS
// FUNCTION: SH3 0x004c4d60  TMisNetMsg::GetObjectType (folded with creator)
// FUNCTION: SH3 0x004c48d0  creator GetCreator
// FUNCTION: SH3 0x004c48e0  creator GetName
// FUNCTION: SH3 0x004c4d70  TMisNetMsg::GetObjectType (folded with creator)
// FUNCTION: SH3 0x004c48f0  creator GetCreator
// FUNCTION: SH3 0x004c4900  creator GetName
// FUNCTION: SH3 0x004c4c40  TMisNetMsg::GetObjectType (folded with creator)
// FUNCTION: SH3 0x004c4910  creator GetCreator
// FUNCTION: SH3 0x004c4920  creator GetName
// FUNCTION: SH3 0x004c4c50  TMisNetMsg::GetObjectType (folded with creator)
// FUNCTION: SH3 0x004c4930  creator GetCreator
// FUNCTION: SH3 0x004c4940  creator GetName
// FUNCTION: SH3 0x004c4c60  TMisNetMsg::GetObjectType (folded with creator)
// FUNCTION: SH3 0x004c4950  creator GetCreator
// FUNCTION: SH3 0x004c4960  creator GetName
// FUNCTION: SH3 0x004c4c70  TMisNetMsg::GetObjectType (folded with creator)
// FUNCTION: SH3 0x004c4970  creator GetCreator
// FUNCTION: SH3 0x004c4980  creator GetName
// FUNCTION: SH3 0x004c4c80  TMisNetMsg::GetObjectType (folded with creator)
// FUNCTION: SH3 0x004c4990  creator GetCreator
// FUNCTION: SH3 0x004c49a0  creator GetName
// FUNCTION: SH3 0x004c4ce0  TMisNetMsg::GetObjectType (folded with creator)
// FUNCTION: SH3 0x004c49b0  creator GetCreator
// FUNCTION: SH3 0x004c49c0  creator GetName
// FUNCTION: SH3 0x004c4cf0  TMisNetMsg::GetObjectType (folded with creator)
// FUNCTION: SH3 0x004c49d0  creator GetCreator
// FUNCTION: SH3 0x004c49e0  creator GetName
// FUNCTION: SH3 0x004c4d00  TMisNetMsg::GetObjectType (folded with creator)
// FUNCTION: SH3 0x004c49f0  creator GetCreator
// FUNCTION: SH3 0x004c4a00  creator GetName
// FUNCTION: SH3 0x004c4d10  TMisNetMsg::GetObjectType (folded with creator)
// FUNCTION: SH3 0x004c4a10  creator GetCreator
// FUNCTION: SH3 0x004c4a20  creator GetName
// FUNCTION: SH3 0x004c4d20  TMisNetMsg::GetObjectType (folded with creator)
// FUNCTION: SH3 0x004c4a30  creator GetCreator
// FUNCTION: SH3 0x004c4a40  creator GetName
// FUNCTION: SH3 0x004c4d30  TMisNetMsg::GetObjectType (folded with creator)
// FUNCTION: SH3 0x004c4a50  creator GetCreator
// FUNCTION: SH3 0x004c4a60  creator GetName
// FUNCTION: SH3 0x004c4d40  TMisNetMsg::GetObjectType (folded with creator)
// FUNCTION: SH3 0x004c4a70  creator GetCreator
// FUNCTION: SH3 0x004c4a80  creator GetName
// FUNCTION: SH3 0x004c4d50  TMisNetMsg::GetObjectType (folded with creator)
// FUNCTION: SH3 0x004c4a90  creator GetCreator
// FUNCTION: SH3 0x004c4aa0  creator GetName
// FUNCTION: SH3 0x004b9e40  TMisNetMsg<0x6f> deleting dtor
// FUNCTION: SH3 0x004c4d90  TMisNetMsg deleting dtor
// FUNCTION: SH3 0x004c4de0  TMisNetMsg deleting dtor
// FUNCTION: SH3 0x004c4e30  TMisNetMsg deleting dtor
// FUNCTION: SH3 0x004c4e80  TMisNetMsg deleting dtor
// FUNCTION: SH3 0x004c4ed0  TMisNetMsg deleting dtor
// FUNCTION: SH3 0x004c4f20  TMisNetMsg deleting dtor
// FUNCTION: SH3 0x004c4f70  TMisNetMsg deleting dtor
// FUNCTION: SH3 0x004c4fc0  TMisNetMsg deleting dtor
// FUNCTION: SH3 0x004c5010  TMisNetMsg deleting dtor
// FUNCTION: SH3 0x004c5060  TMisNetMsg deleting dtor
// FUNCTION: SH3 0x004c50b0  TMisNetMsg deleting dtor
// FUNCTION: SH3 0x004c5100  TMisNetMsg deleting dtor
// FUNCTION: SH3 0x004c5150  TMisNetMsg deleting dtor
// FUNCTION: SH3 0x004c51a0  TMisNetMsg deleting dtor
// FUNCTION: SH3 0x004c55e0  TMisNetMsg<0x7c> adjustor (jmp 0x4c5150) -- lines 126-140 in the in-place emission order: sh3match binds these byte-identical thunks in annotation-line order (codegen-recipes item 109).  The batch's order moves with any token change in an included header (c1 heap order); fableL2 re-derived it from bindcheck's relocation evidence after the StateMachine.h / MissionGenerator.h edits, fableL10 from the object's symbols after TVector.h's resize() got its early return (fableX11; measured on a copy: the old header gives the old order)
// FUNCTION: SH3 0x004c5670  TMisNetMsg<0x7a> adjustor (jmp 0x4c50b0)
// FUNCTION: SH3 0x004c5630  TMisNetMsg<0x76> adjustor (jmp 0x4c4f70)
// FUNCTION: SH3 0x004c55c0  TMisNetMsg<0x71> adjustor (jmp 0x4c4de0)
// FUNCTION: SH3 0x004c55d0  TMisNetMsg<0x70> adjustor (jmp 0x4c4d90)
// FUNCTION: SH3 0x004c5680  TMisNetMsg<0x73> adjustor (jmp 0x4c4e80)
// FUNCTION: SH3 0x004c5640  TMisNetMsg<0x79> adjustor (jmp 0x4c5060)
// FUNCTION: SH3 0x004c5660  TMisNetMsg<0x74> adjustor (jmp 0x4c4ed0)
// FUNCTION: SH3 0x004c5650  TMisNetMsg<0x75> adjustor (jmp 0x4c4f20)
// FUNCTION: SH3 0x004c5620  TMisNetMsg<0x7d> adjustor (jmp 0x4c51a0)
// FUNCTION: SH3 0x004c5610  TMisNetMsg<0x78> adjustor (jmp 0x4c5010)
// FUNCTION: SH3 0x004c5600  TMisNetMsg<0x7b> adjustor (jmp 0x4c5100)
// FUNCTION: SH3 0x004c55b0  TMisNetMsg<0x77> adjustor (jmp 0x4c4fc0)
// FUNCTION: SH3 0x004b9f50  TMisNetMsg<0x6f> adjustor (jmp 0x4b9e40)
// FUNCTION: SH3 0x004c55f0  TMisNetMsg<0x72> adjustor (jmp 0x4c4e30)
// FUNCTION: SH3 0x004c61a0  CNetArchive::WriteDouble (MessageNet header inline)
// FUNCTION: SH3 0x004c6270  CNetArchive::ReadDouble (MessageNet header inline)
// FUNCTION: SH3 0x004ba790  TNetMessage::GetInterface (folded)
// FUNCTION: SH3 0x004ba7c0  TNetMessage<0x6f> adjustor
// FUNCTION: SH3 0x004ba720  TNetMessage<0x6f> dtor
// FUNCTION: SH3 0x004c5e90  TNetMessage::GetRole (folded)
// FUNCTION: SH3 0x004c5d00  TNetMessage::GetPhysicalDest<7> (folded)
// FUNCTION: SH3 0x004c5d10  TNetMessage adjustor
// FUNCTION: SH3 0x004c5d20  TNetMessage dtor
// FUNCTION: SH3 0x004c5d90  TNetMessage adjustor
// FUNCTION: SH3 0x004c5da0  TNetMessage dtor
// FUNCTION: SH3 0x004c5e10  TNetMessage adjustor
// FUNCTION: SH3 0x004c5e20  TNetMessage dtor
// FUNCTION: SH3 0x004c5ea0  TNetMessage adjustor
// FUNCTION: SH3 0x004c5eb0  TNetMessage dtor
// FUNCTION: SH3 0x004c5f20  TNetMessage adjustor
// FUNCTION: SH3 0x004c5f30  TNetMessage dtor
// FUNCTION: SH3 0x004c5fa0  TNetMessage adjustor
// FUNCTION: SH3 0x004c5fb0  TNetMessage dtor
// FUNCTION: SH3 0x004c6020  TNetMessage adjustor
// FUNCTION: SH3 0x004c6030  TNetMessage dtor
// FUNCTION: SH3 0x004c60a0  TNetMessage adjustor
// FUNCTION: SH3 0x004c60b0  TNetMessage dtor
// FUNCTION: SH3 0x004c6120  TNetMessage adjustor
// FUNCTION: SH3 0x004c6130  TNetMessage dtor
// FUNCTION: SH3 0x004c61f0  TNetMessage adjustor
// FUNCTION: SH3 0x004c6200  TNetMessage dtor
// FUNCTION: SH3 0x004c62c0  TNetMessage adjustor
// FUNCTION: SH3 0x004c62d0  TNetMessage dtor
// FUNCTION: SH3 0x004c6340  TNetMessage adjustor
// FUNCTION: SH3 0x004c6350  TNetMessage dtor
// FUNCTION: SH3 0x004c63c0  TNetMessage adjustor
// FUNCTION: SH3 0x004c63d0  TNetMessage dtor
// FUNCTION: SH3 0x004c6440  TNetMessage adjustor
// FUNCTION: SH3 0x004c6450  TNetMessage dtor
// FUNCTION: SH3 0x004ba7d0  TNetMessage<0x6f> deleting dtor
// FUNCTION: SH3 0x004c51f0  creator dtor
// FUNCTION: SH3 0x004c64c0  TNetMessage deleting dtor
// FUNCTION: SH3 0x004c5230  creator dtor
// FUNCTION: SH3 0x004c64e0  TNetMessage deleting dtor
// FUNCTION: SH3 0x004c5270  creator dtor
// FUNCTION: SH3 0x004c6500  TNetMessage deleting dtor
// FUNCTION: SH3 0x004c52b0  creator dtor
// FUNCTION: SH3 0x004c6520  TNetMessage deleting dtor
// FUNCTION: SH3 0x004c52f0  creator dtor
// FUNCTION: SH3 0x004c6540  TNetMessage deleting dtor
// FUNCTION: SH3 0x004c5330  creator dtor
// FUNCTION: SH3 0x004c6560  TNetMessage deleting dtor
// FUNCTION: SH3 0x004c5370  creator dtor
// FUNCTION: SH3 0x004c6580  TNetMessage deleting dtor
// FUNCTION: SH3 0x004c53b0  creator dtor
// FUNCTION: SH3 0x004c65a0  TNetMessage deleting dtor
// FUNCTION: SH3 0x004c53f0  creator dtor
// FUNCTION: SH3 0x004c65c0  TNetMessage deleting dtor
// FUNCTION: SH3 0x004c5430  creator dtor
// FUNCTION: SH3 0x004c65e0  TNetMessage deleting dtor
// FUNCTION: SH3 0x004c5470  creator dtor
// FUNCTION: SH3 0x004c6600  TNetMessage deleting dtor
// FUNCTION: SH3 0x004c54b0  creator dtor
// FUNCTION: SH3 0x004c6620  TNetMessage deleting dtor
// FUNCTION: SH3 0x004c54f0  creator dtor
// FUNCTION: SH3 0x004c6640  TNetMessage deleting dtor
// FUNCTION: SH3 0x004c5530  creator dtor
// FUNCTION: SH3 0x004c6660  TNetMessage deleting dtor
// FUNCTION: SH3 0x004c5570  creator dtor
// FUNCTION: SH3 0x004ba7f0  CUpdateLogicMsg adjustor -- lines 206-235 in the emission order (byte-identical adjustors bind in annotation-line order, item 109)
// FUNCTION: SH3 0x004ba800  CUpdateLogicMsg deleting dtor
// FUNCTION: SH3 0x004c6720  CCreateRndGrpInstMsg adjustor
// FUNCTION: SH3 0x004c6730  CCreateRndGrpInstMsg deleting dtor
// FUNCTION: SH3 0x004c67d0  CRemove3DInstMsg adjustor
// FUNCTION: SH3 0x004c67e0  CRemove3DInstMsg deleting dtor
// FUNCTION: SH3 0x004c69b0  CCreate3DInstMsg adjustor
// FUNCTION: SH3 0x004c69c0  CCreate3DInstMsg deleting dtor
// FUNCTION: SH3 0x004c6a40  CDisbandGroupMsg adjustor
// FUNCTION: SH3 0x004c6a50  CDisbandGroupMsg deleting dtor
// FUNCTION: SH3 0x004c6ad0  CDetachFromGroupMsg adjustor
// FUNCTION: SH3 0x004c6ae0  CDetachFromGroupMsg deleting dtor
// FUNCTION: SH3 0x004c6b60  CWPReachedMsg adjustor
// FUNCTION: SH3 0x004c6b70  CWPReachedMsg deleting dtor
// FUNCTION: SH3 0x004c6bf0  CSetGroupLeaderMsg adjustor
// FUNCTION: SH3 0x004c6c00  CSetGroupLeaderMsg deleting dtor
// FUNCTION: SH3 0x004c6c90  CUnitDestroyedMsg adjustor
// FUNCTION: SH3 0x004c6ca0  CUnitDestroyedMsg deleting dtor
// FUNCTION: SH3 0x004c6d90  CLocationReachedMsg adjustor
// FUNCTION: SH3 0x004c6da0  CLocationReachedMsg deleting dtor
// FUNCTION: SH3 0x004c6e70  CCreateAirStrikeMsg adjustor
// FUNCTION: SH3 0x004c6e80  CCreateAirStrikeMsg deleting dtor
// FUNCTION: SH3 0x004c7050  CMissLogicSaveMsg adjustor
// FUNCTION: SH3 0x004c7060  CMissLogicSaveMsg deleting dtor
// FUNCTION: SH3 0x004c72f0  CUnitsReportTimeISMsg adjustor
// FUNCTION: SH3 0x004c7300  CUnitsReportTimeISMsg deleting dtor
// FUNCTION: SH3 0x004c73d0  CEventsStateISMsg adjustor
// FUNCTION: SH3 0x004c73e0  CEventsStateISMsg deleting dtor
// FUNCTION: SH3 0x004c74a0  C3DUnitsDataMsg adjustor
// FUNCTION: SH3 0x004c74b0  C3DUnitsDataMsg deleting dtor
// FUNCTION: SH3 0x004c6ea0  CCreateAirStrikeMsg dtor
// FUNCTION: SH3 0x004c7ef0  creator Create
// FUNCTION: SH3 0x004c7f20  creator Create
// FUNCTION: SH3 0x004c7f50  creator Create
// FUNCTION: SH3 0x004c7f80  creator Create
// FUNCTION: SH3 0x004c7fb0  creator Create
// FUNCTION: SH3 0x004c7fe0  creator Create
// FUNCTION: SH3 0x004c8010  creator Create
// FUNCTION: SH3 0x004c8040  creator Create
// FUNCTION: SH3 0x004c8070  creator Create
// FUNCTION: SH3 0x004c80a0  creator Create
// FUNCTION: SH3 0x004c80d0  creator Create
// FUNCTION: SH3 0x004c8100  creator Create
// FUNCTION: SH3 0x004c8130  creator Create
// FUNCTION: SH3 0x004c8160  creator Create
// FUNCTION: SH3 0x004c8190  creator Create
// FUNCTION: SH3 0x0051b410  dynamic initializer
// FUNCTION: SH3 0x0051b430  dynamic initializer
// FUNCTION: SH3 0x0051b450  dynamic initializer
// FUNCTION: SH3 0x0051b470  dynamic initializer
// FUNCTION: SH3 0x0051b490  dynamic initializer
// FUNCTION: SH3 0x0051b4b0  dynamic initializer
// FUNCTION: SH3 0x0051b4d0  dynamic initializer
// FUNCTION: SH3 0x0051b4f0  dynamic initializer
// FUNCTION: SH3 0x0051b510  dynamic initializer
// FUNCTION: SH3 0x0051b530  dynamic initializer
// FUNCTION: SH3 0x0051b550  dynamic initializer
// FUNCTION: SH3 0x0051b570  dynamic initializer
// FUNCTION: SH3 0x0051b590  dynamic initializer
// FUNCTION: SH3 0x0051b5b0  dynamic initializer
// FUNCTION: SH3 0x0051b5d0  dynamic initializer
// FUNCTION: SH3 0x0051ca70  atexit destructor
// FUNCTION: SH3 0x0051ca90  atexit destructor
// FUNCTION: SH3 0x0051cab0  atexit destructor
// FUNCTION: SH3 0x0051cad0  atexit destructor
// FUNCTION: SH3 0x0051caf0  atexit destructor
// FUNCTION: SH3 0x0051cb10  atexit destructor
// FUNCTION: SH3 0x0051cb30  atexit destructor
// FUNCTION: SH3 0x0051cb50  atexit destructor
// FUNCTION: SH3 0x0051cb70  atexit destructor
// FUNCTION: SH3 0x0051cb90  atexit destructor
// FUNCTION: SH3 0x0051cbb0  atexit destructor
// FUNCTION: SH3 0x0051cbd0  atexit destructor
// FUNCTION: SH3 0x0051cbf0  atexit destructor
// FUNCTION: SH3 0x0051cc10  atexit destructor
// FUNCTION: SH3 0x0051cc30  atexit destructor
// END GENERATED ANNOTATIONS
#define STAB_SEL(fixed, orig)   orig
#endif                                  // ---------------------------------------------------------------------------
// CMisUnitsConfig members placed in this TU
namespace MsgNet { template <> inline void TObjectCreator<CUpdateLogicMsg, 0x6f>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<CCreateRndGrpInstMsg, 0x70>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<CRemove3DInstMsg, 0x71>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<CCreate3DInstMsg, 0x72>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<CDisbandGroupMsg, 0x73>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<CDetachFromGroupMsg, 0x74>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<CSetGroupLeaderMsg, 0x75>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<CWPReachedMsg, 0x76>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<CUnitDestroyedMsg, 0x77>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<CLocationReachedMsg, 0x78>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<CCreateAirStrikeMsg, 0x79>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<CMissLogicSaveMsg, 0x7a>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<CUnitsReportTimeISMsg, 0x7b>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<CEventsStateISMsg, 0x7c>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<C3DUnitsDataMsg, 0x7d>::operator delete(void *p) { EngFree(p); } } namespace MsgNet { template <> inline IBaseObject *TObjectCreator<CUpdateLogicMsg, 0x6f>::CreateObject/**/() { MN_L5(); return new("../MessageNet/IMessageNet.h", 285) CUpdateLogicMsg(false); } template <> inline IBaseObject *TObjectCreator<CCreateRndGrpInstMsg, 0x70>::CreateObject/**/() { MN_L5(); return new("../MessageNet/IMessageNet.h", 285) CCreateRndGrpInstMsg(false); } template <> inline IBaseObject *TObjectCreator<CRemove3DInstMsg, 0x71>::CreateObject/**/() { MN_L5(); return new("../MessageNet/IMessageNet.h", 285) CRemove3DInstMsg(false); } template <> inline IBaseObject *TObjectCreator<CCreate3DInstMsg, 0x72>::CreateObject/**/() { MN_L5(); return new("../MessageNet/IMessageNet.h", 285) CCreate3DInstMsg(false); } template <> inline IBaseObject *TObjectCreator<CDisbandGroupMsg, 0x73>::CreateObject/**/() { MN_L5(); return new("../MessageNet/IMessageNet.h", 285) CDisbandGroupMsg(false); } template <> inline IBaseObject *TObjectCreator<CDetachFromGroupMsg, 0x74>::CreateObject/**/() { MN_L5(); return new("../MessageNet/IMessageNet.h", 285) CDetachFromGroupMsg(false); } template <> inline IBaseObject *TObjectCreator<CSetGroupLeaderMsg, 0x75>::CreateObject/**/() { MN_L5(); return new("../MessageNet/IMessageNet.h", 285) CSetGroupLeaderMsg(false); } template <> inline IBaseObject *TObjectCreator<CWPReachedMsg, 0x76>::CreateObject/**/() { MN_L5(); return new("../MessageNet/IMessageNet.h", 285) CWPReachedMsg(false); } template <> inline IBaseObject *TObjectCreator<CUnitDestroyedMsg, 0x77>::CreateObject/**/() { MN_L5(); return new("../MessageNet/IMessageNet.h", 285) CUnitDestroyedMsg(false); } template <> inline IBaseObject *TObjectCreator<CLocationReachedMsg, 0x78>::CreateObject/**/() { MN_L5(); return new("../MessageNet/IMessageNet.h", 285) CLocationReachedMsg(false); } template <> inline IBaseObject *TObjectCreator<CCreateAirStrikeMsg, 0x79>::CreateObject/**/() { MN_L5(); return new("../MessageNet/IMessageNet.h", 285) CCreateAirStrikeMsg(false); } template <> inline IBaseObject *TObjectCreator<CMissLogicSaveMsg, 0x7a>::CreateObject/**/() { MN_L5(); return new("../MessageNet/IMessageNet.h", 285) CMissLogicSaveMsg(false); } template <> inline IBaseObject *TObjectCreator<CUnitsReportTimeISMsg, 0x7b>::CreateObject/**/() { MN_L5(); return new("../MessageNet/IMessageNet.h", 285) CUnitsReportTimeISMsg(false); } template <> inline IBaseObject *TObjectCreator<CEventsStateISMsg, 0x7c>::CreateObject/**/() { MN_L5(); return new("../MessageNet/IMessageNet.h", 285) CEventsStateISMsg(false); } template <> inline IBaseObject *TObjectCreator<C3DUnitsDataMsg, 0x7d>::CreateObject/**/() { MN_L5(); return new("../MessageNet/IMessageNet.h", 285) C3DUnitsDataMsg(false); } }  // FITTED (emission order, items 108/110): the creators' operator delete specialised (their ??_G out of the template block, after TMisNetMsg's: MisNet.h's MISNET_ORDER pre-instantiation) and CreateObject specialised (body and literal file/line as IMessageNet.h) on a 5-level late chain (after InstantSave)

// FUNCTION: SH3 0x004c4c00
void* CMisUnitsConfig::GetInterface(unsigned int iid, unsigned short cls)
{   MN_L1(); CUpdateLogicMsg::s_creator.GetCreator/**/(); CUpdateLogicMsg::s_creator.GetName/**/(); CCreateRndGrpInstMsg::s_creator.GetCreator/**/(); CCreateRndGrpInstMsg::s_creator.GetName/**/(); CRemove3DInstMsg::s_creator.GetCreator/**/(); CRemove3DInstMsg::s_creator.GetName/**/(); CCreate3DInstMsg::s_creator.GetCreator/**/(); CCreate3DInstMsg::s_creator.GetName/**/(); CDisbandGroupMsg::s_creator.GetCreator/**/(); CDisbandGroupMsg::s_creator.GetName/**/(); CDetachFromGroupMsg::s_creator.GetCreator/**/(); CDetachFromGroupMsg::s_creator.GetName/**/(); CSetGroupLeaderMsg::s_creator.GetCreator/**/(); CSetGroupLeaderMsg::s_creator.GetName/**/(); CWPReachedMsg::s_creator.GetCreator/**/(); CWPReachedMsg::s_creator.GetName/**/(); CUnitDestroyedMsg::s_creator.GetCreator/**/(); CUnitDestroyedMsg::s_creator.GetName/**/(); CLocationReachedMsg::s_creator.GetCreator/**/(); CLocationReachedMsg::s_creator.GetName/**/(); CCreateAirStrikeMsg::s_creator.GetCreator/**/(); CCreateAirStrikeMsg::s_creator.GetName/**/(); CMissLogicSaveMsg::s_creator.GetCreator/**/(); CMissLogicSaveMsg::s_creator.GetName/**/(); CUnitsReportTimeISMsg::s_creator.GetCreator/**/(); CUnitsReportTimeISMsg::s_creator.GetName/**/(); CEventsStateISMsg::s_creator.GetCreator/**/(); CEventsStateISMsg::s_creator.GetName/**/(); C3DUnitsDataMsg::s_creator.GetCreator/**/(); C3DUnitsDataMsg::s_creator.GetName/**/();  // FITTED: late inline (item 108) + dead direct references (item 107), no code
    if (iid == 0xdc4d7b64)
        return static_cast<MsgNet::ISaveLoad*>(this);
    return 0;
}

// FUNCTION: SH3 0x004c4c20
void CMisUnitsConfig::ConfigObject(unsigned int cfg)
{   MN_L1();  // FITTED: late inline (emission order, item 108)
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
void CCreateRndGrpInstMsg::Init(SIDNet to, SNetEntity* group, SNetEntity* inst, int count)
{
    m_To = to;
    m_group = group->m_netID;
    m_inst = inst->m_netID;
    m_count = count;
}

// FUNCTION: SH3 0x004c4af0
void CCreate3DInstMsg::Init(SIDNet to, SNetEntity* obj)
{
    m_To = to;
    m_obj = obj->m_netID;
}

// FUNCTION: SH3 0x004c4b20
void CDisbandGroupMsg::Init(SIDNet to, SNetGroup* group)
{
    m_To = to;
    m_group = group->m_netID;
}

// FUNCTION: SH3 0x004c4b50
void CWPReachedMsg::Init(SIDNet to, SNetEntity* unit, int wp)
{
    m_To = to;
    m_unit = unit->m_netID;
    m_nWaypoint = wp;
}

// FUNCTION: SH3 0x004c4b80
void CUnitDestroyedMsg::Init(SIDNet to, SNetEntity* unit, SIDNet killer, int cause, int tonnage)
{
    m_To = to;
    m_unit = unit->m_netID;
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
{   MN_L1();  // FITTED: late inline (emission order, item 108)
    CNetArchive* ar = (CNetArchive*)s; ((CUpdateLogicMsg*)this)->TMisNetMsg<0x6f>::GetObjectType/**/(); ((CCreateRndGrpInstMsg*)this)->TMisNetMsg<0x70>::GetObjectType/**/(); ((CRemove3DInstMsg*)this)->TMisNetMsg<0x71>::GetObjectType/**/(); ((CCreate3DInstMsg*)this)->TMisNetMsg<0x72>::GetObjectType/**/(); ((CDisbandGroupMsg*)this)->TMisNetMsg<0x73>::GetObjectType/**/(); ((CDetachFromGroupMsg*)this)->TMisNetMsg<0x74>::GetObjectType/**/(); ((CSetGroupLeaderMsg*)this)->TMisNetMsg<0x75>::GetObjectType/**/(); ((CWPReachedMsg*)this)->TMisNetMsg<0x76>::GetObjectType/**/(); ((CUnitDestroyedMsg*)this)->TMisNetMsg<0x77>::GetObjectType/**/(); ((CLocationReachedMsg*)this)->TMisNetMsg<0x78>::GetObjectType/**/(); ((CCreateAirStrikeMsg*)this)->TMisNetMsg<0x79>::GetObjectType/**/(); ((CMissLogicSaveMsg*)this)->TMisNetMsg<0x7a>::GetObjectType/**/(); ((CUnitsReportTimeISMsg*)this)->TMisNetMsg<0x7b>::GetObjectType/**/(); ((CEventsStateISMsg*)this)->TMisNetMsg<0x7c>::GetObjectType/**/(); ((C3DUnitsDataMsg*)this)->TMisNetMsg<0x7d>::GetObjectType/**/();  // FITTED: dead direct references (emission order), no code
    ar->Serialize(&m_To);
    ar->SerializeInt(m_nTick);
}

// FUNCTION: SH3 0x004c56d0
void CCreateRndGrpInstMsg::Serialize(CMsgStream* s)
{   MN_L1();  // FITTED: late inline (emission order, item 108)
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_group);
    ar->Serialize(&m_inst);
    ar->SerializeInt(m_count);
}

// FUNCTION: SH3 0x004c5720
void CCreate3DInstMsg::Serialize(CMsgStream* s)
{   MN_L1();  // FITTED: late inline (emission order, item 108)
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_obj);
}

// Identical code, folded with 0x4c5720 by the linker.
void CDisbandGroupMsg::Serialize(CMsgStream* s)
{   MN_L1();  // FITTED: late inline (emission order, codegen-recipes item 108)
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_group);
}

void CDetachFromGroupMsg::Serialize(CMsgStream* s)
{   MN_L1();  // FITTED: late inline (emission order, codegen-recipes item 108)
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_unit);
}

void CSetGroupLeaderMsg::Serialize(CMsgStream* s)
{   MN_L1();  // FITTED: late inline (emission order, codegen-recipes item 108)
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_unit);
}

void CLocationReachedMsg::Serialize(CMsgStream* s)
{   MN_L1();  // FITTED: late inline (emission order, codegen-recipes item 108)
    CNetArchive* ar = (CNetArchive*)s; if (0) *(CEarthCoords*)0 = *(CEarthCoords*)0;  // FITTED: dead direct reference (emission order), no code
    ar->Serialize(&m_To);
    ar->Serialize(&m_unit);
}

// FUNCTION: SH3 0x004c5750
void CCreateAirStrikeMsg::Init(SIDNet to, SNetEntity* base, int planes, int type, SNetEntity* target,
                               int side, CEarthCoords from, CEarthCoords dest)
{   MN_L1();  // FITTED: late inline (emission order, item 108)
    m_To = to;
    m_base = base->m_netID;
    m_nPlanes = planes;
    m_nType = type;
    m_target = target->m_netID;
    m_nSide = side;
    m_from = from;
    m_to = dest;
}

// FUNCTION: SH3 0x004c57e0
bool CMissLogicSaveMsg::OnReceive(IMessenger* m)
{   MN_L1();  // FITTED: late inline (emission order, item 108)
    char file[512];
    char base[512];
    SIDNet id = m_To;
    SMissionLogicState* logic = (SMissionLogicState*)MsgNet::GetDefaultIDManager()->FindObject(id); STAB_DO(if (!logic) return true)   // MIS-26
    logic->m_state[0] = m_state[0];
    logic->m_state[1] = m_state[1];
    logic->m_state[2] = m_state[2];
    logic->m_nScore = m_nScore;
    logic->m_nDate = m_nDate;
    logic->m_nTime = m_nTime;
    logic->m_dElapsed = m_dElapsed;
    logic->m_counters[0] = m_counters[0];
    logic->m_counters[1] = m_counters[1];
    logic->m_counters[2] = m_counters[2];
    logic->m_counters[3] = m_counters[3];
    logic->m_counters[4] = m_counters[4];
    logic->m_counters[5] = m_counters[5];
    logic->m_counters[6] = m_counters[6];
    logic->m_counters[7] = m_counters[7];
    logic->m_counters[8] = m_counters[8];
    logic->m_counters[9] = m_counters[9];
    logic->m_counters[10] = m_counters[10];
    logic->m_counters[11] = m_counters[11];
    sprintf(base, "%s\\%s", GetSaveLoadPath(), GetSaveLoadFile());
    sprintf(file, "%s.rms", base);
    logic->m_rms.Clear();
    logic->m_rms.Load(file, true);
    sprintf(file, "%s.rmr", base);
    logic->m_rmr.Clear();
    logic->m_rmr.Load(file, true);
    sprintf(file, "%s.clg", base);
    logic->m_clg.Clear();
    logic->m_clg.Load(file, true);
    sprintf(file, "%s.crp", base);
    logic->m_crp.Clear();
    logic->m_crp.Load(file, true);
    return true;
}

// FUNCTION: SH3 0x004c5970
bool CMissLogicSaveMsg::OnSend(IMessenger* m)
{   MN_L1();  // FITTED: late inline (emission order, item 108)
    char file[512];
    char base[512];
    SIDNet id = m_To;
    SMissionLogicState* logic = (SMissionLogicState*)MsgNet::GetDefaultIDManager()->FindObject(id); STAB_DO(if (!logic) return true)   // MIS-26 (the result is not used by the messenger)
    m_state[0] = logic->m_state[0];
    m_state[1] = logic->m_state[1];
    m_state[2] = logic->m_state[2];
    m_nScore = logic->m_nScore;
    m_nDate = logic->m_nDate;
    m_nTime = logic->m_nTime;
    m_dElapsed = logic->m_dElapsed;
    m_counters[0] = logic->m_counters[0];
    m_counters[1] = logic->m_counters[1];
    m_counters[2] = logic->m_counters[2];
    m_counters[3] = logic->m_counters[3];
    m_counters[4] = logic->m_counters[4];
    m_counters[5] = logic->m_counters[5];
    m_counters[6] = logic->m_counters[6];
    m_counters[7] = logic->m_counters[7];
    m_counters[8] = logic->m_counters[8];
    m_counters[9] = logic->m_counters[9];
    m_counters[10] = logic->m_counters[10];
    m_counters[11] = logic->m_counters[11];
    sprintf(base, "%s\\%s", GetSaveLoadPath(), GetSaveLoadFile());
    sprintf(file, "%s.rms", base);
    logic->m_rms.Save(file);
    sprintf(file, "%s.rmr", base);
    logic->m_rmr.Save(file);
    sprintf(file, "%s.clg", base);
    logic->m_clg.Save(file);
    sprintf(file, "%s.crp", base);
    logic->m_crp.Save(file);
    return true;
}

// FUNCTION: SH3 0x004c5ae0
bool CUnitsReportTimeISMsg::OnReceive(IMessenger* m)
{   MN_L1();  // FITTED: late inline (emission order, item 108)
    SSimUnit* obj = (SSimUnit*)FindSimObject(m_unit); STAB_DO(if (!obj) return true)   // MIS-26: unknown ID: the message is consumed
    switch (obj->GetTypeID()) {
    case SIMTYPE_EVENT:
        obj->m_dEventTime = m_dReportTime;
        break;
    case SIMTYPE_GROUP:
        ((CUnitGroup*)obj)->SetSecondsUntilReport(m_dReportTime);   // SimData's own class (fableL19): its members are not dllimport for clients, the call binds the import library's thunk 0x4d6862 by the real name.  The view CUnitGroupRT above is unused now and left in place (a declaration less redraws the heap-tied thunk batch).
        break;
    case SIMTYPE_UNIT:
        obj->m_dReportTime = m_dReportTime;
        break;
    }
    return true;
}

// FUNCTION: SH3 0x004c5b50
bool CEventsStateISMsg::OnReceive(IMessenger* m)
{   MN_L1();  // FITTED: late inline (emission order, item 108)
    SSimEvent* ev = (SSimEvent*)FindSimObject(m_event); STAB_DO(if (!ev) return true)   // MIS-26
    ev->m_bActive = m_bActive;
    ev->m_bDone = m_bDone;
    return true;
}

// FUNCTION: SH3 0x004c5b80
bool C3DUnitsDataMsg::OnReceive(IMessenger* m)
{   MN_L1();  // FITTED: late inline (emission order, item 108)
    SSimUnit* obj = (SSimUnit*)FindSimObject(m_unit); STAB_DO(if (!obj) return true)   // MIS-26
    switch (obj->GetTypeID()) {
    case SIMTYPE_GROUP:
        STAB_DO(if (!obj->m_pLeader) break) *(int*)((char*)obj->m_pLeader + 0x34) = m_data;   // MIS-26/MIS-08: leaderless group
        break;
    case SIMTYPE_UNIT:
        *(int*)&obj->m_pLeader = m_data;
        break;
    }
    return true;
}

// Shows the 3D object of a freshly created unit; the machine owning the unit simulates it.
// FUNCTION: SH3 0x004c5bd0
int CMisUnitsConfig::OnUnitSpawned(CUnit* unit, sObject* obj)
{   MN_L1();  // FITTED: late inline (emission order, item 108)
    bool local;
    if ((unit->m_nCommander == 1 || unit->m_nCommander == 0 && m_net.m_n2c20 == m_net.m_nLocalSlot)
        && GetMultiplayerMaster()->GetMode() != 2 && GetMultiplayerMaster()->GetMode() != 3)
        local = true;
    else
        local = false;
    unsigned char world;
    if (unit->m_nCommander == 0)
        world = g_pSim->m_pIDManager->SetCrtWorld((unsigned char)m_net.m_n2c20);
    else
        world = g_pSim->m_pIDManager->SetCrtWorld((unsigned char)unit->m_nPlayer);
    ShowUnitObject(obj, true, local);
    g_pSim->m_pIDManager->SetCrtWorld(world);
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
void CRemove3DInstMsg::Init(SIDNet to, S3DInstance* inst)
{   MN_L2();  // FITTED: late inline (emission order, item 108)
    m_To = to;
    m_inst = inst->m_netID;
    m_nClass = inst->m_nClass;
    m_nFlags = inst->m_nFlags;
    m_nType = inst->m_nType;
    CEarthCoords pos(*inst);
    m_pos.m_lTypeID = pos.m_lTypeID;
    m_pos.m_dX = pos.m_dX;
    m_pos.m_dZ = pos.m_dZ;
    m_pos.m_fY = pos.m_fY;
}

// FUNCTION: SH3 0x004c6880
void CRemove3DInstMsg::Serialize(CMsgStream* s)
{   MN_L2();  // FITTED: late inline (emission order, item 108)
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_inst);
    ar->SerializeDouble(m_pos.m_dX);
    ar->SerializeDouble(m_pos.m_dZ);
    ar->SerializeFloat(m_pos.m_fY);
    ar->SerializeInt(m_nClass);
    ar->SerializeInt(m_nFlags);
    ar->SerializeInt(m_nType);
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
{   MN_L2();  // FITTED: late inline (emission order, item 108)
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
{   MN_L2();  // FITTED: late inline (emission order, item 108)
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
{   MN_L2();  // FITTED: late inline (emission order, item 108)
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->SerializeUChar(&m_state[0]);
    ar->SerializeUChar(&m_state[1]);
    ar->SerializeUChar(&m_state[2]);
    ar->SerializeInt(m_nScore);
    ar->SerializeInt(m_nDate);
    ar->SerializeInt(m_nTime);
    ar->SerializeDouble(m_dElapsed);
    ar->SerializeInt(m_counters[0]);
    ar->SerializeInt(m_counters[1]);
    ar->SerializeInt(m_counters[2]);
    ar->SerializeInt(m_counters[3]);
    ar->SerializeInt(m_counters[4]);
    ar->SerializeInt(m_counters[5]);
    ar->SerializeInt(m_counters[6]);
    ar->SerializeInt(m_counters[7]);
    ar->SerializeInt(m_counters[8]);
    ar->SerializeInt(m_counters[9]);
    ar->SerializeInt(m_counters[10]);
    ar->SerializeInt(m_counters[11]);
}

// FUNCTION: SH3 0x004c72a0
CUnitsReportTimeISMsg::CUnitsReportTimeISMsg(bool owned) : Base(owned)
{
    m_Flags = 0;
    m_unit.machine = 0;
}

// FUNCTION: SH3 0x004c7330
void CUnitsReportTimeISMsg::Serialize(CMsgStream* s)
{   MN_L2();  // FITTED: late inline (emission order, item 108)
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
{   MN_L2();  // FITTED: late inline (emission order, item 108)
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_event);
    ar->SerializeUChar(&m_bActive);
    ar->SerializeUChar(&m_bDone);
}

// FUNCTION: SH3 0x004c7450
C3DUnitsDataMsg::C3DUnitsDataMsg(bool owned) : Base(owned)
{
    m_Flags = 0;
    m_unit.machine = 0;
}

// FUNCTION: SH3 0x004c74e0
void C3DUnitsDataMsg::Serialize(CMsgStream* s)
{   MN_L2();  // FITTED: late inline (emission order, item 108)
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_unit);
    ar->SerializeInt(m_data);
}

// Identical code, folded with 0x4c74e0 by the linker.
void CWPReachedMsg::Serialize(CMsgStream* s)
{   MN_L2();  // FITTED: late inline (emission order, codegen-recipes item 108)
    CNetArchive* ar = (CNetArchive*)s;
    ar->Serialize(&m_To);
    ar->Serialize(&m_unit);
    ar->SerializeInt(m_nWaypoint);
}






























// Instant save: replicate the unit report times, 3D unit data, event states and the
// mission-logic state to the messenger.
// FUNCTION: SH3 0x004c78e0
int CMisUnitsConfig::InstantSave(MsgNet::IMessenger* m, const char* const file, const char* const name)
{   MN_L3();  // FITTED: late inline (emission order, item 108)
    int i;
    for (i = 0; i < g_pSim->m_pMission->m_units.m_size; i++) {
        CUnit* unit = g_pSim->m_pMission->m_units.m_data[i];
        CUnitsReportTimeISMsg* msg = new(__FILE__, __LINE__) CUnitsReportTimeISMsg(); /*@845*/
        msg->Init(m_id, ((SNetEntity*)unit)->m_netID, ((SSimUnit*)unit)->m_dReportTime);
        MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
        if (unit->m_bPersistent) {



            C3DUnitsDataMsg* data = new(__FILE__, __LINE__) C3DUnitsDataMsg(); /*@852*/
            data->Init(m_id, ((SNetEntity*)unit)->m_netID, ((S3DInstance*)unit)->m_nType);
            MsgNet::GetDefaultMessenger()->Post(data, 0, 0);
        }
    }
    for (i = 0; i < g_pSim->m_pMission->m_groups.m_size; i++) {
        CUnitGroup* group = g_pSim->m_pMission->m_groups.m_data[i]; STAB_DO(if (!group->m_pLeader) continue)   // MIS-08: no report-time / 3D messages for a leaderless group


        CUnitsReportTimeISMsg* msg = new(__FILE__, __LINE__) CUnitsReportTimeISMsg(); /*@861*/
        msg->Init(m_id, ((SNetGroup*)group)->m_netID, ((SSimUnit*)group->m_pLeader)->m_dReportTime);
        MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
        if (group->m_pLeader->m_bPersistent) {



            C3DUnitsDataMsg* data = new(__FILE__, __LINE__) C3DUnitsDataMsg(); /*@868*/
            data->Init(m_id, ((SNetGroup*)group)->m_netID, ((S3DInstance*)group->m_pLeader)->m_nType);
            MsgNet::GetDefaultMessenger()->Post(data, 0, 0);
        }
    }
    for (int g = 0; g < g_pSim->m_pMission->m_randomGroups.m_size; g++) {
        CRandomUnitGroup* group = g_pSim->m_pMission->m_randomGroups.m_data[g];
        for (int j = 0; j < group->m_instances.m_size; j++) {
            CRandomUnitGroupInst* inst = group->m_instances.m_data[j];


            CUnitsReportTimeISMsg* msg = new(__FILE__, __LINE__) CUnitsReportTimeISMsg(); /*@879*/
            msg->Init(m_id, ((SNetEntity*)inst)->m_netID, ((SSimUnit*)inst)->m_dEventTime);
            MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
        }
    }
    for (i = 0; i < g_pSim->m_pMission->m_events.m_size; i++) {
        CEvent* ev = g_pSim->m_pMission->m_events.m_data[i];



        CEventsStateISMsg* msg = new(__FILE__, __LINE__) CEventsStateISMsg(); /*@889*/
        msg->Init(m_id, (SNetEvent*)ev);
        MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
    }


    CMissLogicSaveMsg* state = new(__FILE__, __LINE__) CMissLogicSaveMsg(); /*@895*/
    state->Init(m_id);
    MsgNet::GetDefaultMessenger()->Post(state, 0, 0);
    return 1;
}

// Replicated mission-logic events (server -> clients), dispatched by message type.
// FUNCTION: SH3 0x004c7530
bool CMisUnitsConfig::HandleMessage(MsgNet::IBaseObject* from)
{   MN_L2();  // FITTED: late inline (emission order, item 108)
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
        g_pContactsMgr->ForgetUnit((SContactUnit*)inst);
        g_pSim->m_pMission->CreateGroupFromRndGroupInst(group, inst);
        RandomSeed(seed);
        return true;
    }
    case 0x71: {
        CRemove3DInstMsg* msg = (CRemove3DInstMsg*)from;
        S3DInstance* unit = (S3DInstance*)FindSimObject(msg->m_inst);
        if (!unit)
            break;
        unit->m_nClass = msg->m_nClass;
        unit->m_nFlags = msg->m_nFlags;
        unit->m_nType = msg->m_nType;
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
} inline void MN_L1() {} inline void MN_L2() { MN_L2_2(); } inline void MN_L2_2() {} inline void MN_L3() { MN_L3_2(); } inline void MN_L3_2() { MN_L3_3(); } inline void MN_L3_3() {} inline void MN_L4() { MN_L4_2(); } inline void MN_L4_2() { MN_L4_3(); } inline void MN_L4_3() { MN_L4_4(); } inline void MN_L4_4() {} inline void MN_L5() { MN_L5_2(); } inline void MN_L5_2() { MN_L5_3(); } inline void MN_L5_3() { MN_L5_4(); } inline void MN_L5_4() { MN_L5_5(); } inline void MN_L5_5() {} extern const float g_mn52ab7c = -1000.0f;  // FITTED: late inlines, MN_Lk is k levels deep (emission order).  g_mn52ab7c: FITTED stand-in for the object's plain .rdata head 0x52ab7c, MisContacts.h's kContactUnknown (as in MisContacts / MisEvTrigObj / MisUnitsConfig / MisUnits); the include itself, and the same definition at the head of the file, flip the heap-tied thunk batch (13 / 14 bindings, fableL8)
