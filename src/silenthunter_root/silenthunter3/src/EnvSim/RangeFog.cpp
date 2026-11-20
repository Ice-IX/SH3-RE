// RangeFog.cpp - EnvSim.act, 0x10006010-0x10006126 (no __FILE__ of its own; the header is
// attested).  The runtime class is a plain sRuntimeClass (dynamic initializer 0x100145c0, atexit
// 0x10014870); its GetClassID and ??_G are folded (ICF) with RangeFog::GetClassID and GlobalWind's.
#include "RangeFog.h"

RangeFogClass g_RangeFogClass;

// FUNCTION: ENVSIM 0x10006010
unsigned int RangeFog::GetClassID() { return RANGEFOG_CLASSID; }

// FUNCTION: ENVSIM 0x10006020
bool RangeFog::IsKindOf(unsigned int classID) { return classID == RANGEFOG_CLASSID || sRenderController::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x10006050
sRuntimeClass *RangeFog::GetRuntimeClass() { return &g_RangeFogClass; }

// FUNCTION: ENVSIM 0x10006060
bool RangeFog::BeforeRender(sCamera *cam, Transform3D *tr, bool render)
{
    sCamera::EnableRangeFog(true);
    return true;
}

// FUNCTION: ENVSIM 0x10006070
void RangeFog::AfterRender(sCamera *cam, Transform3D *tr, bool render)
{
    sCamera::EnableRangeFog(false);
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: ENVSIM 0x10006080
// RangeFog::Clone
// FUNCTION: ENVSIM 0x100060c0
// RangeFogClass::CreateInstance
// FUNCTION: ENVSIM 0x10006100
// ??_GRangeFog
