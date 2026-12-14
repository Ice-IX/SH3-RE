// CPHsieCore.h -- shared helpers of the community-patch features (WP3, docs/community-patches/PLAN.md):
// H.sie V16B1's helper routines (INVENTORY.md "hsie.helper.*") and Stiebler 4C's game-hour key, in C++.
// Compiled only into the community-patch build.
//
// Two kinds:
//  * pure functions (CPHsieCoreCalc.cpp; no game data, unit-tested in src/tests/CommunityPatches);
//  * game accessors (CPHsieCore.cpp) that read the game's globals the way the patches did.
// Arguments and results are plain types, so any TU can include this next to its own game headers.
#ifndef CPHSIECORE_H
#define CPHSIECORE_H

#include "CommunityPatchState.h"

#ifdef CP_ENABLED
class unit_Submarine;   // Sim/Submarine.h

namespace cp
{
namespace core
{
// ------------------------------------------------------------------ pure (CPHsieCoreCalc.cpp)
// hsie.helper.day_number: (year - 1939) * 360 + (month - 1) * 30 + day (30-day months; 1939-01-01 = 1).
int      DayNumberOf(int year, int month, int day);
// hsie.helper.random: r rotated left by (ms & 31), modulo n (n <= 0 counts as 1): 0..n-1.
unsigned RandomOf(unsigned r, unsigned ms, int n);
// hsie.helper.range_round (WO / WP range inaccuracy): x rounded to the step of its size class
// (<= 1000: 50, <= 2000: 100, <= 4000: 200, <= 9000: 500, <= 12000: 1000, else 2000), halves to even.  A double: the cave 0x6331e7 works on st0, the caller's unrounded product.
double   RangeRoundOf(double x);
// x87 `fist`/`fistp` in the default rounding mode: round to nearest, halves to even.
int      RoundNearestEven(double x);
// hsie.helper.telegraph_cap: the telegraph value to set when |tel| exceeds limit (sign kept); false = keep.
bool     TelegraphCapOf(float tel, float limit, float* capped);
// hsie.helper.pow / one_minus: the probability of at least one success in n trials of probability p.
double   AtLeastOnceOf(float p, float n);
// stiebler.helper.game_hour_key: ((year - 1938) & 0xff) << 24 | (month & 0xff) << 16 | (uint16)(24 * day + hour).
unsigned HourKeyOf(int year, int month, int day, int hour);
// Stiebler's minute_of_day(): (uint16)((uint8)hour * 60 + minute).
unsigned MinuteOfDayOf(int hour, int minute);
// hsie.helper.per_second_gate: acc += dt; true (and acc = 0, the remainder is dropped) once acc >= 1.
bool     PerSecondStep(float* acc, float dt);
// hsie.helper.marker_units, one candidate unit: phase / count / list are CommunityPatchState::Hsie's
// marker fields; fixDuplicates (FixWolfpackDuplicateMarkers) skips a unit that is in the list already.
void     MarkerStep(int* phase, int* count, void** list, int index, void* unit, double x, double z,
                    bool fixDuplicates);
// hsie.night_vision's NightFactor: 1 above sunHigh, factor below sunLow, linear between.
float    NightFactorOf(float sunY, float factor, float sunHigh, float sunLow);
// hsie.helper.weather_snapshot: CGameSim::IsInRange's result (range > limWind || rain > limRain, the
// object's floats +0xb0 / +0xb4) and what H.sie records (the weather only on the visual, non-career call;
// the two flags on both).
struct WeatherSnapshot {
    bool  weather;                          // the fields below the flags were written (non-career call)
    int   fog;                              // -> CP_SHARED.missionFog
    float rain;                             // -> g_cps.hsie.precipitation
    int   rainX2;                           // -> g_cps.hsie.precipitationX2
    float wind;                             // -> g_cps.hsie.windSpeed
    int   windInt;                          // -> CP_SHARED.windSpeed
    int   badWeather;                       // -> CP_SHARED.extReloadWeatherBlocked
    int   badWeatherWind;                   // -> CP_SHARED.intReloadWeatherBlocked
};
bool     InRangeOf(bool career, float range, float rain, float seaWind, float limWind, float limRain, int fog,
                   WeatherSnapshot* s);
// hsie.helper.state_init: zero the per-scene state (g_cps.hsie, g_cps.stiebler) and the shared .pdata
// range 0x63e100-0x63feff (H.sie's addresses; pdata = the 0x2000-byte live state, &CP_SHARED: its offsets
// 0x100-0x1eff).
void     ResetSceneState(CommunityPatchState* s, void* pdata);

// ------------------------------------------------------------------ game accessors (CPHsieCore.cpp)
// All of them tolerate missing objects (0 / no effect) where H.sie's caves would have faulted.
int      DayNumber();                       // of the game time (g_pSim->m_time)
unsigned Random(int n);                     // hsie.helper.random (Kernel Random32, rotated by the game ms)
bool     Chance(int percent);               // H.sie Chance: Random(100) < percent
bool     RandomChance(float p);             // H.sie 0x6371fd: p == 0 ? false : RandomFloat(0, 1) <= p
float    RandomFloat(float lo, float hi);   // the game's RandomFloat (PageBarracks.cpp 0x417ee0)
unsigned GameHourKey();                     // stiebler.helper.game_hour_key; also stores g_cps.stiebler.hourKey
unsigned MinuteOfDay();                     // of the game time
void     Report(int station, int msgId, float value);   // hsie.helper.report: OrdersQueue::Report(st, id, -1, v)
unit_Submarine* PlayerSub();                // the player boat (g_pGuiDials->m_sub), 0 outside the 3D game
float    Telegraph();                       // the player boat's ordered speed (m_pRecs->m_fOrder, -1..1)
void     CapTelegraph(float limit);         // hsie.helper.telegraph_cap: OrderPropeller(+-limit, -1) above the limit
float    Depth();                           // g_pGuiDials->m_values[0]: keel depth (m)
int      BoatClass();                       // g_CampaignMode: 0 II, 1 VII, 2 IX, 3 XXI
HsieSaved* Saved();                         // H.sie's persistent fields in g_crew[1]

// The time-compression manager's fields (Utils CTimeComprManager +0x28..+0x34 = ITimeComprManager + 4):
// the interface has no setters for them and the patches write them directly.
struct TimeComprState {
    float prevCompr;                        // +0x04 the TC in effect (GetTimeCompr(0x12))
    float compr;                            // +0x08 requested TC
    float prevMax;                          // +0x0c limit of the last update
    float max;                              // +0x10 current limit
};
TimeComprState* TimeCompr();
} // namespace core
} // namespace cp
#endif

#endif
