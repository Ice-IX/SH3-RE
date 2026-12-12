// CPStieblerSim.h -- Stiebler 4C sim / sensor features (work package WP8, docs/community-patches/PLAN.md
// section 2; docs/community-patches/WP8.md).  Compiled only into the community-patch build.
//
// Two parts:
//  1. The community-patch form of the hook macros of WP8's own host files (Mission/MisFight.cpp,
//     Mission/MisUnitsConfig.cpp, SH3/Pages/PageLayout.cpp, game/TerUtils.cpp) and their entry points.
//     Each host includes this header only under `#ifdef CP_ENABLED` and defines the vanilla form (exactly
//     the vanilla tokens, or nothing) in its `#else` branch: any #include takes one of cl's $L numbers and
//     would change the byte-identical object (WP3.md "The #include trap").
//     The hooks WP8 fills in for other packages' files are declared in CPHooks.h (WP3).
//  2. The pure computations (CPStieblerSimCalc.cpp; no game data, unit-tested in
//     src/tests/CommunityPatches/test_cp_stiebler_sim.cpp).
// Credit: Stiebler (4C add-on; icons by SquareSteelBar).  Re-implemented from the documented logic
// (docs/community-patches/INVENTORY.md "Stiebler B" and stiebler.air_torpedo_fido); no patch code is copied.
#ifndef CPSTIEBLERSIM_H
#define CPSTIEBLERSIM_H

#ifdef CP_ENABLED
#include "CommunityPatches.h"
// ---------------------------------------------------------------- host macros (community-patch form)
// Mission/MisFight.cpp (stiebler.cam_ship)
#define CP_CAM_SQUADRON(rangeKm)    cp::hooks::CamSquadron(rangeKm);        // UpdateAirStrikes, strike size
#define CP_CAM_CLAMP(planes)        cp::hooks::CamClamp(planes);            // UpdateAirStrikes, before the clamp
#define CP_CAM_PLANE(name)          cp::hooks::CamPlaneName(name);          // CreateAirStrike, per named plane
#define CP_CAM_RETURN               return cp::hooks::CamStrikeEnd()        // CreateAirStrike's early returns
#define CP_CAM_STRIKE_END()         cp::hooks::CamStrikeEnd();              // CreateAirStrike's end
// Mission/MisUnitsConfig.cpp (stiebler.radar_on_turms): the player-settings lookup of GetUnitTexture
#define CP_RADAR_TURMS(key, r)      cp::hooks::RadarOnTurms(key, r)
// SH3/Pages/PageLayout.cpp (stiebler.weather_meter): the value the zoom marks are chosen by
// (the option tested inline: no call while zoom is live with it off; docs/stability/FLOAT_RESTORE.md)
#define CP_WEATHER_METER(zoom)      if (g_cp.stiebler.weatherMeter) zoom = cp::hooks::WeatherMeterZoom(zoom);
// game/TerUtils.cpp (stiebler.shallow_water_asdic): GetHeight's first corner sample
#define CP_ASDIC_HEIGHT(h)          cp::hooks::AsdicHeightSample(h);

namespace cp
{
namespace hooks
{
// stiebler.cam_ship (CPStieblerSim.cpp)
void  CamSquadron(float rangeKm);           // the picked squadron's aircraft range (km)
void  CamClamp(long* planes);               // &squadron->m_nPlanes
void  CamPlaneName(const char* name);       // the name GetNextAvailableName gave a new plane (not 0)
void  CamStrikeEnd();                       // every exit of CreateAirStrike
// stiebler.radar_on_turms: r = the configured equipment of node `key` (or 0); returns the one to use
char* RadarOnTurms(const char* key, char* r);
// stiebler.weather_meter: zoom = vanilla's value; returns the one to select the mark by
float WeatherMeterZoom(float zoom);
// stiebler.shallow_water_asdic: h = the height (m) of the first corner sample of a GetHeight call
void  AsdicHeightSample(float h);
} // namespace hooks

namespace stiebler
{
// ---------------------------------------------------------------- pure (CPStieblerSimCalc.cpp)
// stiebler.smoke_on_horizon: one contact of ScanConvoy (a group contact of the opposing side, a ship or a
// submarine, of size class >= 1); ownSide = the player's side (1 Allied, 2 Axis; other sides see nothing).
bool  SmokeConvoyContactOf(int kind, bool removed, int type, int side, int sizeClass, int ownSide);
// the interval test: false while (int)(nowKey - hours) < (int)lastKey
bool  SmokeIntervalOk(unsigned nowKey, unsigned lastKey, int hours);
// the English text test: fmt is "S" + "hip spotted"...
bool  SmokeTextMatches(const char* fmt);
extern const char kSmokeFormat[];           // "Smoke on horizon, sir! Bearing %03d! %s range!"

// stiebler.reduce_ship_sighted: the SetTimeCompr mode (1 = drop TC, 0x80 = no drop) for a new closest
// contact; key = the fresh hour key (feature on, not an aircraft) or the last computed one (otherwise);
// *last = the hour key of the last real drop.
int   ReduceShipSightedModeOf(bool on, int category, unsigned key, unsigned* last, int hours);

// stiebler.cam_ship: one CAM strike (counter: free strikes left; planes: the squadron's plane count).
void  CamStrikeStepOf(unsigned char* counter, long* planes, int freeStrikes);

// stiebler.shallow_water_asdic: the asdic MinSurface for height h (m, negative = sea depth); bands = the
// three depth limits (m, positive: 150, 100, 50), minSurface = the four values; *band = the band index.
// Heights above the last limit give band 3 (the patch ran past its table there: garbage).
float AsdicMinSurfaceOf(float h, const float* bands, const float* minSurface, int* band);

// stiebler.weather_meter: the value the marks are selected by (50 none, 25 haze, 10 medium fog, 4 medium
// fog and wind > 8 m/s, 1 heavy fog; 50 deeper than 20 m)
float WeatherMeterZoomOf(float depth, int fog, int wind);
// vanilla's mark rule (CPageLayout::Update47ce20): the last mark i with zoom <= limits[i], else 0
int   LayoutMarkOf(float zoom, const float* limits);

// stiebler.radar_on_turms (Type VII / IX): node "R?1?T..." hides its radar (unless its name has '2' at
// [4]) and remembers it; node "R?2?T..." shows the remembered one.  *saved = the remembered pointer.
// bounded (A2-CPK-09: KRN-62 behind [Stability] Enabled): key / r are not read past their terminator; false = the
// v1.3 test (key[4] / r[4] whatever the length)
const char* RadarTurmsOf(const char* key, const char* r, int boatClass, const char** saved, bool bounded = true);

// stiebler.silent_running: one step of the ordered depth below 100 m in silent running at contact speed
// `speed`; saved = the crept depth of the last step, tc = the time compression in effect.
float SilentRunningStepOf(float ordered, float saved, float speed, float tc);

// stiebler.air_torpedo_fido
bool  FidoArmedOf(int kind, bool active, int year, int month);   // kind 2 (aircraft), from June 1943
bool  FidoExpiredOf(unsigned minute, unsigned start, bool fixMidnight);   // the 10-minute window is over
bool  FidoHitOf(unsigned r4, float speedKn);                     // r4 = Random32() & 15
float FidoHullAfterHitOf(float remaining, float full);           // remaining - 0.75 * full, >= 0
} // namespace stiebler
} // namespace cp
#endif

#endif
