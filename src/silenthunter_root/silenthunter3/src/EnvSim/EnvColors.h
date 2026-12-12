// EnvColors.h - the environment colour table user data (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\EnvColors.h").
// EngAlloc lines 32 (Clone) and 51 (CreateInstance) are attested: keep them in place.
#ifndef ENVSIM_ENVCOLORS_H
#define ENVSIM_ENVCOLORS_H
#include "EnvSim.h"

#define ENVCOLORS_CLASSID 0x3FABB4CE

// One weather type: its colour sets for different sun altitudes (0x48 bytes each).
struct EnvColorSet
{
    float m_fSunAltitude;           // +0x00 "SunAltitudeAngle" (degrees)
    unsigned int m_dwClouds;        // +0x04 "CloudsColor"
    unsigned int m_dwFog;           // +0x08 "FogColor"
    unsigned int m_dwUnderwaterFog; // +0x0C "UnderwaterFogColor"
    unsigned int m_dwWaterLight;    // +0x10 "WaterLightColor"
    unsigned int m_dwWaterDark;     // +0x14 "WaterDarkColor"
    unsigned int m_dwUnderwaterUp;  // +0x18 "UnderwaterUpColor".Color
    float m_fUnderwaterUp;          // +0x1C "UnderwaterUpColor".intensity
    unsigned int m_dwUnderwaterDown; // +0x20 "UnderwaterDownColor".Color
    float m_fUnderwaterDown;        // +0x24 "UnderwaterDownColor".intensity
    unsigned int m_dwSunLight;      // +0x28 "SunLightColor"
    unsigned int m_dwSunReflect;    // +0x2C "SunReflectColor"
    unsigned int m_dwAmbientLight;  // +0x30 "AmbientLightColor"
    unsigned int m_dwSun;           // +0x34 "SunColor"
    unsigned int m_dwSunHalo;       // +0x38 "SunHaloColor"
    unsigned int m_dwShipWakeAbove; // +0x3C "ShipWakeAboveWaterColor"
    unsigned int m_dwShipWakeUnder; // +0x40 "ShipWakeUnderWaterColor"
    float m_fSunLightMul;           // +0x44 "SunLightMultiplication"
};
#line 12
struct EnvWeatherType
{
    EnvColorSet *colors;            // +0x00  "Colors"
    int          count;             // +0x04
};

// The colours of the sky, fog, water, sun and lights per weather type and sun altitude (read by
// SEnvMgr, which interpolates them).
class EnvColors : public sRuntimeInstance
{
public:
    EnvWeatherType *m_pWeatherTypes;    // +0x18  "WeatherTypes"
    int             m_nWeatherTypes;    // +0x1C

    EnvColors(sRuntimeInstance **list) : sRuntimeInstance(list) { m_pWeatherTypes = 0; m_nWeatherTypes = 0; }
    __forceinline EnvColors(EnvColors &other) : sRuntimeInstance(other) { m_pWeatherTypes = 0; m_nWeatherTypes = 0; }   // FITTED: __forceinline
    virtual ~EnvColors();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    //
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) EnvColors(*this); }
    virtual sRuntimeClass *GetRuntimeClass();

    // SEnvMgr's lookups: weather value (fractional type), sun altitude (rad), byte offset in a set
    void FindWeather(float weather, int *lo, int *hi, float *t);
    float GetFloatAt(EnvWeatherType *type, float alt, int off);
    unsigned int GetColorAt(EnvWeatherType *type, float alt, int off);
    float GetFloat(float weather, float alt, int off);
    unsigned int GetColor(float weather, float alt, int off);
};
unsigned int LerpColor(unsigned int c0, unsigned int c1, float t);

class EnvColorsClass : public CRuntimeProps
{
public:
    EnvColorsClass();
    virtual unsigned int GetClassID() { return ENVCOLORS_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    {
        return new(__FILE__, __LINE__) EnvColors(list);
    }
};

#endif
