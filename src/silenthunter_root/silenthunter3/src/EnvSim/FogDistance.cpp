// FogDistance.cpp - the fog distance render controller (EnvSim.act, __FILE__ .\FogDistance.cpp,
// 0x10003cd0-0x10003f23; dynamic initializer 0x100144e0, atexit 0x10014810).
// EngAlloc lines 24 and 25 are attested: keep them in place.
#include "FogDistance.h"
// "FogDistance": an object drawn with its own fog range.  BeforeRender saves the camera's fog
// start/end and sets ZMin/ZMax (same fog type, colour and density), AfterRender restores them.
// (The '//' lines keep the EngAlloc __LINE__ values in place.)
//
//
//
//
//
//
//
//
//
//
//
//
// FUNCTION: ENVSIM 0x10003cd0
FogDistanceClass::FogDistanceClass()
{
    ExportClass("FogDistance", "FogDistance Render Controller.", (RuntimeCategory)1001,
        new(__FILE__, __LINE__) CCopyProp("ZMin", "float", "Start fog distance", (void *)offsetof(FogDistance, m_fZMin), 4,
        new(__FILE__, __LINE__) CCopyProp("ZMax", "float", "Start fog distance", (void *)offsetof(FogDistance, m_fZMax), 4, 0)));
}
ENG_ASSERT_OFFSET(FogDistance, m_fZMin, 0x40);
ENG_ASSERT_OFFSET(FogDistance, m_fZMax, 0x44);
FogDistanceClass g_FogDistanceClass;

// FUNCTION: ENVSIM 0x10003d80
unsigned int FogDistance::GetClassID() { return FOGDISTANCE_CLASSID; }

// FUNCTION: ENVSIM 0x10003d90
bool FogDistance::IsKindOf(unsigned int classID) { return classID == FOGDISTANCE_CLASSID || sRenderController::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x10003dc0
sRuntimeClass *FogDistance::GetRuntimeClass() { return &g_FogDistanceClass; }

// FUNCTION: ENVSIM 0x10003dd0
void FogDistance::Action(float dt) {}

// FUNCTION: ENVSIM 0x10003de0
bool FogDistance::BeforeRender(sCamera *cam, Transform3D *tr, bool render)
{
    m_fSavedZMin = sCamera::fogZmin;
    m_fSavedZMax = sCamera::fogZmax;
    sCamera::SetFog(sCamera::fogtype, sCamera::fogcolor, m_fZMin, m_fZMax, sCamera::fogDensity);
    return true;
}

// FUNCTION: ENVSIM 0x10003e30
void FogDistance::AfterRender(sCamera *cam, Transform3D *tr, bool render)
{
    sCamera::SetFog(sCamera::fogtype, sCamera::fogcolor, m_fSavedZMin, m_fSavedZMax, sCamera::fogDensity);
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: ENVSIM 0x10003e60
// FogDistance::Clone
// FUNCTION: ENVSIM 0x10003eb0
// FogDistanceClass::CreateInstance
// FUNCTION: ENVSIM 0x10003f00
// ??_GFogDistance
