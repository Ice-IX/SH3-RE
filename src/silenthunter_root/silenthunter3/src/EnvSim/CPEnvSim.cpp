// CPEnvSim.cpp - EnvSim.act's community-patch features (not part of the original EnvSim.act; spec:
// docs/community-patches/NATIVE_DLLS.md, behaviour and evidence: docs/community-patches/N3.md).  Each helper
// reproduces one cave of GWX's / H.sie's patched EnvSim.act (INVENTORY.md "DLL" section 2), patch bugs
// included; the hooked functions (FogTable::GetRange, SEnvMgr::Animate) call them only when the gate byte of
// the feature is set.  The gate is filled once, at DLL load, from the exe's CPInterface: our community-patch
// exe sets a switch only when its communitypatches.ini key is on; the Steam exe has no interface (all off).
//
// GWX's caves read fixed sh3.exe addresses; here the engine's own values:
//   * the sun height (exe g_sunDirection[1], 0x541cf0, CTerrain::Update's copy of column 1 of the "SunLight"
//     light's world matrix): SEnvMgr::m_pSunLight->world.m[1][1], the same light and column (EnvSim itself
//     reads that column for the clouds, SEnvMgr::UpdateColors); it can differ from the exe's copy by at most
//     the frame in which Terrain copies it.  No light: 1.0 (g_sunDirection's initial {0, 1, 0}).
//   * the game time (exe g_pSim 0x554a88, +0x82c SYSTEMTIME): SEnvMgr::m_pRoot +0x82c, m_pRoot being the
//     game root CGameSim (class GAMEROOT_CLASSID), the object g_pSim points to.
//   * the 0x63c000 constants (1.9, the sun band 0.0 / -0.2588): literals; Val2 / Val22 / Val23: the options.
#include "SEnvMgr.h"
#include "../Sim/SimScene.h"   // CGameSim::m_time
#include "CPEnvSim.h"
#include "../CommunityPatches/CPInterface.h"
#include <stddef.h>
#if _MSC_VER >= 1900
#include <emmintrin.h>     // RoundNearest (STAGE3_PLAN 3b)
#endif
#include "../Stability/Stability.h"

CPEnvSimGate g_cpEnvSim;            // zero until CPEnvSimInit (.bss): the original EnvSim

// H.sie's bad-weather state (GWX/H.sie: EnvSim .patch 0x10024fa0, the same layout and initial values):
// process lifetime, not saved, not reset per mission
struct CPBadWeatherState
{
    int fogCount;                   // +0x0 weather periods the fog has lasted (-1 .. )
    int fogMax;                     // +0x4 random 1..Val22
    int stormCount;                 // +0x8 weather periods the storm has lasted
    int stormMax;                   // +0xC random 1..Val23 (no lower clamp, as H.sie)
};
CPBadWeatherState g_cpBadWeather = { 0, 1, 0, 2 };

// Stiebler's weather state (GWX: EnvSim .text 0x10014c00, the same layout and initial values).  OneAlex's
// EnvSim keeps its state in the same block: +0x00 the count of changes that found rain fog, +0x04 its last
// random number (never read back), +0x08 the stamp of the frame, +0x0C the stamp of the last weather change (the
// 0x99999999 it writes there when it clears a fog is overwritten three instructions later), +0x10 the fog target,
// +0x11 a flag that is always 1 when tested.  Here its cycle has a field of its own (lastChange), so that the
// cycle and Stiebler's rain-fog window can be combined; with OneAlex's values the result is the same.
struct CPStieblerState
{
    int count;                      // +0x00 Stiebler: storm wraps in a row; OneAlex: changes with rain fog (byte tests)
    int unused04;                   // +0x04 2, never referenced (as in GWX's file)
    int now;                        // +0x08 game hour stamp of the last wrap test
    int rainStart;                  // +0x0C stamp of the last rain-fog start (0x99999999: none)
    unsigned char prevFog;          // +0x10 the fog target of the previous period (byte)
    int lastChange;                 // +0x14 ours: stamp of the last weather change of the cycle (OneAlex: +0x0C)
};
CPStieblerState g_cpStiebler = { 0, 2, 0, 0, 0, 0 };

typedef char CPEnvSimFogOffset[sizeof(void *) != 4 || offsetof(SEnvMgr, m_fog) == 0x2B8 ? 1 : -1];   // (x86: D10)

// == SEnvMgr.cpp's / Flash.cpp's RandomRange (EnvSim 0x10003290, the function GWX's caves call)
static float RandomRange(float min, float max) { if (min >= max) return max; return (float)((max - min) * (Random32() * 2.3283064365386963e-10) + min); }

// fistp: round to nearest (the current x87 rounding mode), as the caves; the value as it left the x87
// stack (a double holds it exactly at both precisions)
#if _MSC_VER >= 1900
// STAGE3_PLAN 3b: SSE2's cvtsd2si, the same conversion: the rounding mode of MXCSR (to nearest, halves to even: DoFrame
// sets it every frame, Modernization/FloatState.h), 0x80000000 for a value out of the int range or NaN (fistp m32's
// integer indefinite); x86 and x64 alike
static int RoundNearest(double v)
{
    return _mm_cvtsd_si32(_mm_set_sd(v));
}
#else
static int RoundNearest(double v)
{
    int r;
    __asm fld qword ptr v
    __asm fistp dword ptr r
    return r;
}
#endif

static int CPEnvSimInit()
{
    const CPInterface *cp = CPFindInterface();
    if (cp) {
        const CPPluginOptions *o = cp->options;
        g_cpEnvSim.options = o;
        g_cpEnvSim.nightVision = o->nightVisionFix;
        // user decision 2026-11-26: Stiebler's weather wins, as in GWX's EnvSim (which removed H.sie's hooks):
        // with FoggyStormsWeather on, BadWeatherFix is ignored (N3.md "Bad weather and Stiebler's weather")
        g_cpEnvSim.badWeather = o->badWeatherFix && !o->foggyStormsWeather;
        g_cpEnvSim.randomFirstPeriod = o->randomFirstWeatherPeriod;
        g_cpEnvSim.foggyStorms = o->foggyStormsWeather;
        // COL-29 (B, [Stiebler] FixFoggyStormsMonthWrap): a field added to CPPluginOptions
        // (like the [Stability] category B switches, also off with [Stability] Enabled=0).
        // A2-SIM-05: no per-field size test: CPFindInterface (CPInterface.h) keeps the interface only when
        // o->size >= sizeof(CPPluginOptions), so every field is present; an exe with a smaller options block
        // (the first released 0x40 size) gets no interface at all and every community-patch feature stays off.
        // (The former `o->size > offsetof(...)` tests were always true here.)
        g_cpEnvSim.foggyStormsMonthWrap = StabOn() && o->fixFoggyStormsMonthWrap;
        // COL-29 part 2 ([Stiebler] FixFoggyStormsRainTime, default 0): a field of the 0x44 block (2026-11-27)
        g_cpEnvSim.foggyStormsRainTime = StabOn() && o->fixFoggyStormsRainTime;
        // [Stiebler] FixFoggyStormsCycleRewind (2026-11-28, default 1): the cycle after loading an older save
        g_cpEnvSim.foggyStormsCycleRewind = StabOn() && o->fixFoggyStormsCycleRewind;
        // The parameters of Stiebler's weather (2026-11-28, user decision: one implementation for Stiebler's /
        // GWX's weather and OneAlex Extended's rework; N3.md "Weather variants").  The exe has clamped them to the ini
        // ranges; the helpers below read the rest through g_cpEnvSim.options.
        if (o->foggyStormsWeather) {
            g_cpEnvSim.foggyStormsVariant = o->foggyStormsVariant == 1;
            g_cpEnvSim.foggyStormsCycle = o->foggyStormsChangeHours > 0;
            g_cpEnvSim.foggyStormsMinWind = o->foggyStormsMinWind;
            g_cpEnvSim.foggyStormsPolarMinWind = o->foggyStormsPolarMinWind;
        }
    }
    return 0;
}
static int s_cpEnvSimInit = CPEnvSimInit();

// the sun band of the night factor (GWX: 0x63c0ec / 0x63c0f0).  Data, not literals: with constants cl
// turns the division by (hi - lo) into a multiplication by its reciprocal, which rounds differently
float g_cpEnvSimSunHigh = 0.0f;
float g_cpEnvSimSunLow = -0.2588f;

// H.sie V16B1 night vision (cave 0x10024152 / 0x1002416d): far * NightFactor(sun height), V = Val2,
// linear from 1 at the horizon (0.0) to V at 15 degrees below (-0.2588), every step on the x87 stack
float CPEnvSim_NightFar(FogTable *fog, double farValue)
{
    SEnvMgr *mgr = (SEnvMgr *)((char *)fog - offsetof(SEnvMgr, m_fog));     // GetRange's only caller: m_fog
    sObject *light = mgr->m_pSunLight;
    float y = light ? light->world.m[1][1] : 1.0f;
    float v = g_cpEnvSim.options->nightVisionFactor;
    float hi = g_cpEnvSimSunHigh;
    float lo = g_cpEnvSimSunLow;
    if (!(hi >= y))                 // the sun above the horizon (and a NaN: `jb`)
        return (float)(farValue * 1.0f);
    if (lo > y)                     // more than 15 degrees below
        return (float)(farValue * v);
    return (float)(farValue * ((y - hi) * (1.0f - v) / (hi - lo) + 1.0f));
}

// H.sie V16B1 (kept by GWX), cave 0x1002401d: a weather timer of exactly +0.0 (bit test: a new mission or a
// loaded save) starts at a random 0..95 % of the period instead of 0
bool CPEnvSim_WeatherTimer(SEnvMgr *mgr, float dt, int period)
{
    double t;
    if (*(int *)&mgr->m_fWeatherTimer == 0)
        t = RandomRange(0.0f, 0.95f) * period;
    else
        t = dt + mgr->m_fWeatherTimer;
    mgr->m_fWeatherTimer = (float)t;
    if (t > period) {
        mgr->m_fWeatherTimer = (float)(t - period);
        return true;
    }
    return false;
}

// H.sie V16B1 bad weather fix, cave 0x1002405a (before the wind change of a weather period, master only)
float CPEnvSim_BadWeatherWindHigh(SEnvMgr *mgr)
{
    CPBadWeatherState &d = g_cpBadWeather;
    const CPPluginOptions *o = g_cpEnvSim.options;
    if (mgr->m_fog.m_nTarget < 3) {         // no rain fog: a new fog length
        d.fogCount = -1;
        d.fogMax = RoundNearest(RandomRange(0.0f, o->badWeatherMaxFogPeriods));
        if (d.fogMax < 1)
            d.fogMax = 1;
    }
    d.fogCount++;
    if (!(mgr->m_fEndWindSpeed > 14.5f)) {  // no storm: a new storm length
        d.stormCount = -1;
        d.stormMax = RoundNearest(RandomRange(1.0f, o->badWeatherMaxStormPeriods));
    }
    d.stormCount++;
    return d.stormCount >= d.stormMax ? -0.3f : 1.0f;   // a long storm: the wind can only drop
}

// H.sie V16B1 bad weather fix, cave 0x10024108 (at `m_nCloudsType = m_pClouds->m_nChangeToWeather`): after
// fogMax periods of fog, rain clouds (2) are re-rolled to round(RandomRange(0, 1.9)) = 0, 1 or 2
void CPEnvSim_BadWeatherClouds(Clouds *clouds)
{
    CPBadWeatherState &d = g_cpBadWeather;
    if ((unsigned)d.fogCount >= (unsigned)d.fogMax && (unsigned)clouds->m_nChangeToWeather >= 2)
        clouds->m_nChangeToWeather = RoundNearest(RandomRange(0.0f, 1.9f));
}

// The cave's game hour stamp (0x10014ada), with its 8- and 16-bit arithmetic: (year - 1938) and the month
// as bytes in the high word, day * 24 + hour (16 bits) in the low word
static int GameHourStamp(SEnvMgr *mgr)
{
    const unsigned short *st = (const unsigned short *)&((CGameSim *)mgr->m_pRoot)->m_time;
    unsigned high = (unsigned)(unsigned char)(st[0] - 1938) << 24 | (unsigned)(unsigned char)st[1] << 16;
    unsigned low = (unsigned short)((unsigned char)st[3] * 24 + st[4]);
    return (int)(high + low);
}

// COL-29 (B, [Stiebler] FixFoggyStormsMonthWrap): the stamp as real game hours (days since 1 March of year 0
// times 24 plus the hour), so "72 hours ago" also works across a month or year end.  Stiebler's packed stamp
// puts the year and month in the high bits: a rain fog that began late in a month always counts as old during
// the first days of the next one.  (Both the test and the stored rain-fog start use the same stamp.)
static int GameHourCount(SEnvMgr *mgr)
{
    const unsigned short *st = (const unsigned short *)&((CGameSim *)mgr->m_pRoot)->m_time;
    int y = st[0], m = st[1], d = st[3];
    if (m < 1 || m > 12)
        m = 1;
    if (m <= 2)
        y--;
    int mp = m > 2 ? m - 3 : m + 9;                     // March = 0
    int days = y * 365 + y / 4 - y / 100 + y / 400 + (153 * mp + 2) / 5 + d - 1;
    return days * 24 + st[4];
}

// The game-hour stamp of the weather rules: Stiebler's packed one or, with COL-29's fix, real game hours
static int WeatherStamp(SEnvMgr *mgr)
{
    return g_cpEnvSim.foggyStormsMonthWrap ? GameHourCount(mgr) : GameHourStamp(mgr);
}

// OneAlex Extended 1.5.2's EnvSim.act, cave 0x10014aac (hook 0x1000ddbe, where Stiebler's cave was hooked): a
// wind target above the maximum is re-rolled to a whole number 0..FoggyStormsRerollWindMax (OneAlex:
// Random32() & 15) and raised to the minimum wind; it is not clamped to the maximum
static void OneAlexWind(SEnvMgr *mgr)
{
    if (!(mgr->m_fEndWindSpeed > mgr->m_fMaxWindSpeed))
        return;
    int n = (int)(Random32() % (unsigned)(g_cpEnvSim.options->foggyStormsRerollWindMax + 1));
    double v = n;
    mgr->m_fEndWindSpeed = (float)v;
    if (v < mgr->m_fMinWindSpeed)
        mgr->m_fEndWindSpeed = mgr->m_fMinWindSpeed;
}

// OneAlex's cave 0x10014a1b, the part from 0x10014a36 (hook 0x1000dcba, the weather-change test of the master):
// when a weather change begins and the fog target is rain fog (3), a counter goes up; from its
// FoggyStormsRainFogChanges-th count on (OneAlex: 2) the fog target, the cloud type and the precipitation are
// set to 0 and the wind target to a whole number 0..FoggyStormsCalmWindMax (OneAlex: Random32() & 3); the
// counter starts again after 5.  The weather change that follows starts from these values (it rolls the wind,
// the clouds, the rain and the fog as always, so with a cloud and a rain object in the scene only the wind and
// the fog start values survive).  The counter is not reset when a change finds no rain fog.
void CPEnvSim_OneAlexRainFog(SEnvMgr *mgr)
{
    CPStieblerState &d = g_cpStiebler;
    const CPPluginOptions *o = g_cpEnvSim.options;
    unsigned char &fog = *(unsigned char *)&mgr->m_fog.m_nTarget;     // byte accesses, as the cave
    if (fog != 3)
        return;
    d.count++;
    if ((unsigned char)d.count < (unsigned char)o->foggyStormsRainFogChanges)
        return;
    if ((unsigned)d.count >= 5)
        d.count = 0;
    mgr->m_fEndWindSpeed = (float)(int)(Random32() % (unsigned)(o->foggyStormsCalmWindMax + 1));
    fog = 0;
    *(unsigned char *)&mgr->m_nCloudsType = 0;
    *(unsigned char *)&mgr->m_nPrecipitation = 0;
}

// The master's weather timer with FoggyStormsChangeHours > 0 (OneAlex: 18; its cave 0x10014a1b / 0x10014b04
// replaces the `timer > period` test at 0x1000dcba).  The timer still runs as before (H.sie's random first
// period included, when that switch is on: its random draw comes first, as in OneAlex's file), but a weather
// change is due when the game-hour stamp is more than ChangeHours after the stamp of the last change
// (signed, as the cave: `now - hours > last`), i.e. in the first frame of the (hours + 1)-th clock hour after
// it.  The stamp is the one of Stiebler's 72-hour test: packed (OneAlex's; a new month or year starts a
// change at once) or, with FixFoggyStormsMonthWrap, real hours.  The first change comes with the first frame
// (the stamp of the last change starts at 0); the state lives as long as the process (as OneAlex's), so after
// loading an older save there is no change until the game time has passed the last change again
// ([Stiebler] FixFoggyStormsCycleRewind: a game time earlier than the last change, or the first check after an
// in-mission load, restarts the cycle's clock there, with no change; the next one comes FoggyStormsChangeHours
// later.  User decisions 2026-11-28: a change at once would let a reload re-roll the weather; after a program
// start lastChange is 0, so without the load case the first check after any load would change it (audit4
// REWIND_AND_AI03.md F1).  A new mission or patrol keeps OneAlex's immediate first change.)
static bool s_cpCycleLoaded;   // set by CPEnvSim_LoadDone, cleared by the next cycle check
void CPEnvSim_LoadDone()
{
    s_cpCycleLoaded = true;
}
// At a change the timer loses one period, as in the original code (it may run negative; nothing else reads it).
bool CPEnvSim_WeatherCycle(SEnvMgr *mgr, float dt, int period)
{
    CPStieblerState &d = g_cpStiebler;
    double t;
    if (g_cpEnvSim.randomFirstPeriod && *(int *)&mgr->m_fWeatherTimer == 0)
        t = RandomRange(0.0f, 0.95f) * period;
    else
        t = dt + mgr->m_fWeatherTimer;
    mgr->m_fWeatherTimer = (float)t;
    int now = WeatherStamp(mgr);
    bool loaded = s_cpCycleLoaded;
    s_cpCycleLoaded = false;
    if (g_cpEnvSim.foggyStormsCycleRewind && (loaded || now < d.lastChange)) {   // FixFoggyStormsCycleRewind
        d.lastChange = now;
        return false;
    }
    if (!((int)((unsigned)now - (unsigned)g_cpEnvSim.options->foggyStormsChangeHours) > d.lastChange))
        return false;
    d.lastChange = now;
    mgr->m_fWeatherTimer = (float)(t - period);
    return true;
}

// Stiebler 4C weather, cave 0x10014a1b (each weather period, master, after the minimum wind clamp; the
// original maximum clamp is replaced): a wind target above the maximum resets to FoggyStormsResetWind (3 m/s;
// and ends a rain fog) unless rain fog began within the last FoggyStormsRainFogHours (72) game hours, then it
// wraps to the excess, at most twice in a row.  With FoggyStormsVariant=1: OneAlex's rule instead.
void CPEnvSim_StieblerWind(SEnvMgr *mgr)
{
    if (g_cpEnvSim.foggyStormsVariant) {
        OneAlexWind(mgr);
        return;
    }
    CPStieblerState &d = g_cpStiebler;
    const CPPluginOptions *o = g_cpEnvSim.options;
    unsigned char &fog = *(unsigned char *)&mgr->m_fog.m_nTarget;     // byte accesses, as the cave
    double v;
    if ((unsigned char)d.count >= 2)
        goto reset;
    if (!(mgr->m_fEndWindSpeed > mgr->m_fMaxWindSpeed))
        goto tail;
    d.now = WeatherStamp(mgr);              // COL-29
    if ((int)((unsigned)d.now - (unsigned)o->foggyStormsRainFogHours) > d.rainStart)
        goto reset;
    d.count++;
    v = mgr->m_fEndWindSpeed - mgr->m_fMaxWindSpeed;
    goto store;
reset:
    d.count = 0;
    v = o->foggyStormsResetWind;
    if (fog == 3) {
        fog = 1;
        d.rainStart = (int)0x99999999;
    }
store:
    mgr->m_fEndWindSpeed = (float)v;
    if (v < mgr->m_fMinWindSpeed)
        mgr->m_fEndWindSpeed = mgr->m_fMinWindSpeed;
tail:
    if (fog == 3 && d.prevFog != 3)     // rain fog begins
        // COL-29 part 2: Stiebler's code stamps it with d.now, the time of the last over-maximum check (hours or
        // days old, or 0 after the start), so the 72-hour window is often used up already; the fix uses the
        // current game time (in the same stamp form as the test above)
        d.rainStart = g_cpEnvSim.foggyStormsRainTime ? WeatherStamp(mgr) : d.now;
    d.prevFog = fog;
}
