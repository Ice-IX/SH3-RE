// SunHalo.h - sun halo and post-effect configuration (SunHalo.cpp, sh3.exe 0x5037f0-0x5046ff).
// Part of sh3.exe (game library).  Included by SunHalo_pch.h (the TU's precompiled header).
#ifndef GAME_SUNHALO_H
#define GAME_SUNHALO_H

#include "../Kernel/Kernel.h"

// Halo sprite drawn over the sun, faded by an occlusion query (size 0xb8).
class CSunHalo
{
public:
    sObject *m_sun;                 // +0x00 the sun object of the sky (its material gives colour and alpha)
    sMaterial m_material;           // +0x04 halo texture
    sMaterial *m_bbMaterial;        // +0xac "SunBackBuffer" copy of the screen around the sun
    sOcclusionQuery *m_query;       // +0xb0
    float m_intensity;              // +0xb4 0..1 current halo strength (visible fraction, smoothed)

    CSunHalo(sObject *sun, char *texture);  // 0x5037f0
    ~CSunHalo();                            // 0x5038f0
    void Render(sCamera *cam);              // 0x503940
    void Update(sCamera *cam);              // 0x503ce0
};

// data\cfg\effects.cfg (global 0x5ff15c, size 0x20).
class CEffectsConfig
{
public:
    float m_dropletsDiffraction;    // +0x00 [WaterDroplets] DifractionCoef
    float m_dropletsSpeed;          // +0x04 [WaterDroplets] WaterSpeed
    float m_dropletsMaxBlur;        // +0x08 [WaterDroplets] MaxBlurMipMap
    sTexture *m_droplets;           // +0x0c data\misc\waterdroplets.tga
    float m_blurMaxMip;             // +0x10 [BlurEffect] MaxBlurMipMap
    float m_glareLod0Factor;        // +0x14 [Glare] LOD0Factor
    float m_glareLod1Factor;        // +0x18 [Glare] LOD1Factor
    float m_glareLod1;              // +0x1c [Glare] LOD1

    CEffectsConfig();               // 0x504030
};

extern CEffectsConfig g_effects;

#endif
