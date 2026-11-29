// HideObj.cpp - "HideObj" and its configurator "HideObjCfg" (CameraBehavior.act, __FILE__
// .\HideObj.cpp; EngAlloc lines 23, 24, 40 and 77 must stay).
#include <stdio.h>
#include <string.h>
#include "../../Utils/TRuntime.h"   // (the original included it by the absolute path e:\ubi_projects\...\utils\TRuntime.H)
#include "HideObj.h"

// HideObj: each frame the camera manager is asked for the active camera type (0xCE48E00A);
// if it is one of "CamerasList", the object (and with it its subhierarchy) is made invisible
// and flag bit 0 at +0xB1 is set (meaning not known), otherwise it is shown again.  Typical use:
// hiding parts of the boat model that would block an interior or periscope view.
// The camera manager is looked up on the first Action (on the scene camera).
// HideObjCfg is the matching configurator controller (TRuntime.H's TConfiguratorCtl).
//
// (The comment lines in this file are line-number padding: the EngAlloc calls on lines 23,
// 24, 40 and 77 keep their original __LINE__ values.)
//
//
// FUNCTION: CAMERABEHAVIOR 0x10007710
CRuntimeHideObj::CRuntimeHideObj()
{
    ExportClass("HideObj", "Hide this object (with its subhierarchy) if the active camera is in the cameras list", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CListProp("CamerasList", "List of cameras (right click -> add new entry)", (void *)0x44, (void *)0x40, 4,
        new(__FILE__, __LINE__) CCopyProp("Camera", "enum{Cam_None=-1, Cam_CommandRoomFree, Cam_Free, Cam_Periscope, Cam_InteriorFore, Cam_InteriorAft, Cam_ConningDeck, Cam_Binocular, Cam_DeckGun, Cam_RadioSonarRoom, Cam_FlakGun, Cam_A01Gun, Cam_A02Gun, Cam_NavigatorView, Cam_WeaponsOffView, Cam_ObjectView, Cam_ConningTower, Cam_ConningPeriscope, Cam_DeckGunZoom, Cam_UZO, Cam_RadioRoomFree, Cam_ConningTowerFree, Cam_HelmsmanView, Cam_HydrophoneView, Cam_RadioView, Cam_CaptainsBed, Cam_WatchView, Cam_Museum, Cam_ObsPeriscope}",
                                          "Hide when this camera is active", (void *)0, 4, 0), 0));
}
CRuntimeHideObj g_HideObjClass;

//
//
//
//
//
// FUNCTION: CAMERABEHAVIOR 0x10007830
CHideObj::CHideObj(CHideObj &other) : sController(other)
{
    m_nCams = other.m_nCams;
    m_pCams = 0;
    if (m_nCams) {
        m_pCams = new(__FILE__, __LINE__) int[m_nCams];
        if (m_pCams)
            memcpy(m_pCams, other.m_pCams, m_nCams * 4);
    }
    m_pCamCtl = 0;
}

// FUNCTION: CAMERABEHAVIOR 0x100078a0
sRuntimeClass *CHideObj::GetRuntimeClass() { return &g_HideObjClass; }

// FUNCTION: CAMERABEHAVIOR 0x100078b0
void CHideObj::Action(float dt)
{
    if (!m_pCamCtl) {
        if (target) m_pCamCtl = utl::FindCtl(sCamera::camlist, CAMERACTL_CLASSID, false);
        return;
    }
    int cam = m_pCamCtl->Message(CAMMSG_GETCAMERA, 0, 0);
    bool found = false;
    int i = 0;
    do {
        if (i >= m_nCams)
            break;
        found = m_pCams[i] == cam;
        i++;
    } while (!found);
    ((sObject *)target)->visible = !found;
    if (found) ((sObject *)target)->_unk_0xb1 |= 1;
    else ((sObject *)target)->_unk_0xb1 &= ~1;
}

// FUNCTION: CAMERABEHAVIOR 0x10007940
template <>
HideObjCfg::Base::RuntimeClass::RuntimeClass()
{
    static char szInfo[128]; static char szName[64];
    sprintf(szName, "%sCfg", name); sprintf(szInfo, "Parameters configurator for %s", name);
    ExportClass(szName, szInfo, (RuntimeCategory)1000, new(__FILE__, __LINE__) CCopyProp("InstaceOccurence", "int", "The instance occurrence to be configured; 0 = all ocurrences", (void *)0x9C, 4, 0));
    m_pProps->m_pChild->m_pOffset = (void *)0x50;
}
template <> HideObjCfg::Base::RuntimeClass HideObjCfg::Base::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> HideObjCfg::Base::RuntimeClass HideObjCfg::Base::rtClass{};
#endif

// FUNCTION: CAMERABEHAVIOR 0x10007a80
CHideObj::~CHideObj() { EngFree(m_pCams); }

// Header (HideObj.h, TRuntime.H) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x100077c0
// CRuntimeHideObj::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x100077f0
// CHideObj::GetClassID (folded with the runtime class's)
// FUNCTION: CAMERABEHAVIOR 0x10007800
// CHideObj::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x100079f0
// TRuntime<HideObjCfg,...>::GetClassID (folded with RuntimeClass::GetClassID)
// FUNCTION: CAMERABEHAVIOR 0x10007a00
// CHideObj::Clone
// FUNCTION: CAMERABEHAVIOR 0x10007a30
// CRuntimeHideObj::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x10007aa0
// CHideObj::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10007ae0
// TRuntime<HideObjCfg,...>::RuntimeClass::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x10007b20
// TConfiguratorCtl<CHideObj,...>::TConfiguratorCtl(sRuntimeInstance **, sObject *)
// FUNCTION: CAMERABEHAVIOR 0x10007b80
// TConfiguratorCtl::Accept (IConfigurator)
// FUNCTION: CAMERABEHAVIOR 0x10007ba0
// TRuntime<HideObjCfg,...>::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10007bd0
// TRuntime<HideObjCfg,...>::GetRuntimeClass
// FUNCTION: CAMERABEHAVIOR 0x10007be0
// TConfiguratorCtl::`vector deleting destructor' adjustor thunk (IConfigurator)
// FUNCTION: CAMERABEHAVIOR 0x10007bf0
// TRuntime<HideObjCfg,...>::Clone
// FUNCTION: CAMERABEHAVIOR 0x10007c20
// TConfiguratorCtl::TConfiguratorCtl(TConfiguratorCtl &)
// FUNCTION: CAMERABEHAVIOR 0x10007c80
// TConfiguratorCtl::`scalar deleting destructor'
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
