// Unit tests for CommunityPatches/CPHsieCrewCalc.cpp (WP4: the pure parts of H.sie V16B1's crew / career
// features), built with the original toolchain and CP_ENABLED.  The expected numbers are those of the patch
// analysis (docs/community-patches/INVENTORY.md: hsie.realistic_repair, hsie.oxygen_supply,
// hsie.move_1wo_to_bridge, hsie.u_tanker, hsie.version_string).
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPHsieCrew.h"

using namespace cp::crew;

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_failures++; } } while (0)

static bool Near(double a, double b, double eps) { return fabs(a - b) <= eps; }

static void TestRepair()
{
    char buf[32];
    CHECK(RepairHoursOf(1800.0f, 60.0f) == 31);          // 108000 s -> 30 h -> "31:00"
    FormatRepairHoursOf(1800.0f, 60.0f, buf);
    CHECK(!strcmp(buf, "31:00"));
    CHECK(RepairHoursOf(3600.0f, 1.0f) == 2);            // exact hours also get +1 (faithful)
    CHECK(RepairHoursOf(10.0f, 1.0f) == 1);
    FormatRepairHoursOf(59.0f, 1.0f, buf);
    CHECK(!strcmp(buf, "01:00"));
    // Decay(dt 1, k 1): step 0.2 / 60 per call, divided by 60
    CHECK(Near(RepairStepOf(0.2f / 60.0f, 60.0f), 0.2 / 60 / 60, 1e-9));
}

static void TestOxygen()
{
    O2State s = {0.0f, 0.0f, 0, 1};
    float air = 0.0f, pct;
    bool tc;
    // Type VII (mode 1, j 2), crew 44, activity 1 (1.0), renewable factor 2: D += 0.0038 * 44 / 37 / 2
    int msg = OxygenTickOf(&s, &air, 1, 44, 2.0f, 2.5f, &pct, &tc);
    CHECK(Near(s.deficit, 0.0038 * 44 / 37 / 2, 1e-6));
    CHECK(s.activity == 0);
    CHECK(msg == 0 && air == 0.0f && !tc);               // 21 - 0.00226 * 24.49 = 20.94 -> 21: not reported
    int ticks = 1, first20 = 0, bottled = 0;
    for (; ticks < 200 && !bottled; ticks++) {
        s.activity = 1;
        msg = OxygenTickOf(&s, &air, 1, 44, 2.0f, 2.5f, &pct, &tc);
        if (msg == 4815 && !first20) {
            first20 = ticks + 1;
            CHECK(pct == 20.0f);
            CHECK(s.deficit >= 0.0204f * 0.99f);
        }
        if (msg == 4817)
            bottled = ticks + 1;
    }
    CHECK(first20 == 10);                                // D = 10 * 0.00226 = 0.0226 >= 0.0204
    CHECK(bottled == 65);                                // D passes 0.1429 after 64 ticks; the 65th is bottled
    CHECK(tc && s.bottledLatch == 1);
    CHECK(Near(air, 0.0038 * 44 / 37 / 2.5, 1e-6));      // x / bottled factor = 0.00181
    msg = OxygenTickOf(&s, &air, 1, 44, 2.0f, 2.5f, &pct, &tc);
    CHECK(msg == 0 && !tc);                              // the latch holds: reported once
    CHECK(Near(air, 0.0038 * 44 / 37 / 2.5 * 1.7, 1e-6)); // activity 0 this time: factor 0.7
    // activity table: level 3 = 1.5
    O2State t = {0.0f, 0.0f, 0, 3};
    OxygenTickOf(&t, &air, 3, 50, 1.0f, 1.0f, &pct, &tc);   // Type XXI: j 0
    CHECK(Near(t.deficit, 0.0017 * 1.5, 1e-7));
    CHECK(OxygenTickOf(&t, &air, 4, 50, 1.0f, 1.0f, &pct, &tc) == -1);
    CHECK(OxygenTickOf(&t, &air, -1, 50, 1.0f, 1.0f, &pct, &tc) == -1);
    // surfacing
    CHECK(OxygenSurfacedOf(&s) == 4816);
    CHECK(s.deficit == 0.0f && s.lastPercent == 0.0f && s.bottledLatch == 0);
    CHECK(OxygenSurfacedOf(&s) == 0);
    O2State u = {0.01f, 0.0f, 1, 0};                     // deficit but nothing reported yet
    CHECK(OxygenSurfacedOf(&u) == 0 && u.deficit == 0.0f && u.bottledLatch == 0);
    // activity feed
    CHECK(O2ActivityFeedOf(0, false, true) == 0);
    CHECK(O2ActivityFeedOf(0, false, false) == 1);
    CHECK(O2ActivityFeedOf(0, true, true) == 2);
    CHECK(O2ActivityFeedOf(3, true, false) == 3);
    CHECK(O2ActivityRaiseOf(1, 3) == 3 && O2ActivityRaiseOf(3, 2) == 3);
}

static void TestMove1WO()
{
    char mem[0x3000];
    CHECK(Move1WOZoneOf(mem, mem + 0x100) == mem + 0x100);
    CHECK(Move1WOZoneOf(mem, mem + 0x1000) == mem);
    CHECK(Move1WOZoneOf(mem + 0x1000, mem) == mem);          // d = -0x1000: 0xfff -> second
    CHECK(Move1WOZoneOf(mem + 0x1001, mem) == mem + 0x1001);  // d = -0x1001: 0x1000 -> first
    CHECK(Move1WOSourceOf(true, -1, 5, 6, 0.0f, 0.9f) == 8);
    CHECK(Move1WOSourceOf(true, -1, -1, 6, 0.0f, 0.9f) == 9);
    CHECK(Move1WOSourceOf(true, -1, -1, -1, 0.0f, 0.9f) == -1);
    CHECK(Move1WOSourceOf(true, 0, 5, 6, 0.0f, 0.9f) == -1);  // bridge manned
    CHECK(Move1WOSourceOf(false, -1, 5, 6, 0.0f, 0.9f) == -1);
    CHECK(Move1WOSourceOf(true, -1, 5, 6, 0.9f, 0.9f) == -1); // damaged
}

static void TestUTanker()
{
    CHECK(UTankerRefusalOf(0, 600, 0, 14, 0, 0) == 4833);
    CHECK(UTankerRefusalOf(3, 600, 0, 14, 0, 0) == 4833);
    CHECK(UTankerRefusalOf(-1, 600, 0, 14, 0, 0) == 4833);
    CHECK(UTankerRefusalOf(1, 600, 590, 14, 0, 0) == 4832);
    CHECK(UTankerRefusalOf(2, 604, 590, 14, 0, 0) == 0);
    CHECK(UTankerRefusalOf(1, 600, 0, 14, 3, 0) == 4831);
    CHECK(UTankerRefusalOf(1, 600, 0, 14, 2, 11) == 4831);
    CHECK(UTankerRefusalOf(1, 600, 0, 14, 2, 10) == 0);
    CHECK(Near(UTankerFuelOf(50.0, 100.0, 0.3f), 80.0, 1e-5));
    CHECK(UTankerFuelOf(90.0, 100.0, 0.3f) == 100.0);
    CHECK(Near(UTankerStoreOf(10.0f, 100.0f, 0), 15.0, 1e-4));
    CHECK(Near(UTankerStoreOf(10.0f, 100.0f, 15), 30.0, 1e-4));
    CHECK(UTankerStoreOf(95.0f, 100.0f, 15) == 100.0f);
    int t;
    void* slots[4] = {&t, 0, 0, &t};
    CHECK(UTankerLoadOf(slots, &t, 4) == 2 && slots[1] == &t && slots[2] == &t);
    void* s2[4] = {0, 0, 0, 0};
    CHECK(UTankerLoadOf(s2, &t, 1) == 1 && s2[0] == &t && !s2[1]);
    CHECK(UTankerLoadOf(s2, &t, 0) == 0);
    // where the torpedo object is: our SH3Sim's address, else none
    void* torps[1] = {&t};
    CHECK(UTankerTorpedoesOf(torps) == torps);
    CHECK(UTankerTorpedoesOf(0) == 0);
    CHECK(UTankerDockTextOf("Dock at: U-459"));
    CHECK(UTankerDockTextOf("Anlegen in: U-462"));
    CHECK(!UTankerDockTextOf("Dock at: Kiel"));
    CHECK(!UTankerDockTextOf("Accoster: U-459"));
    CHECK(!UTankerDockTextOf("") && !UTankerDockTextOf("Dock") && !UTankerDockTextOf("Anlegen in: U"));   // KRN-62
    CHECK(UTankerDockTextOf("Dock at: U-"));
    // A2-CPK-09: with [Stability] Enabled=0 (bounded false) the v1.3 memcmp test; the same answers on full-length texts
    CHECK(UTankerDockTextOf("Dock at: U-459", false) && UTankerDockTextOf("Anlegen in: U-462", false));
    CHECK(!UTankerDockTextOf("Dock at: Kiel", false) && !UTankerDockTextOf("Accoster: U-459", false) && !UTankerDockTextOf(0, false));
    CHECK(UTankerBaseNameOf("U-459") && !UTankerBaseNameOf("Kiel") && !UTankerBaseNameOf(0));
}

static void TestVersion()
{
    char buf[0x40];
    strcpy(buf, "v 1.4");
    VersionLabelOf(buf, sizeof(buf), "", "");
    CHECK(!strcmp(buf, "v 1.4"));
    VersionLabelOf(buf, sizeof(buf), "", "+ Community Patches");
    CHECK(!strcmp(buf, "v 1.4 + Community Patches"));
    strcpy(buf, "v 1.4");
    VersionLabelOf(buf, sizeof(buf), "v 1.6B1", "");
    CHECK(!strcmp(buf, "v 1.6B1"));
    char small[8];
    strcpy(small, "v 1.4");
    VersionLabelOf(small, sizeof(small), "", "+ Community Patches");
    CHECK(!strcmp(small, "v 1.4 +") && strlen(small) == 7);
}

int main()
{
    TestRepair();
    TestOxygen();
    TestMove1WO();
    TestUTanker();
    TestVersion();
    if (g_failures)
        printf("%d failure(s)\n", g_failures);
    else
        printf("all passed\n");
    return g_failures ? 1 : 0;
}
