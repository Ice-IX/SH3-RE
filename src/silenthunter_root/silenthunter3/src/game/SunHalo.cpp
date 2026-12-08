// SunHalo.cpp - sun halo with occlusion query; full-screen post effects (sh3.exe 0x5037f0-0x5046ff).
#include "SunHalo_pch.h"            // Kernel.h, FileManager.h, SunHalo.h: this TU's precompiled header (game/build.json tu_options)
// Part of sh3.exe (game library).  CSunHalo: the glow sprite over the sun, faded by GPU occlusion queries; CEffectsConfig and
// CGameSim::RenderPostEffect: the full-screen water-droplet / blur / glare effects (data\cfg\effects.cfg).  (Lines 1-14 fixed: __LINE__.) (scene.h is included behind the destructor: see SunHalo_pch.h)
#include "../Stability/Stability.h"
// FUNCTION: SH3 0x005037f0
CSunHalo::CSunHalo(sObject *sun, char *texture) : m_material((unsigned int)-2, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0)
{
    m_sun = sun;
    m_material.textures[0] = LoadTgaTexture(texture, 0x28, 9, 0); if (m_material.textures[0]) m_material.textures[0]->refcount++;
    sTexture *bb = Tex.AddTexture("SunBackBuffer", 0, (MatFlag)0x20, (TexFormat)9, 0x20, 0x20, (DataFormat)3, (TexType)0, 1, true);
    m_bbMaterial = new(__FILE__, __LINE__) sMaterial((unsigned int)-1, 0, 0.0f, 0.0f, 0.0f, 0, bb, 0);
    m_bbMaterial->_unk_0xa7 = true;
    m_query = new(__FILE__, __LINE__) sOcclusionQuery;
    m_intensity = 0.0f;
}

// FUNCTION: SH3 0x005038f0
CSunHalo::~CSunHalo()
{
    delete m_bbMaterial;
    delete m_query;
}

// FUNCTION: SH3 0x00503920
// sOcclusionQuery::`scalar deleting destructor'

#include <math.h>

// sPoint (DrawPrimitive vertex, 0x3c bytes) comes from Kernel.h.
#include "scene.h"                  // CGameSim::LoadEffects/ReleaseEffects/RenderPostEffect; FITTED (emission order): behind the destructor, see SunHalo_pch.cpp
#ifdef MOD_ENABLED                  // [Display] SunHaloBrightness
#include "../Modernization/Modernization.h"
#else
#define MOD_SUN_HALO(pixels)        pixels
#endif
//
//
//
//

// Scales the colour part of a Quat.  (double factor: sh3.exe keeps it on the x87 stack over the
// three products and pops it afterwards; a float factor is consumed by the last product.)
inline void ScaleColor(Quat &q, double s)
{
    q.x *= s;
    q.y *= s;
    q.z *= s;
}

#define CAM_ASPECT(cam)     (*(float *)((char *)(cam) + 0xec))

// WORKAROUND: sPoint with its colour as one Quat (Kernel.h spells it r, g, b, a; sh3.exe copies
// the colour into each vertex with four integer moves, i.e. as a struct).
struct sColorPoint
{
    float x, y, z;
    Quat color;
    float u, v, su, sv;
    float _unk_0x2c[4];
};

// FUNCTION: SH3 0x00503940 (fableB4: the vertex colour as a Quat member, the double scale factor, cosf / sinf, u, v, su, sv written out in every vertex; FITTED, small: the angle in two statements (two x87 copy nodes more put the scheduler's 81-node region boundary behind pts[1].y; `half` split off the radius does the same))
// Draws the halo as a camera-facing quad over the sun, rotated with the sun's horizontal
// screen position, coloured with the sun colour times m_intensity (additive, no depth writes).
void CSunHalo::Render(sCamera *cam)
{
    float p[3];
    Quat color; STAB_DO(color.x = color.y = color.z = 1.0f)   // SIM-223: white when the sun has no material
    VectorInverseTransform(p, cam->world, m_sun->world.t);
    if (m_sun->geometry && m_sun->geometry->materials[0]) {
        sMaterial *mat = m_sun->geometry->materials[0];
        color.x = mat->colorVec[0];
        color.y = mat->colorVec[1];
        color.z = mat->colorVec[2];
    }
    if (m_intensity > 0.05f && cam->ProjectToViewport(p, p)) {
        ScaleColor(color, m_intensity);
        color.w = 1.0f;
        int width = cam->viewportRight - cam->viewportLeft;
        float r = (float)((float)(width * 0.4f) / cam->_unk_0xe4 * 0.466308f * sqrt(2.0));   // 0.4f kept separate (not folded)
        float t = p[0] / width;                 // FITTED: see above
        t = (t - 0.5f) * -0.78539813f;
        float ang = t - 0.88246983f;
#define aspect CAM_ASPECT(cam)
        sColorPoint pts[4] = {
            { p[0] + cosf(ang + 1.5707963f) * r, p[1] + sinf(ang + 1.5707963f) * aspect * r, 0.0f,
              color, 0.0f, 0.0f, 0.0f, 0.0f },
            { p[0] + cosf(ang) * r, p[1] + sinf(ang) * aspect * r, 0.0f,
              color, 0.0f, 1.0f, 0.0f, 0.0f },
            { p[0] + cosf(ang + 4.712389f) * r, p[1] + sinf(ang + 4.712389f) * aspect * r, 0.0f,
              color, 1.0f, 1.0f, 0.0f, 0.0f },
            { p[0] + cosf(ang + 3.1415925f) * r, p[1] + sinf(ang + 3.1415925f) * aspect * r, 0.0f,
              color, 1.0f, 0.0f, 0.0f, 0.0f }
        };
#undef aspect
        sPoint *list[4] = { (sPoint *)&pts[0], (sPoint *)&pts[1], (sPoint *)&pts[2], (sPoint *)&pts[3] };
        sCamera::SetBlendFunction((BlendFunc)2, (BlendFunc)2);
        sCamera::EnableDepthWrite(false);
        cam->BeginDrawPrimitive(&m_material, 4, false);
        cam->DrawPrimitive(list, true);
        cam->EndDrawPrimitive();
        sCamera::EnableDepthWrite(true);
        sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
    }
}

// FUNCTION: SH3 0x00503ce0 (occlusion-query visibility of the sun; fableB4: both extents as `__min(..)` reduced in place give sh3.exe's registers (h in ebp, y0 in ebx, w and x0 in memory); fableX6: the pixel count's float conversion is a statement of its own (a double local), so the material chain is evaluated behind it)
// Fades m_intensity towards the fraction of the 32x32 screen patch around the sun that
// is not covered (counted by the occlusion query over three alpha-tested passes).
void CSunHalo::Update(sCamera *cam)
{
    STAB_DO(if (!m_sun->geometry || !m_sun->geometry->materials[0]) { m_intensity = 0.0f; return; }) if (!sOcclusionQuery::bAvailable) {   // SIM-223: a sun without geometry/material: no halo
        m_intensity = m_sun->geometry->materials[0]->alpha;
        return;
    }
    float p[3];
    VectorInverseTransform(p, cam->world, m_sun->world.t);
    if (cam->ProjectToViewport(p, p)) {
        int sx = (int)p[0];
        int sy = (int)p[1];
        // the 32x32 patch around the sun, clipped to the viewport: the far edges first,
        // then reduced to the extents in place
        int w = __min(sx + 16, cam->viewportRight - cam->viewportLeft - 1);
        int x0 = __max(sx - 16, 0);
        w -= x0;

        int h = __min(sy + 16, cam->viewportBottom - cam->viewportTop - 1);
        int y0 = __max(sy - 16, 0);
        h -= y0;

        if (m_query->result == (unsigned int)-1)
            m_query->Poll();
        unsigned int pixels = m_query->result;
        if (pixels != (unsigned int)-1) {
            float cur = m_intensity; double n = MOD_SUN_HALO((float)pixels); float f = (float)n * (1.0f / 3072.0f); m_intensity = cur + (f * m_sun->geometry->materials[0]->alpha - cur) * 0.2f;   // FITTED (fableX6): the count converted to float and kept in a double local: c2 does not forward the conversion into the product, so the material chain is loaded behind the unsigned fix-up (sh3.exe 0x503df9, eax free again) and the fix-up constant stays the float 2^32
            m_query->StartCounter();
            if (w > 0 && h > 0) {
                // copy the screen patch and redraw it with decreasing alpha thresholds
                m_bbMaterial->textures[0]->Update(0, 0, w, h, cam->viewportLeft + x0, cam->viewportTop + y0, 0, 0, 0);
                sCamera::SetColorMask(1);
                sCamera::SetAlphaFunc((Func)3, 0.4f);
                cam->BeginDrawPrimitive(m_bbMaterial, 4, false);
                cam->DrawBitmap(32.0f, 32.0f, 32.0f, 32.0f, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.015625f, 0.015625f,
                                w * 0.03125f - 0.015625f, h * 0.03125f - 0.015625f);
                cam->EndDrawPrimitive();
                sCamera::SetAlphaFunc((Func)3, 0.2f);
                cam->BeginDrawPrimitive(m_bbMaterial, 4, false);
                cam->DrawBitmap(32.0f, 32.0f, 32.0f, 32.0f, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.015625f, 0.015625f,
                                w * 0.03125f - 0.015625f, h * 0.03125f - 0.015625f);
                cam->EndDrawPrimitive();
                sCamera::SetAlphaFunc((Func)3, 0.1f);
                cam->BeginDrawPrimitive(m_bbMaterial, 4, false);
                cam->DrawBitmap(32.0f, 32.0f, 32.0f, 32.0f, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.015625f, 0.015625f,
                                w * 0.03125f - 0.015625f, h * 0.03125f - 0.015625f);
                cam->EndDrawPrimitive();
                sCamera::SetAlphaFunc((Func)0, 0.0f);
                sCamera::SetColorMask(0xf);
            }
            m_query->StopCounter();
        }
    } else {
        float cur = m_intensity; m_intensity = cur + (0.0f - cur) * 0.1f;
    }
}

// Static settings of the post effects from data\cfg\effects.cfg (defaults as below).
// FUNCTION: SH3 0x00504030
CEffectsConfig::CEffectsConfig()
{
    CIniFile ini("data\\cfg\\effects.cfg", false);
    m_dropletsDiffraction = ini.GetPrivateProfileFloat("WaterDroplets", "DifractionCoef", 0.03f);
    m_dropletsSpeed = ini.GetPrivateProfileFloat("WaterDroplets", "WaterSpeed", 3.0f);
    m_dropletsMaxBlur = ini.GetPrivateProfileFloat("WaterDroplets", "MaxBlurMipMap", 4.0f);
    m_blurMaxMip = ini.GetPrivateProfileFloat("BlurEffect", "MaxBlurMipMap", 4.0f);
    m_glareLod0Factor = ini.GetPrivateProfileFloat("Glare", "LOD0Factor", 0.7f);
    m_glareLod1 = ini.GetPrivateProfileFloat("Glare", "LOD1", 3.0f);
    m_glareLod1Factor = ini.GetPrivateProfileFloat("Glare", "LOD1Factor", 0.7f);
}

char *g_diffractionPS = "ps.1.1\ntex\t\t\t\t\t\tt0\ntexbem\t\t\t\tt1, t0\nmov\t\t\t\t\t\tr0,\tt1\n";   // 0x541ca8

// FUNCTION: SH3 0x0051ba40
// (dynamic initializer of g_diffractionShader, .text$yc)
// FUNCTION: SH3 0x0051ce90
// (its atexit destructor, .text$yd)
sPixelShader g_diffractionShader("DiffractionShader", (unsigned char *)g_diffractionPS,
                                 strlen(g_diffractionPS), false);       // 0x5ff120
// FUNCTION: SH3 0x0051ba80
// (dynamic initializer of g_effects, .text$yc)
CEffectsConfig g_effects;           // 0x5ff15c

// FUNCTION: SH3 0x00504130
void CGameSim::LoadEffects()
{
    g_effects.m_droplets = LoadTgaTexture("data\\misc\\waterdroplets.tga", 8, 0x13, 0);
    if (g_effects.m_droplets)
        g_effects.m_droplets->refcount++;
}

// FUNCTION: SH3 0x00504160
void CGameSim::ReleaseEffects()
{
    if (g_effects.m_droplets)
        ((sRefTarget *)g_effects.m_droplets)->DeleteMe();
}


// CGameSim members past m_858 and sMaterial fields not named in the shared headers.
#define SIM_EFFECT(sim)         (*(int *)((char *)(sim) + 0x900))      // 0 none, 1 droplets, 2 blur, 3 glare
#define SIM_EFFECT_AMOUNT(sim)  (*(float *)((char *)(sim) + 0x904))
#define MAT_COLOR(m)            (*(unsigned int *)((char *)(m) + 0x80))
#define MAT_LODBIAS(m)          (*(float *)((char *)(m) + 0x90))
#define MAT_94(m)               (*(float *)((char *)(m) + 0x94))

inline unsigned char FtoB(float f)
{
    f += 8388608.0f;
    return *(unsigned char *)&f;
}

// glare clamp: a macro (its argument expression is CSE-d and kept on the FPU stack: the fld st(0) copy)
#define Clamp01(v) (__min(1.0f, __max(0.0f, (v))))







// FUNCTION: SH3 0x00504170
// Draws the back buffer copy in m_858 as a full-screen quad with the current effect.
// The effect (CGameSim +0x900) and its strength (+0x904, a fading time fraction for droplets /
// blur) are set by the CameraEffects camera behaviour (camera/CameraBehavior/CameraEffects.cpp).
void CGameSim::RenderPostEffect()
{
    sPoint pts[4] = {
        { 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, { 0.0f, 1.0f, 0.0f, 1.0f } },
        { (float)m_camera.viewportRight - m_camera.viewportLeft, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, { 1.0f, 1.0f, 1.0f, 1.0f } },
        { (float)m_camera.viewportRight - m_camera.viewportLeft, (float)m_camera.viewportBottom - m_camera.viewportTop, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, { 1.0f, 0.0f, 1.0f, 0.0f } },
        { 0.0f, (float)m_camera.viewportBottom - m_camera.viewportTop, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, { 0.0f, 0.0f, 0.0f, 0.0f } }
    };


    sPoint *list[4] = { &pts[0], &pts[1], &pts[2], &pts[3] };
    switch (SIM_EFFECT(this)) {
    case 1: {
        // water droplets running down the screen (bump-env diffraction)
        m_858.textures[1] = m_858.textures[0];
        m_858.textures[0] = g_effects.m_droplets;
        sMaterial::SetGlobalPixelShader((PixelShaderMode)1, &g_diffractionShader);
        float k = g_effects.m_dropletsDiffraction * SIM_EFFECT_AMOUNT(this);
        sMaterial::SetBumpEnvParams(1, k, 0.0f, 0.0f, k, 1.0f, 0.0f);
        MAT_94(&m_858) = g_effects.m_dropletsMaxBlur * SIM_EFFECT_AMOUNT(this);
        m_858.Update();
        pts[0].v = g_effects.m_dropletsSpeed * SIM_EFFECT_AMOUNT(this);
        pts[1].v = pts[0].v;
        pts[2].v = pts[0].v - g_effects.m_dropletsSpeed;
        pts[3].v = pts[0].v - g_effects.m_dropletsSpeed;

        m_camera.BeginDrawPrimitive(&m_858, 4, false);
        m_camera.DrawPrimitive(list, true);
        m_camera.EndDrawPrimitive();
        m_858.textures[0] = m_858.textures[1];
        m_858.textures[1] = 0;
        MAT_94(&m_858) = 0.0f;
        sMaterial::SetGlobalPixelShader((PixelShaderMode)0, 0);
        break;
    }
    case 2:
        // blur through the mip-map LOD bias
        MAT_LODBIAS(&m_858) = g_effects.m_blurMaxMip * SIM_EFFECT_AMOUNT(this);
        m_858.Update();
        m_camera.BeginDrawPrimitive(&m_858, 4, false);
        m_camera.DrawPrimitive(list, true);
        m_camera.EndDrawPrimitive();
        MAT_LODBIAS(&m_858) = 0.0f;
        break;
    case 3: {
        // glare: blend the sharp image with a blurred mip level
        m_858.textures[1] = m_858.textures[0];
        MAT_94(&m_858) = g_effects.m_glareLod1;
        m_858.SetTexEnvFunction(0, (RGBAFunc)5, (RGBASource)0, (RGBASource)1, (RGBASource)1, (RGBAOp)2, (RGBAOp)2,
                                (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0, (RGBASource)3, (RGBASource)1,
                                (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
        m_858.SetTexEnvFunction(1, (RGBAFunc)0xd, (RGBASource)0, (RGBASource)1, (RGBASource)3, (RGBAOp)2, (RGBAOp)0,
                                (RGBAOp)2, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0, (RGBASource)3, (RGBASource)1,
                                (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
        unsigned char hi = FtoB(Clamp01((g_effects.m_glareLod1Factor - 1.0f) * SIM_EFFECT_AMOUNT(this) + 1.0f) * 255.0f);
        MAT_COLOR(&m_858) = hi * 0x1010100 + FtoB(Clamp01(g_effects.m_glareLod1Factor * SIM_EFFECT_AMOUNT(this)) * 255.0f);









        m_858.Update();
        m_camera.BeginDrawPrimitive(&m_858, 4, false);
        m_camera.DrawPrimitive(list, true);
        m_camera.EndDrawPrimitive();
        MAT_94(&m_858) = 0.0f;
        m_858.textures[1] = 0;
        break;
    }
    }
}
