// EnvMap.cpp - "EnvMap" (SH3Controllers.act; no __FILE__ of its own: between EnvData and FadeObject
// by link order, 0x10007200-0x10007370; EnvMap.h is attested, the .cpp name is not).
#include "EnvMap.h"

bool EnvMap::s_bTexGen;
EnvMapClass g_EnvMapClass;

// FUNCTION: SH3CONTROLLERS 0x10007240
sRuntimeClass *EnvMap::GetRuntimeClass() { return &g_EnvMapClass; }

// "EnvMap" (no properties): environment (reflection) mapping.  While the object is drawn, texture
// stage 1 gets sphere-map coordinates, if the first material has a texture on stage 1 (the
// reflection map); AfterRender switches the texgen off again.
// FUNCTION: SH3CONTROLLERS 0x10007250
bool EnvMap::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    sObject *obj = (sObject *)target;
    if (obj->geometry && obj->geometry->materials[0]->textures[1]) {
        sCamera::EnableTexGen(1, 3, 0, (TexGenMode)0, 0, 0, 0);
        s_bTexGen = true;
    }
    return true;
}

// FUNCTION: SH3CONTROLLERS 0x10007290
void EnvMap::AfterRender(sCamera *cam, Transform3D *tr, bool b)
{
    if (s_bTexGen)
        sCamera::EnableTexGen(1, 0, 3, (TexGenMode)0, 0, 0, 0);
    s_bTexGen = false;
}

// Header (EnvMap.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10007200
// EnvMap::GetClassID (folded with EnvMapClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10007210
// EnvMap::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x100072c0
// EnvMap::Clone
// FUNCTION: SH3CONTROLLERS 0x10007300
// EnvMapClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10007340
// EnvMap::`scalar deleting destructor'
