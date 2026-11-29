// SensorParams.cpp -- per-sensor-type detection parameters ([SensorParameters] of
// Data/Cfg/Sensors.cfg).  Second object of piece C: its .data (the default table) starts on a
// fresh 16-byte boundary at 0x5439e0, after Sensors.cpp's two floats at 0x5439d4/0x5439d8.
// Image: sh3.exe.  The keys are "<Type> <factor name>" in section [SensorParameters], for the
// types Visual, Radar, Sonar, Hydrophone, Radar Warning and Radio DF; a missing key keeps the
// built-in default of g_SensorParams.
#include "Sensors.h"

#define SENSORS_MAX(a, b) ((a) > (b) ? (a) : (b))

// Sensor type flag -> index into g_SensorParams.
// FUNCTION: SH3 0x00519c60
int __cdecl GetSensorIndex(int type)
{
    switch (type) {
    case SENSOR_VISUAL:
        return 0;
    case SENSOR_RADAR:
        return 1;
    case SENSOR_SONAR:
        return 2;
    case SENSOR_HYDROPHONE:
        return 3;
    case SENSOR_RADAR_WARNING:
        return 4;
    case SENSOR_RADIO_DF:
        return 5;
    }
    return 0;
}

// The parameters of one sensor type (an ESensorType flag; unknown types get Visual's).
// FUNCTION: SH3 0x00519ce0
SSensorParams* __cdecl GetSensorParams(int type)
{
    return &g_SensorParams[GetSensorIndex(type)];
}

// Reads the 12 keys per sensor type; the decay time is kept at 0.001 s or more because Detect
// divides by it.  Runs once at start-up through g_SensorsConfig below.
// FUNCTION: SH3 0x00519d00
CSensorsConfig::CSensorsConfig()
{
    const char* names[6];
    names[0] = "Visual";
    names[1] = "Radar";
    names[2] = "Sonar";
    names[3] = "Hydrophone";
    names[4] = "Radar Warning";
    names[5] = "Radio DF";
    CIniFile ini("Data/Cfg/Sensors.cfg", false);
    char key[512];
    for (int i = 0; i < 6; i++) {
        SSensorParams* p = &g_SensorParams[i];
        const char* n = names[i];
        sprintf(key, "%s range factor", n);
        p->m_fRangeFactor = ini.GetPrivateProfileFloat("SensorParameters", key, p->m_fRangeFactor);
        sprintf(key, "%s fog factor", n);
        p->m_fFogFactor = ini.GetPrivateProfileFloat("SensorParameters", key, p->m_fFogFactor);
        sprintf(key, "%s light factor", n);
        p->m_fLightFactor = ini.GetPrivateProfileFloat("SensorParameters", key, p->m_fLightFactor);
        sprintf(key, "%s waves factor", n);
        p->m_fWavesFactor = ini.GetPrivateProfileFloat("SensorParameters", key, p->m_fWavesFactor);
        sprintf(key, "%s speed factor", n);
        p->m_fSpeedFactor = ini.GetPrivateProfileFloat("SensorParameters", key, p->m_fSpeedFactor);
        sprintf(key, "%s aspect", n);
        p->m_fAspect = ini.GetPrivateProfileFloat("SensorParameters", key, p->m_fAspect);
        sprintf(key, "%s enemy speed", n);
        p->m_fEnemySpeed = ini.GetPrivateProfileFloat("SensorParameters", key, p->m_fEnemySpeed);
        sprintf(key, "%s noise factor", n);
        p->m_fNoiseFactor = ini.GetPrivateProfileFloat("SensorParameters", key, p->m_fNoiseFactor);
        sprintf(key, "%s sensor height factor", n);
        p->m_fSensorHeightFactor = ini.GetPrivateProfileFloat("SensorParameters", key, p->m_fSensorHeightFactor);
        sprintf(key, "%s already tracking modifier", n);
        p->m_fTrackingModifier = ini.GetPrivateProfileFloat("SensorParameters", key, p->m_fTrackingModifier);
        sprintf(key, "%s decay time", n);
        p->m_fDecayTime = ini.GetPrivateProfileFloat("SensorParameters", key, p->m_fDecayTime);
        p->m_fDecayTime = SENSORS_MAX(p->m_fDecayTime, 0.001f);
        sprintf(key, "%s uses crew efficiency", n);
        p->m_bUsesCrewEfficiency = ini.GetPrivateProfileBool("SensorParameters", key, p->m_bUsesCrewEfficiency);
    }
}

// Default parameters, overridden by Data/Cfg/Sensors.cfg (.data 0x5439e0).  Field order as in
// SSensorParams: range, fog, light, waves, own speed, aspect, enemy speed, noise, sensor height,
// tracking modifier, decay time (s), uses crew efficiency.
SSensorParams g_SensorParams[6] = {
    { 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 120.0f, 120.0f, false },   // Visual
    { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 10.0f, 150.0f, true },      // Radar
    { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 10.0f, 150.0f, true },      // Sonar
    { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 10.0f, 150.0f, true },      // Hydrophone
    { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 10.0f, 30.0f, true },       // Radar Warning
    { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 10.0f, 150.0f, false },     // Radio DF
};

// The loader object: its constructor runs before WinMain (.bss 0x631118, one byte; .CRT$XCU 0x53b29c).
// FUNCTION: SH3 0x0051bd80
// dynamic initializer of g_SensorsConfig (.text$yc, compiler-generated `_$E1`)
CSensorsConfig g_SensorsConfig;

#ifdef CP_ENABLED
// [GWX] IniParserFix (CommunityPatches::Startup): g_SensorsConfig's constructor read Sensors.cfg before WinMain, when
// FileManager could not see the switch yet (1.4b's parser: "Visual uses crew efficiency=true\t\t;..." read as false).
// The same constructor once more, now with the fix: a key keeps the value already read when it is missing.
void CP_ReloadSensorParams()
{
    CSensorsConfig again;
    (void)again;
}
#endif
