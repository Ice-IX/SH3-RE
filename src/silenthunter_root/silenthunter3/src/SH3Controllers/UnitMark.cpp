// UnitMark.cpp - "UnitMark" (SH3Controllers.act, __FILE__ .\UnitMark.cpp; EngAlloc lines 22-25
// must stay).  CUnitMark's runtime class is the exported TRuntime<CUnitMark, ...>::rtClass.
#include "UnitMark.h"
#include <stdlib.h>
#include "../Stability/Stability.h"

STAB_SWITCH(FixSubMarkerHeight, 0)

// FUNCTION: SH3CONTROLLERS 0x100116b0
template <> UnitMarkBase::RuntimeClass::RuntimeClass()
{
    ExportClass("UnitMark", "CUnitMark Render Controller.", (RuntimeCategory)1001,
// "UnitMark": a marker drawn flat on the sea surface over a submerged unit (e.g. so that a
// submarine below periscope depth can still be located in the external view).  Properties:
//   Tga_file   the mark picture (up to 256 characters)
//   XDim, YDim size of the mark quad, metres (half of each is used per side, x 0.05 world)
//   Depth      the mark appears when the unit's top is below this depth (metres; x 0.1)
// The mark is drawn at the highest sea height seen under the unit, faded in over the last
// 0.1 units around Depth and faded out when the camera is close to the water surface (or
// below it); not drawn when the camera is within 1.5 units.  For the player's unit a key
// (input state +0x448 with a key-edge test; which key is not known) toggles the mark.
//
// (The comment lines here pad the EngAlloc calls to their original lines 22-25; the blank
// lines below keep the one in Action on line 63.)
        new(__FILE__, __LINE__) CCopyProp("Tga_file", "string", "Mark tga file (max 256 chars)", (void *)offsetof(CUnitMark, m_TgaFile), 0x104,
        new(__FILE__, __LINE__) CCopyProp("XDim", "float", "Mark X dimension (in meters)", (void *)offsetof(CUnitMark, m_fXDim), 4,
        new(__FILE__, __LINE__) CCopyProp("YDim", "float", "Mark Y dimension (in meters)", (void *)offsetof(CUnitMark, m_fYDim), 4,
        new(__FILE__, __LINE__) CCopyProp("Depth", "float", "Mark will be displayed when object is below this depth (in meters)", (void *)offsetof(CUnitMark, m_fDepth), 4, 0)))));
}
ENG_ASSERT_OFFSET(CUnitMark, m_TgaFile, 0x48);
ENG_ASSERT_OFFSET(CUnitMark, m_fXDim, 0x14c);
ENG_ASSERT_OFFSET(CUnitMark, m_fYDim, 0x150);
ENG_ASSERT_OFFSET(CUnitMark, m_fDepth, 0x154);
template <> UnitMarkBase::RuntimeClass UnitMarkBase::rtClass SH3CTL_RTCLASS_INIT;

#include "../FileManager/FileManager.h"




























// FUNCTION: SH3CONTROLLERS 0x10011800
void CUnitMark::Action(float dt)
{
    if (!m_bFlag) {
        sTexture *t = LoadTgaTexture(m_TgaFile, 0x28, 9, 0);
        m_pMaterial = t ? new(__FILE__, __LINE__) LocalMaterial(0xFFFFFFFE, 0, 0.0f, 0.0f, 0.0f, 0, t, 0) : 0; //@L63
        if (StabOn()) {     // COL-88: convert into m_f*W, the properties stay as loaded
            m_fDepthW = m_fDepth * 0.1f;
            m_fXDimW = m_fXDim * 0.05f;
            m_fYDimW = m_fYDim * 0.05f;
        } else {
        m_fDepth *= 0.1f;
        m_fXDim *= 0.05f;
        m_fYDim *= 0.05f;
        }
        m_pOwner = m_pOwner && m_pOwner->IsKindOf(SEA_CLASSID) ? m_pOwner : 0;
        m_bFlag = true;
    }
    // COL-89 (B, FixSubMarkerHeight): the stored height is a slowly decaying maximum (0.05 units = 0.5 m per
    // second), so the mark follows the sea of the last few seconds; the original keeps the highest crest of the
    // mission.  BeforeRender still takes the larger of it and the current height.
    if (STAB_FIX(FixSubMarkerHeight) && dt > 0.0f)
        m_fWaterY -= 0.05f * dt;
    sInput *in = sInput::Input;
    if (FLD(float, in, 0x5BC) > FLD(float, in, 0x1BC) &&FLD(float, in, 0x448) != 0.0f && m_pOwner
        && CtlScene(m_pOwner)->m_player == target)
        m_b160 = !m_b160;
}

// FUNCTION: SH3CONTROLLERS 0x10011970
CUnitMark::CUnitMark(sRuntimeInstance **list, sObject *owner) : UnitMarkBase(list, owner)
{
    m_TgaFile[0] = 0;
    m_fYDim = 0;
    m_fXDim = 0;
    m_fWaterY = 0;
    m_fDepth = 0;
    m_pMaterial = 0;
    m_b160 = true;
    m_fDepthW = m_fXDimW = m_fYDimW = 0;    // COL-88
}

// FUNCTION: SH3CONTROLLERS 0x10011a00
CUnitMark::CUnitMark(CUnitMark &other) : UnitMarkBase(other)
{
    strncpy(m_TgaFile, other.m_TgaFile, sizeof(m_TgaFile));
    m_fXDim = other.m_fXDim;
    m_fYDim = other.m_fYDim;
    m_fDepth = other.m_fDepth;
    m_fWaterY = other.m_fWaterY;
    m_b160 = other.m_b160;
    m_pMaterial = 0;
    m_fDepthW = m_fXDimW = m_fYDimW = 0;    // COL-88: converted again by the clone's first Action
}

// FUNCTION: SH3CONTROLLERS 0x10011a90
bool CUnitMark::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    sObject *obj;
    if (!m_b160 || !m_pMaterial || !(obj = (sObject *)target) || !m_pOwner)
        return true;
    const float depth = STAB_SEL(m_fDepthW, m_fDepth), xdim = STAB_SEL(m_fXDimW, m_fXDim),
                ydim = STAB_SEL(m_fYDimW, m_fYDim);     // COL-88
    float h = __max(m_fWaterY, ((WaveField *)((char *)m_pOwner + SEA_WAVES_OFFSET))->GetHeight(obj->world.t[0], obj->world.t[2]));
    m_fWaterY = h;
    float dx = obj->world.t[0] - cam->world.t[0];
    float dy = obj->world.t[1] - cam->world.t[1];
    float dz = obj->world.t[2] - cam->world.t[2];
    float d2 = dz * dz + dy * dy + dx * dx;
    float dist;
    *(unsigned int *)&dist = (*(unsigned int *)&d2 >> 1) + 0x1FBC4B00;
    float top = ((sObject *)target)->geometry->bboxMin[1] + obj->world.t[1];
    if (depth + 0.1f < top)
        return true;
    if (!(dist > 1.5f))
        return true;
    float a = top > depth ? 1.0f - (top - depth) * 10.0f : 1.0f;
    a *= h + 0.1f > cam->world.t[1] ? 0.0f : h + 0.2f > cam->world.t[1] ? (cam->world.t[1] - h) * 5.0f : 1.0f;
    if (a < 0.01f)
        return true;
    sCamera::EnableDepthWrite(false);
    sCamera::LoadModelViewMatrix(tr);
    float y = m_fWaterY - obj->world.t[1];
    sPoint *list[4];
    sPoint p[4];
    p[0].x = -xdim; p[0].y = y; p[0].z = ydim;
    p[0].r = 1.0f; p[0].g = 1.0f; p[0].b = 1.0f; p[0].a = a;
    p[0].u = 0; p[0].v = 0; memset(&p[0].su, 0, 24);
    p[1].x = -xdim; p[1].y = y; p[1].z = -ydim;
    p[1].r = 1.0f; p[1].g = 1.0f; p[1].b = 1.0f; p[1].a = a;
    p[1].u = 0; p[1].v = 1.0f; memset(&p[1].su, 0, 24);
    p[2].x = xdim; p[2].y = y; p[2].z = -ydim;
    p[2].r = 1.0f; p[2].g = 1.0f; p[2].b = 1.0f; p[2].a = a;
    p[2].u = 1.0f; p[2].v = 1.0f; memset(&p[2].su, 0, 24);
    p[3].x = xdim; p[3].y = y; p[3].z = ydim;
    p[3].r = 1.0f; p[3].g = 1.0f; p[3].b = 1.0f; p[3].a = a;
    p[3].u = 1.0f; p[3].v = 0; memset(&p[3].su, 0, 24);
    list[0] = &p[0]; list[1] = &p[1]; list[2] = &p[2]; list[3] = &p[3];
    cam->BeginDrawPrimitive(m_pMaterial, 4, false);
    cam->DrawPrimitive(list, false);
    cam->EndDrawPrimitive();
    sCamera::LoadModelViewMatrix(0);
    sCamera::EnableDepthWrite(true);
    return true;
}

// Header (UnitMark.h, TRuntime.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10011920
// TRuntime<CUnitMark,...>::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10011950
// TRuntime<CUnitMark,...>::GetRuntimeClass
// FUNCTION: SH3CONTROLLERS 0x10011960
// TRuntime<CUnitMark,...>::GetClassID (folded with RuntimeClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x100119c0
// CUnitMark::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10011ef0
// TRuntime<CUnitMark,...>::Clone
// FUNCTION: SH3CONTROLLERS 0x10011f20
// TRuntime<CUnitMark,...>::RuntimeClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10011f60
// TRuntime<CUnitMark,...>::`scalar deleting destructor' (ICF-folded: the plain render controllers' ??_G)
