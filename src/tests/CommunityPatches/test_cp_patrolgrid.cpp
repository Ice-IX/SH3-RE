// Unit tests for CommunityPatches/CPPatrolGridCalc.cpp (WP7: the pure parts of Stiebler 4C's Change Patrol
// Grid and Null Grid Fix), built with the original toolchain and CP_ENABLED.  The expected values come from
// the decoded tables and the cave logic in docs/community-patches/INVENTORY.md ("Stiebler A").
#include <stdio.h>
#include <string.h>
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPStieblerCmd.h"

using namespace cp::stiebler;

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_failures++; } } while (0)

static bool Is(const char* g, const char* want) { return g && memcmp(g, want, 4) == 0; }

static void TestArea()
{
    CHECK(GridAreaOf('A', 'N') == 1);
    CHECK(GridAreaOf('A', 'M') == 2);
    CHECK(GridAreaOf('A', 'O') == 2);
    CHECK(GridAreaOf('B', 'C') == 3);
    CHECK(GridAreaOf('B', 'D') == 4);
    CHECK(GridAreaOf('C', 'B') == 5);
    CHECK(GridAreaOf('C', 'C') == 6);
    CHECK(GridAreaOf('C', 'G') == 6);
    CHECK(GridAreaOf('C', 'H') == 7);
    CHECK(GridAreaOf('D', 'D') == 8);
    CHECK(GridAreaOf('D', 'E') == 9);
    CHECK(GridAreaOf('D', 'J') == 9);
    CHECK(GridAreaOf('D', 'K') == 10);
    CHECK(GridAreaOf('D', 'P') == 10);
    CHECK(GridAreaOf('D', 'Q') == 11);
    CHECK(GridAreaOf('E', 'E') == 12);
    CHECK(GridAreaOf('E', 'F') == 13);
    CHECK(GridAreaOf('E', 'K') == 13);
    CHECK(GridAreaOf('E', 'L') == 14);
    CHECK(GridAreaOf('G', 'R') == 15);
    CHECK(GridAreaOf('F', 'Q') == 16);
    CHECK(GridAreaOf('H', 'A') == 16);
    CHECK(GridAreaOf('Z', 'Z') == 16);
    CHECK(GridAreaOf('@', 'A') == 0);
    CHECK(GridAreaOf(0, 0) == 0);
}

static void TestPick()
{
    CHECK(Is(PickGridOf("BE34", 0, true), "BE63"));
    CHECK(Is(PickGridOf("BE34", 2, true), "BE87"));     // entry 2 is the current grid: the next one
    CHECK(Is(PickGridOf("BE34", 6, true), "BE87"));     // rnd & 3
    CHECK(Is(PickGridOf("BE87", 3, true), "BE63"));     // wraps
    CHECK(Is(PickGridOf("AN17", 0, true), "AN76"));
    CHECK(Is(PickGridOf("DQ12", 1, false), "Cf98"));    // the patch's table typo
    CHECK(Is(PickGridOf("DQ12", 1, true), "CF98"));     // FixPatrolGridTableTypo
    CHECK(Is(PickGridOf("CF98", 1, true), "CG79"));     // area 6, its entry 1 is the current grid
    CHECK(Is(PickGridOf("GR82", 0, true), "GR89"));
    CHECK(Is(PickGridOf(0, 1, true), "BE45"));          // no order: area 0
    CHECK(Is(PickGridOf("BE3", 2, true), "BE34"));      // KRN-62: a shorter order never equals an entry
    CHECK(Is(PickGridOf("BE", 2, true), "BE34"));
    for (unsigned r = 0; r < 64; r++)
        CHECK(!Is(PickGridOf("CN26", r, true), "CN26"));
    // A2-CPK-09: bounded false (Enabled=0) is the v1.3 4-byte memcmp; on full grid orders the same pick
    for (unsigned r = 0; r < 8; r++) {
        CHECK(PickGridOf("BE34", r, true, false) == PickGridOf("BE34", r, true, true));
        CHECK(PickGridOf("CF98", r, true, false) == PickGridOf("CF98", r, true, true));
        CHECK(PickGridOf("DQ12", r, false, false) == PickGridOf("DQ12", r, false, true));
    }
}

static void TestRequest()
{
    CHECK(GridRequestOf(true, true, 1.0, 1.0, 0.5f, false) == 2921);
    CHECK(GridRequestOf(false, false, 1.0, 1.0, 0.5f, false) == 2920);
    CHECK(GridRequestOf(false, true, 0.5, 1.0, 0.5f, false) == 2924);  // <= 0.5
    CHECK(GridRequestOf(false, true, 0.6, 1.0, 0.5f, true) == 2922);
    CHECK(GridRequestOf(false, true, 0.6, 1.0, 0.5f, false) == 2923);
    CHECK(GridDenyOf(0, 0.25f) && !GridDenyOf(1, 0.25f) && GridDenyOf(4, 0.25f) && !GridDenyOf(7, 0.25f));
    CHECK(!GridDenyOf(0, 0.0f) && GridDenyOf(0xffffffffu, 1.0f));
    CHECK(GridDenyOf(1, 0.5f) && !GridDenyOf(2, 0.5f));
    CHECK(GridDenyOf(0, 0.1f) && !GridDenyOf(0xffffff, 0.1f));
    int n = 0;
    for (unsigned r = 0; r < 1000; r++)
        n += GridDenyOf(r * 2654435761u, 0.25f);
    CHECK(n > 200 && n < 300);
}

static void TestReply()
{
    unsigned t0 = (2u << 24) | (5u << 16) | 100;
    CHECK(!GridReplyDueOf(t0 + 1, t0, 2, false));
    CHECK(GridReplyDueOf(t0 + 2, t0, 2, false));
    CHECK(!GridReplyDueOf(t0 + 3, t0, 2, false));       // the patch: lost when the exact hour is skipped
    CHECK(GridReplyDueOf(t0 + 3, t0, 2, true));         // FixPatrolGridReplyTiming
    CHECK(!GridReplyDueOf(t0 + 1, t0, 2, true));
    CHECK(GridReplyDueOf(t0 + 0x10000 - 700, t0, 2, true));   // next month
    CHECK(!GridReplyDueOf(t0 + 0x10000 - 700, t0, 2, false));
    CHECK(GridReplyDueOf(t0, t0, 0, false));
}

static void TestText()
{
    char b[128];
    GridTextOf(b, sizeof(b), "New patrol grid XXXX assigned. Good luck!", "CF32", false);
    CHECK(strcmp(b, "New patrol grid CF32 assigned. Good luck!") == 0);
    GridTextOf(b, sizeof(b), "New patrol grid XXXX assigned. Good luck!", "CF32", true);
    CHECK(strcmp(b, "New patrol grid CF32 assigned. Good luck!") == 0);
    GridTextOf(b, sizeof(b), "Neues Gebiet XXXX zugewiesen", "AN17", true);
    CHECK(strcmp(b, "Neues Gebiet AN17 zugewiesen") == 0);
    GridTextOf(b, sizeof(b), "Neues Gebiet XXXX zugewiesen", "AN17", false);
    CHECK(strcmp(b, "Neues Gebiet XXXAN17gewiesen") == 0);  // the patch's fixed offset 0x10
    GridTextOf(b, sizeof(b), "short", "AN17", false);
    CHECK(strcmp(b, "short") == 0);
    GridTextOf(b, sizeof(b), 0, "AN17", true);
    CHECK(b[0] == 0);
    GridTextOf(b, 6, "New patrol grid XXXX", "AN17", true);
    CHECK(strcmp(b, "New p") == 0);
}

static void TestNullGrid()
{
    CHECK(NullGridYearClassOf(1942) == 1);
    CHECK(NullGridYearClassOf(1945) == 2);
    CHECK(NullGridYearClassOf(1940) == 0 && NullGridYearClassOf(1939) == 0 && NullGridYearClassOf(1944) == 0);
    CHECK(NullGridYearClassOf(0) == 0 && NullGridYearClassOf(2002) == 0);
    CHECK(NullGridFlotillaOf(907) == 7 && NullGridFlotillaOf(902) == 2 && NullGridFlotillaOf(909) == 9);
    CHECK(NullGridFlotillaOf(901) == 4 && NullGridFlotillaOf(0) == 4 && NullGridFlotillaOf(910) == 4);
    CHECK(Is(NullGridPickOf(1, 4, 1, 2), "AK13"));      // 1942 / VII / rnd 2 (INVENTORY's example)
    CHECK(Is(NullGridPickOf(0, 7, 1, 0), "CN63"));      // flotilla 907: group 9 whatever the year
    CHECK(Is(NullGridPickOf(2, 7, 2, 7), "CJ76"));
    CHECK(Is(NullGridPickOf(1, 8, 0, 7), "GR83"));      // flotilla 908: group 10
    CHECK(Is(NullGridPickOf(0, 4, 3, 0), "DH33"));      // XXI uses the IX column
    CHECK(Is(NullGridPickOf(0, 4, 0, 0), "AN17"));      // type II, 1944: group 0
    CHECK(Is(NullGridPickOf(2, 4, 2, 5), "CG87"));      // 1945 / IX
    CHECK(Is(NullGridPickOf(0, 4, 1, 15), "CG79"));     // rnd & 7
    CHECK(Is(NullGridPickOf(0, 4, -1, 0), "AL66"));     // out-of-range type: the patch's fallback offset 0x20
}

int main()
{
    TestArea();
    TestPick();
    TestRequest();
    TestReply();
    TestText();
    TestNullGrid();
    if (g_failures)
        printf("%d failure(s)\n", g_failures);
    else
        printf("all tests passed\n");
    return g_failures ? 1 : 0;
}
