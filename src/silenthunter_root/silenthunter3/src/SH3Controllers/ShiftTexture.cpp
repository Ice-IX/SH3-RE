// ShiftTexture.cpp - "ShiftTexture" (SH3Controllers.act, __FILE__ .\ShiftTexture.cpp; EngAlloc lines 23-25 must stay).
#include "../Stability/Stability.h"
#include "ShiftTexture.h"

// FUNCTION: SH3CONTROLLERS 0x10010bc0
ShiftTextureClass::ShiftTextureClass()
{
    ExportClass("ShiftTexture", "ShiftTexture Render Controller.", (RuntimeCategory)1001,
// "ShiftTexture": scrolling textures (flowing water, smoke, running lights...).  Properties:
//   USpeed, VSpeed  scroll speed of the u and v texture coordinates, in texture repeats per
//                   second (defaults 0.2 and 0)
//   TexUnit         the texture stage whose coordinates are scrolled (0)
// Action accumulates time and sets the offsets u = t x USpeed, v = t x VSpeed (wrapping the
// time by one period once an offset exceeds 5 to keep the values small); BeforeRender applies
// them as a texture matrix translation on that stage and AfterRender removes it.
// Note: TexUnit is not copied by the copy constructor (a cloned object scrolls stage 0).
//
//
//
//
//
// (The comment lines here pad the EngAlloc calls to their original lines 23-25.)
        new(__FILE__, __LINE__) CCopyProp("USpeed", "float", "Texture u coord speed", (void *)offsetof(ShiftTexture, m_fUSpeed), 4,
        new(__FILE__, __LINE__) CCopyProp("VSpeed", "float", "Texture v coord speed", (void *)offsetof(ShiftTexture, m_fVSpeed), 4,
        new(__FILE__, __LINE__) CCopyProp("TexUnit", "int", "Texture unit", (void *)offsetof(ShiftTexture, m_nTexUnit), 4, 0))));
}
ENG_ASSERT_OFFSET(ShiftTexture, m_fUSpeed, 0x44);
ENG_ASSERT_OFFSET(ShiftTexture, m_fVSpeed, 0x48);
ENG_ASSERT_OFFSET(ShiftTexture, m_nTexUnit, 0x40);
ShiftTextureClass g_ShiftTextureClass;

// FUNCTION: SH3CONTROLLERS 0x10010cf0
sRuntimeClass *ShiftTexture::GetRuntimeClass() { return &g_ShiftTextureClass; }

// FUNCTION: SH3CONTROLLERS 0x10010d00
void ShiftTexture::Action(float dt)
{
    float tu = dt + m_fTU;
    m_fTU = tu;
    float u = tu * m_fUSpeed;
    m_fU = u;
    float tv = dt + m_fTV;
    m_fTV = tv;
    float v = tv * m_fVSpeed;
    m_fV = v;
    if (u > 5.0f)
        m_fTU = tu - 1.0f / m_fUSpeed;
    if (v > 5.0f)
        m_fTV = tv - 1.0f / m_fVSpeed;
}

// FUNCTION: SH3CONTROLLERS 0x10010d80
void ShiftTexture::AfterRender(sCamera *cam, Transform3D *tr, bool b)
{
    if (b)
        sCamera::EnableTexGen((unsigned char)m_nTexUnit, 0, 0, (TexGenMode)4, 0, 0, 0);
}

// FUNCTION: SH3CONTROLLERS 0x10010de0
bool ShiftTexture::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    static Transform3D s_tr(true);
    if (!b)
        return false;
    s_tr.t[0] = m_fU;
    s_tr.t[1] = m_fV;
    s_tr.t[2] = m_fW;
    sCamera::EnableTexGen((unsigned char)m_nTexUnit, 0, 0, (TexGenMode)4, 0, &s_tr, 0);
    return true;
}

// Header (ShiftTexture.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10010cb0
// ShiftTexture::GetClassID (folded with ShiftTextureClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10010cc0
// ShiftTexture::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10010db0
// ShiftTexture::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10010e50
// ShiftTexture::Clone
// FUNCTION: SH3CONTROLLERS 0x10010eb0
// ShiftTextureClass::CreateInstance
