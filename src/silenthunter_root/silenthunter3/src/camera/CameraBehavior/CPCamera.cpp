// CPCamera.cpp -- community-patch features of CameraBehavior.act (docs/community-patches/N4.md; the interface:
// ../../CommunityPatches/CPInterface.h, docs/community-patches/NATIVE_DLLS.md).
//
// hsie.periscope_vibration (H.sie's "Periscopes Fix", GWX's CameraBehavior.act cave 0x1000bfd0 at
// CCameraEffects::Action +0x93): while the exe's flag CPLiveState::periscopeVibration (GWX: dword 0x63e138) is
// 1, Action's two sign tests of the previous camera height (m_fDepth) see -1.0, so above the water every frame
// restarts the drops effect.  The exe sets the flag only with [HSie] PeriscopesFix on; it has no option here.
// The hook itself is in CameraEffects.cpp (CAMERABEHAVIOR_CP).
#include "../../CommunityPatches/CPInterface.h"

// &live->periscopeVibration when the exe provides the interface, else 0 (the original).  Set once when the
// plugin loads (the .act plugins load after the exe's start-up).
static const int *CPCam_Init()
{
    const CPInterface *cp = CPFindInterface();
    return cp ? &cp->live->periscopeVibration : 0;
}
const int *g_cpCamVibration = CPCam_Init();
