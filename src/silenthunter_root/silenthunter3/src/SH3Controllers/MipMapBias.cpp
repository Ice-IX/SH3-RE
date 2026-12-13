// MipMapBias.cpp - "MipMapBias" (SH3Controllers.act, __FILE__ .\MipMapBias.cpp; EngAlloc line
// 23 must stay).  First TU of the plugin: it establishes the build flags (build.json).
#include <math.h>
#include "MipMapBias.h"
//
// "MipMapBias" (category 1004: placed on a material): on its first Action it writes "Bias"
// into the material's mipmap level-of-detail bias (material +0x90) and deletes itself.
// A negative bias makes the texture sharper (higher-resolution mip levels are used earlier),
// a positive one blurrier.
//
// The file also holds SafeAsin, used by MoveCannon.
//
//
//
//
//
//
// (The comment lines above are line-number padding: the EngAlloc call stays on line 23.)
// FUNCTION: SH3CONTROLLERS 0x1000b680
MipMapBiasClass::MipMapBiasClass()
{
    ExportClass("MipMapBias", "MipMapBias Action Controller.", (RuntimeCategory)1004,
        new(__FILE__, __LINE__) CCopyProp("Bias", "float", "Mipmap Bias", (void *)offsetof(MipMapBias, m_fBias), 4, 0));
}
ENG_ASSERT_OFFSET(MipMapBias, m_fBias, 0x40);
MipMapBiasClass g_MipMapBiasClass;

// FUNCTION: SH3CONTROLLERS 0x1000b730
sRuntimeClass *MipMapBias::GetRuntimeClass() { return &g_MipMapBiasClass; }

// FUNCTION: SH3CONTROLLERS 0x1000b740
void MipMapBias::Action(float dt)
{
    ((sMaterial *)target)->lodBias[0] = m_fBias;
    Remove();
    DeleteMe();
}

// asin clamped to [-1, 1] (called from MoveCannon.cpp; where it is declared is not attested)
// FUNCTION: SH3CONTROLLERS 0x1000b820
float SafeAsin(float x)
{
    if (x >= 1.0f)
        return 1.5707963f;
    if (x <= -1.0f)
        return -1.5707963f;
    return (float)asin(x);
}

// Header (MipMapBias.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x1000b6f0
// MipMapBias::GetClassID (folded with MipMapBiasClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x1000b700
// MipMapBias::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x1000b770
// MipMapBias::Clone
// FUNCTION: SH3CONTROLLERS 0x1000b7b0
// MipMapBiasClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x1000b7f0
// MipMapBias::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x1000b850
//   asin(float) (<math.h> inline; first copy in link order, MoveCannon's folded)
