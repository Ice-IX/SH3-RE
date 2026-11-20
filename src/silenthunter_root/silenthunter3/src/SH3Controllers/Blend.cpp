// Blend.cpp - "Blend" (SH3Controllers.act; no __FILE__ of its own: between BirdCtrl and BumpMap by
// link order, 0x100032d0-0x10003400; Blend.h is attested, the .cpp name is not).
#include "Blend.h"

BlendClass g_BlendClass;

// FUNCTION: SH3CONTROLLERS 0x10003310
sRuntimeClass *Blend::GetRuntimeClass() { return &g_BlendClass; }

// Header (Blend.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x100032d0
// Blend::GetClassID (folded with BlendClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x100032e0
// Blend::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10003320
// Blend::BeforeRender
// FUNCTION: SH3CONTROLLERS 0x10003340
// Blend::AfterRender
// FUNCTION: SH3CONTROLLERS 0x10003350
// Blend::Clone
// FUNCTION: SH3CONTROLLERS 0x10003390
// BlendClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x100033d0
// Blend::`scalar deleting destructor'
