// CameraParams.cpp - "CameraParams" and its configurator (CameraBehavior.act, __FILE__
// .\CameraParams.cpp; EngAlloc lines 13 and 27-36 must stay).
#include <stdio.h>
#include <math.h>
#include "../../Utils/TRuntime.h"   // (the original included it by the absolute path e:\ubi_projects\...\utils\TRuntime.H)
#include "CameraParams.h"
#include "../../Stability/Stability.h"
STAB_SWITCH(ClampCameraZoom, 1)         // GD-13

// FUNCTION: CAMERABEHAVIOR 0x100032c0
template <>
CameraParamsCfg::Base::RuntimeClass::RuntimeClass()
{
    static char szInfo[128]; static char szName[64]; sprintf(szName, "%sCfg", name); sprintf(szInfo, "Parameters configurator for %s", name);
    ExportClass(szName, szInfo, (RuntimeCategory)1000, new(__FILE__, __LINE__) CCopyProp("InstaceOccurence", "int", "The instance occurrence to be configured; 0 = all ocurrences", (void *)0xD8, 4, 0));
    m_pProps->m_pChild->m_pOffset = (void *)0x50;
}
template <> CameraParamsCfg::Base::RuntimeClass CameraParamsCfg::Base::rtClass CAMERAPARAMS_RTCLASS_INIT;

// CameraParams: while its camera is active, the scene camera uses this view angle (full
// vertical/horizontal field of view in degrees, stored by the engine as tan(angle / 2)), near
// clip and far distance (both entered in 0.1 m) and the normalized viewport; the previous
// values are saved on activation and restored on deactivation.  (These lines are padding:
// the EngAlloc calls must stay on lines 27-36.)
// FUNCTION: CAMERABEHAVIOR 0x10002b60
CRuntimeCameraParams::CRuntimeCameraParams()
{
    ExportClass("CameraParams", "CameraParams Action Controller.", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("AngularAngle", "float?=39", "The angular angle [deg]", (void *)0x40, 4,
        new(__FILE__, __LINE__) CCopyProp("ClipDistance", "float?=0.8", "The clipping distance [m]", (void *)0x44, 4,
        new(__FILE__, __LINE__) CCopyProp("FarDistance", "float?=10000", "The maximum distance on Z axis [m]", (void *)0x48, 4,
        new(__FILE__, __LINE__) CCopyProp("FreeMode", "bool", "Receive action if game in pause mode", (void *)0x4C, 1,
        new(__FILE__, __LINE__) CCopyProp("Environment", "enum { Cam_Type_Interior = 1, Cam_Type_Periscope, Cam_Type_Exterior}", "Use to specify the interior", (void *)0x50, 4,
        new(__FILE__, __LINE__) CGroupProp("Viewport", "Normalized viewport coordinates", 0,
            new(__FILE__, __LINE__) CCopyProp("Left", "float", "Left", (void *)0x54, 4,
            new(__FILE__, __LINE__) CCopyProp("Right", "float", "Right", (void *)0x58, 4,
            new(__FILE__, __LINE__) CCopyProp("Top", "float", "Top", (void *)0x5C, 4,
            new(__FILE__, __LINE__) CCopyProp("Bottom", "float", "Bottom", (void *)0x60, 4, 0)))), 0)))))));
}
CRuntimeCameraParams g_CameraParamsClass;

// FUNCTION: CAMERABEHAVIOR 0x10002e60
CCameraParams::CCameraParams(sRuntimeInstance **list, sObject *) : sController(list)
{
    m_fAngle = 39.0f;
    m_fClip = 0.8f;
    m_fFar = 10000.0f;
    m_bFreeMode = false;
    m_nEnvironment = 1;
    m_Viewport[0] = 0;
    m_Viewport[1] = 1.0f;
    m_Viewport[2] = 1.0f;
    m_Viewport[3] = 0;
    m_SavedViewport[0] = 0;         // FITTED order (rsw pass): the saved viewport before the saved
    m_SavedViewport[1] = 1.0f;      // projection, in both constructors (codegen-recipes item 40)
    m_SavedViewport[2] = 1.0f;
    m_SavedViewport[3] = 0;
    m_fSavedFov = 0.5f;
    m_fSavedNear = 0.5f;
    m_fSavedFar = 1000.0f;
    m_fZoom = 0;
    m_bActive = false;
}

// FUNCTION: CAMERABEHAVIOR 0x10002f10
CCameraParams::CCameraParams(CCameraParams &other) : sController(other)
{
    m_fAngle = other.m_fAngle;
    m_fClip = other.m_fClip;
    m_fFar = other.m_fFar;
    m_bFreeMode = other.m_bFreeMode;
    m_nEnvironment = other.m_nEnvironment;
    m_Viewport[0] = other.m_Viewport[0];
    m_Viewport[1] = other.m_Viewport[1];
    m_Viewport[2] = other.m_Viewport[2];
    m_Viewport[3] = other.m_Viewport[3];
    m_SavedViewport[0] = 0;
    m_SavedViewport[1] = 1.0f;
    m_SavedViewport[2] = 1.0f;
    m_SavedViewport[3] = 0;
    m_fSavedFov = 0.5f;
    m_fSavedNear = 0.5f;
    m_fSavedFar = 1000.0f;
    m_fZoom = 0;
    m_bActive = false;
}

// FUNCTION: CAMERABEHAVIOR 0x10002fa0
sRuntimeClass *CCameraParams::GetRuntimeClass() { return &g_CameraParamsClass; }

#define CAMF(cam, ofs) FLD(float, cam, ofs)

// FUNCTION: CAMERABEHAVIOR 0x10002fb0
void CCameraParams::ApplyViewport(bool restore)
{
    sCamera *cam = sCamera::camlist;
    if (restore) {
        cam->SetParameters(m_SavedViewport[0], m_SavedViewport[3], m_SavedViewport[1], m_SavedViewport[2],
                           cam->zFar, cam->zNear, cam->_unk_0xe4, 1.0f, 0, 0);
        return;
    }
    m_SavedViewport[0] = CAMF(cam, 0xB4);
    m_SavedViewport[1] = CAMF(cam, 0xBC);
    m_SavedViewport[2] = CAMF(cam, 0xC0);
    m_SavedViewport[3] = CAMF(cam, 0xB8);
    cam->SetParameters(m_Viewport[0], m_Viewport[3], m_Viewport[1], m_Viewport[2],
                       cam->zFar, cam->zNear, cam->_unk_0xe4, 1.0f, 0, 0);
}

// Smooth zoom: a pending change m_fZoom (in units of tan(fov / 2)) is applied at a rate of
// 1.0 per second; a positive pending value narrows the field of view (zooms in).
// FUNCTION: CAMERABEHAVIOR 0x10003050
void CCameraParams::Action(float dt)
{
    if (m_fZoom == 0.0f)
        return;
    float step;
    if (m_fZoom < 0.0f) {
        step = dt;
        m_fZoom += dt;
        if (m_fZoom > 0.0f) {
            step = dt - m_fZoom;
            m_fZoom = 0;
        }
    } else {
        step = -dt;
        m_fZoom -= dt;
        if (m_fZoom < 0.0f) {
            step -= m_fZoom;
            m_fZoom = 0;
        }
    }
    sCamera *cam = sCamera::camlist;
    float fov = cam->_unk_0xe4 + step;
    if (STAB_FIX(ClampCameraZoom)) {
        // GD-13 (B, ClampCameraZoom): keep tan(fov / 2) in 0.05..3 (about 5.7 to 143 degrees) so that unpaired
        // zoom steps cannot drive the view angle to 0 or below.  Only in the step's direction: a camera whose data
        // already lies outside the range is not snapped to it.
        float cur = cam->_unk_0xe4;
        if (step < 0.0f) {
            float lo = cur < 0.05f ? cur : 0.05f;
            if (fov < lo)
                fov = lo;
        } else {
            float hi = cur > 3.0f ? cur : 3.0f;
            if (fov > hi)
                fov = hi;
        }
    }
    cam->SetParameters(CAMF(cam, 0xB4), CAMF(cam, 0xB8), CAMF(cam, 0xBC), CAMF(cam, 0xC0),
                       cam->zFar, cam->zNear, fov, 1.0f, 0, 0);
}

// 0xCE48E005 / 0xCE48E004: camera activated / deactivated (apply / restore the projection);
// 0xCE48E023 / 0xCE48E024: zoom in / out one step (0.15); 0xCE48E028: answers the camera's
// Environment (1 interior, 2 periscope, 3 exterior); 0xCE48E00D: answers FreeMode (the camera
// manager then keeps updating this camera while the game is paused); 0xCE48E02A: p1 == 0
// restores the saved viewport, otherwise applies this camera's Viewport.
// FUNCTION: CAMERABEHAVIOR 0x10003130
int CCameraParams::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case 0xCE48E005:
        Apply(false);
        m_bActive = true;
        Reset();
        m_fZoom = 0;
        return 0;
    case 0xCE48E004:
        Apply(true);
        m_bActive = false;
        Stop();
        m_fZoom = 0;
        return 0;
    case 0xCE48E028:
        return m_nEnvironment;
    case 0xCE48E023:
        m_fZoom += 0.15f;
        return 0;
    case 0xCE48E024:
        m_fZoom -= 0.15f;
        return 0;
    case 0xCE48E00D:
        return m_bFreeMode != 0;
    case 0xCE48E02A:
        ApplyViewport(p1 == 0);
        return 0;
    }
    return 0;
}

// FUNCTION: CAMERABEHAVIOR 0x10003370
void CCameraParams::Apply(bool restore)
{
    if (restore) {
        if (!m_bActive)
            return;
    } else if (m_bActive)
        return;
    sCamera *cam = sCamera::camlist;
    if (!cam)
        return;
    if (!restore) {
        m_fSavedFov = cam->_unk_0xe4;
        m_fSavedNear = cam->zNear;
        m_fSavedFar = cam->zFar;
        cam->SetParameters(CAMF(cam, 0xB4), CAMF(cam, 0xB8), CAMF(cam, 0xBC), CAMF(cam, 0xC0),
                           m_fFar * 0.1f, m_fClip * 0.1f, (float)tan(0.017453292f * (m_fAngle * 0.5f)), 1.0f, 0, 0);
        return;
    }
    cam->SetParameters(CAMF(cam, 0xB4), CAMF(cam, 0xB8), CAMF(cam, 0xBC), CAMF(cam, 0xC0),
                       m_fSavedFar, m_fSavedNear, m_fSavedFov, 1.0f, 0, 0);
    cam->SetActive();
}

// FUNCTION: CAMERABEHAVIOR 0x10003460
CCameraParams::~CCameraParams()
{
    sCamera *cam;
    if (m_bActive && (cam = sCamera::camlist) != 0) {
        cam->SetParameters(CAMF(cam, 0xB4), CAMF(cam, 0xB8), CAMF(cam, 0xBC), CAMF(cam, 0xC0),
                           m_fSavedFar, m_fSavedNear, m_fSavedFov, 1.0f, 0, 0);
        cam->SetActive();
    }
}

// Header (CameraParams.h, TRuntime.H) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x10002e50
// CCameraParams::GetClassID (folded with CRuntimeCameraParams::GetClassID)
// FUNCTION: CAMERABEHAVIOR 0x10002ee0
// CCameraParams::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10003250
// CCameraParams::Clone
// FUNCTION: CAMERABEHAVIOR 0x10003280
// CRuntimeCameraParams::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x100034d0
// CCameraParams::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x100034f0
// TRuntime<CameraParamsCfg,...>::RuntimeClass::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x10003530
// TConfiguratorCtl<CCameraParams,...>::TConfiguratorCtl(sRuntimeInstance **, sObject *)
// FUNCTION: CAMERABEHAVIOR 0x10003590
// TConfiguratorCtl::Accept
// FUNCTION: CAMERABEHAVIOR 0x100035b0
// TRuntime::GetClassID (folded with RuntimeClass::GetClassID)
// FUNCTION: CAMERABEHAVIOR 0x100035c0
// TRuntime::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x100035f0
// TRuntime::GetRuntimeClass
// FUNCTION: CAMERABEHAVIOR 0x10003600
// TConfiguratorCtl::`vector deleting destructor' adjustor thunk (IConfigurator)
// FUNCTION: CAMERABEHAVIOR 0x10003610
// TRuntime::Clone
// FUNCTION: CAMERABEHAVIOR 0x10003640
// TConfiguratorCtl::TConfiguratorCtl(TConfiguratorCtl &)
// FUNCTION: CAMERABEHAVIOR 0x100036a0
// TConfiguratorCtl::`scalar deleting destructor'
// (0x100036e0, an 11-byte initializer of {0, 1,1,1,1,1,1,1}: owner not identified)
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
