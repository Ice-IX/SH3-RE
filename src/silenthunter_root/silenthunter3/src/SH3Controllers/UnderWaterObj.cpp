// UnderWaterObj.cpp - "UnderWaterFloatingObject" (SH3Controllers.act; no __FILE__ of its own:
// between SpecularMask and UnitMark by link order, 0x10011510-0x100116b0; UnderWaterObj.h is
// attested, the .cpp name is not).
#include "UnderWaterObj.h"

UnderWaterFloatingObjectClass g_UnderWaterFloatingObjectClass;

// FUNCTION: SH3CONTROLLERS 0x10011510
UnderWaterFloatingObject::UnderWaterFloatingObject(sRuntimeInstance **list, unsigned int id) : sController(list)
{
    sRuntimeInstance *sea = (sRuntimeInstance *)id;
    m_pWaves = sea && sea->GetClassID() == SEA_CLASSID ? (WaveField *)((char *)sea + SEA_WAVES_OFFSET) : 0;
    m_bInit = false;
}

// FUNCTION: SH3CONTROLLERS 0x100115a0
sRuntimeClass *UnderWaterFloatingObject::GetRuntimeClass() { return &g_UnderWaterFloatingObjectClass; }

// "UnderWaterFloatingObject" (no properties): keeps the object at a fixed offset below (or
// above) the moving sea surface: its initial local height is taken as the offset, and each
// frame its local height is set to the wave height at its world x, z plus that offset (e.g.
// submerged parts of floating wreckage).  Created for the sea object (else height 0).
// FUNCTION: SH3CONTROLLERS 0x100115b0
void UnderWaterFloatingObject::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!m_bInit) {
        m_fDepth = obj->local.t[1];
        m_bInit = true;
    }
    obj->local.t[1] = (m_pWaves ? m_pWaves->GetHeight(obj->world.t[0], obj->world.t[2]) : 0.0f) + m_fDepth;
    obj->local.flag = true;
}

// Header (UnderWaterObj.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10011560
// UnderWaterFloatingObject::GetClassID (folded with UnderWaterFloatingObjectClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10011570
// UnderWaterFloatingObject::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10011610
// UnderWaterFloatingObject::Clone
// FUNCTION: SH3CONTROLLERS 0x10011650
// UnderWaterFloatingObjectClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10011680
// UnderWaterFloatingObject::`scalar deleting destructor'
