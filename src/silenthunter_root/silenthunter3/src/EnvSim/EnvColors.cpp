// EnvColors.cpp - the environment colour table user data (EnvSim.act, __FILE__ .\EnvColors.cpp,
// 0x10002450-0x1000303c).  The
// colour lookup/interpolation methods (0x10002b10-0x10002e30, 0x10002f30, 0x10002fc0, called by SEnvMgr; names are ours).
#include "../Stability/Stability.h"
#include "EnvColors.h"
#include <math.h>
#include "../ModApi/ModFilterHooks.h"    // SH3F_ENV_COLOR (the mod API; the plain value without it)
// The colour table of the environment (the "EnvColors" user data of the scene): per weather type
// (clear, overcast, rain...) a list of entries keyed by sun altitude, each giving the cloud, fog,
// water, light, sun, halo and wake colours.  SEnvMgr asks for a colour at (weather, sun altitude):
// both are interpolated between the two neighbouring entries (GetColor / GetFloat).
// FUNCTION: ENVSIM 0x10002450
EnvColorsClass::EnvColorsClass()
{
    ExportClass("EnvColors", "EnvColors User Data.", (RuntimeCategory)1002,
        new(__FILE__, __LINE__) CListProp("WeatherTypes", "List of different weather types", (void *)offsetof(EnvColors, m_pWeatherTypes), (void *)offsetof(EnvColors, m_nWeatherTypes), sizeof(EnvWeatherType),
            new(__FILE__, __LINE__) CGroupProp("Colors", "Colors for diferent sun positions", 0,
                new(__FILE__, __LINE__) CListProp("Colors", "Colors for diferent sun positions", (void *)offsetof(EnvWeatherType, colors), (void *)offsetof(EnvWeatherType, count), sizeof(EnvColorSet),
                    new(__FILE__, __LINE__) CGroupProp(0, 0, 0,
                        new(__FILE__, __LINE__) CCopyProp("SunAltitudeAngle", "float", "The sun altitude angle corresponding to following values", (void *)offsetof(EnvColorSet, m_fSunAltitude), 4,
                        new(__FILE__, __LINE__) CCopyProp("CloudsColor", "color", "The clouds should be white during the day, red at sunset and dark during the night", (void *)offsetof(EnvColorSet, m_dwClouds), 4,
                        new(__FILE__, __LINE__) CCopyProp("FogColor", "color", "The fog color should match the sky texture color at horizon", (void *)offsetof(EnvColorSet, m_dwFog), 4,
                        new(__FILE__, __LINE__) CCopyProp("UnderwaterFogColor", "color", "The underwater fog color", (void *)offsetof(EnvColorSet, m_dwUnderwaterFog), 4,

                        new(__FILE__, __LINE__) CCopyProp("SunColor", "color", "Sun turns to red at sunrise/sunset", (void *)offsetof(EnvColorSet, m_dwSun), 4,
                        new(__FILE__, __LINE__) CCopyProp("SunHaloColor", "color", "Sun halo color", (void *)offsetof(EnvColorSet, m_dwSunHalo), 4,
                        new(__FILE__, __LINE__) CCopyProp("SunLightColor", "color", "Color of the sun directional light", (void *)offsetof(EnvColorSet, m_dwSunLight), 4,
                        new(__FILE__, __LINE__) CCopyProp("SunReflectColor", "color", "Color of the light reflected by sea water", (void *)offsetof(EnvColorSet, m_dwSunReflect), 4,
                        new(__FILE__, __LINE__) CCopyProp("AmbientLightColor", "color", "Ambient light color", (void *)offsetof(EnvColorSet, m_dwAmbientLight), 4,

                        new(__FILE__, __LINE__) CCopyProp("WaterLightColor", "color", "Light water color (67, 128, 139)", (void *)offsetof(EnvColorSet, m_dwWaterLight), 4,
                        new(__FILE__, __LINE__) CCopyProp("WaterDarkColor", "color", "Dark water color (36, 76, 93)", (void *)offsetof(EnvColorSet, m_dwWaterDark), 4,
                        new(__FILE__, __LINE__) CCopyProp("UnderwaterUpColor", "struct {color Color=2;float intensity=0.2f/*0..1*/;}", "Light near water surface", (void *)offsetof(EnvColorSet, m_dwUnderwaterUp), 8,
                        new(__FILE__, __LINE__) CCopyProp("UnderwaterDownColor", "struct {color Color;float intensity=0.7f/*0..1*/;}", "Light at water bottom", (void *)offsetof(EnvColorSet, m_dwUnderwaterDown), 8,
                        new(__FILE__, __LINE__) CCopyProp("ShipWakeAboveWaterColor", "color", "", (void *)offsetof(EnvColorSet, m_dwShipWakeAbove), 4,
                        new(__FILE__, __LINE__) CCopyProp("ShipWakeUnderWaterColor", "color", "", (void *)offsetof(EnvColorSet, m_dwShipWakeUnder), 4,
                        new(__FILE__, __LINE__) CCopyProp("SunLightMultiplication", "float?=1.0f", "", (void *)offsetof(EnvColorSet, m_fSunLightMul), 4, 0)))))))))))))))), 0), 0), 0), 0));
}
ENG_ASSERT_OFFSET(EnvColors, m_pWeatherTypes, 0x18);
ENG_ASSERT_OFFSET(EnvColors, m_nWeatherTypes, 0x1c);
EnvColorsClass g_EnvColorsClass;
#include "../Kernel/ArgLog.h"
// FUNCTION: ENVSIM 0x10002a00
unsigned int EnvColors::GetClassID() { return ENVCOLORS_CLASSID; }

// FUNCTION: ENVSIM 0x10002a10
bool EnvColors::IsKindOf(unsigned int classID) { return classID == ENVCOLORS_CLASSID || sRuntimeInstance::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x10002a40
sRuntimeClass *EnvColors::GetRuntimeClass() { return &g_EnvColorsClass; }

// The low byte of x + 2^23 is round(x) (0..255).
#define COLOR_BYTE(f) (*(unsigned char *)&(f))

// Per-channel blend of two A8R8G8B8 colours.
// FUNCTION: ENVSIM 0x10002b10
unsigned int LerpColor(unsigned int c0, unsigned int c1, float t)
{ SH3_ARGLOG(SH3ArgRec("EnvSim!LerpColor").U(0, c0).U(1, c1).F(2, t));
    float a = ((float)(c1 >> 24) - (float)(c0 >> 24)) * t + (float)(c0 >> 24) + 8388608.0f;
    float r = ((float)(c1 >> 16 & 0xFF) - (float)(c0 >> 16 & 0xFF)) * t + (float)(c0 >> 16 & 0xFF) + 8388608.0f;
    float g = ((float)(c1 >> 8 & 0xFF) - (float)(c0 >> 8 & 0xFF)) * t + (float)(c0 >> 8 & 0xFF) + 8388608.0f;
    float b = ((float)(c1 & 0xFF) - (float)(c0 & 0xFF)) * t + (float)(c0 & 0xFF) + 8388608.0f;
    return ((((((COLOR_BYTE(a) << 8) + COLOR_BYTE(r)) << 8) + COLOR_BYTE(g)) << 8) + COLOR_BYTE(b));
}

// FUNCTION: ENVSIM 0x10002c60
EnvColors::~EnvColors()
{
    for (int i = 0; i < m_nWeatherTypes; i++)
        EngFree(m_pWeatherTypes[i].colors);
    EngFree(m_pWeatherTypes);
}

static inline int ClampIndex(int v, int max)
{
    if (max < 0)
        return 0;
    if (v < 0)
        return 0;
    if (v > max)
        return max;
    return v;
}

// The two weather types around a weather value and the blend factor.
// FUNCTION: ENVSIM 0x10002cb0
void EnvColors::FindWeather(float weather, int *lo, int *hi, float *t)
{
    int i = (int)floor(weather);
    *lo = ClampIndex(i, m_nWeatherTypes - 1);
    *hi = ClampIndex(*lo + 1, m_nWeatherTypes - 1);
    float f = weather - *lo;
    if (f < 0.0f)
        *t = 0.0f;
    else if (f > 1.0f)
        *t = 1.0f;
    else
        *t = f;
}

// A float of the colour sets of one weather type, blended by sun altitude.
// FUNCTION: ENVSIM 0x10002d60
float EnvColors::GetFloatAt(EnvWeatherType *type, float alt, int off)
{
    STAB_RETV(type->count <= 0 || !type->colors, 0.0f) float *sets = (float *)type->colors;
    int last = type->count - 1;
    int i = 0;
    if (last > 0) {
        float *p = sets;
        do {
            if (!(*p * 0.017453292f > alt))
                break;
            i++;
            p += 0x12;
        } while (i < last);
    }
    int lo = ClampIndex(i - 1, last);
    float t = lo < i ? (alt - sets[i * 0x12] * 0.017453292f) / (sets[lo * 0x12] * 0.017453292f - sets[i * 0x12] * 0.017453292f) : 0.0f;
    if (t < 0.0f)
        t = 0.0f;
    else if (t > 1.0f)
        t = 1.0f;
    float v = *(float *)((char *)&sets[i * 0x12] + off);
    return (*(float *)((char *)&sets[lo * 0x12] + off) - v) * t + v;
}

// The same for a colour.
// FUNCTION: ENVSIM 0x10002e30
unsigned int EnvColors::GetColorAt(EnvWeatherType *type, float alt, int off)
{
    STAB_RETV(type->count <= 0 || !type->colors, 0) float *sets = (float *)type->colors;
    int last = type->count - 1;
    int i = 0;
    if (last > 0) {
        float *p = sets;
        do {
            if (!(*p * 0.017453292f > alt))
                break;
            i++;
            p += 0x12;
        } while (i < last);
    }
    int lo = ClampIndex(i - 1, last);
    alt = lo < i ? (alt - sets[i * 0x12] * 0.017453292f) / (sets[lo * 0x12] * 0.017453292f - sets[i * 0x12] * 0.017453292f) : 0.0f;
    if (alt < 0.0f) alt = 0.0f;
    else if (alt > 1.0f)
        alt = 1.0f;
    return LerpColor(*(unsigned int *)((char *)&sets[i * 0x12] + off), *(unsigned int *)((char *)&sets[lo * 0x12] + off), alt);
}

// FUNCTION: ENVSIM 0x10002f30
float EnvColors::GetFloat(float weather, float alt, int off)
{
    STAB_RETV(m_nWeatherTypes <= 0 || !m_pWeatherTypes, 0.0f) if (!m_pWeatherTypes->count)   // GC-11: no weather types (or a Clone: m_pWeatherTypes 0)
        return 0.0f;
    int lo, hi;
    float t;
    FindWeather(weather, &lo, &hi, &t);
    EnvWeatherType *types = m_pWeatherTypes;
    float a = GetFloatAt(&types[lo], alt, off);
    return (GetFloatAt(&types[hi], alt, off) - a) * t + a;
}

// FUNCTION: ENVSIM 0x10002fc0
unsigned int EnvColors::GetColor(float weather, float alt, int off)
{
    STAB_RETV(m_nWeatherTypes <= 0 || !m_pWeatherTypes, 0) if (!m_pWeatherTypes->count)   // GC-11
        return 0;
    int lo, hi;
    float w = weather;                      // (FindWeather reuses `weather` for the blend; the mods get the weather)
    FindWeather(weather, &lo, &hi, &weather);
    EnvWeatherType *types = m_pWeatherTypes;
    unsigned int c1 = GetColorAt(&types[hi], alt, off);
    unsigned int c = LerpColor(GetColorAt(&types[lo], alt, off), c1, weather);
    if (SH3MOD_FILTERING(SH3F_ENV_COLOR)) {     // the mods' colour (MOD_API_STEP2_WORKPLAN.md WP2)
        SH3CtxEnvColor ctx = { sizeof(ctx), off / 4, w, alt * 57.29578f };
        sh3u32 v = c;
        SH3MOD_FILTER_VALUE(SH3F_ENV_COLOR, &ctx, &v, sizeof(v));
        c = v;
    }
    return c;
}

// In-class members:
// FUNCTION: ENVSIM 0x10002a50
// ??_GCListProp
// FUNCTION: ENVSIM 0x10002a70
// EnvColors::Clone
// FUNCTION: ENVSIM 0x10002ac0
// EnvColorsClass::CreateInstance
// FUNCTION: ENVSIM 0x10002f10
// ??_GEnvColors
