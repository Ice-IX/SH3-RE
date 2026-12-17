// CPHsieCoreCalc.cpp -- the pure computations of the shared community-patch helpers (WP3; declared in
// CPHsieCore.h).  No game data: src/tests/CommunityPatches/test_cp_core.cpp links this TU alone.
//
// H.sie V16B1: day number, random, range rounding, telegraph cap, at-least-once probability, the
// per-second gate, the marker-unit collection and the night-vision factor (helper routines and the EnvSim
// NightFactor of his patch, re-implemented from the documented logic in docs/community-patches/
// INVENTORY.md).  Stiebler 4C: the game-hour key and minute of day.
// Only CRT functions sh3.exe already imports are used (floor; pow compiles to the imported _CIpow).
#ifdef CP_ENABLED
#include <math.h>
#include <stddef.h>
#include <string.h>
#include "CPHsieCore.h"
#include "CPInterface.h"            // CPLiveState: the per-scene part of the live state

namespace cp
{
namespace core
{

// H.sie V16B1: hsie.helper.day_number (16-bit products in the patch, exact for the game's years)
int DayNumberOf(int year, int month, int day)
{
    return (year - 1939) * 360 + ((month & 0xff) - 1) * 30 + (day & 0xff);
}

// H.sie V16B1: hsie.helper.random
unsigned RandomOf(unsigned r, unsigned ms, int n)
{
    if (n <= 0)
        n = 1;
    unsigned k = ms & 31;
    if (k)
        r = (r << k) | (r >> (32 - k));
    return r % (unsigned)n;
}

int RoundNearestEven(double x)
{
    double f = floor(x);
    double d = x - f;
    int i = (int)f;
    if (d > 0.5 || (d == 0.5 && (i & 1)))
        ++i;
    return i;
}

// H.sie V16B1: hsie.helper.range_round 0x6331e7 (`fist` of st0 gives the step class, then `fdiv; frndint; fmulp` on st0).  x is a double so that the caller's product (an integer times 0.1f: 25.00000037 for 25.0 km) is not rounded to a float first
double RangeRoundOf(double x)
{
    int xi = RoundNearestEven(x);
    int step = xi <= 1000 ? 50 : xi <= 2000 ? 100 : xi <= 4000 ? 200 : xi <= 9000 ? 500 : xi <= 12000 ? 1000 : 2000;
    return (double)RoundNearestEven(x / step) * step;
}

// H.sie V16B1: hsie.helper.telegraph_cap (0x637231)
bool TelegraphCapOf(float tel, float limit, float* capped)
{
    if (limit >= fabs(tel))
        return false;
    *capped = tel < 0.0f ? -limit : limit;
    return true;
}

// H.sie V16B1: hsie.helper.pow / one_minus (0x635818: 1 - pow(1 - p, n))
double AtLeastOnceOf(float p, float n)
{
    return 1.0 - pow(1.0 - (double)p, (double)n);     // 1 - p exact, as the original's x87 fld1 / fsub (not rounded to float)
}

// Stiebler 4C: stiebler.helper.game_hour_key (0x638a31)
unsigned HourKeyOf(int year, int month, int day, int hour)
{
    return ((unsigned)(year - 1938) & 0xff) << 24 | ((unsigned)month & 0xff) << 16 |
           (unsigned)(unsigned short)(24 * (day & 0xff) + hour);
}

// Stiebler 4C: minute_of_day() (`mov eax,60; mul byte [hour]; add ax,[minute]`)
unsigned MinuteOfDayOf(int hour, int minute)
{
    return (unsigned short)((hour & 0xff) * 60 + minute);
}

// H.sie V16B1: hsie.helper.per_second_gate (0x635000; `fld1; fcompi; ja skip`: runs unless 1 > acc)
bool PerSecondStep(float* acc, float dt)
{
    *acc += dt;
    if (1.0f > *acc)
        return false;
    *acc = 0.0f;
    return true;
}

// H.sie V16B1: hsie.helper.marker_units (0x633d9a): during the first full unit pass after a scene load,
// collect up to 12 units parked at X = -1e7, Z = 7e6 (the wolfpack's U-boats).
void MarkerStep(int* phase, int* count, void** list, int index, void* unit, double x, double z,
                bool fixDuplicates)
{
    if (*phase >= 2)
        return;
    if (index == 0)
    {
        if (++*phase >= 2)
            return;
        *phase = 1;
        *count = 0;
    }
    if (*count < 12 && x == -10000000.0 && z == 7000000.0)
    {
        // Bug fix (FixWolfpackDuplicateMarkers): when unit 0 never reaches the hook, the phase stays 0 and
        // H.sie registers the same parked units again on every pass
        if (fixDuplicates)
            for (int k = 0; k < *count; k++)
                if (list[k] == unit)
                    return;
        list[(*count)++] = unit;
    }
}

// H.sie V16B1: hsie.night_vision, EnvSim's NightFactor (linear from 1 at sunHigh to factor at sunLow)
float NightFactorOf(float sunY, float factor, float sunHigh, float sunLow)
{
    if (sunHigh < sunY)
        return 1.0f;
    if (sunLow > sunY)
        return factor;
    return (sunY - sunHigh) * (1.0f - factor) / (sunHigh - sunLow) + 1.0f;
}

// H.sie V16B1: hsie.helper.weather_snapshot (IsInRange cave 0x63303e; `test ah,0x41`: strictly greater)
bool InRangeOf(bool career, float range, float rain, float seaWind, float limWind, float limRain, int fog,
               WeatherSnapshot* s)
{
    s->weather = !career;
    if (!career)
    {
        s->fog = fog;
        s->rain = rain;
        s->rainX2 = RoundNearestEven(rain * 2.0f);
        s->wind = seaWind;
        s->windInt = RoundNearestEven(seaWind);
    }
    if (range > limWind)
    {
        s->badWeather = 1;
        s->badWeatherWind = 1;
        return true;
    }
    if (rain > limRain)
    {
        s->badWeather = 1;
        s->badWeatherWind = 0;
        return true;
    }
    s->badWeather = 0;
    s->badWeatherWind = 0;
    return false;
}

// H.sie V16B1: hsie.helper.state_init (LoadScene cave 0x633f91, Stiebler 4C's form in GWX: one loop over
// 0x63e100-0x63feff; 0x63e000-0x63e0ff, the SH3Sim base, and Stiebler's persistent 0x63ff00.. are kept)
void ResetSceneState(CommunityPatchState* s, void* pdata)
{
    memset(&s->hsie, 0, sizeof(s->hsie));
    memset(&s->stiebler, 0, sizeof(s->stiebler));
    if (pdata)
        memset(((CPLiveState*)pdata)->_sceneStart, 0, offsetof(CPLiveState, _sceneEnd) - offsetof(CPLiveState, _sceneStart));
}

} // namespace core
} // namespace cp
#endif
