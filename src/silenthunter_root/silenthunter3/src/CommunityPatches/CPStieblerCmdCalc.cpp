// CPStieblerCmdCalc.cpp -- the pure computations of Stiebler 4C's minimum-TC and surrender features (work
// package WP7, declared in CPStieblerCmd.h).  No game data: src/tests/CommunityPatches/test_cp_stieblercmd.cpp
// links this TU (and CPHsieCoreCalc.cpp for the rounding helper).
//
// Credit: Stiebler (4C "Minimum TC" and "Surrender option").  Re-implemented from the documented logic
// (docs/community-patches/INVENTORY.md, "Stiebler A"); no patch code is copied.
#ifdef CP_ENABLED
#include "CPStieblerCmd.h"
#include "CPHsieCore.h"

namespace cp
{
namespace stiebler
{

// Stiebler 4C: stiebler.minimum_tc enforcement (0x6389c1)
bool MinimumTCOf(float* compr, float* prevMax, float* max, float minTC)
{
    if (!(*compr < minTC))
        return false;
    *compr = minTC;
    *max = minTC;
    *prevMax = minTC;
    return true;
}

// Stiebler 4C: the abandon timer of the MenuStaticText::Draw cave (0x638428): `(int16)(minute_of_day() - 10)
// > (int16)start` with 16-bit arithmetic.  A start after 23:49 never fires (minute_of_day() tops at 1439).
bool ScuttleDueByMinuteOf(unsigned nowMinute, unsigned startMinute, int minutes)
{
    short now = (short)(unsigned short)(nowMinute - (unsigned)minutes);
    return now > (short)(unsigned short)startMinute;
}

bool ScuttleDueByTimeOf(float elapsedSeconds, int minutes)
{
    return elapsedSeconds > (float)minutes * 60.0f;
}

// Stiebler 4C: the "Mission Summary" heading (0x638428): (Random32() & 0xff) * 0.390625 against the hull
// percent at the moment of abandoning; "Saved by Allies" when the roll is greater.
bool SavedByUboatOf(unsigned rnd, float hullPercent)
{
    float r = (float)(int)(rnd & 0xff) * 0.390625f;
    return !(r > hullPercent);
}

// Stiebler 4C: RewriteCrewLine (0x638591): fild / fidiv 256 / fimul d / fistp (round to nearest even).
void SurvivorSplitOf(int total, int excluded, unsigned rnd, int* survivors, int* dead)
{
    int d = total - excluded;
    if (d < 0)
        d = 0;
    int s = cp::core::RoundNearestEven((double)(int)(rnd & 0xff) / 256.0 * (double)d);
    *survivors = s;
    *dead = total - s;
}

// Stiebler 4C: CountCrew (0x63868a) tests Morale (+0x50) == 0, apparently meant as the HealthStatus field
// (+0x58, INVENTORY stiebler.surrender bug 4).  FixSurrenderCrewTest: only living crew (fit or wounded) can be
// saved; men already lost (HealthStatus 2, as CountCrewGrades counts the dead) are excluded from the draw.
bool SurrenderCrewExcludedOf(bool fix, int index, char name0, int compartment, int healthStatus, int moraleBits)
{
    if (!name0 || compartment == -1)
        return false;
    if (!fix)
        return moraleBits == 0;
    return index != 1 && healthStatus == 2;
}

int SurrenderExcludedOf(bool fix, int count, int endDead)
{
    if (!fix)
        return count;
    if (endDead < 0)
        endDead = 0;
    return count < endDead ? count : endDead;
}

} // namespace stiebler
} // namespace cp
#endif
