/* FITTED item-11 ordinal pin (rsw pass) */ inline void EnvDataLiteralPin(const char **p) { p[0] = "EnvData"; p[1] = "EnvData User Data."; p[2] = "Scale"; p[3] = "struct {float X;float Y;float Z;float Normal;int Patches;}"; p[4] = "Water Scale (4, 0.08, 4, 1, 4)"; p[5] = "BumpScale"; p[6] = "struct{float U; float V; float Amplitude;}"; p[7] = "Water Bump Scale (27, 33, 1)"; p[8] = "EarthRadius"; p[9] = "float"; p[10] = "Earth Radius, in meters/10 (137813)"; p[11] = "LightColor"; p[12] = "color"; p[13] = "Light water color (67, 128, 139)"; p[14] = "DarkColor"; p[15] = "Dark water color (36, 76, 93)"; p[16] = "WaterOpacity"; p[17] = "int"; p[18] = "Water opacity(0..255)"; p[19] = "FresnelCoef"; p[20] = "Fresnel Reflection coefficient (8)"; p[21] = "ReflIntensity"; p[22] = "Reflection intensity (1)"; p[23] = "ReflBias"; p[24] = "Reflection bias (0)"; p[25] = "ReflDeformation"; p[26] = "Reflection deformation (1)"; p[27] = "MaxWaveHeight"; p[28] = "Maximum Wave Height (256)"; p[29] = "param_WindSpeed"; p[30] = "Wind Speed (10)"; p[31] = "SupressWaves"; p[32] = "Supress large or small waves"; p[33] = "SmallWaves"; p[34] = "Supress small waves coefficient (5e-5)"; p[35] = "LargeWavesArmonics"; p[36] = "Supress large waves first armonics"; p[37] = "LargeWavesCoef"; p[38] = "Large waves supression coefficient (0..1). 0 is maximum supression."; p[39] = "SeaSpeed"; p[40] = "Sea speed (0.08)"; p[41] = "ChoppyWave"; p[42] = "Choppy Wave factor (0.01)"; p[43] = "WindDirection"; p[44] = "struct {float X;float Z;}"; p[45] = "Normalized wind direction (0.7, 0.7)"; p[46] = "Fog"; p[47] = "struct {float ZMin;float ZMax;color Color;}"; p[48] = "Above Water Fog parameters"; p[49] = "Camera"; p[50] = "struct {float ZMin;float ZMax;float angle;}"; p[51] = "Camera parameters"; p[52] = "LodFactor"; p[53] = "Lod factor (1)"; p[54] = "Underwater"; p[55] = "Under water parameters"; p[56] = "Fresnel Reflection coefficient under water(3)"; p[57] = "Under Water Fog parameters"; p[58] = "UpLight"; p[59] = "struct {color Color;float intensity/*0..1*/;}"; p[60] = "Light near water surface"; p[61] = "DownLight"; p[62] = "Light at water bottom"; } typedef int EnvDataPin0, EnvDataPin1, EnvDataPin2, EnvDataPin3, EnvDataPin4, EnvDataPin5, EnvDataPin6, EnvDataPin7, EnvDataPin8, EnvDataPin9, EnvDataPin10, EnvDataPin11, EnvDataPin12, EnvDataPin13, EnvDataPin14, EnvDataPin15, EnvDataPin16, EnvDataPin17, EnvDataPin18, EnvDataPin19, EnvDataPin20, EnvDataPin21, EnvDataPin22, EnvDataPin23, EnvDataPin24, EnvDataPin25, EnvDataPin26, EnvDataPin27, EnvDataPin28, EnvDataPin29, EnvDataPin30, EnvDataPin31, EnvDataPin32, EnvDataPin33, EnvDataPin34, EnvDataPin35, EnvDataPin36, EnvDataPin37, EnvDataPin38, EnvDataPin39, EnvDataPin40, EnvDataPin41, EnvDataPin42, EnvDataPin43; // EnvData.cpp - "EnvData" (SH3Controllers.act, __FILE__ .\EnvData.cpp; EngAlloc lines 20-47 must
// stay).  The water environment user data, and the "Environment" render controller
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
// (These comment lines pad the EngAlloc calls to their original lines 20-47.)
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
            new(__FILE__, __LINE__) CCopyProp("SmallWaves", "float", "Supress small waves coefficient (5e-5)", (void *)0x4C, 4,
            new(__FILE__, __LINE__) CCopyProp("LargeWavesArmonics", "int", "Supress large waves first armonics", (void *)0xAC, 4,
            new(__FILE__, __LINE__) CCopyProp("LargeWavesCoef", "float", "Large waves supression coefficient (0..1). 0 is maximum supression.", (void *)0xB0, 4, 0))),

        new(__FILE__, __LINE__) CCopyProp("SeaSpeed", "float", "Sea speed (0.08)", (void *)offsetof(EnvData, m_fSeaSpeed), 4,
        new(__FILE__, __LINE__) CCopyProp("ChoppyWave", "float", "Choppy Wave factor (0.01)", (void *)offsetof(EnvData, m_fChoppyWave), 4,
        new(__FILE__, __LINE__) CCopyProp("WindDirection", "struct {float X;float Z;}", "Normalized wind direction (0.7, 0.7)", (void *)offsetof(EnvData, m_fWindX), 8,
        new(__FILE__, __LINE__) CCopyProp("Fog", "struct {float ZMin;float ZMax;color Color;}", "Above Water Fog parameters", (void *)offsetof(EnvData, m_fFogZMin), 0xC,
        new(__FILE__, __LINE__) CCopyProp("Camera", "struct {float ZMin;float ZMax;float angle;}", "Camera parameters", (void *)offsetof(EnvData, m_fCamZMin), 0xC,
        new(__FILE__, __LINE__) CCopyProp("LodFactor", "float", "Lod factor (1)", (void *)offsetof(EnvData, m_fLodFactor), 4,
        new(__FILE__, __LINE__) CGroupProp("Underwater", "Under water parameters", 0,
            new(__FILE__, __LINE__) CCopyProp("FresnelCoef", "float", "Fresnel Reflection coefficient under water(3)", (void *)0x74, 4,
            new(__FILE__, __LINE__) CCopyProp("Fog", "struct {float ZMin;float ZMax;color Color;}", "Under Water Fog parameters", (void *)0x8C, 0xC,
            new(__FILE__, __LINE__) CCopyProp("UpLight", "struct {color Color;float intensity/*0..1*/;}", "Light near water surface", (void *)0x9C, 8,
            new(__FILE__, __LINE__) CCopyProp("DownLight", "struct {color Color;float intensity/*0..1*/;}", "Light at water bottom", (void *)0xA4, 8, 0)))),
            0)))))))))))))))))))));
}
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
    // FITTED (sw2 pass): Scale's four floats and BumpScale are copied as 16- and 12-byte structs (item 30: the
    // original copies both through lea pointers; Patches and the other groups member by member)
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
        if (FLD(float, geo, 0x94) > FLD(float, cam, 0xD4)) {
            float s = FLD(float, cam, 0xD4) / FLD(float, geo, 0x94);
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
