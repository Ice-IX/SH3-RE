// CPWolfpackCalc.cpp -- the pure computations of H.sie V16B1's "Wolfpack Mod" (hsie.wolfpack, with
// "Wolfpk less contact reports", hsie.wolfpack_less_reports) (WP6; declared in CPHsieRadio.h).  The idea of
// the wolfpack mod is credited by H.sie to LGN1.  No game data: src/tests/CommunityPatches/test_cp_radio.cpp
// links this TU alone.  Re-implemented from the documented logic (docs/community-patches/INVENTORY.md
// "H.sie B"; checked against GWX's caves 0x633a3d-0x633f04); no patch code is copied.
// sin / cos compile to fsin / fcos (no new import).
#ifdef CP_ENABLED
#include <math.h>
#include "CPHsieRadio.h"

namespace cp
{
namespace wolfpack
{

// H.sie V16B1: InRect (0x63708e) on the rounded player position
static bool InRect(int x, int z, int zmin, int xmax, int zmax, int xmin)
{
    return x >= xmin && x <= xmax && z >= zmin && z <= zmax;
}

// H.sie V16B1: Available (0x633e21) before its Chance(pct)
int AvailablePercentOf(int packUnits, int playerX, int playerZ, int day)
{
    if (packUnits <= 0)
        return 0;
    int pct = 80;                                       // North Atlantic
    if (!InRect(playerX, playerZ, 5000000, -1400000, 8000000, -6000000)) {
        pct /= 2;                                       // mid Atlantic
        if (!InRect(playerX, playerZ, 3200000, -1400000, 5000000, -6000000))
            return 0;
    }
    if (day < 590)                                      // before about 20 Aug 1940
        return 0;
    if (day < 1275)                                     // until about mid Jul 1942
        return pct / 2;
    if (day < 1560)                                     // until about end of Apr 1943
        return pct;
    if (day < 1710)                                     // until about end of Sep 1943
        return pct / 2;
    return 0;
}

// H.sie V16B1: PackFails (0x633ea5)
int PackFailPercentOf(int day)
{
    return day < 1455 ? 5 : day < 1605 ? 40 : 80;
}

// H.sie V16B1: the abort chance (0x633b0d)
int AbortPercentOf(int wind, int gapMinutes)
{
    int p = 2 + (wind > 9) + (wind > 12) + (wind > 14);
    p += 20 * ((gapMinutes > 181) + (gapMinutes > 300) + (gapMinutes > 480) + (gapMinutes > 720));
    return p;
}

// H.sie V16B1: PlacePack (0x633c4b): the four bearings around the convoy course
void PackBearingsOf(float course, float out[4])
{
    out[0] = course + 12.0f;
    out[1] = course - 12.0f;
    out[2] = course + 37.0f;
    out[3] = course - 37.0f;
}

// H.sie V16B1: PlaceOne (0x633cef): dist metres from the player along the bearing (x east, z north)
void PlaceOneOf(float bearingDeg, float dist, double playerX, double playerZ, double* x, double* z)
{
    float rad = bearingDeg * 0.0174533f;
    *x = sin(rad) * dist + playerX;
    *z = cos(rad) * dist + playerZ;
}

static bool Chance(const RadioRng& rng, int pct)
{
    return (int)rng.below(rng.ctx, 100) < pct;
}

// H.sie V16B1: WolfpackStep (0x633a3d).  Episode word: bits 0-7 reports counted, 8-15 reports required,
// bit 16 "the pack loses contact".
int StepOf(int* episode, int* lastEpisodeDay, const StepInput& in, const RadioRng& rng)
{
    int pending;
    bool started = false;
    int count;
    if (in.launchNow)
        goto launch;
    if (in.convoySpeed > in.maxConvoySpeed || in.day - *lastEpisodeDay < 3)
        return 4863 + (int)rng.below(rng.ctx, 4);       // convoy too fast / cooldown: no pack (no reset)
    if (*episode == 0 || in.gap >= 1440) {              // a new episode
        int pct = AvailablePercentOf(in.packUnits, in.playerX, in.playerZ, in.day);
        if (pct <= 0 || !Chance(rng, pct)) {
            pending = 4863 + (int)rng.below(rng.ctx, 4);
            goto reset;
        }
        int required = (int)rng.below(rng.ctx, in.lessReports ? 11 : 23) + 2;
        int fails = Chance(rng, PackFailPercentOf(in.day)) ? 1 : 0;
        *episode = (required << 8) | (fails << 16);
        started = true;
    }
    ++*episode;
    count = (signed char)(*episode & 0xff);
    if (count >= (signed char)((*episode >> 8) & 0xff)) {
        if (*episode & 0x10000) {
            pending = 4889 + (int)rng.below(rng.ctx, 4);    // contact to the pack lost
            goto reset;
        }
        // the patch tests the count after masking it away: its forced launch never happens
        if ((in.fixForcedLaunch && count >= 50) || (in.fog < 3 && !in.sunUp))
            goto launch;
    }
    if (Chance(rng, AbortPercentOf(in.wind, started && in.fixFirstReportAbort ? 0 : in.gap))) {
        pending = 4885 + (int)rng.below(rng.ctx, 4);    // the pack cannot come
        goto reset;
    }
    if (count <= 1)
        return 4867 + (int)rng.below(rng.ctx, 4);       // you are the contact holder
    return 4871 + (int)rng.below(rng.ctx, 10);          // continue the homing reports
launch:
    if (in.placePack(in.placeCtx) <= 0)
        pending = 4885 + (int)rng.below(rng.ctx, 4);    // the pack cannot come
    else
        pending = 4881 + (int)rng.below(rng.ctx, 4);    // the pack attacks tonight
reset:
    *episode = 0;
    *lastEpisodeDay = in.day;
    return pending;
}

} // namespace wolfpack
} // namespace cp
#endif
