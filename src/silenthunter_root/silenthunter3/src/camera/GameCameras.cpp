// GameCameras.cpp - camera tags and their configurator (CameraManager.act, __FILE__
// .\GameCameras.cpp).  EngAlloc lines 25 and 54 must stay.
#include <stdio.h>
#include "GameCameras.h"
void __cdecl operator delete(void *p);   // defined at the end (operator new: CameraManager.h)
//
//
#include "../Stability/Stability.h"
CRuntimeCamUserData CamUserDataClass;

// (The comment lines around here are line-number padding for the EngAlloc calls on lines 25
// and 54.)
// CamUserData's Action runs once: it links the tag into CCameraManager::g_pDummiesList at the
// position given by its camera type and stops itself.  CCamUserDataCfg ("CamUserDataCfg", from
// TRuntime.H's TConfiguratorCtl) is a configurator controller: it applies its own copy of the
// CamUserData parameters to the n-th CamUserData instance ("InstaceOccurence", 0 = all).
//
//
//

// FUNCTION: CAMERAMANAGER 0x10001ec0
CRuntimeCamUserData::CRuntimeCamUserData()
{
    ExportClass("CamUserData", "Camera User Data.", (RuntimeCategory)1002,
                new(__FILE__, __LINE__) CCopyProp("Camera", "enum{Cam_None=-1, Cam_CommandRoomFree, Cam_Free, Cam_Periscope, Cam_InteriorFore, Cam_InteriorAft, Cam_ConningDeck, Cam_Binocular, Cam_DeckGun, Cam_RadioSonarRoom, Cam_FlakGun, Cam_A01Gun, Cam_A02Gun, Cam_NavigatorView, Cam_WeaponsOffView, Cam_ObjectView, Cam_ConningTower, Cam_ConningPeriscope, Cam_DeckGunZoom, Cam_UZO, Cam_RadioRoomFree, Cam_ConningTowerFree, Cam_HelmsmanView, Cam_HydrophoneView, Cam_RadioView, Cam_CaptainsBed, Cam_WatchView, Cam_Museum, Cam_ObsPeriscope}",
                                                  "Camera will be linked by this object", (void *)offsetof(CCamUserData, m_nCamera), 4, 0));
}
ENG_ASSERT_OFFSET(CCamUserData, m_nCamera, 0x40);

inline CCamUserData::CCamUserData(sRuntimeInstance **list) : sController(list)
{
}

// FUNCTION: CAMERAMANAGER 0x10001fb0
sRuntimeClass *CCamUserData::GetRuntimeClass() { return &CamUserDataClass; }

// FUNCTION: CAMERAMANAGER 0x10001fc0
void CCamUserData::Action(float dt)
{
    sPtrList *p = CCameraManager::g_pDummiesList;
    while (p && m_nCamera >= ((CCamUserData *)p->m_pData)->m_nCamera)
        p = (sPtrList *)p->next;
    m_Dummy.m_pData = this;
    m_Dummy.Link(STAB_SEL((sAutoList **)0, (sAutoList **)&p));   // UI-03: no link into the local p
    Stop();
}
// FUNCTION: CAMERAMANAGER 0x10002010
template <>
CCamUserDataCfg::Base::RuntimeClass::RuntimeClass()
{
    static char szInfo[128];
    static char szName[64];
    sprintf(szName, "%sCfg", name);
    sprintf(szInfo, "Parameters configurator for %s", name);
    ExportClass(szName, szInfo, (RuntimeCategory)1000, new(__FILE__, __LINE__) CCopyProp("InstaceOccurence", "int", "The instance occurrence to be configured; 0 = all ocurrences", (void *)0xA4, 4, 0));
    m_pProps->m_pChild->m_pOffset = (void *)0x50;
}
template <> CCamUserDataCfg::Base::RuntimeClass CCamUserDataCfg::Base::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> CCamUserDataCfg::Base::RuntimeClass CCamUserDataCfg::Base::rtClass{};
#endif

inline void __cdecl operator delete(void *p) { EngFree(p); }

// Header (GameCameras.h, TRuntime.H) and compiler-generated functions:
// FUNCTION: CAMERAMANAGER 0x10001f30
// CRuntimeCamUserData::GetClassID (folded with CCamUserData::GetClassID)
// FUNCTION: CAMERAMANAGER 0x10001f40
// CRuntimeCamUserData::`scalar deleting destructor' (folded with RuntimeClass's)
// FUNCTION: CAMERAMANAGER 0x10001f60
// CCamUserData::IsKindOf
// FUNCTION: CAMERAMANAGER 0x10001f90
// CCamUserData::~CCamUserData (the original calls it from the configurator's ??_G; ours inlines it: FUNC-EQ)
// FUNCTION: CAMERAMANAGER 0x100020c0
// CCopyProp::`scalar deleting destructor' (local)
// FUNCTION: CAMERAMANAGER 0x100020e0
// sPtrList::`scalar deleting destructor'
// FUNCTION: CAMERAMANAGER 0x10002100
// CCamUserData::Clone (inlines the copy constructor: __forceinline in GameCameras.h)
// FUNCTION: CAMERAMANAGER 0x10002160
// CRuntimeCamUserData::CreateInstance
// FUNCTION: CAMERAMANAGER 0x100021c0
// CCamUserData::`scalar deleting destructor'
// FUNCTION: CAMERAMANAGER 0x10002200
// TRuntime<CCamUserDataCfg,...>::RuntimeClass::CreateInstance
// FUNCTION: CAMERAMANAGER 0x10002240
// TConfiguratorCtl<CCamUserData,...>::TConfiguratorCtl(sRuntimeInstance **, sObject *)
// FUNCTION: CAMERAMANAGER 0x100022b0
// IConfigurator::Accept
// FUNCTION: CAMERAMANAGER 0x100022c0
// TConfiguratorCtl::Action
// FUNCTION: CAMERAMANAGER 0x10002320
// TConfiguratorCtl::Accept (0/1 in eax: TRUNTIME_ACCEPT_EXPR in build.json)
// FUNCTION: CAMERAMANAGER 0x10002340
// TConfiguratorCtl::GetSource
// FUNCTION: CAMERAMANAGER 0x10002350
// TRuntime::GetClassID (folded with RuntimeClass::GetClassID)
// FUNCTION: CAMERAMANAGER 0x10002360
// TRuntime::IsKindOf
// FUNCTION: CAMERAMANAGER 0x10002390
// TRuntime::GetRuntimeClass
// FUNCTION: CAMERAMANAGER 0x100023a0
// TConfiguratorCtl::`vector deleting destructor' adjustor thunk (IConfigurator)
// FUNCTION: CAMERAMANAGER 0x100023b0
// IConfigurator::Configure
// FUNCTION: CAMERAMANAGER 0x10002430
// CConfiguratorSweep::Message
// FUNCTION: CAMERAMANAGER 0x10002480
// IConfigurator::Apply
// FUNCTION: CAMERAMANAGER 0x100024d0
// IConfigurator::`scalar deleting destructor'
// FUNCTION: CAMERAMANAGER 0x100024f0
// CConfiguratorSweep::`scalar deleting destructor' (folded with sMessageSweep's)
// FUNCTION: CAMERAMANAGER 0x10002510
// TConfiguratorCtl::`scalar deleting destructor' (the original inlines the implicit dtor; FUNC-EQ)
// FUNCTION: CAMERAMANAGER 0x10002550
// TRuntime::Clone
// FUNCTION: CAMERAMANAGER 0x10002580
// TConfiguratorCtl::TConfiguratorCtl(TConfiguratorCtl &)
// FUNCTION: CAMERAMANAGER 0x10002610
// TRuntime::`scalar deleting destructor'
