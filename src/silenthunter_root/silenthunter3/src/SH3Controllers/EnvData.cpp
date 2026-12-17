// EnvData.cpp - "EnvData" (SH3Controllers.act).
// The water environment user data, and the "Environment" render controller
// (Environment.h).
#include "EnvData.h"
#include "Environment.h"

// FUNCTION: SH3CONTROLLERS 0x10006510
EnvDataClass::EnvDataClass()
{
    ExportClass("EnvData", "EnvData User Data.", (RuntimeCategory)1002,
// EnvData is pure data (category 1002, no behaviour in this plugin): the parameters of the sea
// surface and of the above/under-water environment, read by the game's sea and environment
// code.  The defaults quoted in the property comments are those of the original editor text;
// the constructor (below) sets the same values except EarthRadius (337813 there, 137813 in the
// text; "in meters/10").  Colours are 0xRRGGBBAA.  Fog/Camera distances are in the engine's
// world units (not stated in the code).
// "Environment" (BeforeRender, below) shrinks its object, for every camera except the main
// one, so that its bounding sphere fits inside that camera's far distance (sky sphere).
        new(__FILE__, __LINE__) CCopyProp("Scale", "struct {float X;float Y;float Z;float Normal;int Patches;}", "Water Scale (4, 0.08, 4, 1, 4)", (void *)offsetof(EnvData, m_fScaleX), 0x14,
        new(__FILE__, __LINE__) CCopyProp("BumpScale", "struct{float U; float V; float Amplitude;}", "Water Bump Scale (27, 33, 1)", (void *)offsetof(EnvData, m_fBumpU), 0xC,
        new(__FILE__, __LINE__) CCopyProp("EarthRadius", "float", "Earth Radius, in meters/10 (137813)", (void *)offsetof(EnvData, m_fEarthRadius), 4,
        new(__FILE__, __LINE__) CCopyProp("LightColor", "color", "Light water color (67, 128, 139)", (void *)offsetof(EnvData, m_LightColor), 4,
        new(__FILE__, __LINE__) CCopyProp("DarkColor", "color", "Dark water color (36, 76, 93)", (void *)offsetof(EnvData, m_DarkColor), 4,
        new(__FILE__, __LINE__) CCopyProp("WaterOpacity", "int", "Water opacity(0..255)", (void *)offsetof(EnvData, m_nWaterOpacity), 4,
        new(__FILE__, __LINE__) CCopyProp("FresnelCoef", "float", "Fresnel Reflection coefficient (8)", (void *)offsetof(EnvData, m_fFresnel), 4,
        new(__FILE__, __LINE__) CCopyProp("ReflIntensity", "float", "Reflection intensity (1)", (void *)offsetof(EnvData, m_fReflIntensity), 4,
        new(__FILE__, __LINE__) CCopyProp("ReflBias", "float", "Reflection bias (0)", (void *)offsetof(EnvData, m_fReflBias), 4,
        new(__FILE__, __LINE__) CCopyProp("ReflDeformation", "float", "Reflection deformation (1)", (void *)offsetof(EnvData, m_fReflDeformation), 4,
        new(__FILE__, __LINE__) CCopyProp("MaxWaveHeight", "float", "Maximum Wave Height (256)", (void *)offsetof(EnvData, m_fMaxWaveHeight), 4,
        new(__FILE__, __LINE__) CCopyProp("param_WindSpeed", "float", "Wind Speed (10)", (void *)offsetof(EnvData, m_fWindSpeed), 4,
        new(__FILE__, __LINE__) CGroupProp("SupressWaves", "Supress large or small waves", 0,
            new(__FILE__, __LINE__) CCopyProp("SmallWaves", "float", "Supress small waves coefficient (5e-5)", (void *)offsetof(EnvData, m_fSmallWaves), 4,
            new(__FILE__, __LINE__) CCopyProp("LargeWavesArmonics", "int", "Supress large waves first armonics", (void *)offsetof(EnvData, m_nLargeWavesArmonics), 4,
            new(__FILE__, __LINE__) CCopyProp("LargeWavesCoef", "float", "Large waves supression coefficient (0..1). 0 is maximum supression.", (void *)offsetof(EnvData, m_fLargeWavesCoef), 4, 0))),

        new(__FILE__, __LINE__) CCopyProp("SeaSpeed", "float", "Sea speed (0.08)", (void *)offsetof(EnvData, m_fSeaSpeed), 4,
        new(__FILE__, __LINE__) CCopyProp("ChoppyWave", "float", "Choppy Wave factor (0.01)", (void *)offsetof(EnvData, m_fChoppyWave), 4,
        new(__FILE__, __LINE__) CCopyProp("WindDirection", "struct {float X;float Z;}", "Normalized wind direction (0.7, 0.7)", (void *)offsetof(EnvData, m_fWindX), 8,
        new(__FILE__, __LINE__) CCopyProp("Fog", "struct {float ZMin;float ZMax;color Color;}", "Above Water Fog parameters", (void *)offsetof(EnvData, m_fFogZMin), 0xC,
        new(__FILE__, __LINE__) CCopyProp("Camera", "struct {float ZMin;float ZMax;float angle;}", "Camera parameters", (void *)offsetof(EnvData, m_fCamZMin), 0xC,
        new(__FILE__, __LINE__) CCopyProp("LodFactor", "float", "Lod factor (1)", (void *)offsetof(EnvData, m_fLodFactor), 4,
        new(__FILE__, __LINE__) CGroupProp("Underwater", "Under water parameters", 0,
            new(__FILE__, __LINE__) CCopyProp("FresnelCoef", "float", "Fresnel Reflection coefficient under water(3)", (void *)offsetof(EnvData, m_fFresnelUW), 4,
            new(__FILE__, __LINE__) CCopyProp("Fog", "struct {float ZMin;float ZMax;color Color;}", "Under Water Fog parameters", (void *)offsetof(EnvData, m_fUWFogZMin), 0xC,
            new(__FILE__, __LINE__) CCopyProp("UpLight", "struct {color Color;float intensity/*0..1*/;}", "Light near water surface", (void *)offsetof(EnvData, m_UpLightColor), 8,
            new(__FILE__, __LINE__) CCopyProp("DownLight", "struct {color Color;float intensity/*0..1*/;}", "Light at water bottom", (void *)offsetof(EnvData, m_DownLightColor), 8, 0)))),
            0)))))))))))))))))))));
}
ENG_ASSERT_OFFSET(EnvData, m_fSmallWaves, 0x4c);
ENG_ASSERT_OFFSET(EnvData, m_nLargeWavesArmonics, 0xac);
ENG_ASSERT_OFFSET(EnvData, m_fLargeWavesCoef, 0xb0);
ENG_ASSERT_OFFSET(EnvData, m_fFresnelUW, 0x74);
ENG_ASSERT_OFFSET(EnvData, m_fUWFogZMin, 0x8c);
ENG_ASSERT_OFFSET(EnvData, m_UpLightColor, 0x9c);
ENG_ASSERT_OFFSET(EnvData, m_DownLightColor, 0xa4);
ENG_ASSERT_OFFSET(EnvData, m_fScaleX, 0x18);
ENG_ASSERT_OFFSET(EnvData, m_fBumpU, 0x2c);
ENG_ASSERT_OFFSET(EnvData, m_fEarthRadius, 0x38);
ENG_ASSERT_OFFSET(EnvData, m_LightColor, 0x3c);
ENG_ASSERT_OFFSET(EnvData, m_DarkColor, 0x40);
ENG_ASSERT_OFFSET(EnvData, m_nWaterOpacity, 0x6c);
ENG_ASSERT_OFFSET(EnvData, m_fFresnel, 0x70);
ENG_ASSERT_OFFSET(EnvData, m_fReflIntensity, 0x78);
ENG_ASSERT_OFFSET(EnvData, m_fReflBias, 0x7c);
ENG_ASSERT_OFFSET(EnvData, m_fReflDeformation, 0xb4);
ENG_ASSERT_OFFSET(EnvData, m_fMaxWaveHeight, 0x44);
ENG_ASSERT_OFFSET(EnvData, m_fWindSpeed, 0x48);
ENG_ASSERT_OFFSET(EnvData, m_fSeaSpeed, 0x50);
ENG_ASSERT_OFFSET(EnvData, m_fChoppyWave, 0x54);
ENG_ASSERT_OFFSET(EnvData, m_fWindX, 0x58);
ENG_ASSERT_OFFSET(EnvData, m_fFogZMin, 0x60);
ENG_ASSERT_OFFSET(EnvData, m_fCamZMin, 0x80);
ENG_ASSERT_OFFSET(EnvData, m_fLodFactor, 0x98);
EnvDataClass g_EnvDataClass;

// FUNCTION: SH3CONTROLLERS 0x10006d00
sRuntimeClass *EnvData::GetRuntimeClass() { return &g_EnvDataClass; }

// FUNCTION: SH3CONTROLLERS 0x10006d40
EnvData::EnvData(EnvData &other) : sRuntimeInstance(other)
{
    // Scale's four floats and BumpScale are copied as 16- and 12-byte structs; Patches and the other
    // groups member by member
    struct EnvF4 { float v[4]; }; struct EnvF3 { float v[3]; };
    *(EnvF4 *)&m_fScaleX = *(EnvF4 *)&other.m_fScaleX;
    m_nPatches = other.m_nPatches;
    *(EnvF3 *)&m_fBumpU = *(EnvF3 *)&other.m_fBumpU;


    m_fEarthRadius = other.m_fEarthRadius;
    m_LightColor = other.m_LightColor;
    m_DarkColor = other.m_DarkColor;
    m_fMaxWaveHeight = other.m_fMaxWaveHeight;
    m_fWindSpeed = other.m_fWindSpeed;
    m_fSmallWaves = other.m_fSmallWaves;
    m_fSeaSpeed = other.m_fSeaSpeed;
    m_fChoppyWave = other.m_fChoppyWave;
    m_fWindX = other.m_fWindX;
    m_fWindZ = other.m_fWindZ;
    m_fFogZMin = other.m_fFogZMin;
    m_fFogZMax = other.m_fFogZMax;
    m_FogColor = other.m_FogColor;
    m_nWaterOpacity = other.m_nWaterOpacity;
    m_fFresnel = other.m_fFresnel;
    m_fFresnelUW = other.m_fFresnelUW;
    m_fReflIntensity = other.m_fReflIntensity;
    m_fReflBias = other.m_fReflBias;
    m_fCamZMin = other.m_fCamZMin;
    m_fCamZMax = other.m_fCamZMax;
    m_fCamAngle = other.m_fCamAngle;
    m_fUWFogZMin = other.m_fUWFogZMin;
    m_fUWFogZMax = other.m_fUWFogZMax;
    m_UWFogColor = other.m_UWFogColor;
    m_fLodFactor = other.m_fLodFactor;
    m_UpLightColor = other.m_UpLightColor;
    m_fUpLight = other.m_fUpLight;
    m_DownLightColor = other.m_DownLightColor;
    m_fDownLight = other.m_fDownLight;
    m_nLargeWavesArmonics = other.m_nLargeWavesArmonics;
    m_fLargeWavesCoef = other.m_fLargeWavesCoef;
    m_fReflDeformation = other.m_fReflDeformation;
}

// FUNCTION: SH3CONTROLLERS 0x10006ee0
EnvData::EnvData(sRuntimeInstance **list, unsigned int id) : sRuntimeInstance(list)
{
    m_fScaleX = 4.0f;
    m_fScaleZ = 4.0f;
    m_fScaleY = 0.08f;
    m_fScaleNormal = 1.0f;
    m_fBumpAmplitude = 1.0f;
    m_fBumpU = 27.0f;
    m_fBumpV = 33.0f;
    m_fSeaSpeed = 0.08f;
    m_fWindX = 0.7f;
    m_fWindZ = 0.7f;
    m_fLodFactor = 1.0f;
    m_fReflIntensity = 1.0f;
    m_fReflDeformation = 1.0f;
    m_fEarthRadius = 337813.0f;
    m_LightColor = 0x43808BFF;
    m_DarkColor = 0x244C5DFF;
    m_fMaxWaveHeight = 256.0f;
    m_fWindSpeed = 1e+01f;
    m_fSmallWaves = 5e-05f;
    m_fChoppyWave = 0.01f;
    m_fFogZMin = 5e+01f;
    m_fFogZMax = 9e+01f;
    m_FogColor = 0xA0C0DF00;
    m_nWaterOpacity = 248;
    m_fFresnel = 8.0f;
    m_fFresnelUW = 3.0f;
    m_fCamZMin = 0.05f;
    m_fCamZMax = 1e+02f;
    m_fCamAngle = 0.8f;
    m_nPatches = 4;
    m_fUWFogZMin = -2e+01f;
    m_fUWFogZMax = 4e+01f;
    m_UWFogColor = 0x213A4100;
    m_UpLightColor = 0xFFFF0000;
    m_fUpLight = 0.3f;
    m_DownLightColor = 0x00800000;
    m_fDownLight = 0.5f;
    m_nLargeWavesArmonics = 3;
    m_fLargeWavesCoef = 0;
    m_fReflBias = 0;
}

EnvironmentClass g_Environment;

// FUNCTION: SH3CONTROLLERS 0x100070a0
sRuntimeClass *Environment::GetRuntimeClass() { return &g_Environment; }

// FUNCTION: SH3CONTROLLERS 0x10007160
bool Environment::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    sObject *obj = (sObject *)target;
    if (cam != sCamera::camlist) {
        sGeometry *geo = obj->geometry;
        if (geo->radius > cam->zFar) {
            float s = cam->zFar / geo->radius;
            tr->m[0][0] *= s; tr->m[0][1] *= s; tr->m[0][2] *= s;
            tr->m[1][0] *= s; tr->m[1][1] *= s; tr->m[1][2] *= s;
            tr->m[2][0] *= s; tr->m[2][1] *= s; tr->m[2][2] *= s;
            tr->t[0] *= s; tr->t[1] *= s; tr->t[2] *= s;
        }
    }
    return true;
}

// Header (EnvData.h, Environment.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10006cc0
// EnvData::GetClassID (folded with EnvDataClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10006cd0
// EnvData::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10006d10
// EnvData::Clone
// FUNCTION: SH3CONTROLLERS 0x10006eb0
// EnvData::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10007020
// EnvDataClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10007060
// Environment::GetClassID (folded with EnvironmentClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10007070
// Environment::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x100070b0
// Environment::Clone
// FUNCTION: SH3CONTROLLERS 0x100070f0
// EnvironmentClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10007130
// Environment::`scalar deleting destructor'
