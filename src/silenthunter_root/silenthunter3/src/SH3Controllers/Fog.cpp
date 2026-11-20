// Fog.cpp - "Fog" and "FogParameters" (SH3Controllers.act, __FILE__ .\Fog.cpp; EngAlloc lines
// 76-78 must stay).  The TU starts with the Fog methods (0x10008aa0), before the first __FILE__
// user.
#include "Fog.h"

FogClass g_FogClass;
static int s_nFogType;              // the camera's fog type saved by BeforeRender

// FUNCTION: SH3CONTROLLERS 0x10008ae0
sRuntimeClass *Fog::GetRuntimeClass() { return &g_FogClass; }

// FUNCTION: SH3CONTROLLERS 0x10008af0
bool Fog::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    s_nFogType = sCamera::fogtype;
    if (s_nFogType)
        sCamera::SetFog(0, sCamera::fogcolor, sCamera::fogZmin, sCamera::fogZmax, sCamera::fogDensity);
    return true;
}

// FUNCTION: SH3CONTROLLERS 0x10008b40
void Fog::AfterRender(sCamera *cam, Transform3D *tr, bool b)
{
    if (s_nFogType)
        sCamera::SetFog(s_nFogType, sCamera::fogcolor, sCamera::fogZmin, sCamera::fogZmax, sCamera::fogDensity);
}

// FUNCTION: SH3CONTROLLERS 0x10008b80
FogParametersClass::FogParametersClass()
{
    ExportClass("FogParameters", "FogParameters User Data. Apply on submarine interior sectors to set the fog parameters.",
        (RuntimeCategory)1002,
// The two classes of this file work together in the submarine interior:
//  * "FogParameters" (user data on an interior sector): NearDistance / FarDistance in metres
//    (defaults 0 and 4) and the fog Color; the game's interior code reads them (this plugin
//    only stores them).
//  * "Fog" (render controller, no properties): switches the camera's fog off while its object
//    is drawn (BeforeRender saves sCamera::fogtype and sets fog type 0, keeping colour and
//    range) and restores the saved type afterwards; i.e. objects under it are drawn unfogged.
//    The saved type is one static, so Fog objects must not be nested.
//
// (The comment lines here are line-number padding: the EngAlloc calls must stay on lines
// 76-78, and Fog.h's on 24, 34, 58 and 66.)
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
//
//
//
//
//
//
//
//
        new(__FILE__, __LINE__) CCopyProp("NearDistance", "float", "Near distance in meters", (void *)0x18, 4,
        new(__FILE__, __LINE__) CCopyProp("FarDistance", "float", "Far distance in meters", (void *)0x1C, 4,
        new(__FILE__, __LINE__) CCopyProp("Color", "color", "Fog color", (void *)0x20, 4, 0))));
}
FogParametersClass g_FogParametersClass;

// FUNCTION: SH3CONTROLLERS 0x10008cb0
sRuntimeClass *FogParameters::GetRuntimeClass() { return &g_FogParametersClass; }

// Header (Fog.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10008aa0
// Fog::GetClassID (folded with FogClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10008ab0
// Fog::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10008c70
// FogParameters::GetClassID (folded with FogParametersClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10008c80
// FogParameters::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10008cc0
// Fog::Clone
// FUNCTION: SH3CONTROLLERS 0x10008d00
// FogClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10008d40
// FogParameters::Clone
// FUNCTION: SH3CONTROLLERS 0x10008d90
// FogParametersClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10008de0
// FogParametersClass::`scalar deleting destructor' (the runtime classes' shared ??_G)
// FUNCTION: SH3CONTROLLERS 0x10008e00
// Fog::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10008e30
// FogParameters::`scalar deleting destructor'
