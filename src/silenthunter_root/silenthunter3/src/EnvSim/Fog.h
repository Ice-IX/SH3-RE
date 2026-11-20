// Fog.h - the per-weather parameter table that SEnvMgr blends between weather types (EnvSim.act,
// 0x10003af0-0x10003cca).  FITTED: the file and class names are not attested (no __FILE__, no
// runtime class); "Fog" is chosen for the link order (between Float.cpp and FogDistance.cpp) and
// because the first entries look like fog parameters.  Field names are guesses.
#ifndef ENVSIM_FOG_H
#define ENVSIM_FOG_H

#define FOG_WEATHER_TYPES 4

struct FogWeatherParams             // 0x2c bytes
{
    float m_fNear;                  // +0x00  0.5
    float m_fFar;                   // +0x04  2.0
    float m_fDensityMin;            // +0x08  -0.004
    float m_fDensityMax;            // +0x0C  0.018
    float m_fA;                     // +0x10  0.9
    float m_fB;                     // +0x14  0.95
    float m_fC;                     // +0x18  2.0
    float m_fD;                     // +0x1C  2.1
    float m_fE;                     // +0x20  0.3
    float m_fF;                     // +0x24  1.0
    float m_fG;                     // +0x28  0
};

class FogTable
{
public:
    int   m_nCurrent;               // +0x00  weather type blended from
    int   m_nTarget;                // +0x04  weather type blended to
    float m_fSpeed;                 // +0x08  blend speed (1/s)
    float m_fBlend;                 // +0x0C  0..1
    float m_fScale;                 // +0x10
    FogWeatherParams m_params[FOG_WEATHER_TYPES];   // +0x14

    FogTable();
    void SetTarget(int type);
    void Update(float dt);
    void GetRange(float *a, float *b);
    void GetAB(float *a, float *b);
    void GetEF(float *a, float *b);
    float GetG();
};

#endif
