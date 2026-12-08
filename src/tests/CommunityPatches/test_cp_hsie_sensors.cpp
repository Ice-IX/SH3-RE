// Unit tests for CommunityPatches/CPHsieSensorsCalc.cpp (WP5: the pure parts of H.sie V16B1's sensors /
// weapons / dive features), built with the original toolchain and CP_ENABLED.  The expected numbers are
// those of the patch analysis (docs/community-patches/INVENTORY.md "H.sie A" / "H.sie C"; the caves were
// disassembled again for WP5, docs/community-patches/WP5.md).
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPHsieCore.h"
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPHsieSensors.h"

using namespace cp::hsie;

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_failures++; } } while (0)

static bool Near(double a, double b, double eps) { return fabs(a - b) <= eps; }

static void TestTables()
{
    CHECK(PeriscopeDepthOf(0) == 12.0f && PeriscopeDepthOf(1) == 13.0f && PeriscopeDepthOf(2) == 13.6f);
    CHECK(PeriscopeDepthOf(3) == 16.0f && PeriscopeDepthOf(7) == 16.0f && PeriscopeDepthOf(-1) == 12.0f);
    CHECK(HydrophoneDepthOf(0) == 7.7f && HydrophoneDepthOf(1) == 9.0f && HydrophoneDepthOf(2) == 9.5f);
    CHECK(HydrophoneDepthOf(3) == 8.5f);
}

static void TestRanges()
{
    // WP: the TDC range is RangeRoundOf (tested in test_cp_core); WO: the short report
    CHECK(WatchOfficerRangeOf(12, false, true) == 1200.0f);
    CHECK(WatchOfficerRangeOf(43, false, true) == 4500.0f);
    CHECK(WatchOfficerRangeOf(131, false, true) == 14000.0f);
    CHECK(WatchOfficerRangeOf(45, true, false) == 0.0f);           // H.sie: 4.5 km rounded with the 50 m step
    CHECK(WatchOfficerRangeOf(249, true, false) == 0.0f);          // 24.9 km: still 0
    CHECK(WatchOfficerRangeOf(250, true, false) == 50.0f);         // 250 x 0.1f = 25.00000037 > 25: 50, as GWX's cave (not the tie)
    CHECK(WatchOfficerRangeOf(750, true, false) == 100.0f);
    CHECK(WatchOfficerRangeOf(1250, true, false) == 150.0f);       // 125.0000019 / 50 > 2.5
    CHECK(Near(WatchOfficerRangeOf(45, true, true), 4.5, 1e-6));   // fixed: 4500 m -> 4500 -> 4.5 km
    CHECK(Near(WatchOfficerRangeOf(123, true, true), 12.0, 1e-6)); // 12300 m -> 12000 (step 2000)
    CHECK(Near(WatchOfficerRangeOf(12, true, true), 1.2, 1e-6));
}

static void TestRadar()
{
    CHECK(!RadarClearMannedOf(10.0f, 1));      // Type VII at 10 m: kept
    CHECK(RadarClearMannedOf(14.0f, 1));       // 14 m: cleared
    CHECK(RadarClearMannedOf(13.0f, 1));       // equal: cleared (`jb keep`)
    CHECK(!RadarClearMannedOf(15.9f, 3));      // XXI 16 m
}

static void TestHydrophone()
{
    int count = 0, deaf = 0;
    HydrophoneStepOf(5.0f, 1, false, 0.0f, &count, &deaf);         // shallow: noisy
    CHECK(count == 0 && deaf == 1);
    for (int k = 1; k <= 9; k++) {
        HydrophoneStepOf(30.0f, 1, false, 0.5f, &count, &deaf);    // deep, quiet (electric motors)
        CHECK(count == k && deaf == 1);
    }
    HydrophoneStepOf(30.0f, 1, false, 0.5f, &count, &deaf);        // the 10th quiet second
    CHECK(count == 10 && deaf == 0);
    HydrophoneStepOf(30.0f, 1, false, 0.5f, &count, &deaf);
    CHECK(count == 10 && deaf == 0);
    HydrophoneStepOf(30.0f, 1, true, 0.5f, &count, &deaf);         // diesels turning
    CHECK(count == 0 && deaf == 1);
    HydrophoneStepOf(30.0f, 1, true, 0.005f, &count, &deaf);       // diesel room but stopped: quiet
    CHECK(count == 1 && deaf == 1);
    HydrophoneStepOf(9.0f, 1, false, 0.0f, &count, &deaf);         // at the class depth: noisy
    CHECK(count == 0 && deaf == 1);
}

static void TestDiesel()
{
    DieselParams p = { 2e-4f, 1e-6f, { 1.0f, 4.0f, 8.0f }, { 200.0f, 20.0f, 10.0f } };
    int dam, dest;
    DieselCountOf(0.0f, 0.0f, &dam, &dest);
    CHECK(dam == 0 && dest == 0);
    DieselCountOf(0.3f, 1.0f, &dam, &dest);
    CHECK(dam == 1 && dest == 1);
    DieselCountOf(0.3f, 0.5f, &dam, &dest);
    CHECK(dam == 2 && dest == 0);
    CHECK(Near(DieselProbabilityOf(1.0f, 0, p), 2e-4, 1e-10));
    CHECK(DieselProbabilityOf(0.9f, 0, p) < 1e-6);                 // 0.9^200 = 7e-10: below the threshold
    CHECK(Near(DieselProbabilityOf(1.0f, 1, p), 8e-4, 1e-10));
    CHECK(Near(DieselProbabilityOf(0.9f, 2, p), pow(0.9, 10.0) * 8 * 2e-4, 1e-9));
    CHECK(DieselPerRealSecondOf(2e-4, 1.0f) == 2e-4);
    CHECK(Near(DieselPerRealSecondOf(2e-4, 8.0f), 1.0 - pow(1.0 - 2e-4, 8.0), 1e-9));
    // the engine choice
    CHECK(DieselEngineOf(0.0f, 1.0f, 1, false) == 0);              // e1 destroyed: e0
    CHECK(DieselEngineOf(1.0f, 0.2f, 1, false) == 1);              // e0 destroyed: e1
    CHECK(DieselTieOf(0.0f, 0.0f, 0) && !DieselTieOf(0.0f, 1.0f, 1) && !DieselTieOf(0.1f, 0.2f, 0));
    CHECK(DieselEngineOf(0.0f, 0.0f, 0, true) == 0 && DieselEngineOf(0.0f, 0.0f, 0, false) == 1);
    CHECK(DieselEngineOf(0.4f, 0.2f, 0, false) == 0);              // the more damaged one
    CHECK(DieselEngineOf(0.1f, 0.2f, 0, false) == 1);
    CHECK(DieselDamageOf(0.5f, 0.3f) == 0.8f);
    CHECK(DieselDamageOf(0.8f, 0.5f) == 1.0f);
}

static void TestDive()
{
    CHECK(CrashDiveEndOf(0, 1) && !CrashDiveEndOf(1, 0) && !CrashDiveEndOf(0, 0) && !CrashDiveEndOf(1, 1));
    // fog warning: Type VII (13 m)
    CHECK(FogWarningOf(3, 0, 5.0f, 1) == 4818);
    CHECK(FogWarningOf(2, 3, 5.0f, 1) == 4814);
    CHECK(FogWarningOf(3, 0, 30.0f, 1) == 0);                      // deep: nothing
    CHECK(FogWarningOf(3, 3, 5.0f, 1) == 0 && FogWarningOf(1, 2, 5.0f, 1) == 0);
    CHECK(FogWarningOf(3, 0, 14.9f, 1) == 4818 && FogWarningOf(3, 0, 15.0f, 1) == 0);
    float c = 0;
    CHECK(TCCapOf(32.0f, 16.0f, &c) && c == 16.0f);
    CHECK(!TCCapOf(16.0f, 16.0f, &c) && !TCCapOf(8.0f, 16.0f, &c));
    // periscopes at 12 m, Type VII
    bool vib, low;
    PeriscopesOf(12.0f, 1, 4.0f, 4.5f, 7.0f, &vib, &low);
    CHECK(!vib && !low);
    PeriscopesOf(12.0f, 1, -4.5f, 4.5f, 7.0f, &vib, &low);         // astern: |speed|
    CHECK(vib && !low);
    PeriscopesOf(12.0f, 1, 7.0f, 4.5f, 7.0f, &vib, &low);
    CHECK(vib && low);
    PeriscopesOf(8.0f, 1, 9.0f, 4.5f, 7.0f, &vib, &low);           // 8 + 4 < 13: not at periscope depth
    CHECK(!vib && !low);
    PeriscopesOf(9.0f, 1, 9.0f, 4.5f, 7.0f, &vib, &low);           // 9 + 4 = 13
    CHECK(vib && low);
    // snorkelling
    unsigned n = 0;
    for (int k = 1; k < 20; k++)
        CHECK(!SnorkelStepOf(true, 12.0f, &n, 20));
    CHECK(SnorkelStepOf(true, 12.0f, &n, 20) && n == 20);
    CHECK(SnorkelStepOf(true, 12.0f, &n, 20) && n == 21);
    CHECK(!SnorkelStepOf(true, 9.0f, &n, 20) && n == 0);
    CHECK(!SnorkelStepOf(false, 12.0f, &n, 20) && n == 0);
    CHECK(SnorkelCapOf(5.0f, 10.0f, 15.0f) == 0.45f);
    CHECK(SnorkelCapOf(10.0f, 10.0f, 15.0f) == 0.45f);
    CHECK(SnorkelCapOf(12.0f, 10.0f, 15.0f) == 0.25f);
    CHECK(SnorkelCapOf(16.0f, 10.0f, 15.0f) == 0.0f);
}

static void TestDud()
{
    const float imp[3] = { 0.25f, 0.10f, 0.03f }, mag[3] = { 0.15f, 0.10f, 0.02f };
    CHECK(DudProbabilityOf(2.0f, 10.0f, 0, 600, imp, mag) == 0.98f);              // shallower than wind/4
    CHECK(Near(DudProbabilityOf(3.0f, 10.0f, 0, 600, imp, mag), 0.98 - (0.98 - 0.10) * 0.5 / 1.5, 1e-6));
    CHECK(DudProbabilityOf(5.0f, 10.0f, 0, 600, imp, mag) == 0.10f);              // deeper than 0.4 wind
    CHECK(DudProbabilityOf(5.0f, 10.0f, 0, 100, imp, mag) == 0.25f);              // before 15 Jun 1940
    CHECK(DudProbabilityOf(5.0f, 10.0f, 0, 1245, imp, mag) == 0.03f);             // from 15 Jun 1942
    CHECK(DudProbabilityOf(5.0f, 10.0f, 1, 524, imp, mag) == 0.15f);              // magnetic
    CHECK(DudProbabilityOf(5.0f, 10.0f, 1, 525, imp, mag) == 0.10f);
    CHECK(DudProbabilityOf(5.0f, 10.0f, 1, 2000, imp, mag) == 0.02f);
    CHECK(DudProbabilityOf(2.5f, 10.0f, 1, 2000, imp, mag) == 0.98f);             // exactly wind/4: the blend's start
}

static unsigned g_rng;
static int g_rngCalls;
static unsigned FakeRng() { ++g_rngCalls; return g_rng; }

static void TestReload()
{
    // internal reload messages, every pair of 0/1/2
    int expect[3][3] = {   // [now][prev]
        { 0, 0, 0 }, { 0, 0, 4826 }, { 4827, 4827, 0 } };
    for (int a = 0; a < 3; a++)
        for (int b = 0; b < 3; b++)
            CHECK(InternalReloadMessageOf(a, b) == expect[a][b]);
    // external reload state machine
    int S = 0, D = 0, W = 0;
    ExtReloadOut o;
    g_rngCalls = 0;
    o = ExtReloadStepOf(&S, 0, &D, &W, 1.0f, FakeRng);
    CHECK(S == 0 && o.msg == 0 && !o.cap);
    o = ExtReloadStepOf(&S, 3, &D, &W, 1.0f, FakeRng);
    CHECK(S == 3 && o.msg == 4821 && !o.cap);
    o = ExtReloadStepOf(&S, 0, &D, &W, 1.0f, FakeRng);
    CHECK(S == 0 && o.msg == 0);                                   // weather fine again: silently
    o = ExtReloadStepOf(&S, 1, &D, &W, 1.0f, FakeRng);
    CHECK(S == 1 && o.msg == 4819 && !o.cap);
    o = ExtReloadStepOf(&S, 1, &D, &W, 1.0f, FakeRng);
    CHECK(S == 1 && o.msg == 0 && o.cap);
    o = ExtReloadStepOf(&S, 3, &D, &W, 1.0f, FakeRng);
    CHECK(S == 3 && o.msg == 4821 && o.cap);
    o = ExtReloadStepOf(&S, 1, &D, &W, 1.0f, FakeRng);
    CHECK(S == 1 && o.msg == 4819);
    o = ExtReloadStepOf(&S, 0, &D, &W, 1.0f, FakeRng);
    CHECK(S == 0 && o.msg == 4820 && o.cap);
    CHECK(g_rngCalls == 0);
    // the dive alarm: wait = (rnd & 0x1ff) + 270, counted down by the TC each second
    S = 1;
    D = 1;
    g_rng = 0xfffffe00u;                                           // & 0x1ff = 0
    o = ExtReloadStepOf(&S, 1, &D, &W, 1.0f, FakeRng);
    CHECK(S == 2 && D == 0 && W == 270 && o.msg == 4822 && o.value == 5.5f && g_rngCalls == 1);
    int steps = 0;
    do {
        o = ExtReloadStepOf(&S, 1, &D, &W, 8.0f, FakeRng);
        CHECK(o.cap);
        ++steps;
    } while (S == 2 && steps < 100);
    CHECK(steps == 34 && S == 0 && W == 0 && o.msg == 4824);
    g_rng = 0x1ff;
    S = 1;
    D = 1;
    ExtReloadStepOf(&S, 0, &D, &W, 1.0f, FakeRng);                 // E == 0 wins over the request
    CHECK(S == 0 && D == 1);
    S = 1;
    ExtReloadStepOf(&S, 1, &D, &W, 1.0f, FakeRng);
    CHECK(S == 2 && W == 781);
    W = 3;
    o = ExtReloadStepOf(&S, 1, &D, &W, 2.5f, FakeRng);             // 0.5 -> 0 (halves to even): done
    CHECK(S == 0 && o.msg == 4824);
    W = 4;
    S = 2;
    ExtReloadStepOf(&S, 1, &D, &W, 2.5f, FakeRng);                 // 1.5 -> 2
    CHECK(S == 2 && W == 2);
    // the command lockout
    bool rep;
    D = 0;
    CHECK(!DiveLockoutOf(0, 0xa4, &D, &rep) && !rep);
    CHECK(DiveLockoutOf(1, 0xa4, &D, &rep) && !rep && D == 0);
    CHECK(DiveLockoutOf(1, 0x400ad, &D, &rep) && D == 1 && !rep);  // a voice crash dive: alarm request
    D = 0;
    CHECK(DiveLockoutOf(2, 0xad, &D, &rep) && D == 0 && rep);
    CHECK(DiveLockoutOf(2, 0xa2, &D, &rep) && rep);
    CHECK(DiveLockoutOf(1, 0xa6, &D, &rep) && DiveLockoutOf(1, 0xa7, &D, &rep));
    CHECK(!DiveLockoutOf(1, 0xa5, &D, &rep) && !DiveLockoutOf(3, 0xa4, &D, &rep));
    float m1 = DiveWaitMinutesOf(270), m0 = DiveWaitMinutesOf(0);   // (stored first: the x87 results
    CHECK(m1 == 5.5f);                                              // compared in one expression failed)
    CHECK(m0 == 1.0f);
}

// a fake CTDC: +0x2c tube system, +0x30 mask; tube system +0xac tubes, +0xb0 count; STube 0x38;
// torpedo +0xe8 -> object, byte +0x24
static void TestPistol()
{
    static char tdc[0x40], ts[0xb4], tubes[6 * 0x38], torp[6][0xec], wire[6][0x28];
    memset(tdc, 0, sizeof(tdc));
    *(char**)(tdc + 0x2c) = ts;
    *(unsigned*)(tdc + 0x30) = 5;                                  // tubes 0 and 2
    *(char**)(ts + 0xac) = tubes;
    *(int*)(ts + 0xb0) = 6;
    for (int t = 0; t < 6; t++) {
        *(char**)(tubes + t * 0x38) = t == 4 ? 0 : torp[t];        // tube 4 empty
        *(char**)(torp[t] + 0xe8) = wire[t];
        wire[t][0x24] = 0;
    }
    PistolAllSelectedTubesOf(tdc, 1);
    CHECK(wire[0][0x24] == 1 && wire[1][0x24] == 0 && wire[2][0x24] == 1 && wire[3][0x24] == 0);
    *(unsigned*)(tdc + 0x30) = 0x3f;
    PistolAllSelectedTubesOf(tdc, 0);
    CHECK(wire[0][0x24] == 0 && wire[2][0x24] == 0);
    PistolAllSelectedTubesOf(tdc, 1);
    CHECK(wire[0][0x24] == 1 && wire[1][0x24] == 1 && wire[3][0x24] == 1 && wire[5][0x24] == 1);
    *(int*)(ts + 0xb0) = 4;                                        // a 4-tube boat: tubes 4/5 untouched
    wire[5][0x24] = 0;
    PistolAllSelectedTubesOf(tdc, 1);
    CHECK(wire[5][0x24] == 0);
    PistolAllSelectedTubesOf(0, 1);                                // no TDC: nothing
}

int main()
{
    TestTables();
    TestRanges();
    TestRadar();
    TestHydrophone();
    TestDiesel();
    TestDive();
    TestDud();
    TestReload();
    TestPistol();
    if (g_failures)
        printf("%d failure(s)\n", g_failures);
    else
        printf("all tests passed\n");
    return g_failures ? 1 : 0;
}
