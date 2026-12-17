// Clouds.h - the cloud layer render controller (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\Clouds.h").
#ifndef ENVSIM_CLOUDS_H
#define ENVSIM_CLOUDS_H
#include "EnvSim.h"

#define CLOUDS_CLASSID 0x33A51598

// The clouds' vertex program object (vftable 0x1001591c; ??_G 0x100017d0).
class CloudsProgram : public sVertexProgram
{
public:
    CloudsProgram(char *name, unsigned char *code, unsigned int size, bool b) : sVertexProgram(name, code, size, b) {}
};

struct CloudsSceneParams            // "SceneParameters", 0xc bytes
{
    float m_fReflection;            // +0x00  "CloudsReflection"
    float m_fReflectionIntensity;   // +0x04  "GlobalReflectionIntensity"
    float m_fFresnel;               // +0x08  "GlobalFresnel"
};

// Draws the sky's cloud texture (one per weather type, blended through a transition texture while
// the weather changes) through the "CloudsProgram" vertex shader.
class Clouds : public sRenderController
{
public:
    Clouds(sRuntimeInstance **list, sRuntimeInstance *owner);
    // GC-12: the copy constructor is out of line (Clouds.cpp): with the fixes on it copies the properties and
    // resets the runtime members; the original copies nothing (every member of a Clone was heap garbage)
    Clouds(Clouds &other);
    virtual ~Clouds();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) Clouds(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool render);

    void SetWindHeading(float heading);
    float GetWeather();
    float GetReflectionIntensity();
    float GetFresnel();

    unsigned int m_dwColor40, m_dwColor44;  // +0x40 (0xFFFFFFFF), +0x44: shader constants c11, c10 (colours)
    float   m_vDir48[3];            // +0x48  a direction, rotated into the object space (c9)
    int     m_nTimeScale;           // +0x54  1: time compression (SEnvMgr)
    float   m_vWindDir[2];          // +0x58  sin/cos of the wind heading
    float   m_fWindSpeed;           // +0x60  m/s (SEnvMgr's current wind)
    float   m_fWindHeading;         // +0x64  degrees
    int     m_nChangeToWeather;     // +0x68  "ChangeToWeather"
    float   m_fTilingFactor;        // +0x6C  "CloudsTilingFactor"
    float   m_fFogG;                // +0x70  the fog's G term (SEnvMgr: FogTable::GetG; the net copy); the shader's v[8].z
    float   m_fFogA;                // +0x74  0.9; the fog's A term (FogTable::GetAB)
    float   m_fFogB;                // +0x78  0.95; the fog's B term (FogTable::GetAB); the shader's v[8].y = B / (B - A)
    float   m_fRainDarkening;       // +0x7C  0.5: the rain darkening (0..0.5, c8.w)
    int     m_nCurrentWeather;      // +0x80  "CurrentWeather"
    char    m_szTransitionTexture[0x20];    // +0x84  "CloudsTransitionTextureName"
    char    m_szTextures[3][0x20];  // +0xA4  "CloudTextures"
    CloudsProgram *m_pProgram;      // +0x104
    float   m_fSunLightScale;       // +0x108 "SunLightScale"
    sRuntimeInstance *m_pOwner;     // +0x10C
    CloudsSceneParams m_scene[3];   // +0x110 "SceneParameters"
    bool    m_bRendered;            // +0x134
    sTexture *m_pTextures[3];       // +0x138
    sTexture *m_pTransitionTexture; // +0x144
    float   m_fScrollU;             // +0x148 texture scroll by the wind, wrapped to 0..1
    float   m_fScrollV;             // +0x14C
    float   m_fScrollAngle;         // +0x150 angle of the scroll axes
    bool    m_bChanging;            // +0x154 weather transition in progress
    int     m_nFromWeather;         // +0x158
    int     m_nToWeather;           // +0x15C
    float   m_fTransition;          // +0x160 0..1 between the current and the upcoming weather
    float   m_fWindAngle;           // +0x164 radians
    sRuntimeInstance *m_pWaterReflection; // +0x168 the target's WaterReflection controller
};

class CloudsClass : public CRuntimeProps
{
public:
    CloudsClass();
    virtual unsigned int GetClassID() { return CLOUDS_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new(__FILE__, __LINE__) Clouds(list, (sRuntimeInstance *)id0);
    }
};

#endif
