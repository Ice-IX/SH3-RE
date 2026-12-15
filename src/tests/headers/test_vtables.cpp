// test_vtables.cpp - reconstructions of real sh3.exe functions that make virtual
// calls on engine interfaces, used to prove the vtable slot order (and class layouts)
// of the engine headers: each function must compile to the bytes of the original.
//
//   python E:\SH3\re\tools\cc.py test_vtables.cpp -o %TEMP%\test_vtables.obj
//   python E:\SH3\re\archive\tools\match.py E:\SH3\vanilla\sh3.exe.vanilla nul %TEMP%\test_vtables.obj ^
//       --at ?InstantSave@TstMsgE@@UAEHPAVIMessenger@MsgNet@@QBD1@Z=40a660 ^
//       --at ??_GTstMsgE@@UAEPAXI@Z=40d5b0  --at ??_GTstMsgA@@UAEPAXI@Z=482e30 ^
//       --at ?TstTimeCompr@@YAXXZ=402900   --at ?Shutdown@TstInit@@QAEXXZ=401650 ^
//       --at ?Reset@TstNetObj@@QAEXXZ=40abd0
//   (check_vtables.py runs exactly this.)
//
// Proven slots: IMessenger[1], IIDManager[0], ITimeComprManager[6],
// IManagerInit[2], ISaveLoad layout/dtor chain, CMessage size 0x24 and its
// IBaseObject/IMessage subobject order, SIDNet size/alignment, inline EngFree delete.
#include "../../silenthunter_root/silenthunter3/src/Kernel/Kernel.h"
#include "../../silenthunter_root/silenthunter3/src/MessageNet/IMessageNet.h"
#include "../../silenthunter_root/silenthunter3/src/Utils/Utils.h"
#include "../../silenthunter_root/silenthunter3/src/FileManager/FileManager.h"

using namespace MsgNet;

// --- 0x40a660 / 0x40d5b0: a message that is also an ISaveLoad -------------------
// InstantSave posts itself to the messenger: IMessenger slot 1 (+4) with (msg,0,0);
// the IMessage subobject is at +4, the ISaveLoad subobject at +0x24 (sizeof CMessage).
// 0x40d5b0 is its compiler-generated scalar deleting destructor
// (~ISaveLoad, ~CMessage through the imports, then the inline EngFree delete).
class TstMsgE : public CMessage, public ISaveLoad
{
public:
    TstMsgE();
    virtual void Serialize(CMsgStream *s);
    virtual unsigned short GetClassID();
    virtual int InstantSave(IMessenger *messenger, char const *const file, char const *const name);
};
TstMsgE::TstMsgE() : CMessage(false) {}

int TstMsgE::InstantSave(IMessenger *messenger, char const *const, char const *const)
{
    messenger->Post(this, 0, 0);
    return 1;
}

// --- 0x482e30: scalar deleting destructor of a message owning a network ID ------
// IIDManager slot 0 (+0) receives the SIDNet by value.
class TstMsgA : public CMessage
{
public:
    SIDNet m_ObjID;     // +0x24
    TstMsgA();
    virtual ~TstMsgA()
    {
        if (!m_ObjID.IsNil())
            GetDefaultIDManager()->ReleaseID(m_ObjID);
    }
    virtual void Serialize(CMsgStream *s);
    virtual unsigned short GetClassID();
};
TstMsgA::TstMsgA() : CMessage(false) {}

// --- 0x40abd0: releases an object ID and resets the owner -----------------------
struct TstNetObj
{
    char   _pad_0x000[0x1F2];
    SIDNet m_ID;                 // +0x1F2
    char   _pad_0x1f6[0x848 - 0x1F6];
    int    m_848;                // +0x848
    char   _pad_0x84c[0x8C8 - 0x84C];
    int    m_8c8;                // +0x8C8
    void Reset();
    void Done();                 // 0x4c4d80 (empty in sh3.exe)
};
void TstNetObj::Reset()
{
    GetDefaultIDManager()->ReleaseID(m_ID);
    m_ID.SetNil();
    m_848 = 0;
    m_8c8 = -1;
    Done();
}

// --- 0x402900: ITimeComprManager slot 6 (+0x18) with (1, 1.0f) ---------------
bool TstIsFlag(void *p);         // 0x50f690
void TstApply();                 // 0x50f660
extern char TstFlagData[];       // 0x51de6c
void TstTimeCompr()
{
    if (TstIsFlag(TstFlagData))
        TstApply();
    GetTimeComprManager()->DoCommand(1, 1.0f);
}

// --- 0x401650: IManagerInit slot 2 (+8) ----------------------------------------
struct TstInit
{
    int   m_nCount;   // +0
    void *m_pData;    // +4
    void Shutdown();
};
void TstInit::Shutdown()
{
    IManagerInit::GetInitManager()->DeinitGroup(0x544533B4);
    if (m_nCount)
        EngFree(m_pData);
    IManagerInit::GetInitManager()->DeinitGroup(0xC7E74714);
}

// --- 0x4d7620: reads the time-compression table from an ini file ----------------
// CIniFile slot 12 (+0x30) GetPrivateProfileFloat (float return),
// ITimeComprManager slots 3 (+0xc) and 4 (+0x10).
struct TstTimeComprCfg
{
    void Load(CIniFile *ini);
};
void TstTimeComprCfg::Load(CIniFile *ini)
{
    for (int i = 0; i < 15; i++)
    {
        char const *key = GetTimeComprManager()->GetComprName(i);
        float f = ini->GetPrivateProfileFloat("TIME COMPRESSION", key, -1.0f);
        GetTimeComprManager()->SetCompr(i, f);
    }
}

// --- vtable offsets of engine classes (compile-time listing; see check_vtables.py) ---
// Each function makes one virtual call; check_vtables.py reads the displacement of
// the `call [reg+disp]` from the object code and compares it with the slot below.
#define VCALL_TEST(name, expr) void Tst_V_##name(void *p) { expr; }
VCALL_TEST(sVirtual_GetClassID_04, ((sVirtual *)p)->GetClassID())
VCALL_TEST(sVirtual_Message_0c, ((sVirtual *)p)->Message(0, 0, 0))
VCALL_TEST(sAutoList_SweepSubObjects_10, ((sAutoList *)p)->SweepSubObjects(0, 0))
VCALL_TEST(sRuntimeInstance_Clone_14, ((sRuntimeInstance *)p)->Clone())
VCALL_TEST(sRuntimeInstance_GetData_20, ((sRuntimeInstance *)p)->GetData(0, 0))
VCALL_TEST(sRefTarget_DeleteMe_28, ((sRefTarget *)p)->DeleteMe())
VCALL_TEST(sObject_AddChild_2c, ((sObject *)p)->AddChild(0))
VCALL_TEST(sObject_HierarchySweep_40, ((sObject *)p)->HierarchySweep(0, 0, 0))
VCALL_TEST(sCamera_SetWorld_48, ((sCamera *)p)->SetWorld(0))
VCALL_TEST(sCamera_Render_50, ((sCamera *)p)->Render())
VCALL_TEST(sController_Assign_34, ((sController *)p)->Assign(0, 0, 0))
VCALL_TEST(sKeyController_ComputeValue_38, ((sKeyController *)p)->ComputeValue(0, 0.0f))
VCALL_TEST(sRenderController_AfterRender_3c, ((sRenderController *)p)->AfterRender(0, 0, false))
VCALL_TEST(sGeometry_UpdateDrawList_30, ((sGeometry *)p)->UpdateDrawList(0, 0, false))
VCALL_TEST(sSector_InSector_44, { float v[3]; ((sSector *)p)->InSector(v); })
VCALL_TEST(sLight_Affect_44, ((sLight *)p)->Affect(0))
VCALL_TEST(sRuntimeClass_GetData_20, ((sRuntimeClass *)p)->GetData(0, 0, 0))
VCALL_TEST(sInput_SetMouseSenzitivity_08, ((sInput *)p)->SetMouseSenzitivity(0, 0))
VCALL_TEST(cAnswer_AcceptConnexion_0c, ((cAnswer *)p)->AcceptConnexion())
VCALL_TEST(IMessage_OnReceive_30, ((IMessage *)p)->OnReceive(0))
VCALL_TEST(IMessage_DeleteMe_64, ((IMessage *)p)->DeleteMe())
VCALL_TEST(IBaseObject_HandleMessage_0c, ((IBaseObject *)p)->HandleMessage(0))
VCALL_TEST(ISaveLoad_InstantSave_04, ((ISaveLoad *)p)->InstantSave(0, 0, 0))
VCALL_TEST(IObjectCreator_CreateObject_08, ((IObjectCreator *)p)->CreateObject())
VCALL_TEST(utl_CString_opassign_cstr_04, *((utl::CString *)p) = "x")
VCALL_TEST(utl_CString_opplus_0c, *((utl::CString *)p) += "x")
