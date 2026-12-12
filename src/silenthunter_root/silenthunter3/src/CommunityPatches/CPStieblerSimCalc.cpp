// CPStieblerSimCalc.cpp -- the pure computations of WP8's Stiebler 4C features (CPStieblerSim.h), without
// game data, so that src/tests/CommunityPatches/test_cp_stiebler_sim.cpp links this TU alone.
// Credit: Stiebler (4C add-on).  Re-implemented from the documented logic (docs/community-patches/INVENTORY.md
// "Stiebler B", stiebler.air_torpedo_fido); the constants are the patch's (.pconst 0x63d099-0x63d0d8,
// 0x63d359-0x63d370), the comparisons follow its x87 / integer tests.
#ifdef CP_ENABLED
#include "CPStieblerSim.h"

namespace cp
{
namespace stiebler
{

// Stiebler 4C: stiebler.smoke_on_horizon, ScanConvoy's test of one contact (cave 0x638201)
bool SmokeConvoyContactOf(int kind, bool removed, int type, int side, int sizeClass, int ownSide)
{
    if (kind != 0 || removed)                       // the group contact (kind 0), not removed
        return false;
    if (!((type >= 0 && type <= 13) || (type >= 100 && type <= 104)))   // ships, submarines
        return false;
    if (ownSide == 2) {
        if (side != 1)
            return false;
    } else if (ownSide == 1) {
        if (side != 2)
            return false;
    } else
        return false;                               // neutrals never count
    return sizeClass >= 1;                          // size class "Small" or larger
}

// the 12-hour test (cave 0x63818e: `sub eax, 12; cmp eax, [last]; jl` = signed)
bool SmokeIntervalOk(unsigned nowKey, unsigned lastKey, int hours)
{
    return !((int)(nowKey - (unsigned)hours) < (int)lastKey);
}

// fmt[0] == 'S' and fmt[1..] starts with "hip spotted" (the patch compares from index 1 up to the NUL of
// its "Ship spotted")
bool SmokeTextMatches(const char* fmt)
{
    static const char kShip[] = "Ship spotted";
    if (!fmt || fmt[0] != 'S')
        return false;
    for (int i = 1; kShip[i]; i++)
        if (fmt[i] != kShip[i])
            return false;
    return true;
}

const char kSmokeFormat[] = "Smoke on horizon, sir! Bearing %03d! %s range!";

// Stiebler 4C: stiebler.reduce_ship_sighted (cave 0x638901)
int ReduceShipSightedModeOf(bool on, int category, unsigned key, unsigned* last, int hours)
{
    if (on && category != 3) {
        if ((int)(key - (unsigned)hours) <= (int)*last)
            return 0x80;                            // within `hours` of the last drop: no TC change
        *last = key;
        return 1;
    }
    *last = key;                                    // (off / aircraft: the last computed key, maybe stale)
    return 1;
}

// Stiebler 4C: stiebler.cam_ship, CreateAirStrike's epilogue (cave 0x638077)
void CamStrikeStepOf(unsigned char* counter, long* planes, int freeStrikes)
{
    if (*counter != 0) {
        (*counter)--;
        return;
    }
    *counter = (unsigned char)freeStrikes;
    if (--*planes < 0)
        *planes = 0;
}

// Stiebler 4C: stiebler.shallow_water_asdic (cave 0x638850: `fcom band[b]; ja` = while h > band)
float AsdicMinSurfaceOf(float h, const float* bands, const float* minSurface, int* band)
{
    int b = 0;
    while (b < 3 && h > -bands[b])
        b++;
    *band = b;
    return minSurface[b];
}

// Stiebler 4C: stiebler.weather_meter (cave 0x6390c0)
float WeatherMeterZoomOf(float depth, int fog, int wind)
{
    if (depth > 20.0f)
        return 50.0f;
    switch (fog) {
    case 3: return 1.0f;
    case 2: return wind > 8 ? 4.0f : 10.0f;
    case 1: return 25.0f;
    default: return 50.0f;
    }
}

int LayoutMarkOf(float zoom, const float* limits)
{
    int sel = -1;
    for (int i = 0; i < 5; i++)
        if (zoom <= limits[i])
            sel = i;
    return sel == -1 ? 0 : sel;
}

// Stiebler 4C: stiebler.radar_on_turms (cave 0x639400)
const char* RadarTurmsOf(const char* key, const char* r, int boatClass, const char** saved, bool bounded)
{
    // (KRN-62: key[4] / r[4] are read only when the string reaches them; a shorter one cannot match;
    // A2-CPK-09: with bounded false, the v1.3 test)
    if (!key || key[0] != 'R' || (bounded && (!key[1] || !key[2] || !key[3])) || key[4] != 'T' || boatClass == 0 ||
        boatClass == 3)
        return r;
    if (key[2] == '1') {
        if (r && ((bounded && (!r[0] || !r[1] || !r[2] || !r[3])) || r[4] != '2')) {
            *saved = r;                             // hide it on node 1, remember it
            r = 0;
        }
    } else if (key[2] == '2') {
        r = *saved;                                 // node 1's radar on node 2
        *saved = 0;
    }
    return r;
}

// Stiebler 4C: stiebler.silent_running (cave 0x638750)
float SilentRunningStepOf(float ordered, float saved, float speed, float tc)
{
    static const float kBand[2] = { 1.8f, 3.3f };   // 0x63d0a5 (third entry 999)
    static const float kRate[3] = { 0.0025f, 0.001f, 0.0f };   // 0x63d099
    int b = 0;
    while (b < 2 && speed > kBand[b])               // (above 999 the patch read past its table)
        b++;
    if (b == 0 && !(ordered > saved))               // the slowest band: no shallower order
        ordered = saved;
    ordered = (float)(tc * kRate[b] + ordered);
    if (!(ordered < 300.0f))                        // 0x63d0b1
        ordered = 300.0f;
    return ordered;
}

// Stiebler 4C: stiebler.air_torpedo_fido (caves 0x639214 / 0x6392ba)
bool FidoArmedOf(int kind, bool active, int year, int month)
{
    return kind == 2 && !active && (short)((short)((year - 1939) * 12) + month) >= 54;
}

bool FidoExpiredOf(unsigned minute, unsigned start, bool fixMidnight)
{
    if (fixMidnight)
        return (minute + 1440 - start) % 1440 >= 10;
    return (unsigned short)(minute - 10) >= (unsigned short)start;   // wraps at midnight
}

bool FidoHitOf(unsigned r4, float speedKn)
{
    return (double)(int)r4 * speedKn >= 28.0;
}

float FidoHullAfterHitOf(float remaining, float full)
{
    float hit = 0.75f * full;
    float v = remaining - hit;
    if (!(v > 0.0f))
        v = 0.0f;
    return v;
}

} // namespace stiebler
} // namespace cp
#endif
