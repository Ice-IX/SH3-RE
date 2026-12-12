// Rain.h - the rain render controller (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\Rain.h").
// EngAlloc lines 36 (Clone) and 86 (CreateInstance) are attested: keep them in place.
#ifndef ENVSIM_RAIN_H
#define ENVSIM_RAIN_H
#include "EnvSim.h"
#include "../Sim/SimScene.h"   // CGameSim: the game root
#line 7

#define RAIN_CLASSID    0x4081D3D1
#define RAIN_MAXDROPS   2000

struct RainDrop                     // 0x20 bytes, positions relative to the camera
{
    float   pos[3];                 // +0x00
    float   vel[3];                 // +0x0C
    float   speed;                  // +0x18
    float   size;                   // +0x1C
};

// Draws up to DropsNumber drops (scaled by the rain intensity) as lines in a cylinder around the
// camera; Action moves them with the fall speed and a random wind and wraps them (Wrap).
class Rain : public sRenderController
{
public:
    Rain(sRuntimeInstance **list, sRuntimeInstance *root);
    // GC-12: the copy constructor is out of line (Rain.cpp): with the fixes on it copies the properties and
    // resets the runtime members; the original copies nothing (every member of a Clone was heap garbage)
    Rain(Rain &other);
    virtual ~Rain() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render);
    //
    //
    //
    //
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) Rain(*this); }

    bool Wrap(RainDrop *drop, float *move);
    void InitDrops();

    float   m_fChangeTimeMin;       // +0x40 "ChangeTimeMin"
    float   m_fChangeTimeMax;       // +0x44 "ChangeTimeMax"
    float   m_fRandomWindSpeedMax;  // +0x48 "RandomWindSpeedMax"
    float   m_fWindSpeedVariation;  // +0x4C "RandomWindSpeedVariationSpeed"
    float   m_fWindHeadingVariation;    // +0x50 "RandomWindHeadingVariationSpeed"
    float   m_fFallSpeed;           // +0x54 "FallSpeed"
    int     m_nDrops;               // +0x58 "DropsNumber"
    float   m_fMinSize;             // +0x5C "MinSize"
    float   m_fMaxSize;             // +0x60 "MaxSize"
    unsigned int m_dwTailColor;     // +0x64 "TailColor"
    unsigned int m_dwHeadColor;     // +0x68 "HeadColor"
    float   m_fTailAlpha;           // +0x6C "TailAlpha"
    float   m_fHeadAlpha;           // +0x70 "HeadAlpha"
    float   m_fIntensity;           // +0x74 0..1
    float   m_fTargetIntensity;     // +0x78
    float   m_fIntensityChangeSpeed;    // +0x7C "RainIntensityChangeSpeed"
    int     m_n80;                  // +0x80
    RainDrop m_drops[RAIN_MAXDROPS];    // +0x84
    float   m_vWind[3];             // +0xFA84
    float   m_vCamPos[3];           // +0xFA90 the camera relative to its root, last frame
    float   m_ffa9c;                // +0xFA9C
    float   m_fRadius;              // +0xFAA0 0.3
    float   m_fRadius2;             // +0xFAA4 m_fRadius squared
    float   m_fHalfHeight;          // +0xFAA8 0.2
    float   m_fHeight;              // +0xFAAC 0.4
    bool    m_bInit;                // +0xFAB0
    float   m_fWindSpeed, m_fWindSpeedTarget, m_fWindHeading, m_fWindHeadingTarget, m_fWindTimer; // +0xFAB4-0xFAC4 the random wind
    sRuntimeInstance *m_pRoot;      // +0xFAC8 the game root (class GAMEROOT_CLASSID)
};

class RainClass : public CRuntimeProps
{
public:
    RainClass();
    virtual unsigned int GetClassID() { return RAIN_CLASSID; }

    //
    //
    //
    //
    //
    //
    //
    //
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int) { return new(__FILE__, __LINE__) Rain(list, (sRuntimeInstance *)id0); }
};

#endif
