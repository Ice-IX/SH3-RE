// CPHsieCrewCalc.cpp -- the pure computations of H.sie V16B1's crew / career features (work package WP4,
// docs/community-patches/WP4.md).  No game data: unit-tested alone (src/tests/CommunityPatches/
// test_cp_crew.cpp).
//
// Credits: H.sie (V16B1 hardcode fixes; the oxygen idea is LGN1's).  Re-implemented from the documented
// logic (docs/community-patches/INVENTORY.md "H.sie A" / "H.sie C"); no patch code is copied.
#ifdef CP_ENABLED
#include <stdio.h>
#include <string.h>
#include "CPHsieCore.h"                     // RoundNearestEven (frndint; no new import: PLAN.md)
#include "CPHsieCrew.h"

namespace cp
{
namespace crew
{

// H.sie V16B1: hsie.realistic_repair (FormatHours caves 0x633156 / 0x63317b): the time scaled by the factor
// before vanilla's rounding; the hours shown plus one, the minutes as 00.
int RepairHoursOf(float t, float factor)
{
    int s = (int)(t * factor + 0.5f);
    int h = (int)(s * (1.0f / 3600.0f));
    return h + 1;
}

void FormatRepairHoursOf(float t, float factor, char* buf)
{
    sprintf(buf, "%02d:%02d", RepairHoursOf(t, factor), 0);
}

// H.sie V16B1: hsie.realistic_repair (Decay cave 0x633132): the repair step divided by the factor.
float RepairStepOf(float step, float factor)
{
    return step / factor;
}

// H.sie V16B1: hsie.oxygen_supply tables (.pconst 0x63c034 / 0x63c044 / 0x63c054 / 0x63c064), by
// j = 3 - g_CampaignMode.
static const float kO2Rate[4] = {0.0017f, 0.0034f, 0.0038f, 0.0047f};
static const float kO2Limit[4] = {0.0786f, 0.1429f, 0.1429f, 0.1538f};
static const float kO2Crew[4] = {50.0f, 44.0f, 37.0f, 25.0f};
static const float kO2Activity[4] = {0.7f, 1.0f, 1.3f, 1.5f};

static unsigned FloatBits(float f)
{
    unsigned u;
    memcpy(&u, &f, sizeof(u));
    return u;
}

// H.sie V16B1: hsie.oxygen_supply, the UpdateWatch cave 0x6332dd (flag on).
int OxygenTickOf(O2State* s, float* air, int mode, int crew, float renewableFactor, float bottledFactor,
                 float* pct, bool* resetTC)
{
    *resetTC = false;
    *pct = 0.0f;
    if (mode < 0 || mode > 3)
        return -1;                          // H.sie indexes his tables out of bounds here; vanilla adds nothing
    int j = 3 - mode;
    float x = kO2Rate[j] * (float)crew / kO2Crew[j] * kO2Activity[s->activity & 3];
    s->activity = 0;
    if (s->deficit > kO2Limit[j]) {
        // bottled oxygen phase
        *air += x / bottledFactor;
        if (s->bottledLatch != 1) {
            *resetTC = true;
            s->bottledLatch = 1;
            return 4817;
        }
        return 0;
    }
    s->bottledLatch = 0;
    s->deficit += x / renewableFactor;
    // frndint in the default rounding mode: to nearest, halves to even
    double e = 21.0 - (double)s->deficit * 3.5 / (double)kO2Limit[j];
    float p = (float)cp::core::RoundNearestEven(e);
    if (p == s->lastPercent || !(p < 21.0f))
        return 0;
    s->lastPercent = p;
    *pct = p;
    return 4815;
}

// H.sie V16B1: hsie.oxygen_supply, the surfaced branch (cave 0x633414): the deficit and the last percent are
// tested as integers (bit patterns), as the patch does.  The bottled air used (career m_oxygenUsed) is kept.
int OxygenSurfacedOf(O2State* s)
{
    s->bottledLatch = 0;
    if (FloatBits(s->deficit) == 0)
        return 0;
    s->deficit = 0.0f;
    if (FloatBits(s->lastPercent) == 0)
        return 0;
    s->lastPercent = 0.0f;
    return 4816;
}

int O2ActivityRaiseOf(int level, int atLeast)
{
    return level < atLeast ? atLeast : level;
}

// H.sie V16B1: hsie.oxygen_supply activity feed (dispatcher 0x6357a3)
int O2ActivityFeedOf(int level, bool internalReloadRunning, bool silentRunning)
{
    if (internalReloadRunning)
        level = O2ActivityRaiseOf(level, 2);
    if (!silentRunning)
        level = O2ActivityRaiseOf(level, 1);
    return level;
}

// H.sie V16B1: hsie.move_1wo_to_bridge (dispatcher 0x6352df): d = zone2 - zone1, (d ^ (d >> 31)) unsigned
// below 0x1000 -> the second node's zone.
const void* Move1WOZoneOf(const void* zone1, const void* zone2)
{
    int d = (int)((const char*)zone2 - (const char*)zone1);
    unsigned a = (unsigned)(d ^ (d >> 31));
    return a < 0x1000 ? zone2 : zone1;
}

int Move1WOSourceOf(bool transition, int id0, int id8, int id9, float zoneDamage, float maxDamage)
{
    if (!transition || id0 != -1)
        return -1;
    if (!(zoneDamage < maxDamage))
        return -1;
    if (id8 != -1)
        return 8;
    if (id9 != -1)
        return 9;
    return -1;
}

// H.sie V16B1: hsie.u_tanker (cave 0x6335a1): the mode tests are unsigned (0, and >= 3 or negative).
int UTankerRefusalOf(int mode, int today, int lastDay, int minDays, int fog, int wind)
{
    if ((unsigned)mode == 0 || (unsigned)mode >= 3)
        return 4833;
    if (today - lastDay < minDays)
        return 4832;
    if (fog == 3 || wind > 10)
        return 4831;
    return 0;
}

double UTankerFuelOf(double fuel, double fuelMax, float fraction)
{
    double f = fuel + (double)fraction * fuelMax;
    return f < fuelMax ? f : fuelMax;
}

float UTankerStoreOf(float cur, float max, unsigned rnd16)
{
    float v = (float)(int)(rnd16 + 5) * 0.01f * max + cur;
    return v < max ? v : max;
}

int UTankerLoadOf(void** slots, void* torp, int n)
{
    int added = 0;
    for (int i = 0; i < 4 && n > 0; i++) {
        if (!slots[i]) {
            slots[i] = torp;
            n--;
            added++;
        }
    }
    return added;
}

void** UTankerTorpedoesOf(void** sh3simTorpedoes)
{
    return sh3simTorpedoes;
}

// The prefix test stops at text's terminator (KRN-62: memcmp may read all n bytes of a shorter text).
static bool HasPrefix(const char* text, const char* prefix)
{
    while (*prefix)
        if (*text++ != *prefix++)
            return false;
    return true;
}

bool UTankerDockTextOf(const char* text, bool bounded)
{
    if (!bounded)       // A2-CPK-09: the v1.3 test with the fixes off
        return text && (!memcmp(text, "Dock at: U-", 11) || !memcmp(text, "Anlegen in: U-", 14));
    return text && (HasPrefix(text, "Dock at: U-") || HasPrefix(text, "Anlegen in: U-"));
}

bool UTankerBaseNameOf(const char* name)
{
    return name && name[0] == 'U' && name[1] == '-';
}

void VersionLabelOf(char* buf, int size, const char* label, const char* suffix)
{
    if (size <= 0)
        return;
    if (label && label[0]) {
        strncpy(buf, label, size - 1);
        buf[size - 1] = 0;
    }
    if (suffix && suffix[0]) {
        int n = (int)strlen(buf);
        if (n && n < size - 1)
            buf[n++] = ' ';
        for (int i = 0; suffix[i] && n < size - 1; i++)
            buf[n++] = suffix[i];
        buf[n] = 0;
    }
}

} // namespace crew
} // namespace cp
#endif
