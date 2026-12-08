// CPEnvSim.h - EnvSim.act's community-patch features (docs/community-patches/N3.md, NATIVE_DLLS.md): H.sie's
// night vision (FogTable::GetRange), random first weather period and bad weather fix, and Stiebler's weather
// (SEnvMgr::Animate).  Not part of the original EnvSim.act: the code is in CPEnvSim.cpp; the hooked functions
// test one gate byte and call the helper only when it is set.  The gate is filled once at DLL load from the
// exe's CPInterface (CPFindInterface, CPInterface.h); no interface = every byte 0 = the original EnvSim.
// Kept free of <windows.h> (CPInterface.h): Fog.cpp and SEnvMgr.cpp include only this header.
#ifndef ENVSIM_CPENVSIM_H
#define ENVSIM_CPENVSIM_H
#include "../Modernization/FloatState.h"   // SH3_X87_PC: SEnvMgr.cpp's JulianDay sets the x87 precision

struct CPPluginOptions;
class FogTable;
class SEnvMgr;
class Clouds;

struct CPEnvSimGate
{
    unsigned char nightVision;          // +0 CPPluginOptions::nightVisionFix
    unsigned char badWeather;           // +1 CPPluginOptions::badWeatherFix
    unsigned char randomFirstPeriod;    // +2 CPPluginOptions::randomFirstWeatherPeriod
    unsigned char foggyStorms;          // +3 CPPluginOptions::foggyStormsWeather
    const CPPluginOptions *options;     // +4 the exe's options (NULL: no interface, all gates 0)
    unsigned char foggyStormsMonthWrap; // +8 CPPluginOptions::fixFoggyStormsMonthWrap (COL-29; stage 2)
    unsigned char foggyStormsRainTime;  // +9 CPPluginOptions::fixFoggyStormsRainTime (COL-29 part 2; stage 2)
    // the parameters of foggyStorms ([Stiebler] FoggyStorms..., docs/community-patches/N3.md "Weather variants"), all
    // 0 while foggyStorms is 0.  Multiplayer: the host makes the weather, but the minimum wind is applied on every
    // machine, so all players need the same [Stiebler] FoggyStorms... values.
    unsigned char foggyStormsVariant;   // +A  1 = OneAlex's rules (FoggyStormsVariant=1), 0 = Stiebler's
    unsigned char foggyStormsCycle;     // +B  1 = FoggyStormsChangeHours > 0: the game-hour cycle times the changes
    float foggyStormsMinWind;           // +C  FoggyStormsMinWind: forced every frame when > 0
    float foggyStormsPolarMinWind;      // +10 FoggyStormsPolarMinWind (RandomWeather, beyond 60 degrees)
    unsigned char foggyStormsCycleRewind; // +14 CPPluginOptions::fixFoggyStormsCycleRewind (stage 2, [Stability] Enabled)
};
extern CPEnvSimGate g_cpEnvSim;

// [Stiebler] FixFoggyStormsCycleRewind: an in-mission load has just ended (SEnvMgr::ConfigObject(0), which only
// CPageModeB::Run calls); the weather cycle then starts its clock at the loaded time instead of changing
void CPEnvSim_LoadDone();
// hsie.night_vision: the fog far value times the night factor of the sun height (GetRange's *b)
float CPEnvSim_NightFar(FogTable *fog, double farValue);
// hsie.weather_timer_random: the master's weather timer step; true = a weather change is due
bool CPEnvSim_WeatherTimer(SEnvMgr *mgr, float dt, int period);
// hsie.bad_weather: the upper bound of the wind change's RandomRange(-1, hi) (1.0 or -0.3)
float CPEnvSim_BadWeatherWindHigh(SEnvMgr *mgr);
// hsie.bad_weather: a long fog forces the new cloud type down (before m_nCloudsType is set)
void CPEnvSim_BadWeatherClouds(Clouds *clouds);
// stiebler.envsim_weather: the wind target after the minimum clamp (replaces the maximum clamp); Stiebler's
// rule or, with foggyStormsVariant, OneAlex's
void CPEnvSim_StieblerWind(SEnvMgr *mgr);
// stiebler.envsim_weather with foggyStormsCycle: the master's weather timer step and the game-hour cycle that
// replaces the timer test; true = a weather change is due
bool CPEnvSim_WeatherCycle(SEnvMgr *mgr, float dt, int period);
// stiebler.envsim_weather with foggyStormsVariant: at the start of the master's weather change, rain fog that
// is still there is cleared with a calm wind
void CPEnvSim_OneAlexRainFog(SEnvMgr *mgr);

#endif
