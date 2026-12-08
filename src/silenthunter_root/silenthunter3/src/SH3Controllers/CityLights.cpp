// CityLights.cpp - "CityLights" and "MinRenderDim" (SH3Controllers.act, __FILE__ .\CityLights.cpp;
// EngAlloc lines 23, 24 and 90 must stay).
#include "CityLights.h"
#include "../Stability/Stability.h"
// luminance weights of the light colour (.data 0x1001f10c; names not attested)
float g_fLumR = 0.3f;
float g_fLumG = 0.6f;
float g_fLumB = 0.1f;

static inline unsigned char FtoB(float f)
{
    f += 8388608.0f;
    return *(unsigned char *)&f;
}

// FUNCTION: SH3CONTROLLERS 0x10004a70
CityLightsClass::CityLightsClass()
{
    ExportClass("CityLights", "CityLights Action Controller.", (RuntimeCategory)1004,
// Category 1004: the controller sits on a material (the lit-windows texture of a harbour/city).
// The material's alpha = 255 * (L - DayIntensity) / (NightIntensity - DayIntensity), clamped to
// 0..255, where L = 0.3 R + 0.6 G + 0.1 B of the scene light's colour: full lights at night.
        new(__FILE__, __LINE__) CCopyProp("NightIntensity", "float", "Light intensity for maximum city lights (0..1)", (void *)0x70, 4,
        new(__FILE__, __LINE__) CCopyProp("DayIntensity", "float", "Light intensity for no city lights (0..1)", (void *)0x74, 4, 0)));
}
CityLightsClass g_CityLightsClass;

// FUNCTION: SH3CONTROLLERS 0x10004b60
sRuntimeClass *CityLights::GetRuntimeClass() { return &g_CityLightsClass; }

// FUNCTION: SH3CONTROLLERS 0x10004d90
void CityLights::Action(float dt)
{
    sMaterial *mat = (sMaterial *)target;
    if (!FLD(bool, mat, 0xA6))
        return;
    if (!m_Light.Get())
    {
        mat->SetTexEnvFunction(1, (RGBAFunc)13, (RGBASource)0, (RGBASource)1, (RGBASource)3, (RGBAOp)2, (RGBAOp)0,
            (RGBAOp)2, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0, (RGBASource)3, (RGBASource)1, (RGBAOp)0, (RGBAOp)0,
            (RGBAScale)0);
        STAB_RET(!m_pOwner || !FLD(sObject *, m_pOwner, 0x30)) sObject *obj = (sObject *)FLD(sObject *, m_pOwner, 0x30)->HFindByID(2, 1, 0, 2);
        if (!obj)
            obj = m_pOwner;
        m_Light.Assign((sRefTarget *)obj->HFindByID(0, 13, 2, 1), 0, 0, 0);
        STAB_DO(m_fScale = m_fNight != m_fDay ? 255.0f / (m_fNight - m_fDay) : 3.402823466e+38F) STAB_ORIG(m_fScale = 255.0f / (m_fNight - m_fDay))   // COL-79: NightIntensity == DayIntensity: a step, not inf/NaN
    }
    if (m_Light.Get())
    {
        float *col = (float *)((char *)m_Light.Get() + 0xC0);
        float v = (g_fLumB * col[2] + g_fLumG * col[1] + g_fLumR * col[0] - m_fDay) * m_fScale;
        if (v > 255.0f)
            v = 255.0f;
        else if (v < 0.0f)
            v = 0.0f;
        FLD(int, mat, 0x80) = FtoB(v) | 1;
    }
}

// FUNCTION: SH3CONTROLLERS 0x10004b70
MinRenderDimClass::MinRenderDimClass()
{
    ExportClass("MinRenderDim", "MinRenderDim Action Controller.", (RuntimeCategory)1000,
// "MinRenderDim": when its properties are loaded, the object's geometry gets its minimum render
// size (geometry +0xA8): the bounding-sphere diameter in pixels below which the object is not
// drawn (default 40).  It does nothing per frame.
//
// CityLights details (Action, above): on the first update the material's texture stage 1
// combine mode is set and the light is searched: the first light (class 13) in the hierarchy of
// the owner's parent object (or of the owner); 255 / (Night - Day) is cached then, so the two
// intensities only take effect when the controller starts.
// (The comment lines here pad the EngAlloc calls to their original lines 23, 24 and 90.)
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
        new(__FILE__, __LINE__) CCopyProp("MinRenderDim", "float", "Minimum render dimension(bsphere diameter), in pixels", (void *)offsetof(MinRenderDim, m_fMinDim), 4, 0));
}
ENG_ASSERT_OFFSET(MinRenderDim, m_fMinDim, 0x40);
MinRenderDimClass g_MinDimClass;

// FUNCTION: SH3CONTROLLERS 0x10004c20
sRuntimeClass *MinRenderDim::GetRuntimeClass() { return &g_MinDimClass; }

// FUNCTION: SH3CONTROLLERS 0x10004c30
int MinRenderDim::Load(char *data, int size)
{
    int r = sRuntimeInstance::Load(data, size);
    if (target)
        FLD(float, FLD(void *, target, 0x28), 0xA8) = m_fMinDim;
    return r;
}

// Header (CityLights.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10004b20
// CityLights::GetClassID (folded with CityLightsClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10004b30
// CityLights::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10004be0
// MinRenderDim::GetClassID (folded with MinRenderDimClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10004bf0
// MinRenderDim::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10004c60
// CityLights::Clone
// FUNCTION: SH3CONTROLLERS 0x10004cb0
// CityLightsClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10004d10
// MinRenderDimClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10004d50
// CityLights::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10010ba0
// MinRenderDim::`scalar deleting destructor' (ICF-folded)
