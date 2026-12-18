// Unit tests for CommunityPatches/CPHsieCoreCalc.cpp (WP3: the pure parts of the H.sie / Stiebler helpers),
// built with the original toolchain and CP_ENABLED.  The expected numbers are those of the patch analysis
// (docs/community-patches/INVENTORY.md: hsie.helper.*, stiebler.helper.game_hour_key, hsie.night_vision).
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include <math.h>
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPHsieCore.h"
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPInterface.h"   // CPLiveState (the per-scene range)

using namespace cp::core;

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_failures++; } } while (0)

static bool Near(double a, double b, double eps) { return fabs(a - b) <= eps; }

static void TestDayNumber()
{
    CHECK(DayNumberOf(1939, 1, 1) == 1);
    CHECK(DayNumberOf(1940, 6, 15) == 525);
    CHECK(DayNumberOf(1942, 6, 15) == 1245);
    CHECK(DayNumberOf(1943, 5, 1) == 1561);
    CHECK(DayNumberOf(1940, 8, 20) == 590);
}

static void TestRandom()
{
    CHECK(RandomOf(12345, 7, 1) == 0);
    CHECK(RandomOf(12345, 7, 0) == 0);               // n <= 0 counts as 1
    CHECK(RandomOf(12345, 7, -5) == 0);
    CHECK(RandomOf(1, 4, 1000) == 16);               // rotated left by 4
    CHECK(RandomOf(0x80000000u, 1, 1000) == 1);      // the top bit comes round
    CHECK(RandomOf(5, 32, 3) == 2);                  // ms & 31 = 0: no rotation
    CHECK(RandomOf(0xffffffffu, 3, 16) == 15);
    for (unsigned r = 0; r < 2000; r += 7)
        CHECK(RandomOf(r * 2654435761u, r, 4) < 4 && RandomOf(r * 2654435761u, r, 16) < 16);
}

static void TestRounding()
{
    CHECK(RoundNearestEven(0.5) == 0);
    CHECK(RoundNearestEven(1.5) == 2);
    CHECK(RoundNearestEven(2.5) == 2);
    CHECK(RoundNearestEven(2.4) == 2);
    CHECK(RoundNearestEven(-0.5) == 0);
    CHECK(RoundNearestEven(-1.5) == -2);
    CHECK(RoundNearestEven(-2.6) == -3);
    CHECK(RangeRoundOf(1234.0f) == 1200.0f);
    CHECK(RangeRoundOf(1260.0f) == 1300.0f);
    CHECK(RangeRoundOf(4100.0f) == 4000.0f);
    CHECK(RangeRoundOf(4300.0f) == 4500.0f);
    CHECK(RangeRoundOf(13100.0f) == 14000.0f);
    CHECK(RangeRoundOf(975.0f) == 1000.0f);          // 19.5 steps: halves to even
    CHECK(RangeRoundOf(4.5f) == 0.0f);
    CHECK(RangeRoundOf(1025.0f) == 1000.0f);         // step 100 from 1001 on
    CHECK(RangeRoundOf(9001.0f) == 9000.0f);         // step 1000
    CHECK(RangeRoundOf(12500.0f) == 12000.0f);       // step 2000, 6.25 steps
}

static void TestTelegraphCap()
{
    float v = 99.0f;
    CHECK(TelegraphCapOf(0.5f, 0.25f, &v) && v == 0.25f);
    CHECK(TelegraphCapOf(-0.5f, 0.25f, &v) && v == -0.25f);
    v = 99.0f;
    CHECK(!TelegraphCapOf(0.2f, 0.25f, &v) && v == 99.0f);
    CHECK(!TelegraphCapOf(0.25f, 0.25f, &v));         // `jae skip`: equal is kept
    CHECK(!TelegraphCapOf(-0.25f, 0.25f, &v));
    CHECK(TelegraphCapOf(1.0f, 0.0f, &v) && v == 0.0f);   // snorkel stop
    CHECK(TelegraphCapOf(0.9f, 0.45f, &v) && v == 0.45f);
}

static void TestProbability()
{
    CHECK(Near(AtLeastOnceOf(2e-4f, 8.0f), 0.0015988811, 2e-7));
    CHECK(Near(AtLeastOnceOf(2e-4f, 1.0f), 2e-4, 1e-8));
    CHECK(Near(AtLeastOnceOf(0.5f, 2.0f), 0.75, 1e-12));
    CHECK(AtLeastOnceOf(0.0f, 1024.0f) == 0.0);
}

static void TestHourKey()
{
    CHECK(HourKeyOf(1940, 5, 31, 23) == ((2u << 24) | (5u << 16) | (31 * 24 + 23)));
    CHECK(HourKeyOf(1938, 1, 1, 0) == ((1u << 16) | 24));
    CHECK(HourKeyOf(1940, 6, 1, 0) - HourKeyOf(1940, 5, 31, 23) > 60000);   // the month boundary jump
    CHECK(HourKeyOf(1941, 3, 10, 14) - HourKeyOf(1941, 3, 10, 12) == 2);
    CHECK(MinuteOfDayOf(23, 59) == 1439);
    CHECK(MinuteOfDayOf(0, 0) == 0);
    CHECK(MinuteOfDayOf(12, 30) == 750);
}

static void TestPerSecondGate()
{
    float acc = 0.0f;
    int calls = 0;
    for (int i = 0; i < 4; i++)
        calls += PerSecondStep(&acc, 0.3f);
    CHECK(calls == 1 && acc == 0.0f);                // 0.3 x 4: one call at the 4th frame, reset to 0
    CHECK(!PerSecondStep(&acc, 0.5f));
    CHECK(PerSecondStep(&acc, 0.5f) && acc == 0.0f); // exactly 1.0 runs (not 1 > acc)
    CHECK(PerSecondStep(&acc, 2.5f) && acc == 0.0f); // the remainder is dropped
    calls = 0;
    acc = 0.0f;
    for (int j = 0; j < 600; j++)
        calls += PerSecondStep(&acc, 1.0f / 60.0f);
    CHECK(calls >= 9 && calls <= 10);                // about once per second at 60 fps (drift by the reset)
}

static void TestMarkers()
{
    int phase = 0, count = 0;
    void* list[12];
    int u[20];
    memset(list, 0, sizeof(list));
    // first pass after the scene load: unit 0 normal, 1 and 2 parked, 3 normal
    MarkerStep(&phase, &count, list, 0, &u[0], 100.0, 200.0, true);
    MarkerStep(&phase, &count, list, 1, &u[1], -10000000.0, 7000000.0, true);
    MarkerStep(&phase, &count, list, 2, &u[2], -10000000.0, 7000000.0, true);
    MarkerStep(&phase, &count, list, 3, &u[3], -10000000.0, 5.0, true);
    CHECK(phase == 1 && count == 2 && list[0] == &u[1] && list[1] == &u[2]);
    // second pass: done, nothing is added
    MarkerStep(&phase, &count, list, 0, &u[0], 100.0, 200.0, true);
    MarkerStep(&phase, &count, list, 1, &u[1], -10000000.0, 7000000.0, true);
    MarkerStep(&phase, &count, list, 4, &u[4], -10000000.0, 7000000.0, true);
    CHECK(phase == 2 && count == 2);
    // unit 0 never reaches the hook: H.sie registers the parked units again on every pass
    for (int fix = 0; fix < 2; fix++)
    {
        phase = 0; count = 0;
        for (int pass = 0; pass < 3; pass++)
        {
            MarkerStep(&phase, &count, list, 1, &u[1], -10000000.0, 7000000.0, fix != 0);
            MarkerStep(&phase, &count, list, 2, &u[2], -10000000.0, 7000000.0, fix != 0);
        }
        CHECK(phase == 0 && count == (fix ? 2 : 6));
    }
    // at most 12
    phase = 0; count = 0;
    for (int k = 0; k < 20; k++)
        MarkerStep(&phase, &count, list, k, &u[k], -10000000.0, 7000000.0, true);
    CHECK(count == 12 && list[11] == &u[11]);
}

static void TestNightFactor()
{
    const float lo = -0.2588f, hi = 0.0f;
    CHECK(NightFactorOf(0.1f, 0.5f, hi, lo) == 1.0f);
    CHECK(NightFactorOf(0.0f, 0.5f, hi, lo) == 1.0f);
    CHECK(Near(NightFactorOf(-0.1294f, 0.5f, hi, lo), 0.75, 1e-6));
    CHECK(Near(NightFactorOf(-0.2588f, 0.5f, hi, lo), 0.5, 1e-6));
    CHECK(NightFactorOf(-0.5f, 0.5f, hi, lo) == 0.5f);
    CHECK(NightFactorOf(-0.5f, 1.0f, hi, lo) == 1.0f);   // factor 1: no change
}

static void TestInRange()
{
    WeatherSnapshot s;
    memset(&s, 0x55, sizeof(s));
    CHECK(InRangeOf(false, 12.0f, 0.0f, 12.0f, 10.0f, 0.5f, 3, &s));
    CHECK(s.weather && s.fog == 3 && s.wind == 12.0f && s.windInt == 12 && s.badWeather == 1 && s.badWeatherWind == 1);
    CHECK(InRangeOf(false, 5.0f, 0.6f, 5.0f, 10.0f, 0.5f, 1, &s));
    CHECK(s.badWeather == 1 && s.badWeatherWind == 0 && s.rain == 0.6f && s.rainX2 == 1 && s.windInt == 5);
    CHECK(!InRangeOf(false, 10.0f, 0.5f, 12.5f, 10.0f, 0.5f, 0, &s));   // strictly greater
    CHECK(s.badWeather == 0 && s.badWeatherWind == 0 && s.windInt == 12);   // 12.5 rounds to even
    memset(&s, 0, sizeof(s));
    s.fog = 7;
    CHECK(InRangeOf(true, 20.0f, 0.0f, 3.0f, 10.0f, 0.5f, 2, &s));     // career call: the flags only
    CHECK(!s.weather && s.fog == 7 && s.badWeather == 1 && s.badWeatherWind == 1);
}

static void TestReset()
{
    static CommunityPatchState st;
    static unsigned char pdata[sizeof(CPLiveState)];     // (x86 0x2000; x64 0x2010, CPInterface.h)
    memset(&st, 0xab, sizeof(st));
    memset(pdata, 0xcd, sizeof(pdata));
    ResetSceneState(&st, pdata);
    const unsigned char* h = (const unsigned char*)&st.hsie;
    const unsigned char* t = (const unsigned char*)&st.stiebler;
    const unsigned char* k = (const unsigned char*)&st.stieblerKeep;
    bool ok = true;
    for (size_t i = 0; i < sizeof(st.hsie); i++) ok = ok && h[i] == 0;
    for (size_t j = 0; j < sizeof(st.stiebler); j++) ok = ok && t[j] == 0;
    for (size_t m = 0; m < sizeof(st.stieblerKeep); m++) ok = ok && k[m] == 0xab;
    CHECK(ok);
    ok = true;
    // 0x100 .. 0x1eff on x86 (x64: _sceneStart / _sceneEnd move with the pointers before them)
    const size_t lo = offsetof(CPLiveState, _sceneStart), hi = offsetof(CPLiveState, _sceneEnd);
    CHECK(sizeof(void*) != 4 || (lo == 0x100 && hi == 0x1f00));
    for (size_t p = 0; p < sizeof(pdata); p++)
        ok = ok && pdata[p] == (p >= lo && p < hi ? 0 : 0xcd);
    CHECK(ok);
}

static void TestLayout()
{
    CHECK(sizeof(HsieSaved) == 0xe4);
    CHECK(offsetof(HsieSaved, nullGrid) == 0x02);
    CHECK(offsetof(HsieSaved, o2RenewableDeficit) == 0x3c);
    CHECK(offsetof(HsieSaved, uTankerLastDockDay) == 0x40);
    CHECK(offsetof(HsieSaved, bduPendingReply) == 0x44);
    CHECK(offsetof(HsieSaved, bduLastTonnage) == 0x48);
    CHECK(offsetof(HsieSaved, wolfpackEpisode) == 0x58);
    CHECK(offsetof(HsieSaved, wolfpackLastEpisodeDay) == 0x64);
}

int main()
{
    TestDayNumber();
    TestRandom();
    TestRounding();
    TestTelegraphCap();
    TestProbability();
    TestHourKey();
    TestPerSecondGate();
    TestMarkers();
    TestNightFactor();
    TestInRange();
    TestReset();
    TestLayout();
    if (g_failures)
        printf("%d failure(s)\n", g_failures);
    else
        printf("all tests passed\n");
    return g_failures ? 1 : 0;
}
