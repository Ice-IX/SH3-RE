// Unit tests for CommunityPatches/CPStieblerCmdCalc.cpp (WP7: the pure parts of Stiebler 4C's Minimum TC and
// Surrender option), built with the original toolchain and CP_ENABLED.  Expected values from the cave logic
// in docs/community-patches/INVENTORY.md ("Stiebler A": stiebler.minimum_tc, stiebler.surrender).
#include <stdio.h>
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPStieblerCmd.h"

using namespace cp::stiebler;

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_failures++; } } while (0)

static void TestMinimumTC()
{
    float c = 8.0f, pm = 16.0f, m = 16.0f;
    CHECK(MinimumTCOf(&c, &pm, &m, 128.0f) && c == 128.0f && pm == 128.0f && m == 128.0f);
    c = 256.0f; pm = 1024.0f; m = 1024.0f;
    CHECK(!MinimumTCOf(&c, &pm, &m, 128.0f) && c == 256.0f && pm == 1024.0f && m == 1024.0f);
    c = 128.0f; m = 1.0f;
    CHECK(!MinimumTCOf(&c, &pm, &m, 128.0f) && m == 1.0f);     // equal: unchanged (strictly below only)
    c = 1.0f; pm = 1.0f; m = 1.0f;
    CHECK(MinimumTCOf(&c, &pm, &m, 32.0f) && m == 32.0f);
}

static void TestScuttleTimer()
{
    CHECK(!ScuttleDueByMinuteOf(610, 600, 10));
    CHECK(ScuttleDueByMinuteOf(611, 600, 10));            // strictly more than 10 minutes on the clock
    CHECK(ScuttleDueByMinuteOf(16, 5, 10) && !ScuttleDueByMinuteOf(15, 5, 10));
    CHECK(ScuttleDueByMinuteOf(1436, 1425, 10));
    CHECK(!ScuttleDueByMinuteOf(1439, 1430, 10));         // started after 23:49: the patch never fires
    CHECK(!ScuttleDueByMinuteOf(5, 1435, 10));            // nor after midnight
    CHECK(!ScuttleDueByMinuteOf(3, 0, 10));               // 3 - 10 wraps to a negative int16
    CHECK(!ScuttleDueByTimeOf(600.0f, 10) && ScuttleDueByTimeOf(600.5f, 10));
    CHECK(ScuttleDueByTimeOf(61.0f, 1) && !ScuttleDueByTimeOf(0.0f, 1));
}

static void TestSurrenderRolls()
{
    CHECK(SavedByUboatOf(0, 0.0f));                       // 0 > 0 is false: "Saved by U-boat"
    CHECK(!SavedByUboatOf(255, 50.0f));                   // 99.6 > 50
    CHECK(SavedByUboatOf(128, 50.0f));                    // 50.0 > 50 is false
    CHECK(!SavedByUboatOf(129, 50.0f));                   // 50.39
    CHECK(SavedByUboatOf(0x1ff, 100.0f));                 // rnd & 0xff
    int s, d;
    SurvivorSplitOf(50, 0, 128, &s, &d);
    CHECK(s == 25 && d == 25);
    SurvivorSplitOf(50, 0, 0, &s, &d);
    CHECK(s == 0 && d == 50);
    SurvivorSplitOf(50, 0, 255, &s, &d);                  // 49.8 -> 50
    CHECK(s == 50 && d == 0);
    SurvivorSplitOf(51, 0, 128, &s, &d);                  // 25.5 -> 26 (halves to even)
    CHECK(s == 26 && d == 25);
    SurvivorSplitOf(49, 0, 128, &s, &d);                  // 24.5 -> 24
    CHECK(s == 24 && d == 25);
    SurvivorSplitOf(44, 4, 64, &s, &d);                   // 0.25 * 40
    CHECK(s == 10 && d == 34);
    SurvivorSplitOf(10, 20, 100, &s, &d);                 // more excluded than the total: nobody survives
    CHECK(s == 0 && d == 10);
}

static void TestSurrenderCrewTest()
{
    // FixSurrenderCrewTest = 1: only men lost before the surrender (HealthStatus 2) are excluded
    CHECK(SurrenderCrewExcludedOf(true, 20, 'A', 3, 2, 0x3f000000));
    CHECK(!SurrenderCrewExcludedOf(true, 20, 'A', 3, 1, 0));          // wounded: can be saved
    CHECK(!SurrenderCrewExcludedOf(true, 20, 'A', 3, 0, 0));          // fit (Morale 0 does not matter)
    CHECK(!SurrenderCrewExcludedOf(true, 20, 'A', -1, 2, 0));         // empty record
    CHECK(!SurrenderCrewExcludedOf(true, 20, 0, 3, 2, 0));            // no name
    CHECK(!SurrenderCrewExcludedOf(true, 1, 'A', 3, 2, 0));           // record 1: H.sie's saved state
    // 0 = the patch: Morale (+0x50) == 0 as an integer, HealthStatus ignored
    CHECK(SurrenderCrewExcludedOf(false, 20, 'A', 3, 0, 0));
    CHECK(SurrenderCrewExcludedOf(false, 1, 'A', 3, 0, 0));
    CHECK(!SurrenderCrewExcludedOf(false, 20, 'A', 3, 2, 0x3f000000));
    CHECK(!SurrenderCrewExcludedOf(false, 20, 'A', -1, 0, 0));
    CHECK(SurrenderExcludedOf(true, 3, 5) == 3);
    CHECK(SurrenderExcludedOf(true, 7, 5) == 5);                       // at most the end-crew dead
    CHECK(SurrenderExcludedOf(true, 2, -1) == 0);
    CHECK(SurrenderExcludedOf(false, 7, 5) == 7);                      // the patch: as counted
    // 50 men, 4 lost before: the draw is over the 46 living
    int s, d;
    SurvivorSplitOf(50, SurrenderExcludedOf(true, 4, 4), 128, &s, &d);
    CHECK(s == 23 && d == 27);
}

int main()
{
    TestMinimumTC();
    TestScuttleTimer();
    TestSurrenderRolls();
    TestSurrenderCrewTest();
    if (g_failures)
        printf("%d failure(s)\n", g_failures);
    else
        printf("all tests passed\n");
    return g_failures ? 1 : 0;
}
