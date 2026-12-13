/* FITTED item-11 ordinal pin (rsw pass) */ typedef int SlePin0, SlePin1, SlePin2, SlePin3, SlePin4, SlePin5, SlePin6, SlePin7, SlePin8, SlePin9, SlePin10, SlePin11, SlePin12, SlePin13, SlePin14, SlePin15, SlePin16, SlePin17, SlePin18, SlePin19, SlePin20, SlePin21, SlePin22, SlePin23, SlePin24, SlePin25, SlePin26, SlePin27, SlePin28, SlePin29, SlePin30, SlePin31, SlePin32, SlePin33, SlePin34, SlePin35, SlePin36; // SearchLightEffect.cpp - "SearchLightEffect" (SH3Controllers.act, __FILE__ .\SearchLightEffect.cpp;
// EngAlloc lines 22-29 must stay).
// Every function is written (the fifth pass STUBs: 2026-11-04).
#include "SearchLightEffect.h"

sRefTarget *g_pSpotTexture;     // 0x1001f62c (shared, refcounted)
sRefTarget *g_pHaloTexture;     // 0x1001f630

#include <stdio.h>
#include "../Stability/Stability.h"

STAB_SWITCH(FixSearchlightFalloff, 1)

static void ReleaseSpotMaterial(sRefTarget *mat);     // COL-95 (below)

// FUNCTION: SH3CONTROLLERS 0x1000d810
SearchLightEffectClass::SearchLightEffectClass()
{
    ExportClass("SearchLightEffect", "SH3 SearchLightEffect Render Controller. Works only on water surface.", (RuntimeCategory)1000,
// A ship's searchlight at night.  Properties: Angle (cone angle, degrees, default 10), Color,
// Range (metres, 200), Atenuation A/B (intensity = 1 / (A + B x distance); 5, 1), HaloSize
// (halo sprite size as a fraction of the screen width, 0.2).  The object itself is hidden.
// Setup: a spot material (data/misc/LightSpot.tga plus a 128-texel attenuation ramp
// "LightAtenuation") and a halo material (data/misc/lighthalo.tga), both shared; a cone light
// (sConicLight) that lights the scene while the object is visible; a SearchLightHalo on the
// sea's render list.  Each frame the four cone edge rays are intersected with the water plane
// y = 0 to give the lit patch, drawn additively on the water (AfterRender); the halo sprite
// is drawn when the camera looks into the cone, fading with angle and distance.
        new(__FILE__, __LINE__) CCopyProp("Angle", "float", "Cone angle, in degrees", (void *)offsetof(SearchLightEffect, m_fAngle), 4,
        new(__FILE__, __LINE__) CCopyProp("Color", "color", "Light color", (void *)offsetof(SearchLightEffect, m_Color), 4,
        new(__FILE__, __LINE__) CCopyProp("Range", "float", "Light range (meters)", (void *)offsetof(SearchLightEffect, m_fRange), 4,
        new(__FILE__, __LINE__) CGroupProp("Atenuation", "Light intensity = 1 / (A + B*<distance>)", 0,
            new(__FILE__, __LINE__) CCopyProp("A", "float", "A factor", (void *)0x174, 4,
            new(__FILE__, __LINE__) CCopyProp("B", "float", "B factor", (void *)0x178, 4, 0)),

        new(__FILE__, __LINE__) CCopyProp("HaloSize", "float", "Halo size (fraction from camera X size)", (void *)offsetof(SearchLightEffect, m_fHaloSize), 4, 0))))));
}
ENG_ASSERT_OFFSET(SearchLightEffect, m_fAngle, 0x40);
ENG_ASSERT_OFFSET(SearchLightEffect, m_Color, 0x164);
ENG_ASSERT_OFFSET(SearchLightEffect, m_fRange, 0x170);
ENG_ASSERT_OFFSET(SearchLightEffect, m_fHaloSize, 0x17c);
SearchLightEffectClass g_SearchLightEffectClass;

// FUNCTION: SH3CONTROLLERS 0x1000da60
SearchLightEffect::SearchLightEffect(sRuntimeInstance **list, unsigned int id) : sRenderController(list)
{
    m_fAngle = 10.0f;
    m_Color = 0xFFFFFFFF;
    m_bInit = false;
    m_fRange = 200.0f;
    sRuntimeInstance *sea = (sRuntimeInstance *)id;
    m_pSea = sea && sea->GetClassID() == GAMEROOT_CLASSID ? sea : 0;
    //
    //
    m_p16C = 0;
    m_pLight = 0;
    m_fA = 5.0f;
    m_fB = 1.0f;
    m_fHaloSize = 0.2f;
    m_pSpotMat = 0;     // COL-95
}

// FUNCTION: SH3CONTROLLERS 0x1000db30
SearchLightEffect::SearchLightEffect(SearchLightEffect &other) : sRenderController(other)
{
    m_fAngle = other.m_fAngle;
    m_Color = other.m_Color;
    m_bInit = false;
    m_pSea = other.m_pSea;
    m_fRange = other.m_fRange;
    m_p16C = 0;
    m_pLight = 0;
    m_fA = other.m_fA;
    m_fB = other.m_fB;
    m_fHaloSize = other.m_fHaloSize;
    m_pSpotMat = 0;     // COL-95: the clone acquires its own in its first Action
}

// FUNCTION: SH3CONTROLLERS 0x1000dbb0
SearchLightEffect::~SearchLightEffect()
{
    if (m_bInit) {
        if (--g_pSpotTexture->refcount == 0) {
            g_pSpotTexture->DeleteMe();
            g_pSpotTexture = 0;
        }
        if (m_bInit && --g_pHaloTexture->refcount == 0) {
            g_pHaloTexture->DeleteMe();
            g_pHaloTexture = 0;
        }
    }
    ReleaseSpotMaterial(m_pSpotMat);    // COL-95
    if (m_p16C)
        delete m_p16C;
    if (m_pLight && m_pLight->parent)
        m_pLight->parent->RemoveChild(m_pLight, false, true);
    if (m_pLight)
        m_pLight->DeleteMe();
    sCamera::dLightState++;
}

// FUNCTION: SH3CONTROLLERS 0x1000dc60
sRuntimeClass *SearchLightEffect::GetRuntimeClass() { return &g_SearchLightEffectClass; }

// FUNCTION: SH3CONTROLLERS 0x1000dc70
void SearchLightEffect::Assign(void *t, bool *p34, bool *p38)
{
    if (target)
        ((sObject *)target)->visible = true;
    sRenderController::Assign(t, p34, p38);
    if (target)
        ((sObject *)target)->visible = false;
}

#include <math.h>
#include "../FileManager/FileManager.h"
#include "CtlScene.h"   // the game root's sea (CGameSim::m_water)
// COL-95 (B, FixSearchlightFalloff): the water spot's falloff is baked into the 128-texel "LightAtenuation" ramp of
// the shared spot material, built once from the settings of whichever searchlight initialises first; every other
// light reads that curve over its own range.  The ramp depends only on K = B x Range / A (v(i) = 1 / (1 + i K / 128)),
// so with the fix every distinct K gets its own spot material and ramp ("LightAtenuation" + K), refcounted per
// light like g_pSpotTexture.  More distinct settings than the table holds fall back to the shared material.
struct SpotMaterialSlot
{
    float key;                  // B x Range / A
    sRefTarget *mat;            // 0: free
};
static SpotMaterialSlot s_SpotMats[16];

static float SpotKey(float a, float b, float range) { return b * range / a; }

static sRefTarget *AcquireSpotMaterial(float a, float b, float range)
{
    float key = SpotKey(a, b, range);
    int i, freeSlot = -1;
    for (i = 0; i < 16; i++) {
        if (s_SpotMats[i].mat && s_SpotMats[i].key == key) {
            s_SpotMats[i].mat->refcount++;
            return s_SpotMats[i].mat;
        }
        if (!s_SpotMats[i].mat && freeSlot < 0)
            freeSlot = i;
    }
    if (freeSlot < 0)
        return 0;
    char name[48];
    sprintf(name, "LightAtenuation%.6g", key);
    sMaterial *m = new(__FILE__, __LINE__) LocalMaterial(0xFFFFFFFF, 0, 0.0f, 0.0f, 0.0f, 0, LoadTgaTexture("data/misc/LightSpot.tga", 0x28, 7, 0), 0);
    m->textures[1] = Tex.GetTexture(name);
    if (!m->textures[1]) {
        unsigned char texels[128];
        float k = b * range;
        for (i = 0; i < 128; i++) {     // the original's ramp, with this light's A, B and Range
            float v = a / (i * k * 0.0078125f + a);
            if (1.0f < v)
                v = 1.0f;
            v = v * 255.0f + 8388608.0f;
            texels[i] = *(unsigned char *)&v;
        }
        m->textures[1] = Tex.AddTexture(name, (char *)texels, (MatFlag)0x28, (TexFormat)7, 0x80, 1, (DataFormat)1,
                                        (TexType)0, 1, true);
    }
    if (m->textures[1])
        m->textures[1]->refcount++;
    m->SetTexEnvFunction(1, (RGBAFunc)0, (RGBASource)0, (RGBASource)3, (RGBASource)1, (RGBAOp)2, (RGBAOp)2, (RGBAOp)0,
        (RGBAScale)0, (RGBAFunc)5, (RGBASource)0, (RGBASource)3, (RGBASource)1, (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
    m->refcount++;
    s_SpotMats[freeSlot].key = key;
    s_SpotMats[freeSlot].mat = m;
    return m;
}

static void ReleaseSpotMaterial(sRefTarget *mat)
{
    if (!mat || --mat->refcount != 0)
        return;
    for (int i = 0; i < 16; i++)
        if (s_SpotMats[i].mat == mat)
            s_SpotMats[i].mat = 0;
    mat->DeleteMe();
}

// FUNCTION: SH3CONTROLLERS 0x1000dd40
void SearchLightEffect::Action(float dt)
{
    sObject *obj = (sObject *)target;
    int i;
    if (!m_bInit) {
        m_bInit = true;
        if (m_fA <= 0.0f)
            m_fA = 1.0f;
        if (!g_pSpotTexture) {
#line 105 // LAYOUT
            g_pSpotTexture = new(__FILE__, __LINE__) LocalMaterial(0xFFFFFFFF, 0, 0.0f, 0.0f, 0.0f, 0, LoadTgaTexture("data/misc/LightSpot.tga", 0x28, 7, 0), 0); //@L105
            ((sMaterial *)g_pSpotTexture)->textures[1] = Tex.GetTexture("LightAtenuation");
            if (!((sMaterial *)g_pSpotTexture)->textures[1]) {
                unsigned char texels[128];
                float k = m_fB * m_fRange;
                for (i = 0; i < 128; i++) {
                    float v = m_fA / (i * k * 0.0078125f + m_fA);
                    if (1.0f < v)
                        v = 1.0f;
                    v = v * 255.0f + 8388608.0f;
                    texels[i] = *(unsigned char *)&v;
                }
                ((sMaterial *)g_pSpotTexture)->textures[1] = Tex.AddTexture("LightAtenuation", (char *)texels, (MatFlag)0x28,
                    (TexFormat)7, 0x80, 1, (DataFormat)1, (TexType)0, 1, true);
            }
            ((sMaterial *)g_pSpotTexture)->textures[1]->refcount++;
            ((sMaterial *)g_pSpotTexture)->SetTexEnvFunction(1, (RGBAFunc)0, (RGBASource)0, (RGBASource)3,
                (RGBASource)1, (RGBAOp)2, (RGBAOp)2, (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0,
                (RGBASource)3, (RGBASource)1, (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
        }
        g_pSpotTexture->refcount++;
        if (STAB_FIX(FixSearchlightFalloff))    // COL-95: this light's own falloff (m_fA > 0 from here on)
            m_pSpotMat = AcquireSpotMaterial(m_fA, m_fB, m_fRange);
        if (!g_pHaloTexture)
#line 117 // LAYOUT
            g_pHaloTexture = new(__FILE__, __LINE__) LocalMaterial(0xFFFFFFFE, 0, 0.0f, 0.0f, 0.0f, 0, LoadTgaTexture("data/misc/lighthalo.tga", 0x28, 10, 0), 0); //@L117
        g_pHaloTexture->refcount++;
        float s = (float)sin(m_fAngle * 0.017453292f * 0.5f);
        m_Corner[0][2] = 1.0f;
        m_Corner[0][1] = -s;
        m_Corner[0][0] = -s;
        Normalize(m_Corner[0], m_Corner[0]);
        m_Corner[1][0] = -m_Corner[0][0];
        m_Corner[1][1] = m_Corner[0][1];
        m_Corner[1][2] = m_Corner[0][2];
        m_Corner[2][0] = -m_Corner[0][0];
        m_Corner[2][1] = -m_Corner[0][1];
        m_Corner[2][2] = m_Corner[0][2];
        m_Corner[3][0] = m_Corner[0][0];
        m_Corner[3][1] = -m_Corner[0][1];
        m_Corner[3][2] = m_Corner[0][2];
        memset(m_Spot, 0, sizeof(m_Spot));
        Quat *c = (Quat *)&m_Spot[0].r;
        ColorToQuat(m_Color | 0xFF, *c, false);
        float f = 0.00390625f / m_fA;
        c->x *= f;
        c->y *= f;
        c->z *= f;
        *(Quat *)&m_Spot[3].r = *c;
        *(Quat *)&m_Spot[2].r = *c;
        *(Quat *)&m_Spot[1].r = *c;
        if (m_pSea && &((CGameSim *)m_pSea)->m_water)   // (sic) the member's address, never null
#line 130 // LAYOUT
            m_p16C = new(__FILE__, __LINE__) SearchLightHalo((sRuntimeInstance **)&((CGameSim *)m_pSea)->m_water._unk_0xa0, this); //@L130
        m_pLight = new(__FILE__, __LINE__) sConicLight(0, 0, m_Color, 1.0f, m_fRange, m_fAngle, 0); //@L131
        m_pLight->refcount++;
        m_pLight->local.Rotate(0, 1.5707963f, 1);
    }
    obj->UpdateMatrix(0);
    m_bSpot = false;
    for (i = 0; i < 4; i++) {
        float *d = m_Corner[i];
        float wz = obj->world.m[2][1] * d[1] + obj->world.m[2][2] * d[2]; wz = wz + obj->world.m[2][0] * d[0];
        float wx = obj->world.m[0][1] * d[1] + d[0] * obj->world.m[0][0]; wx = wx + obj->world.m[0][2] * d[2];
        float wy = obj->world.m[1][1] * d[1] + obj->world.m[1][2] * d[2]; wy = wy + d[0] * obj->world.m[1][0];
        if (fabs(wy) < 1e-05f)
            wy = (float)(wy < 0.0f ? -1 : 1) * 1e-05f;
        float t = -1.0f / wy; t = t * obj->world.t[1];
        if (t < 0.0f)
            t = m_fRange;
        else
            m_bSpot = true;
        m_Spot[i].x = wx * t + obj->world.t[0];
        m_Spot[i].y = t * wy + obj->world.t[1];
        m_Spot[i].z = wz * t + obj->world.t[2];
        m_Spot[i].y = 0.0f;
        m_Spot[i].su = t / m_fRange;     // the attenuation texture's coordinate (+0x24), as the original
    }
    sObject *l = m_pLight;
    if ((l->parent != 0) != obj->visible) {
        if (obj->visible)
            obj->AddChild(l);
        else
            l->parent->RemoveChild(l, false, false);
        sCamera::dLightState++;
    }
}

// FUNCTION: SH3CONTROLLERS 0x10001390
bool SearchLightEffect::BeforeRender(sCamera *cam, Transform3D *tr, bool b) { return true; }

// FUNCTION: SH3CONTROLLERS 0x1000e510
void SearchLightEffect::AfterRender(sCamera *cam, Transform3D *tr, bool b)
{
    Transform3D m(false);
    sObject *obj = (sObject *)target;
    if (!obj->visible)
        return;
    float axis[3], d[3], scr[3];
    obj->world.GetColumn(axis, 2);
    d[0] = cam->world.t[0] - obj->world.t[0];
    d[1] = cam->world.t[1] - obj->world.t[1];
    d[2] = cam->world.t[2] - obj->world.t[2];
    Normalize(d, d);
    float c = fastcos(m_fAngle * 0.017453292f);
    float k = ((d[0] * axis[0] + axis[2] * d[2] + d[1] * axis[1]) - c) / (1.0f - c);
    VectorInverseTransform(d, cam->world, obj->world.t);
    if (k > 0.0f && d[2] > 0.0f) {
        float inv;
        *(int *)&inv = 0x7EF0D000 - *(int *)&m_fRange;
        k = (1.0f - inv * d[2]) * k;
        if (k > 0.0f && cam->ProjectToViewport(scr, d)) {
            float s = (float)(cam->viewportRight - cam->viewportLeft) * m_fHaloSize;
            float col[3];
            ColorToVector(m_Color, col, true);
            cam->BeginDrawPrimitive((sMaterial *)g_pHaloTexture, 4, false);
            cam->DrawBitmap(scr[0] - s, scr[1] + s, s + s, s + s, 0.0f, col[0], col[1], col[2], k, 0.0f, 0.0f,
                            1.0f, 1.0f);
            cam->EndDrawPrimitive();
        }
    }
    if (m_bSpot) {
        sPoint *pts[4];
        pts[0] = &m_Spot[0];
        pts[3] = &m_Spot[3];
        pts[1] = &m_Spot[1];
        pts[2] = &m_Spot[2];
        float f = 0.5f / fastsin(m_fAngle * 0.017453292f * 0.5f);
        obj->world.Inverse(m);
        Quat q;
        q.x = m.m[2][0];
        q.y = m.m[2][1];
        m.m[0][0] = m.m[2][0] * 0.5f + m.m[0][0] * f;
        m.m[0][1] = m.m[2][1] * 0.5f + m.m[0][1] * f;
        volatile float p02 = m.m[0][2] * f; m.m[0][2] = p02 + m.m[2][2] * 0.5f;   // FITTED (function, P5): the original rounds the product (a float32 slot)
        m.t[0] = m.t[0] * f + m.t[2] * 0.5f;
        m.m[1][0] = m.m[2][0] * 0.5f + m.m[1][0] * f;
        m.m[1][1] = m.m[2][1] * 0.5f + m.m[1][1] * f;
        volatile float p12 = m.m[1][2] * f; m.m[1][2] = m.m[2][2] * 0.5f + p12;
        m.t[1] = m.t[1] * f + m.t[2] * 0.5f;
        q.z = m.m[2][2];
        q.w = m.t[2];
        int fog = sCamera::fogtype;
        if (fog)
            sCamera::SetFog(0, sCamera::fogcolor, sCamera::fogZmin, sCamera::fogZmax, sCamera::fogDensity);
        sCamera::EnableTexGen(0, 0x0F, 0, (TexGenMode)4, 0, &m, &q);
        cam->world.Inverse(m);
        sCamera::LoadModelViewMatrix(&m);
        sCamera::SetBlendFunction((BlendFunc)2, (BlendFunc)2);
        sCamera::EnableDepthTest(false);
        cam->BeginDrawPrimitive((sMaterial *)(m_pSpotMat ? m_pSpotMat : g_pSpotTexture), 4, false);   // COL-95
        cam->DrawPrimitive(pts, false);
        cam->EndDrawPrimitive();
        sCamera::EnableDepthTest(true);
        sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
        sCamera::EnableTexGen(0, 0, 0x0F, (TexGenMode)4, 0, 0, 0);
        if (fog)
            sCamera::SetFog(fog, sCamera::fogcolor, sCamera::fogZmin, sCamera::fogZmax, sCamera::fogDensity);
    }
}

// Header (SearchLightEffect.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x1000da30
// SearchLightEffect::GetClassID (folded with SearchLightEffectClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x1000da40
// SearchLightHalo::BeforeRender
// FUNCTION: SH3CONTROLLERS 0x1000da50
// SearchLightHalo::AfterRender
// FUNCTION: SH3CONTROLLERS 0x1000db00
// SearchLightEffect::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x1000dcb0
// SearchLightEffect::Clone
// FUNCTION: SH3CONTROLLERS 0x1000dce0
// SearchLightEffectClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x1000dd20
// SearchLightEffect::`scalar deleting destructor'
