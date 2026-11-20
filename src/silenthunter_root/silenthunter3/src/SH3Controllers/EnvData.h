// EnvData.h - the "EnvData" user data: the water/sea and underwater environment parameters
// (__FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3controllers\EnvData.h";
// EngAlloc lines 58 (Clone) and 66 (CreateInstance) must stay).  Member names follow the
// property names; not attested otherwise.
#ifndef SH3CONTROLLERS_ENVDATA_H
#define SH3CONTROLLERS_ENVDATA_H
#include "SH3CtlCommon.h"

#define ENVDATA_CLASSID 0x2C913C15

class EnvData : public sRuntimeInstance
{
public:
    float m_fScaleX, m_fScaleY, m_fScaleZ, m_fScaleNormal; int m_nPatches;   // +0x18 "Scale"
    float m_fBumpU, m_fBumpV, m_fBumpAmplitude;       // +0x2C "BumpScale"
    float         m_fEarthRadius;         // +0x38
    unsigned int  m_LightColor;           // +0x3C
    unsigned int  m_DarkColor;            // +0x40
    float         m_fMaxWaveHeight;       // +0x44
    float         m_fWindSpeed;           // +0x48
    float         m_fSmallWaves;          // +0x4C
    float         m_fSeaSpeed;            // +0x50
    float         m_fChoppyWave;          // +0x54
    float m_fWindX, m_fWindZ;                         // +0x58 "WindDirection"
    float m_fFogZMin, m_fFogZMax; unsigned int m_FogColor;       // +0x60 "Fog"
    int           m_nWaterOpacity;        // +0x6C
    float         m_fFresnel;             // +0x70
    float         m_fFresnelUW;           // +0x74
    float         m_fReflIntensity;       // +0x78
    float         m_fReflBias;            // +0x7C
    float m_fCamZMin, m_fCamZMax, m_fCamAngle;        // +0x80 "Camera"
    float m_fUWFogZMin, m_fUWFogZMax; unsigned int m_UWFogColor; // +0x8C "Fog" (under water)
    float         m_fLodFactor;           // +0x98
    unsigned int m_UpLightColor; float m_fUpLight;     // +0x9C "UpLight"
    unsigned int m_DownLightColor; float m_fDownLight; // +0xA4 "DownLight"
    int           m_nLargeWavesArmonics;  // +0xAC
    float         m_fLargeWavesCoef;      // +0xB0
    float         m_fReflDeformation;     // +0xB4

    EnvData(sRuntimeInstance **list, unsigned int id);   // 0x10006ee0
    EnvData(EnvData &other);                             // 0x10006d40
    virtual ~EnvData() {}
    virtual unsigned int GetClassID() { return ENVDATA_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == ENVDATA_CLASSID || sRuntimeInstance::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
// Groups of the property list (EnvData.cpp): Scale (water mesh scale X/Y/Z, normal scale,
// patches), BumpScale (U, V, amplitude), EarthRadius (horizon curvature, meters/10), water
// colours and opacity, Fresnel / reflection terms, wave parameters (MaxWaveHeight, wind speed
// and direction, small/large wave suppression, SeaSpeed, ChoppyWave), above-water Fog, Camera
// near/far/angle, LodFactor, and an Underwater group (Fresnel, fog, light colours/intensities
// near the surface and at the bottom).
//
//
//
//
// (These comment lines keep Clone's EngAlloc on its original line, 58.)
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) EnvData(*this); }
};
class EnvDataClass : public CRuntimeProps
{
public:
    EnvDataClass();
    virtual unsigned int GetClassID() { return ENVDATA_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id, unsigned int)
    { return new(__FILE__, __LINE__) EnvData(list, id); }
};

#endif // SH3CONTROLLERS_ENVDATA_H
