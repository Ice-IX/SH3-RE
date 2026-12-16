// Unit tests for CommunityPatches/CPStieblerSimCalc.cpp (WP8: the pure parts of Stiebler 4C's sim / sensor
// features), built with the original toolchain and CP_ENABLED.  The expected numbers are those of the patch
// analysis (docs/community-patches/INVENTORY.md "Stiebler B", stiebler.air_torpedo_fido) and of the caves'
// comparisons (docs/community-patches/WP8.md).
#include <stdio.h>
#include <string.h>
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CommunityPatches.h"
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPHsieCore.h"
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPStieblerSim.h"

using namespace cp::stiebler;

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_failures++; } } while (0)

static void TestSmoke()
{
    // own side 2 (Axis): an Allied (1) group contact of size class 1 is a convoy
    CHECK(SmokeConvoyContactOf(0, false, 5, 1, 1, 2));
    CHECK(SmokeConvoyContactOf(0, false, 102, 1, 3, 2));     // submarines count too
    CHECK(!SmokeConvoyContactOf(0, false, 5, 0, 1, 2));      // neutral
    CHECK(!SmokeConvoyContactOf(0, false, 5, 2, 1, 2));      // own side
    CHECK(!SmokeConvoyContactOf(0, false, 5, 1, 0, 2));      // size class 0 (single ship)
    CHECK(!SmokeConvoyContactOf(1, false, 5, 1, 1, 2));      // a sensor contact, not the group
    CHECK(!SmokeConvoyContactOf(0, true, 5, 1, 1, 2));       // removed
    CHECK(!SmokeConvoyContactOf(0, false, 14, 1, 1, 2));     // not a ship type
    CHECK(!SmokeConvoyContactOf(0, false, 300, 1, 1, 2));    // aircraft
    CHECK(SmokeConvoyContactOf(0, false, 0, 2, 1, 1));       // own side 1: Axis contacts
    CHECK(!SmokeConvoyContactOf(0, false, 0, 2, 1, 0));      // own side neutral: nothing
    unsigned t0 = cp::core::HourKeyOf(1941, 3, 10, 6);
    CHECK(SmokeIntervalOk(t0, 0, 12));                       // no report yet
    CHECK(!SmokeIntervalOk(t0 + 11, t0, 12));
    CHECK(SmokeIntervalOk(t0 + 12, t0, 12));                 // exactly 12 h
    CHECK(SmokeIntervalOk(cp::core::HourKeyOf(1941, 4, 1, 0), t0 + 700, 12));   // month change: a jump
    CHECK(SmokeTextMatches("Ship spotted! Bearing %03d! %s range!"));
    CHECK(!SmokeTextMatches("Schiff gesichtet! Peilung %03d!"));
    CHECK(!SmokeTextMatches("ship spotted!"));
    CHECK(!SmokeTextMatches(0));
    CHECK(strcmp(kSmokeFormat, "Smoke on horizon, sir! Bearing %03d! %s range!") == 0);
}

static void TestReduceShipSighted()
{
    unsigned last = 0, t0 = cp::core::HourKeyOf(1940, 5, 3, 12);
    CHECK(ReduceShipSightedModeOf(true, 0, t0, &last, 6) == 1 && last == t0);       // first: drop
    CHECK(ReduceShipSightedModeOf(true, 1, t0 + 3, &last, 6) == 0x80 && last == t0);
    CHECK(ReduceShipSightedModeOf(true, 0, t0 + 6, &last, 6) == 0x80);              // 6 h: still none
    CHECK(ReduceShipSightedModeOf(true, 2, t0 + 7, &last, 6) == 1 && last == t0 + 7);
    CHECK(ReduceShipSightedModeOf(true, 3, t0 + 8, &last, 6) == 1 && last == t0 + 8);   // aircraft always
    CHECK(ReduceShipSightedModeOf(false, 0, t0 + 9, &last, 6) == 1);
}

static void TestCam()
{
    unsigned char counter = 0; long planes = 1;
    CamStrikeStepOf(&counter, &planes, 5);                   // new game: the first strike takes the plane
    CHECK(counter == 5 && planes == 0);
    counter = 5; planes = 1;                                 // after ClearSlots
    for (int i = 4; i >= 0; i--) {
        CamStrikeStepOf(&counter, &planes, 5);
        CHECK(counter == i && planes == 1);
    }
    CamStrikeStepOf(&counter, &planes, 5);
    CHECK(counter == 5 && planes == 0);
    CamStrikeStepOf(&counter, &planes, 0);                   // free strikes 0
    CamStrikeStepOf(&counter, &planes, 0);
    CHECK(planes == 0);                                      // clamped at 0
    // the shipped default parses to the patch's marker bits 0x43688ccd
    float f = 0.0f;
    CHECK(CommunityPatches::ParseFloat("232.55", &f) && *(unsigned*)&f == 0x43688ccdu);
    CommunityPatchOptions o;
    CommunityPatches::SetGwxDefaults(o);
    CHECK(*(unsigned*)&o.stiebler.camShipRangeMarkerKm == 0x43688ccdu && o.stiebler.camShipFreeStrikes == 5);
}

static void TestAsdic()
{
    static const float bands[3] = { 150.0f, 100.0f, 50.0f };
    static const float ms[4] = { 100.0f, 150.0f, 200.0f, 300.0f };
    int b;
    CHECK(AsdicMinSurfaceOf(-200.0f, bands, ms, &b) == 100.0f && b == 0);
    CHECK(AsdicMinSurfaceOf(-150.0f, bands, ms, &b) == 100.0f && b == 0);   // the boundary is the deeper band
    CHECK(AsdicMinSurfaceOf(-120.0f, bands, ms, &b) == 150.0f && b == 1);
    CHECK(AsdicMinSurfaceOf(-60.0f, bands, ms, &b) == 200.0f && b == 2);
    CHECK(AsdicMinSurfaceOf(-10.0f, bands, ms, &b) == 300.0f && b == 3);
    CHECK(AsdicMinSurfaceOf(500.0f, bands, ms, &b) == 300.0f && b == 3);    // land (the patch: past its table)
}

static void TestWeatherMeter()
{
    static const float zoom[5] = { 1000.0f, 30.0f, 15.0f, 5.0f, 3.0f };   // g_layoutZoom
    CHECK(LayoutMarkOf(WeatherMeterZoomOf(30.0f, 3, 0), zoom) == 0);       // deeper than 20 m
    CHECK(LayoutMarkOf(WeatherMeterZoomOf(5.0f, 3, 0), zoom) == 4);
    CHECK(LayoutMarkOf(WeatherMeterZoomOf(5.0f, 2, 9), zoom) == 3);
    CHECK(LayoutMarkOf(WeatherMeterZoomOf(5.0f, 2, 8), zoom) == 2);
    CHECK(LayoutMarkOf(WeatherMeterZoomOf(5.0f, 1, 0), zoom) == 1);
    CHECK(LayoutMarkOf(WeatherMeterZoomOf(5.0f, 0, 0), zoom) == 0);
    CHECK(WeatherMeterZoomOf(20.0f, 3, 0) == 1.0f);                         // exactly 20 m: still the fog
}

static void TestRadarTurms()
{
    const char* saved = 0;
    char radar[] = "FuG350";
    char radar2[] = "FuMO2x";
    radar2[4] = '2';
    CHECK(RadarTurmsOf("RA1_T", radar, 1, &saved) == 0 && saved == radar);  // hidden on node 1
    CHECK(RadarTurmsOf("RA2_T", 0, 1, &saved) == radar && saved == 0);      // shown on node 2
    CHECK(RadarTurmsOf("RA2_T", "own", 1, &saved) == 0);                    // node 2 takes the saved one (0)
    CHECK(RadarTurmsOf("RA1_T", radar2, 1, &saved) == radar2 && saved == 0);   // '2' at [4] stays
    CHECK(RadarTurmsOf("RA1_T", radar, 0, &saved) == radar && saved == 0);  // Type II
    CHECK(RadarTurmsOf("RA1_T", radar, 3, &saved) == radar);                // Type XXI
    // A2-CPK-09: bounded false (Enabled=0) is the v1.3 test: the same on full-length keys and names
    saved = 0;
    CHECK(RadarTurmsOf("RA1_T", radar, 1, &saved, false) == 0 && saved == radar);
    CHECK(RadarTurmsOf("RA2_T", 0, 1, &saved, false) == radar && saved == 0);
    CHECK(RadarTurmsOf("RA1_T", radar2, 1, &saved, false) == radar2 && saved == 0);
    CHECK(RadarTurmsOf("XA1_T", radar, 1, &saved, false) == radar && RadarTurmsOf("RA1_X", radar, 1, &saved, false) == radar);
    CHECK(RadarTurmsOf("RA1", radar, 1, &saved, true) == radar);          // bounded: a short key is no node key
    CHECK(RadarTurmsOf("RA1_X", radar, 2, &saved) == radar);                // not a turm key
    CHECK(RadarTurmsOf("HA1_T", radar, 2, &saved) == radar);
    // KRN-62: keys and radar names shorter than 5 characters are not read past their end
    CHECK(RadarTurmsOf("R", radar, 1, &saved) == radar && saved == 0);
    CHECK(RadarTurmsOf("RA1", radar, 1, &saved) == radar && saved == 0);
    CHECK(RadarTurmsOf("RA1_", radar, 1, &saved) == radar && saved == 0);
    char shortName[] = "Fu";
    CHECK(RadarTurmsOf("RA1_T", shortName, 1, &saved) == 0 && saved == shortName);   // short: no '2' at [4]
    saved = 0;
}

// a float result rounded to float (the x87 may return it in extended precision; the game stores it)
static float Stored(float x) { volatile float v = x; return v; }

static void TestSilentRunning()
{
    CHECK(Stored(SilentRunningStepOf(150.0f, 0.0f, 1.0f, 1.0f)) == Stored((float)(150.0 + (double)0.0025f)));
    CHECK(Stored(SilentRunningStepOf(150.0f, 0.0f, 3.0f, 8.0f)) == Stored((float)(150.0 + 8 * (double)0.001f)));
    CHECK(SilentRunningStepOf(150.0f, 0.0f, 5.0f, 8.0f) == 150.0f);        // faster: no change
    CHECK(SilentRunningStepOf(120.0f, 160.0f, 1.0f, 0.0f) == 160.0f);      // slowest band: no shallower order
    CHECK(SilentRunningStepOf(120.0f, 160.0f, 2.0f, 0.0f) == 120.0f);      // second band: allowed
    CHECK(SilentRunningStepOf(299.999f, 0.0f, 1.0f, 1000.0f) == 300.0f);   // clamp
    CHECK(Stored(SilentRunningStepOf(150.0f, 0.0f, 1.8f, 1.0f)) == Stored((float)(150.0 + (double)0.0025f)));   // 1.8: slowest band
}

static void TestFido()
{
    CHECK(FidoArmedOf(2, false, 1943, 6));
    CHECK(!FidoArmedOf(2, false, 1943, 5));
    CHECK(FidoArmedOf(2, false, 1944, 1));
    CHECK(!FidoArmedOf(1, false, 1944, 1));                  // warship detection
    CHECK(!FidoArmedOf(2, true, 1944, 1));                   // already running
    CHECK(!FidoExpiredOf(600, 600, true) && !FidoExpiredOf(609, 600, true) && FidoExpiredOf(610, 600, true));
    CHECK(!FidoExpiredOf(609, 600, false) && FidoExpiredOf(610, 600, false));
    // around midnight: started 23:55, checked 00:02
    CHECK(!FidoExpiredOf(2, 1435, true) && FidoExpiredOf(5, 1435, true));
    CHECK(FidoExpiredOf(2, 1435, false));                    // the patch: expired at once
    CHECK(FidoExpiredOf(5, 5, false) && !FidoExpiredOf(5, 5, true));   // started 00:05
    CHECK(FidoHitOf(4, 7.0f) && !FidoHitOf(3, 9.0f) && FidoHitOf(15, 1.9f) && !FidoHitOf(0, 30.0f));
    CHECK(FidoHullAfterHitOf(1000.0f, 1000.0f) == 250.0f);
    CHECK(FidoHullAfterHitOf(700.0f, 1000.0f) == 0.0f);
    CHECK(FidoHullAfterHitOf(750.0f, 1000.0f) == 0.0f);
}

int main()
{
    TestSmoke();
    TestReduceShipSighted();
    TestCam();
    TestAsdic();
    TestWeatherMeter();
    TestRadarTurms();
    TestSilentRunning();
    TestFido();
    if (g_failures) {
        printf("%d failures\n", g_failures);
        return 1;
    }
    printf("all passed\n");
    return 0;
}
