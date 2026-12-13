// WaterReflection.cpp - "WaterReflection" (SH3Controllers.act, __FILE__ .\WaterReflection.cpp;
// EngAlloc lines 21-26 must stay).
#include "../Stability/Stability.h"   // Every function follows the original (2026-11-04); the ctors, Action and the render functions are DIFFs.
#include "WaterReflection.h"

STAB_SWITCH(FixReflectionClipRestore, 0)    // A3-SIDE-03: default 0 (no stock or GWX object has a ClipPlane controller; mods only)

// FUNCTION: SH3CONTROLLERS 0x10013040
WaterReflectionClass::WaterReflectionClass()
{
    ExportClass("WaterReflection", "WaterReflection Render Controller.", (RuntimeCategory)1001,
// "WaterReflection": controls how an object appears in the water reflection and refraction
// passes (the cameras other than the main one; the main camera draws it normally).
// Properties:
//   ClipHeight    the object is clipped at this height above the local sea surface in those
//                 passes, through the 1x2 ClipPlane texture (below -20: no clipping)
//   Reflection / Refraction  appear in the above-water reflection / under-water refraction
//                 (answered to the sea through Message(1, under); Message(0, on) switches
//                 the clipping)
//   FrustumTest   skip the reflection when the unit itself is not visible
//   MinVisDim, MaxVisDim  the object's projected size (fraction of the screen) from which its
//                 reflection starts to fade in and at which it is fully visible (0.1, 0.5)
        new(__FILE__, __LINE__) CCopyProp("ClipHeight", "float", "Water clipping height (under -20 for no clipping)", (void *)offsetof(WaterReflection, m_fClipHeight), 4,
        new(__FILE__, __LINE__) CCopyProp("Reflection", "bool", "Above water reflection", (void *)offsetof(WaterReflection, m_bReflection), 1,
        new(__FILE__, __LINE__) CCopyProp("Refraction", "bool", "Under water refraction", (void *)offsetof(WaterReflection, m_bRefraction), 1,
        new(__FILE__, __LINE__) CCopyProp("FrustumTest", "bool", "Use frustum test for object to eliminate reflection", (void *)offsetof(WaterReflection, m_bFrustumTest), 1,
        new(__FILE__, __LINE__) CCopyProp("MinVisDim", "float", "Minimum screen dimension for reflection visibility (1 = screen dimension)", (void *)offsetof(WaterReflection, m_fMinVisDim), 4,
        new(__FILE__, __LINE__) CCopyProp("MaxVisDim", "float", "Screen dimension for maximum reflection visibility (1 = screen dimension)", (void *)offsetof(WaterReflection, m_fMaxVisDim), 4, 0)))))));
}
ENG_ASSERT_OFFSET(WaterReflection, m_fClipHeight, 0x50);
ENG_ASSERT_OFFSET(WaterReflection, m_bReflection, 0x69);
ENG_ASSERT_OFFSET(WaterReflection, m_bRefraction, 0x6a);
ENG_ASSERT_OFFSET(WaterReflection, m_bFrustumTest, 0x6b);
ENG_ASSERT_OFFSET(WaterReflection, m_fMinVisDim, 0x54);
ENG_ASSERT_OFFSET(WaterReflection, m_fMaxVisDim, 0x58);
WaterReflectionClass g_WaterReflectionClass;

// FUNCTION: SH3CONTROLLERS 0x10013220
WaterReflection::WaterReflection(WaterReflection &other) : sRenderController(other)
{
    struct WRPlane { float v[4]; };     // FITTED: the plane (normal, clip) is copied as one 16-byte struct (item 30)
    *(WRPlane *)m_vNormal = *(WRPlane *)other.m_vNormal;
    //
    //
    m_b68 = false;
    m_bReflection = other.m_bReflection;
    m_bRefraction = other.m_bRefraction;
    m_bFrustumTest = other.m_bFrustumTest;
    m_fClipHeight = other.m_fClipHeight;
    m_fMinVisDim = other.m_fMinVisDim;
    m_fMaxVisDim = other.m_fMaxVisDim;
    m_pSea = other.m_pSea;
    m_pTexture = 0;
    m_pSaved = 0;       // COL-78
    m_nSaved = 0; m_bStage2Ours = false;
}
#include "CtlScene.h"   // the game root's sea (CGameSim::m_water)
#line 34 // LAYOUT

// FUNCTION: SH3CONTROLLERS 0x100132c0
sRuntimeClass *WaterReflection::GetRuntimeClass() { return &g_WaterReflectionClass; }

unsigned int g_WaterClipTexels[2] = { 0xFFFFFFFF, 0 };  // 0x1001f14c: its own 1x2 texels, inverted vs ClipPlane.cpp's (callcheck 2026-11-24)
unsigned int g_nWaterState;         // 0x1001f9a0  1: transparency set, 2: texgen set (for AfterRender)

// FUNCTION: SH3CONTROLLERS 0x100132d0
void WaterReflection::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!m_b68) {
        m_fScale = 1.0f / (m_fMaxVisDim - m_fMinVisDim);
        if (obj->geometry && obj->geometry->numFaces && m_fClipHeight > -20.0f) {
            m_pTexture = Tex.AddTexture("ClipPlane", (char *)g_WaterClipTexels, (MatFlag)0x20, (TexFormat)9, 1, 2,
                                        (DataFormat)0, (TexType)0, 1, true);
            m_pTexture->refcount++;
        }
    }
    m_b68 = true;
    if (m_bFrustumTest) {
        for (sObject **p = &obj->parent; STAB_SEL(*p && !(*p)->IsKindOf(9), !(*p)->IsKindOf(9)); p = &obj->parent)
            obj = *p;
        m_bVisible = STAB_SEL(obj->parent ? obj->_unk_0xb0 : true, obj->_unk_0xb0);   // COL-78 (A part): no kind-9 ancestor: the walk stops at NULL, visible
    } else
        m_bVisible = true;
}

// FUNCTION: SH3CONTROLLERS 0x10013380
void WaterReflection::AfterRender(sCamera *cam, Transform3D *tr, bool b)
{
    if (g_nWaterState & 1) {
        sCamera::SetGlobalTransparencyFactor(1.0f);
        sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
    }
    if (g_nWaterState & 2) {
        sCamera::EnableTexGen(2, 0, 2, (TexGenMode)4, 0, 0, 0);
        if (STAB_FIX(FixReflectionClipRestore)) {
            // COL-78 (B, FixReflectionClipRestore): a material whose stage 2 held the ClipPlane controller's
            // texture before BeforeRender gets it back (the original clears it, so the object loses that
            // clipping after its first reflection pass).  A3-SIDE-03: every other material is written as the
            // original writes it (0 / false: an authored alpha test is not kept, as in 1.4b)
            sGeometry *g = ((sObject *)target)->geometry;
            for (int i = 0; i < g->numMaterials; i++) {
                bool had = m_pSaved && i < m_nSaved && m_pSaved[i].tex;
                g->materials[i]->_unk_0xa7 = had ? m_pSaved[i].a7 : false;
                g->materials[i]->textures[2] = had ? m_pSaved[i].tex : 0;
            }
            m_bStage2Ours = false;
        } else
        for (int i = 0; i < ((sObject *)target)->geometry->numMaterials; i++) {
            ((sObject *)target)->geometry->materials[i]->_unk_0xa7 = 0;
            ((sObject *)target)->geometry->materials[i]->textures[2] = 0;
        }
    }
}


// FUNCTION: SH3CONTROLLERS 0x10013410
int WaterReflection::Message(int msg, unsigned int a, unsigned int b)
{
    if (msg == 0) {
        m_fClip = a ? m_fClipHeight : -1000.0f;
        return 0;
    }
    if (msg == 1)
        return a ? m_bRefraction : m_bReflection;
    return 0;
}

// FUNCTION: SH3CONTROLLERS 0x10013490
WaterReflection::WaterReflection(sRuntimeInstance **list, unsigned int id) : sRenderController(list)
{
    float *n = m_vNormal; n[0] = 0;
    n[1] = 1.0f;
    n[2] = 0;
    m_fClip = 0;
    m_b68 = false;
    m_bReflection = true;
    m_bRefraction = true;
    m_bFrustumTest = true;
    m_fClipHeight = 0;
    m_fMinVisDim = 0.1f;
    m_fMaxVisDim = 0.5f;
    sRuntimeInstance *sea = (sRuntimeInstance *)id;
    if (!sea || sea->ID[0] != 4 || sea->ID[1] != 1)
        sea = 0;
    m_pSea = sea;
    m_pTexture = 0;
    m_pSaved = 0;       // COL-78
    m_nSaved = 0; m_bStage2Ours = false;
}

void VecScale(float *out, float *v, float s);   // BirdCtrl.cpp (0x100012e0)

// FUNCTION: SH3CONTROLLERS 0x10013540
bool WaterReflection::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    g_nWaterState = 0;
    if (!m_b68)
        return false;
    if (cam == sCamera::camlist)
        return true;
    sObject *obj = (sObject *)target;
    unsigned int pass = (unsigned int)cam->pprev;   // 0: the camera is not linked in a list
    float l2 = tr->t[2] * tr->t[2] + tr->t[1] * tr->t[1]; l2 = l2 + tr->t[0] * tr->t[0] + 1e-05f;
    int bits = 0x5F3485BD - (*(int *)&l2 >> 1);
    float size = obj->geometry->radius * cam->projX * *(float *)&bits;
    if (!pass) {
        if (!m_bVisible)    // the first pass draws nothing while the object is out of sight
            return false;
        if (size < m_fMinVisDim) {
            //
            return false;
        }
    }
    float f = (size - m_fMinVisDim) * m_fScale;
    if (f < 0.05f)
        return false;
    if (f < 1.0f) {
        sCamera::SetGlobalTransparencyFactor(f);
        sCamera::SetBlendFunction((BlendFunc)7, (BlendFunc)8);
        g_nWaterState |= 1;
    }
    if (m_fClip > -20.0f) {
        float planes[8];
        planes[2] = 0;
        planes[1] = 0;
        planes[0] = 0;
        planes[3] = 0;
        VectorInverseRotate(*(float (*)[3])&planes[4], obj->world.m, m_vNormal);
        VecScale(&planes[4], &planes[4], -1.0f);
        planes[7] = (m_fClip - (m_vNormal[0] * obj->world.t[0] + m_vNormal[1] * obj->world.t[1] + m_vNormal[2] * obj->world.t[2])) + 0.5f;
        if (m_pSea)
            planes[7] -= (&((CGameSim *)m_pSea)->m_water)->GetHeight(obj->world.t[0], obj->world.t[2]);
        sCamera::EnableTexGen(2, 2, 0, (TexGenMode)4, (Quat *)planes, 0, 0);
        if (STAB_FIX(FixReflectionClipRestore)) {     // COL-78: remember stage 2 for AfterRender
            int n = obj->geometry->numMaterials;
            if (n > m_nSaved) {
                SavedStage *s = (SavedStage *)EngAlloc(n * sizeof(SavedStage), __FILE__, __LINE__);
                for (int i = 0; i < n; i++) {
                    s[i].tex = i < m_nSaved ? m_pSaved[i].tex : 0;
                    s[i].a7 = i < m_nSaved ? m_pSaved[i].a7 : false;
                }
                if (m_pSaved)
                    EngFree(m_pSaved);
                m_pSaved = s;
                m_nSaved = n;
            }
            // A3-SIDE-03: the ClipPlane controller's texture is the same "ClipPlane" texture object as ours
            // (AddTexture returns the texture of that name), so "stage 2 == m_pTexture" is exactly its case;
            // it was the case the first version skipped.  Whether the pointer there is ClipPlane's or our own
            // write is told by m_bStage2Ours (set here, cleared by AfterRender; it stays set when another
            // WaterReflection reset g_nWaterState in between and our AfterRender did nothing: the snapshot
            // of the last clean pass is kept then).
            if (!m_bStage2Ours)
                for (int i = 0; i < n; i++) {
                    sMaterial *mt = obj->geometry->materials[i];
                    bool had = m_pTexture && mt->textures[2] == (sTexture *)m_pTexture;
                    m_pSaved[i].tex = had ? mt->textures[2] : 0;
                    m_pSaved[i].a7 = had ? mt->_unk_0xa7 : false;
                }
            m_bStage2Ours = true;
        }
        for (int i = 0; i < obj->geometry->numMaterials; i++) {
            obj->geometry->materials[i]->_unk_0xa7 = 1;
            obj->geometry->materials[i]->textures[2] = (sTexture *)m_pTexture;
            obj->geometry->materials[i]->SetTexEnvFunction(2, (RGBAFunc)5, (RGBASource)0, (RGBASource)3,
                (RGBASource)1, (RGBAOp)2, (RGBAOp)2, (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0,
                (RGBASource)3, (RGBASource)1, (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
        }
        g_nWaterState |= 2;
    }
    return true;
}

// Header (WaterReflection.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10013210
// WaterReflection::GetClassID (folded with WaterReflectionClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10013290
// WaterReflection::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10013460
// WaterReflection::Clone
// FUNCTION: SH3CONTROLLERS 0x10013500
// WaterReflection::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10013790
// WaterReflectionClass::CreateInstance
