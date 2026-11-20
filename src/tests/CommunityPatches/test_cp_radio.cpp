// Unit tests for CommunityPatches/CPHsieRadioCalc.cpp and CPWolfpackCalc.cpp (WP6: H.sie's BdU messages with
// Stiebler's variant, the wolfpack state machine), built with the original toolchain and CP_ENABLED.  The
// expected values follow the patch analysis (docs/community-patches/INVENTORY.md "H.sie B") and the caves of
// GWX's sh3.exe (0x634192, 0x633a3d-0x633f04); the random numbers are scripted.
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPHsieRadio.h"

using namespace cp;

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_failures++; } } while (0)

// ---- the scripted generator: raw values and Random(n) values in call order; calls beyond the script fail
struct Script {
    const unsigned* raw; int nRaw, iRaw;
    const unsigned* below; int nBelow, iBelow;
    int lastN;
    bool overrun;
};
static unsigned Raw(void* c)
{
    Script* s = (Script*)c;
    if (s->iRaw >= s->nRaw) { s->overrun = true; return 1; }
    return s->raw[s->iRaw++];
}
static unsigned Below(void* c, int n)
{
    Script* s = (Script*)c;
    s->lastN = n;
    if (s->iBelow >= s->nBelow) { s->overrun = true; return 0; }
    unsigned v = s->below[s->iBelow++];
    return v < (unsigned)n ? v : (unsigned)n - 1;
}
static Script MakeScript(const unsigned* raw, int nRaw, const unsigned* below, int nBelow)
{
    Script s = { raw, nRaw, 0, below, nBelow, 0, 0, false };
    return s;
}
// all scripted values used, no more
static bool Used(const Script& s) { return !s.overrun && s.iRaw == s.nRaw && s.iBelow == s.nBelow; }

// ======================================================================================== BdU messages
static radio::BdUInput In(int id, int neutral, int allied, int axis, bool hull, bool fuel, bool stiebler)
{
    radio::BdUInput in = { id, neutral, allied, axis, hull, fuel, stiebler, 4834 };
    return in;
}
static int Reply(const radio::BdUInput& in, int* last, const unsigned* raw, int n, bool* used)
{
    Script s = MakeScript(raw, n, 0, 0);
    RadioRng rng = { Raw, Below, &s };
    int r = radio::BdUReplyOf(in, last, rng);
    *used = Used(s);
    return r;
}
#define N(a) (int)(sizeof(a) / sizeof(a[0]))

static void TestCategory()
{
    CHECK(radio::BdUCategoryOf(-5) == 0);
    CHECK(radio::BdUCategoryOf(999) == 0);
    CHECK(radio::BdUCategoryOf(1000) == 1);
    CHECK(radio::BdUCategoryOf(19999) == 1);
    CHECK(radio::BdUCategoryOf(20000) == 2);
    CHECK(radio::BdUCategoryOf(39999) == 2);
    CHECK(radio::BdUCategoryOf(40000) == 3);
    CHECK(radio::BdUCategoryOf(99999) == 5);
    CHECK(radio::BdUCategoryOf(100000) == 6);
    CHECK(radio::BdUCategoryOf(1000000) == 6);
}

static void TestBdU()
{
    bool used;
    int last;
    // other answers unchanged, no random call
    { last = 7; CHECK(Reply(In(0x1067, 0, 5000, 0, false, false, false), &last, 0, 0, &used) == 0x1067 && used && last == 7); }
    // transmission error (1/16): the memory is not updated
    { unsigned r[] = { 32 }; last = 7; CHECK(Reply(In(0x1066, 0, 5000, 0, false, false, false), &last, r, N(r), &used) == 4836 && used && last == 7); }
    // a new category (H.sie): 25000 t from 0 -> 4838, remembered
    { unsigned r[] = { 1 }; last = 0; CHECK(Reply(In(0x1066, 0, 25000, 0, false, false, false), &last, r, N(r), &used) == 4838 && used && last == 25000); }
    // net tonnage = allied - neutral - axis: 110000 - 5000 - 5000 = 100000 (cat 6) from 50000 (cat 3)
    { unsigned r[] = { 1 }; last = 50000; CHECK(Reply(In(0x1066, 5000, 110000, 5000, false, false, false), &last, r, N(r), &used) == 4842 && used); }
    // the same category, delta bands (H.sie: 1/8 plain acknowledgement first)
    { unsigned r[] = { 1, 1, 1 }; last = 1000; CHECK(Reply(In(0x1066, 0, 16000, 0, false, false, false), &last, r, N(r), &used) == 4844 && used); }
    { unsigned r[] = { 1, 1, 0 }; last = 1001; CHECK(Reply(In(0x1066, 0, 16000, 0, false, false, false), &last, r, N(r), &used) == 4845 && used); }
    { unsigned r[] = { 1, 1, 1 }; last = 6000; CHECK(Reply(In(0x1066, 0, 16000, 0, false, false, false), &last, r, N(r), &used) == 4846 && used); }
    { unsigned r[] = { 1, 1, 3 }; last = 6000; CHECK(Reply(In(0x1066, 0, 11000, 0, false, false, false), &last, r, N(r), &used) == 4850 && used); }       // 5000
    { unsigned r[] = { 1, 1, 3, 3 }; last = 6001; CHECK(Reply(In(0x1066, 0, 11000, 0, false, false, false), &last, r, N(r), &used) == 4850 && used); }    // 4999: 3/4 band
    { unsigned r[] = { 1, 1, 0, 3 }; last = 6001; CHECK(Reply(In(0x1066, 0, 11000, 0, false, false, false), &last, r, N(r), &used) == 4854 && used); }   // 4999: 1/4 ack
    { unsigned r[] = { 1, 1, 2, 1 }; last = 6000; CHECK(Reply(In(0x1066, 0, 8000, 0, false, false, false), &last, r, N(r), &used) == 4848 && used); }    // 2000
    { unsigned r[] = { 1, 1, 6 }; last = 6001; CHECK(Reply(In(0x1066, 0, 8000, 0, false, false, false), &last, r, N(r), &used) == 4857 && used); }       // 1999: ack
    { unsigned r[] = { 1, 8, 2 }; last = 1000; CHECK(Reply(In(0x1066, 0, 16000, 0, false, false, false), &last, r, N(r), &used) == 4853 && used); }      // & 7 == 0: ack
    // Stiebler: the ack shortcut is 1/4, the 2000..4999 band 1/2, the memory is reset to 0
    { unsigned r[] = { 1, 4, 2 }; last = 1000; CHECK(Reply(In(0x1066, 0, 16000, 0, false, false, true), &last, r, N(r), &used) == 4853 && used && last == 0); }
    { unsigned r[] = { 1, 1, 1, 5 }; last = 6000; CHECK(Reply(In(0x1066, 0, 8000, 0, false, false, true), &last, r, N(r), &used) == 4856 && used); }
    { unsigned r[] = { 1, 1, 2, 3 }; last = 6000; CHECK(Reply(In(0x1066, 0, 8000, 0, false, false, true), &last, r, N(r), &used) == 4850 && used); }
    // Stiebler: with the memory 0 every answer at >= 20000 t congratulates
    { unsigned r[] = { 1 }; last = 0; CHECK(Reply(In(0x1066, 0, 45000, 0, false, false, true), &last, r, N(r), &used) == 4839 && used && last == 0); }
    // damage / fuel (1/2): H.sie 4837; Stiebler 4837 for fuel only, the hull message otherwise
    { unsigned r[] = { 1, 0 }; last = 0; CHECK(Reply(In(0x1066, 0, 500, 0, true, false, false), &last, r, N(r), &used) == 4837 && used); }
    { unsigned r[] = { 1, 0 }; last = 0; CHECK(Reply(In(0x1066, 0, 500, 0, false, true, true), &last, r, N(r), &used) == 4837 && used); }
    { unsigned r[] = { 1, 0 }; last = 0; CHECK(Reply(In(0x1066, 0, 500, 0, true, false, true), &last, r, N(r), &used) == 4834 && used); }
    { unsigned r[] = { 1, 2 }; last = 0; CHECK(Reply(In(0x1066, 0, 500, 0, true, true, true), &last, r, N(r), &used) == 4834 && used); }
    { radio::BdUInput in = In(0x1066, 0, 500, 0, true, false, true); in.hullMessageId = 4900;
      unsigned r[] = { 1, 0 }; last = 0; CHECK(Reply(in, &last, r, N(r), &used) == 4900 && used); }
    // damaged, the roll fails, no tonnage: acknowledgement (no "be more aggressive")
    { unsigned r[] = { 1, 1, 7 }; last = 0; CHECK(Reply(In(0x1066, 0, 0, 0, true, false, false), &last, r, N(r), &used) == 4858 && used); }
    // only sink hostile ships
    { unsigned r[] = { 1 }; last = 0; CHECK(Reply(In(0x1065, 500, 0, 0, false, false, false), &last, r, N(r), &used) == 4835 && used && last == -500); }
    // negative delta, positive tonnage: aggressive roll with the category's mask
    { unsigned r[] = { 1, 32, 2 }; last = 70000; CHECK(Reply(In(0x1066, 0, 60000, 0, false, false, false), &last, r, N(r), &used) == 4861 && used); }  // cat 4: mask 31
    { unsigned r[] = { 1, 8, 1 }; last = 70000; CHECK(Reply(In(0x1066, 0, 60000, 0, false, false, false), &last, r, N(r), &used) == 4852 && used); }   // 8 & 31 != 0: ack
    { unsigned r[] = { 1, 2, 3 }; last = 0; CHECK(Reply(In(0x1066, 0, 0, 0, false, false, false), &last, r, N(r), &used) == 4862 && used); }           // cat 0: mask 1
}

// ======================================================================================== wolfpack
static void TestWolfpackTables()
{
    using namespace wolfpack;
    int xN = -3000000, zN = 6000000;    // North Atlantic
    CHECK(AvailablePercentOf(0, xN, zN, 1300) == 0);
    CHECK(AvailablePercentOf(-1, xN, zN, 1300) == 0);
    CHECK(AvailablePercentOf(1, xN, zN, 589) == 0);
    CHECK(AvailablePercentOf(1, xN, zN, 590) == 40);
    CHECK(AvailablePercentOf(1, xN, zN, 1274) == 40);
    CHECK(AvailablePercentOf(1, xN, zN, 1275) == 80);
    CHECK(AvailablePercentOf(1, xN, zN, 1559) == 80);
    CHECK(AvailablePercentOf(1, xN, zN, 1560) == 40);
    CHECK(AvailablePercentOf(1, xN, zN, 1709) == 40);
    CHECK(AvailablePercentOf(1, xN, zN, 1710) == 0);
    CHECK(AvailablePercentOf(1, xN, 4000000, 1300) == 40);      // mid Atlantic
    CHECK(AvailablePercentOf(1, xN, 4000000, 600) == 20);
    CHECK(AvailablePercentOf(1, xN, 2000000, 1300) == 0);       // south of both
    CHECK(AvailablePercentOf(1, -1400000, 5000000, 1300) == 80);  // edges included
    CHECK(AvailablePercentOf(1, -6000000, 8000000, 1300) == 80);
    CHECK(AvailablePercentOf(1, -1399999, 6000000, 1300) == 0);
    CHECK(AvailablePercentOf(1, xN, 8000001, 1300) == 0);
    CHECK(AvailablePercentOf(1, xN, 3200000, 1300) == 40);
    CHECK(AvailablePercentOf(1, xN, 3199999, 1300) == 0);
    CHECK(PackFailPercentOf(1454) == 5 && PackFailPercentOf(1455) == 40);
    CHECK(PackFailPercentOf(1604) == 40 && PackFailPercentOf(1605) == 80);
    CHECK(AbortPercentOf(9, 181) == 2);
    CHECK(AbortPercentOf(10, 182) == 23);
    CHECK(AbortPercentOf(13, 301) == 44);
    CHECK(AbortPercentOf(15, 721) == 85);
    CHECK(AbortPercentOf(0, 2000) == 82);
    float b[4];
    PackBearingsOf(100.0f, b);
    CHECK(b[0] == 112.0f && b[1] == 88.0f && b[2] == 137.0f && b[3] == 63.0f);
    double x, z;
    PlaceOneOf(0.0f, 25000.0f, 10.0, 20.0, &x, &z);
    CHECK(fabs(x - 10.0) < 1e-6 && fabs(z - 25020.0) < 1e-6);
    PlaceOneOf(90.0f, 25000.0f, 0.0, 0.0, &x, &z);
    CHECK(fabs(x - 25000.0) < 0.01 && fabs(z) < 0.5);
}

static int g_placed, g_placeCalls;
static int Place(void*) { g_placeCalls++; return g_placed; }

static wolfpack::StepInput Base()
{
    wolfpack::StepInput in;
    memset(&in, 0, sizeof(in));
    in.convoySpeed = 8.0f;
    in.maxConvoySpeed = 13.0f;
    in.day = 1300;
    in.gap = 60;
    in.wind = 5;
    in.fog = 0;
    in.sunUp = true;
    in.packUnits = 4;
    in.playerX = -3000000;
    in.playerZ = 6000000;
    in.lessReports = true;
    in.fixForcedLaunch = true;
    in.placePack = Place;
    return in;
}
static int Step(int* ep, int* day, const wolfpack::StepInput& in, const unsigned* below, int n, Script* out)
{
    Script s = MakeScript(0, 0, below, n);
    RadioRng rng = { Raw, Below, &s };
    g_placeCalls = 0;
    int r = wolfpack::StepOf(ep, day, in, rng);
    *out = s;
    return r;
}

static void TestWolfpackStep()
{
    Script s;
    int ep, day;
    // convoy too fast: no pack, no reset
    { wolfpack::StepInput in = Base(); in.convoySpeed = 13.5f; unsigned b[] = { 2 }; ep = 0x203; day = 100;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4865 && Used(s) && ep == 0x203 && day == 100); }
    { wolfpack::StepInput in = Base(); in.convoySpeed = 13.0f; unsigned b[] = { 99, 0 }; ep = 0x203; day = 100;   // 13.0 is not too fast
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4871 && Used(s) && ep == 0x204); }
    // the 3-day cooldown
    { wolfpack::StepInput in = Base(); unsigned b[] = { 3 }; ep = 0; day = 1298;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4866 && Used(s) && ep == 0 && day == 1298); }
    // a new episode, no pack available (no units: no Chance roll): reset restarts the cooldown
    { wolfpack::StepInput in = Base(); in.packUnits = 0; unsigned b[] = { 1 }; ep = 0; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4864 && Used(s) && ep == 0 && day == 1300); }
    // available roll fails (80 %)
    { wolfpack::StepInput in = Base(); unsigned b[] = { 80, 0 }; ep = 0; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4863 && Used(s) && ep == 0 && day == 1300); }
    // a new episode: Chance(80), required Random(11) + 2, PackFails Chance(5), abort Chance(2), first report
    { wolfpack::StepInput in = Base(); unsigned b[] = { 10, 3, 50, 50, 1 }; ep = 0; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4868 && Used(s) && ep == 0x501 && day == 0); }
    // required: Random(23) + 2 (up to 24) without, Random(11) + 2 (up to 12) with WolfpackLessReports (the
    // script's 30 is clamped to n - 1); PackFails Chance(5) at day 1300 sets the fail bit
    { wolfpack::StepInput in = Base(); in.lessReports = false; unsigned b[] = { 10, 30, 4, 50, 0 }; ep = 0; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4867 && Used(s) && ep == ((24 << 8) | 0x10001)); }
    { wolfpack::StepInput in = Base(); unsigned b[] = { 10, 30, 50, 50, 0 }; ep = 0; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4867 && Used(s) && ep == ((12 << 8) | 1)); }
    // a stale episode (gap >= 24 h) restarts
    { wolfpack::StepInput in = Base(); in.gap = 1440; in.fixFirstReportAbort = true; unsigned b[] = { 10, 0, 50, 50, 0 }; ep = 0x305; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4867 && Used(s) && ep == 0x201); }
    // H.sie: the gap counts at the episode's first report (82 % abort), the fix leaves only the wind terms
    { wolfpack::StepInput in = Base(); in.gap = 2000; unsigned b[] = { 10, 3, 50, 50, 2 }; ep = 0; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4887 && Used(s) && ep == 0 && day == 1300); }
    { wolfpack::StepInput in = Base(); in.gap = 2000; in.fixFirstReportAbort = true; unsigned b[] = { 10, 3, 50, 50, 2 }; ep = 0; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4869 && Used(s) && ep == 0x501); }
    // shadowing continues: abort chance with the gap of a continuing episode, then "continue" (Random(10))
    { wolfpack::StepInput in = Base(); in.gap = 200; unsigned b[] = { 22, 9 }; ep = 0x502; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4880 && Used(s) && ep == 0x503); }
    { wolfpack::StepInput in = Base(); in.gap = 200; in.fixFirstReportAbort = true; unsigned b[] = { 21, 0 }; ep = 0x502; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4885 && Used(s) && ep == 0 && day == 1300); }   // 22 %: aborted
    // enough reports, night and fog < 3: the pack is placed
    { wolfpack::StepInput in = Base(); in.sunUp = false; g_placed = 3; unsigned b[] = { 1 }; ep = 0x504; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4882 && Used(s) && g_placeCalls == 1 && ep == 0 && day == 1300); }
    { wolfpack::StepInput in = Base(); in.sunUp = false; g_placed = 0; unsigned b[] = { 1 }; ep = 0x504; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4886 && Used(s) && g_placeCalls == 1); }
    // daylight or fog: no attack yet
    { wolfpack::StepInput in = Base(); unsigned b[] = { 99, 3 }; ep = 0x504; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4874 && Used(s) && g_placeCalls == 0 && ep == 0x505); }
    { wolfpack::StepInput in = Base(); in.sunUp = false; in.fog = 3; unsigned b[] = { 99, 3 }; ep = 0x504; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4874 && Used(s) && g_placeCalls == 0); }
    // the pack loses contact (bit 16)
    { wolfpack::StepInput in = Base(); in.sunUp = false; unsigned b[] = { 3 }; ep = 0x10504; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4892 && Used(s) && g_placeCalls == 0 && ep == 0 && day == 1300); }
    // 50 reports: forced launch with the fix; H.sie never launches it
    { wolfpack::StepInput in = Base(); g_placed = 1; unsigned b[] = { 0 }; ep = 0x0f31; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4881 && Used(s) && g_placeCalls == 1 && ep == 0); }
    { wolfpack::StepInput in = Base(); in.fixForcedLaunch = false; unsigned b[] = { 99, 0 }; ep = 0x0f31; day = 0;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4871 && Used(s) && g_placeCalls == 0 && ep == 0x0f32); }
    { wolfpack::StepInput in = Base(); unsigned b[] = { 99, 0 }; ep = 0x3230; day = 0;   // 49 of 50 required: no launch
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4871 && Used(s) && g_placeCalls == 0); }
    // the "launch now" override
    { wolfpack::StepInput in = Base(); in.launchNow = true; in.convoySpeed = 20.0f; g_placed = 2; unsigned b[] = { 2 }; ep = 0x201; day = 1299;
      CHECK(Step(&ep, &day, in, b, N(b), &s) == 4883 && Used(s) && g_placeCalls == 1 && ep == 0 && day == 1300); }
}

int main()
{
    TestCategory();
    TestBdU();
    TestWolfpackTables();
    TestWolfpackStep();
    if (g_failures) {
        printf("%d failure(s)\n", g_failures);
        return 1;
    }
    printf("all tests passed\n");
    return 0;
}
