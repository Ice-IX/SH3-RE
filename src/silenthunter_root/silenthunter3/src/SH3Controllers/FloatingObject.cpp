// FloatingObject.cpp - "FloatingObject" (SH3Controllers.act; no __FILE__ of its own: between Flag
// and Focusable3DObj by link order, 0x10007e50-0x10007fe0; FloatingObject.h is attested, the .cpp
// name is not).
#include "FloatingObject.h"

FloatingObjectClass g_FloatingObjectClass;

// FUNCTION: SH3CONTROLLERS 0x10007e90
sRuntimeClass *FloatingObject::GetRuntimeClass() { return &g_FloatingObjectClass; }

// "FloatingObject" (no properties): every frame the object's world height is set to the sea
// surface height at its x, z (the wave field of the sea object it was created for; 0 if none),
// so floating debris, buoys and the like ride the waves.  Its orientation is not changed.
// FUNCTION: SH3CONTROLLERS 0x10007ea0
void FloatingObject::Action(float dt)
{
    sObject *obj = (sObject *)target;
    obj->UpdateMatrix(0);
    obj->world.t[1] = m_pWaves ? m_pWaves->GetHeight(obj->world.t[0], obj->world.t[2]) : 0.0f;
//
//
    obj->world.flag = true;
}

// Header (FloatingObject.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10007e50
// FloatingObject::GetClassID (folded with FloatingObjectClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10007e60
// FloatingObject::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10007f00
// FloatingObject::Clone
// FUNCTION: SH3CONTROLLERS 0x10007f40
// FloatingObjectClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10007fb0
// FloatingObject::`scalar deleting destructor'
