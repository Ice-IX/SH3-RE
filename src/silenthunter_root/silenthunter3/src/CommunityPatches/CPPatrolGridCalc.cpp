// CPPatrolGridCalc.cpp -- the pure computations of Stiebler 4C's patrol-grid features (work package WP7,
// declared in CPStieblerCmd.h): stiebler.change_patrol_grid (area, grid pick, request outcome, denial roll,
// reply timing, BdU text) and stiebler.null_grid_fix (year class, flotilla digit, grid pick).  No game data:
// src/tests/CommunityPatches/test_cp_patrolgrid.cpp links this TU alone.
//
// Credit: Stiebler (4C "Change Patrol Grid" and "Null Grid Fix").  Re-implemented from the documented logic
// and the decoded tables (docs/community-patches/INVENTORY.md, "Stiebler A"); no patch code is copied.
#ifdef CP_ENABLED
#include <string.h>
#include "CPStieblerCmd.h"

namespace cp
{
namespace stiebler
{

// Stiebler 4C: the area table of Change Patrol Grid (.pconst 0x63d0dd, 17 areas x 4 grids).  Area 11 has
// "Cf98" in the patch (an order that can never be reached: UpdatePatrolOrders compares case-sensitively);
// FixPatrolGridTableTypo picks the corrected row.
static const char s_gridAreas[17][17] = {
    "BE21BE45BE86BE91",     //  0 first letter below 'A'
    "AN17AN76AN51AN58",     //  1 AN
    "AL66AL32AK66AL38",     //  2 A*
    "CA73BB97BB79BB59",     //  3 BA-BC
    "BE63BE93BE34BE87",     //  4 BD-BZ
    "CA54CA76CA28CA87",     //  5 CA-CB
    "CF32CF98CG79CG87",     //  6 CC-CG
    "CN63CJ87CH93CN26",     //  7 CH-CZ (Mediterranean)
    "DN25DC79DB94DN16",     //  8 DA-DD
    "DH33CF32CF98CF64",     //  9 DE-DJ
    "DN78DN16EC39ED14",     // 10 DK-DP
    "CG88Cf98CG79CG11",     // 11 DQ-DZ (the patch's typo)
    "ED99DN78ED14EC66",     // 12 EA-EE
    "EJ93EJ66EJ11EJ23",     // 13 EF-EK
    "ET43ES69ET98ET11",     // 14 EL-EZ
    "GR82GR89GR91GR83",     // 15 G*
    "ES19ES32ET51ES63",     // 16 F*, H-Z
};
static const char s_gridArea11Fixed[16] = { 'C','G','8','8', 'C','F','9','8', 'C','G','7','9', 'C','G','1','1' };

// Stiebler 4C: AreaOf (inside 0x638b12)
int GridAreaOf(char a, char b)
{
    switch (a) {
    case 'A': return b == 'N' ? 1 : 2;
    case 'B': return b < 'D' ? 3 : 4;
    case 'C': return b < 'C' ? 5 : (b <= 'G' ? 6 : 7);
    case 'D': return b < 'E' ? 8 : (b < 'K' ? 9 : (b < 'Q' ? 10 : 11));
    case 'E': return b < 'F' ? 12 : (b < 'L' ? 13 : 14);
    case 'G': return 15;
    default:  return a >= 'F' ? 16 : 0;
    }
}

const char* GridAreaTableOf(int area, bool fixTypo)
{
    if (area < 0 || area > 16)
        area = 0;
    if (area == 11 && fixTypo)
        return s_gridArea11Fixed;
    return s_gridAreas[area];
}

// The 4 characters of a table entry against an order string that may be shorter.
static bool SameGrid(const char* entry, const char* order)
{
    for (int i = 0; i < 4; i++)
        if (entry[i] != order[i] || !order[i])
            return false;
    return true;
}

const char* PickGridOf(const char* current, unsigned rnd, bool fixTypo, bool bounded)
{
    char a = current ? current[0] : 0;
    char b = a ? current[1] : 0;
    const char* t = GridAreaTableOf(GridAreaOf(a, b), fixTypo);
    int k = rnd & 3;
    // the four entries of an area differ, so at most one equals the current order (the compare stops at
    // current's terminator: KRN-62, memcmp may read all 4 bytes of a shorter order)
    for (int n = 0; n < 4 && current && (bounded ? SameGrid(t + 4 * k, current) : memcmp(t + 4 * k, current, 4) == 0); n++)     // A2-CPK-09
        k = (k + 1) & 3;
    return t + 4 * k;
}

// Stiebler 4C: the order of the tests of RequestNewGrid (0x638b12), after the depth test and the
// acknowledgement.  The "used" flag is set before the denial roll, so a denial also uses up the request.
int GridRequestOf(bool used, bool done, double fuel, double capacity, float minFuel, bool denied)
{
    if (used)
        return 2921;
    if (!done)
        return 2920;
    if (!(fuel / capacity > minFuel))
        return 2924;
    if (denied)
        return 2922;
    return 2923;
}

bool GridDenyOf(unsigned rnd, float chance)
{
    float q = chance * 4.0f;
    int k = (int)q;
    if ((float)k == q)
        return (int)(rnd & 3) < k;
    return (double)(rnd & 0xffffff) < (double)chance * 16777216.0;
}

// Stiebler 4C: the reply timer (0x638dca / 0x638d2b): `jg` and `jl` on (now - 2) against the request key,
// i.e. equality.  Signed compares as in the patch.
bool GridReplyDueOf(unsigned nowKey, unsigned requestKey, int hours, bool fixTiming)
{
    int d = (int)(nowKey - (unsigned)hours);
    if (fixTiming)
        return d >= (int)requestKey;
    return d == (int)requestKey;
}

void GridTextOf(char* buf, int n, const char* text, const char* grid, bool languageIndependent)
{
    if (n <= 0)
        return;
    int len = 0;
    if (text)
        while (text[len] && len < n - 1) {
            buf[len] = text[len];
            len++;
        }
    buf[len] = 0;
    if (!grid || !grid[0])
        return;
    int at = -1;
    if (languageIndependent) {
        for (int i = 0; i + 4 <= len; i++)
            if (buf[i] == 'X' && buf[i + 1] == 'X' && buf[i + 2] == 'X' && buf[i + 3] == 'X') {
                at = i;
                break;
            }
    } else if (len >= 0x14) {
        at = 0x10;
    }
    if (at >= 0)
        memcpy(buf + at, grid, 4);
}

// Stiebler 4C: the null-grid table (.pconst 0x63d1ef, 11 groups x 8 grids) and the year table (0x63d34f).
static const char s_nullGrids[11][33] = {
    "AN17AM39AM29AM27AM25AM32AN51AN58",     //  0 default / II
    "AL66AL32AL38BE63BE93BE34CF32CG79",     //  1 default / VII
    "DH33CF32ET43CF64CG88CF98EJ93EJ11",     //  2 default / IX, XXI
    "AM39AM29AM27AM25AM32BE37AM79AM19",     //  3 1942 / II
    "CG79CG87AK13BG34AL93BE62AL66AE87",     //  4 1942 / VII
    "CA73BB97EC39DN78CA76DC79DN25DB94",     //  5 1942 / IX, XXI
    "AN17AN76AN51AN58AN26AN81AN84AN31",     //  6 1945 / II
    "AN17AN76AN51BE21BE45BE33BE35AM89",     //  7 1945 / VII
    "CA73BB97BB79BB59CG79CG87CF98CF32",     //  8 1945 / IX, XXI
    "CN63CJ87CH93CN26CH57CO17CO51CJ76",     //  9 flotilla 907 (Mediterranean)
    "GR82GR89ES19FQ58FQ79EW78GR91GR83",     // 10 flotilla 908 (12th)
};
static const unsigned char s_yearClass[10] = { 0, 0, 1, 0, 0, 2, 0, 0, 0, 0 };

// The patch tests the value text: '1', '9', any third character, a digit; from the integer that is 1900-1999.
int NullGridYearClassOf(int endYear)
{
    if (endYear >= 1900 && endYear <= 1999)
        return s_yearClass[endYear % 10];
    return 0;
}

// The patch tests '9', '0', '2'..'9' (a missing key reads as no text: 4).
int NullGridFlotillaOf(int flotillaId)
{
    if (flotillaId >= 902 && flotillaId <= 909)
        return flotillaId - 900;
    return 4;
}

// Stiebler 4C: MakeGrid (0x638f4d), byte offsets into the table as the patch computes them.
const char* NullGridPickOf(int yearClass, int flotilla, int boatType, unsigned rnd)
{
    if (flotilla == 7)
        yearClass = 3;
    if (flotilla == 8)
        yearClass = 4;
    int t = boatType == 3 ? 2 : boatType;
    if (yearClass >= 3)
        t = 0;
    int off = yearClass * 0x60;
    if (yearClass >= 4)
        off -= 0x40;
    off += t * 0x20;
    if (off >= 0x156 || off < 0)
        off = 0x20;
    return s_nullGrids[off / 0x20] + (rnd & 7) * 4;     // off is a multiple of 0x20 (one group of 8 grids)
}

} // namespace stiebler
} // namespace cp
#endif
