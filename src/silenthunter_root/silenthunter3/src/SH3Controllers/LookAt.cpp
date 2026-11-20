// LookAt.cpp - "LookAt" (SH3Controllers.act; no __FILE__ of its own: the TU lies between Lod and
// MeshAnimation by link order, 0x1000b070-0x1000b190; file name not attested).
#include "LookAt.h"

// "LookAt" (no properties): when the object is drawn, the rotation of its render transform is
// replaced by the identity while the position is kept (LookAt.h, BeforeRender), so the object
// keeps a fixed orientation relative to the view; used e.g. for camera-facing sprites.
LookAtClass g_LookAtClass;

// FUNCTION: SH3CONTROLLERS 0x1000b0b0
sRuntimeClass *LookAt::GetRuntimeClass() { return &g_LookAtClass; }

// Header (LookAt.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x1000b070
// LookAt::GetClassID (folded with LookAtClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x1000b080
// LookAt::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x1000b0c0
// LookAt::BeforeRender
// FUNCTION: SH3CONTROLLERS 0x1000b0e0
// LookAt::Clone
// FUNCTION: SH3CONTROLLERS 0x1000b120
// LookAtClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x1000b160
// LookAt::`scalar deleting destructor'
