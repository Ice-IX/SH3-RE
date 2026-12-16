// test_fixa_gcd_weather.cpp -- COL-29 ([Stiebler] FixFoggyStormsMonthWrap, FixFoggyStormsRainTime;
// GAMEPLAY_FIXES.md#col-29): EnvSim.act's CPEnvSim_StieblerWind (EnvSim/CPEnvSim.cpp, Stiebler's 4C weather cave
// 0x10014a1b), the rain-fog window: a wind target above the maximum wraps to the excess while rain fog began within
// the last FoggyStormsRainFogHours (72) game hours, else it is reset to FoggyStormsResetWind (3) and the rain fog
// ends.  The two switches are the gate bytes g_cpEnvSim.foggyStormsMonthWrap / foggyStormsRainTime (set at DLL load
// from the exe's options, here directly).
//   MonthWrap off: Stiebler's packed stamp ((year - 1938) << 24 | month << 16 | day * 24 + hour): rain fog that began
//                  late in a month counts as old in the first days of the next one;
//   MonthWrap on:  real game hours: 3 hours across a month (or year) end are 3 hours;
//   RainTime off:  the rain-fog start is stamped with d.now, the time of the last over-maximum check (0 after the
//                  start), so the window is used up at once;
//   RainTime on:   it is stamped with the current game time.
// Built and run by run_fixa_native.py.
// LINK: EnvSim/CPEnvSim.cpp
// INCLUDE: Utils MessageNet Sim
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../silenthunter_root/silenthunter3/src/EnvSim/SEnvMgr.h"
#include "../../silenthunter_root/silenthunter3/src/Sim/SimScene.h"
#include "../../silenthunter_root/silenthunter3/src/EnvSim/CPEnvSim.h"
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPInterface.h"

// CPEnvSim.cpp's state of Stiebler's cave (the same layout; not in a header)
struct CPStieblerState
{
    int count;
    int unused04;
    int now;
    int rainStart;
    unsigned char prevFog;
    int lastChange;
};
extern CPStieblerState g_cpStiebler;

// Kernel's imports used by the TU: plain stand-ins
static unsigned Random32Impl() { return 12345u; }
static void *EngAllocImpl(unsigned n, const char *, int) { return malloc(n); }
static void EngFreeImpl(void *p) { free(p); }
extern "C" void *g_pRandom32 = (void *)Random32Impl, *g_pEngAlloc = (void *)EngAllocImpl, *g_pEngFree = (void *)EngFreeImpl;
#pragma comment(linker, "/alternatename:__imp_?Random32@@YAIXZ=_g_pRandom32")
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_g_pEngAlloc")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_g_pEngFree")

static int s_failed, s_run;
static void Check(bool ok, const char *what)
{
    s_run++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static CPPluginOptions s_opt;
static SEnvMgr *s_mgr;
static CGameSim *s_game;

static void SetTime(int year, int month, int day, int hour)
{
    s_game->m_time.wYear = (WORD)year;
    s_game->m_time.wMonth = (WORD)month;
    s_game->m_time.wDay = (WORD)day;
    s_game->m_time.wHour = (WORD)hour;
}

// one weather period: the fog target, the wind target (the maximum 15, the minimum 0)
static void Period(int fog, float wind)
{
    s_mgr->m_fog.m_nTarget = fog;
    s_mgr->m_fEndWindSpeed = wind;
    s_mgr->m_fMaxWindSpeed = 15.0f;
    s_mgr->m_fMinWindSpeed = 0.0f;
    CPEnvSim_StieblerWind(s_mgr);
}

// rain fog begins at (y, m, d, h); 3 game hours later... the wind is above the maximum (20): true when it wrapped
// (to the excess 5, rain fog kept), false when it was reset (3, rain fog ended)
static bool WrapsLater(int monthWrap, int rainTime, int y, int m, int d, int h, int y2, int m2, int d2, int h2)
{
    memset(&g_cpStiebler, 0, sizeof g_cpStiebler);
    g_cpStiebler.unused04 = 2;
    g_cpEnvSim.foggyStormsMonthWrap = (unsigned char)monthWrap;
    g_cpEnvSim.foggyStormsRainTime = (unsigned char)rainTime;
    SetTime(y, m, d, h);
    Period(0, 10.0f);       // no rain fog
    Period(3, 10.0f);       // rain fog begins (the wind below the maximum: no over-maximum check)
    SetTime(y2, m2, d2, h2);
    Period(3, 20.0f);
    bool wrapped = s_mgr->m_fEndWindSpeed == 5.0f && s_mgr->m_fog.m_nTarget == 3;
    bool reset = s_mgr->m_fEndWindSpeed == 3.0f && s_mgr->m_fog.m_nTarget == 1;
    Check(wrapped != reset, "the period either wraps or resets");
    return wrapped;
}

int main()
{
    s_mgr = (SEnvMgr *)calloc(1, sizeof(SEnvMgr));
    s_game = (CGameSim *)calloc(1, sizeof(CGameSim));
    s_mgr->m_pRoot = (sRuntimeInstance *)s_game;
    s_opt.foggyStormsWeather = 1;
    s_opt.foggyStormsRainFogHours = 72;
    s_opt.foggyStormsResetWind = 3.0f;
    g_cpEnvSim.options = &s_opt;
    g_cpEnvSim.foggyStorms = 1;
    g_cpEnvSim.foggyStormsVariant = 0;

    // both switches on: real hours, the start stamped now
    Check(WrapsLater(1, 1, 1941, 5, 10, 23, 1941, 5, 11, 2), "on/on: 3 hours inside a month: wraps");
    Check(WrapsLater(1, 1, 1941, 5, 31, 23, 1941, 6, 1, 2), "on/on: 3 hours across a month end: wraps (the fix)");
    Check(WrapsLater(1, 1, 1941, 12, 31, 22, 1942, 1, 1, 1), "on/on: 3 hours across a year end: wraps");
    Check(WrapsLater(1, 1, 1940, 2, 28, 23, 1940, 3, 1, 1), "on/on: across 29 February 1940: 26 hours, wraps");
    Check(!WrapsLater(1, 1, 1941, 5, 10, 23, 1941, 5, 14, 0), "on/on: 73 hours later: reset");
    Check(!WrapsLater(1, 1, 1941, 5, 30, 12, 1941, 6, 2, 13), "on/on: 73 hours across a month end: reset");
    Check(WrapsLater(1, 1, 1941, 5, 30, 12, 1941, 6, 2, 11), "on/on: 71 hours across a month end: wraps");
    // MonthWrap off (RainTime on): Stiebler's packed stamp
    Check(WrapsLater(0, 1, 1941, 5, 10, 23, 1941, 5, 11, 2), "MonthWrap off: 3 hours inside a month: wraps");
    Check(!WrapsLater(0, 1, 1941, 5, 31, 23, 1941, 6, 1, 2), "MonthWrap off: 3 hours across a month end: reset "
                                                             "(Stiebler's stamp)");
    Check(!WrapsLater(0, 1, 1941, 5, 10, 23, 1941, 5, 14, 0), "MonthWrap off: 73 hours later: reset");
    // RainTime off: the start is stamped with d.now (0 here: no over-maximum check before), so the window is used up
    Check(!WrapsLater(1, 0, 1941, 5, 10, 23, 1941, 5, 11, 2), "RainTime off: 3 hours later already reset "
                                                             "(the start stamped with the stale d.now)");
    Check(!WrapsLater(0, 0, 1941, 5, 10, 23, 1941, 5, 11, 2), "both off (Stiebler's code): reset");
    // RainTime off with a recent over-maximum check: the start takes that check's time
    memset(&g_cpStiebler, 0, sizeof g_cpStiebler);
    g_cpEnvSim.foggyStormsMonthWrap = 1;
    g_cpEnvSim.foggyStormsRainTime = 0;
    SetTime(1941, 5, 10, 20);
    Period(0, 20.0f);                       // an over-maximum check at 20:00 (no rain fog: reset), d.now = 20:00
    SetTime(1941, 5, 10, 23);
    Period(3, 10.0f);                       // rain fog begins at 23:00, stamped 20:00
    SetTime(1941, 5, 13, 21);               // 70 hours after 23:00, 73 after 20:00
    Period(3, 20.0f);
    Check(s_mgr->m_fEndWindSpeed == 3.0f, "RainTime off: the window counts from the last check (73 h): reset");
    memset(&g_cpStiebler, 0, sizeof g_cpStiebler);
    g_cpEnvSim.foggyStormsRainTime = 1;
    SetTime(1941, 5, 10, 20);
    Period(0, 20.0f);
    SetTime(1941, 5, 10, 23);
    Period(3, 10.0f);
    SetTime(1941, 5, 13, 21);
    Period(3, 20.0f);
    Check(s_mgr->m_fEndWindSpeed == 5.0f, "RainTime on: the window counts from the rain-fog start (70 h): wraps");
    printf("test_fixa_gcd_weather: %d checks, %d failed\n", s_run, s_failed);
    return s_failed ? 1 : 0;
}
