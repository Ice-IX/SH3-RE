// ShellManager.cpp - "ShellUserData" and its configurator (SH3Controllers.act).  Partial: only the
// runtime classes, the user data and the exported configurator rtClass (TRuntime.H, attested as
// "e:\...\src\utils\TRuntime.H") are reconstructed.
#include <stdio.h>
#include "../Utils/TRuntime.h"   // (the original included it by the absolute path e:\ubi_projects\...\utils\TRuntime.H)
#include "ShellManager.h"

typedef TConfiguratorCtl<CShellUserData, (int)SHELLUSERDATA_CFG_CLASSID, CRuntimeShellUserData> ShellUserDataCfg;

// "ShellUserData" (category 1002): tags an object (a gun position on a boat model) with the gun
// slot it stands for ("GunPos": DeckGun, PortGun, StarbGun, MainFlak, MainFlak1, MainFlak2, or
// -1 none), so the game's shell manager can link the gun's ammunition handling to it.  The
// shell manager itself is not part of this reconstruction (the header's original contents
// before CShellUserData are not known).  "ShellUserDataCfg" is the generic configurator
// controller (TRuntime.H): it applies its own GunPos to the n-th ShellUserData instance
// ("InstaceOccurence", 0 = all).
// FUNCTION: SH3CONTROLLERS 0x10010590
CRuntimeShellUserData::CRuntimeShellUserData()
{
    ExportClass("ShellUserData", "Shell User Data.", (RuntimeCategory)1002, new(__FILE__, __LINE__) CCopyProp("GunPos", "enum{Gun_None=-1, Gun_DeckGun, Gun_PortGun, Gun_StarbGun, Gun_MainFlak, Gun_MainFlak1, Gun_MainFlak2}", "ShellManager will be linked by this object", (void *)offsetof(CShellUserData, m_nGunPos), 4, 0));
}
ENG_ASSERT_OFFSET(CShellUserData, m_nGunPos, 0x40);
CRuntimeShellUserData g_ShellUserDataClass;

// FUNCTION: SH3CONTROLLERS 0x10010640
sRuntimeClass *CShellUserData::GetRuntimeClass() { return &g_ShellUserDataClass; }

// FUNCTION: SH3CONTROLLERS 0x10010650
template <>
ShellUserDataCfg::Base::RuntimeClass::RuntimeClass()
{
    static char szInfo[128];
    static char szName[64];
    sprintf(szName, "%sCfg", name); sprintf(szInfo, "Parameters configurator for %s", name);
    ExportClass(szName, szInfo, (RuntimeCategory)1000, new(__FILE__, __LINE__) CCopyProp("InstaceOccurence", "int", "The instance occurrence to be configured; 0 = all ocurrences", (void *)offsetof(ShellUserDataCfg, m_nOccurrence), 4, 0));
    m_pProps->m_pChild->m_pOffset = (void *)offsetof(ShellUserDataCfg, m_Data);
}
ENG_ASSERT_OFFSET(ShellUserDataCfg, m_nOccurrence, 0x94);
ENG_ASSERT_OFFSET(ShellUserDataCfg, m_Data, 0x50);
template <> ShellUserDataCfg::Base::RuntimeClass ShellUserDataCfg::Base::rtClass;
#if _MSC_VER >= 1900    // C++: without an initializer the line above only declares it (VC7.1 defined it)
template <> ShellUserDataCfg::Base::RuntimeClass ShellUserDataCfg::Base::rtClass{};
#endif

// Header (ShellManager.h, TRuntime.H) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10010600
// CShellUserData::GetClassID (folded with CRuntimeShellUserData::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10010610
// CShellUserData::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10010700
// CShellUserData::Clone
// FUNCTION: SH3CONTROLLERS 0x10010740
// CRuntimeShellUserData::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10010780
// CShellUserData::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x100107b0
// TRuntime<ShellUserDataCfg,...>::RuntimeClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x100107f0
// TConfiguratorCtl<CShellUserData,...>::TConfiguratorCtl(sRuntimeInstance **, sObject *)
// FUNCTION: SH3CONTROLLERS 0x10010850
// IConfigurator::Accept (TRuntime.H)
// FUNCTION: SH3CONTROLLERS 0x10010860
// TConfiguratorCtl<CShellUserData,...>::Action
// FUNCTION: SH3CONTROLLERS 0x100108c0
// TConfiguratorCtl<CShellUserData,...>::Accept
// FUNCTION: SH3CONTROLLERS 0x100108e0
// TConfiguratorCtl<CShellUserData,...>::GetSource
// FUNCTION: SH3CONTROLLERS 0x100108f0
// TRuntime<ShellUserDataCfg,...>::GetClassID
// FUNCTION: SH3CONTROLLERS 0x10010900
// TRuntime<ShellUserDataCfg,...>::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10010930
// TRuntime<ShellUserDataCfg,...>::GetRuntimeClass
// FUNCTION: SH3CONTROLLERS 0x10010940
// TConfiguratorCtl<CShellUserData,...>::`vector deleting destructor' adjustor thunk
// FUNCTION: SH3CONTROLLERS 0x10010950
// IConfigurator::Configure
// FUNCTION: SH3CONTROLLERS 0x100109d0
// CConfiguratorSweep::Message
// FUNCTION: SH3CONTROLLERS 0x10010a20
// IConfigurator::Apply
// FUNCTION: SH3CONTROLLERS 0x10010a70
// CConfiguratorSweep::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10010a90
// IConfigurator::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10010ab0
// TConfiguratorCtl<CShellUserData,...>::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10010ad0
// TConfiguratorCtl<CShellUserData,...>::~TConfiguratorCtl
// FUNCTION: SH3CONTROLLERS 0x10010b00
// TRuntime<ShellUserDataCfg,...>::Clone
// FUNCTION: SH3CONTROLLERS 0x10010b30
// TConfiguratorCtl<CShellUserData,...>::TConfiguratorCtl(TConfiguratorCtl &)
// FUNCTION: SH3CONTROLLERS 0x10010ba0
// TRuntime<ShellUserDataCfg,...>::`scalar deleting destructor' (ICF-folded with the plain controllers')
