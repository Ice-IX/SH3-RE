// Caustics.cpp - "Caustics" (SH3Controllers.act, __FILE__ .\Caustics.cpp; EngAlloc lines 27-31, 44
// and 49 must stay).  The TU starts at 0x100042b0 (BumpMap's Clone/CreateInstance precede it).
#include <stdio.h>
#include <string.h>
#include "Caustics.h"
#include "../Stability/Stability.h"
// sObject::sFrame of the last texture update (.data 0x1001f108; name not attested)
unsigned int g_nCausticsFrame = 0xFFFFFFF6;

// FUNCTION: SH3CONTROLLERS 0x100047e0
CausticsClass::CausticsClass()
{
    ExportClass("Caustics", "Caustics Render Controller.", (RuntimeCategory)1001,
// The underwater light pattern on submerged objects.  Properties (the texgen transform maps
// the object's local coordinates to caustics texture coordinates):
//   ScaleX, ScaleY, ScaleZ  scale of the pattern on the local axes (defaults 0, 2, 0.2)
//   OffsetY                 offset of the pattern (the editor text says "on local X axis")
//   FPS                     animation speed, frames per second (default 12)
// The class object loads data/misc/caustics.tga once: 32 frames of 64x64 luminance in a 8 x 4
// grid.  All Caustics instances share one 64x64 texture "Caustics"; at most once per rendered
// frame (and only if some caustics object asked to be drawn) the next animation frame is copied
// into it.  The texture is put on texture stage 2 of every material that has no texture there,
// for as long as the owner (CreateInstance's id0) answers Message(10) with non-zero (presumably
// "the camera is under water"; not verified).
// (The comment lines here pad the EngAlloc calls to their original lines 27-31, 44, 49.)
//
        new(__FILE__, __LINE__) CCopyProp("ScaleX", "float", "Scale on local X axis", (void *)0x44, 4,
        new(__FILE__, __LINE__) CCopyProp("ScaleY", "float", "Scale on local Y axis", (void *)0x54, 4,
        new(__FILE__, __LINE__) CCopyProp("OffsetY", "float", "Offset on local X axis", (void *)0x6C, 4,
        new(__FILE__, __LINE__) CCopyProp("ScaleZ", "float", "Scale on local Z axis", (void *)0x4C, 4,
        new(__FILE__, __LINE__) CCopyProp("FPS", "float", "Animation frames / second", (void *)offsetof(Caustics, m_fFPS), 4, 0))))));
    m_pData = 0;
    m_fTime = 0;
    m_nFrame = -1;
    m_bDirty = true;
    FILE *f = fopen("data/misc/caustics.tga", "rb");
    if (f)
    {
        fseek(f, 0, SEEK_END);
        int size = ftell(f);
        fseek(f, 0, SEEK_SET);
//
//
        STAB_DO(if (size < 18) { fclose(f); return; }) m_pData = new(__FILE__, __LINE__) char[size];
        STAB_DO(if (!m_pData || fread(m_pData, size, 1, f) != 1) { delete[] m_pData; m_pData = 0; fclose(f); return; }) STAB_ORIG(fread(m_pData, size, 1, f))   // COL-74: an empty/short/unreadable file
        fclose(f);
        gliGenericImage *img = gliReadTGA(m_pData); STAB_DO(if (!img || (FLD(int, img, 8) != 1 && FLD(int, img, 8) != 3) || FLD(int, img, 0) < 512 || FLD(int, img, 4) < 256 || !FLD(void *, img, 0x14)) { delete[] m_pData; m_pData = 0; if (img) delete img; return; })   // COL-74: only an 8-bit image of at least 512x256 (Action reads 64x64 tiles with a 512 pitch); else no caustics   // GE-24: no pixel block (gliReadTGA does not test its allocation)
        delete[] m_pData;
        m_pData = new(__FILE__, __LINE__) char[FLD(int, img, 4) * FLD(int, img, 0)];
        memcpy(m_pData, FLD(void *, img, 0x14), FLD(int, img, 4) * FLD(int, img, 0));
        delete img;
    }
}
ENG_ASSERT_OFFSET(Caustics, m_fFPS, 0x78);
CausticsClass g_CausticsClass;

// FUNCTION: SH3CONTROLLERS 0x100042e0
sRuntimeClass *Caustics::GetRuntimeClass() { return &g_CausticsClass; }

// FUNCTION: SH3CONTROLLERS 0x100042f0
bool Caustics::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    void *g = FLD(void *, target, 0x28);
    g_CausticsClass.m_bDirty |= m_pOwner->Message(10, 0, 0) != 0;
    if (m_pOwner->Message(10, 0, 0) && m_pTex && g)
    {
        for (int i = 0; i < FLD(int, g, 0x34); i++)
        {
            if (!FLD(sMaterial **, g, 0x5C)[i]->textures[2])
            {
                FLD(sMaterial **, g, 0x5C)[i]->textures[2] = m_pTex;
                FLD(sMaterial **, g, 0x5C)[i]->SetTexEnvFunction(2, (RGBAFunc)8, (RGBASource)0, (RGBASource)3,
                    (RGBASource)1, (RGBAOp)2, (RGBAOp)2, (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0,
                    (RGBASource)3, (RGBASource)1, (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
                FLD(sMaterial **, g, 0x5C)[i]->Update();
            }
        }
        sCamera::EnableTexGen(2, 3, 0, (TexGenMode)4, 0, &m_Tr, 0);
        sMaterial::SetGlobalPixelShader((PixelShaderMode)1, 0);
    }
    return true;
}

// FUNCTION: SH3CONTROLLERS 0x100043f0
void Caustics::AfterRender(sCamera *cam, Transform3D *tr, bool b)
{
    void *g = FLD(void *, target, 0x28);
    if (m_pOwner->Message(10, 0, 0) && m_pTex && g)
    {
        for (int i = 0; i < FLD(int, g, 0x34); i++)
        {
            if (FLD(sMaterial **, g, 0x5C)[i]->textures[2] == m_pTex)
            {
                FLD(sMaterial **, g, 0x5C)[i]->textures[2] = 0;
                FLD(sMaterial **, g, 0x5C)[i]->Update();
            }
        }
        sCamera::EnableTexGen(2, 0, 3, (TexGenMode)4, 0, 0, 0);
        sMaterial::SetGlobalPixelShader((PixelShaderMode)0, 0);
    }
}

// FUNCTION: SH3CONTROLLERS 0x100044a0
Caustics::Caustics(sRuntimeInstance **list, unsigned int id) : sRenderController(list)
{
    m_pTex = 0;
    m_Tr.Init(true, true);
    m_Tr.m[0][0] = 0;
    m_Tr.m[0][2] = 0.2f;
    m_Tr.m[1][1] = 2.0f;
    m_fFPS = 12.0f;
    float *p = m_LastPos; p[0] = p[1] = p[2] = 0;
    m_pOwner = (sVirtual *)id;
}

// FUNCTION: SH3CONTROLLERS 0x10004550
Caustics::Caustics(Caustics &other) : sRenderController(other)
{
    m_pTex = 0;
    m_Tr = other.m_Tr;
    m_fFPS = other.m_fFPS;
    m_LastPos[0] = m_LastPos[1] = m_LastPos[2] = 0;
    m_pOwner = other.m_pOwner;
}

// Per frame: advances the shared animation (FPS frames per second, 32 frames, looping) and
// shifts the texgen offset by the object's movement along its own Z axis, so the pattern stays
// fixed in the world while the object moves forward.
// FUNCTION: SH3CONTROLLERS 0x100045c0
void Caustics::Action(float dt)
{
    if (!m_pTex)
    {
        m_pTex = Tex.AddTexture("Caustics", g_CausticsClass.m_pData, (MatFlag)8, (TexFormat)7, 0x40, 0x40,
                                (DataFormat)1, (TexType)0, 1, true);
        m_pTex->refcount++;
    }
    if (g_CausticsClass.m_bDirty && g_CausticsClass.m_pData && g_nCausticsFrame != sObject::sFrame)
    {
        g_CausticsClass.m_fTime = dt * m_fFPS + g_CausticsClass.m_fTime;
        while (g_CausticsClass.m_fTime >= 32.0f)
            g_CausticsClass.m_fTime -= 32.0f;
        int frame = (char)g_CausticsClass.m_fTime;
        if (frame != g_CausticsClass.m_nFrame)
        {
            m_pTex->Update(0, 0, 0x40, 0x40, frame % 8 * 0x40, frame / 8 * 0x40, 0x200, 0, 0);
        }
        g_CausticsClass.m_nFrame = frame;   // (p5) stored in both arms, as the original
        g_nCausticsFrame = sObject::sFrame;
        g_CausticsClass.m_bDirty = false;
    }
    float *pos = (float *)((char *)target + 0x90);
    m_LastPos[0] = pos[0] - m_LastPos[0];
    m_LastPos[1] = pos[1] - m_LastPos[1];
    m_LastPos[2] = pos[2] - m_LastPos[2];
    float col[3];
    ((Transform3D *)((char *)target + 0x6C))->GetColumn(col, 2);
    m_Tr.t[0] += col[0] * m_LastPos[0] + col[1] * m_LastPos[1] + col[2] * m_LastPos[2];
    m_LastPos[0] = pos[0];
    m_LastPos[1] = pos[1];
    m_LastPos[2] = pos[2];
}

// Header (Caustics.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x100042b0
// Caustics::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10004490
// Caustics::GetClassID (folded with CausticsClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10004510
// Caustics::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10004770
// Caustics::Clone
// FUNCTION: SH3CONTROLLERS 0x100047a0
// CausticsClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10004a30
// CausticsClass::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x100147c0
//   dynamic initializer ($E2)
