// test_stabfmt.cpp -- a property test of sh3commands/StabFmt.h's printf model (UI-12), for both CRTs
// (run_stabfmt.py builds it with VC7.1 / msvcr71 and with the pinned VS2022 toolset / UCRT; stage 3a WP6).
// Random formats from printf's pieces (flags, width, precision, length modifiers, conversion characters, literal
// text) with a few argument lists: whenever StabFmtNeed accepts a format, sprintf with those arguments must not reach
// the CRT's invalid parameter handler (UCRT ends the process there) and must write fewer characters than the bound.
// Plus the fixed cases of the VS2022 branch.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../silenthunter_root/silenthunter3/src/sh3commands/StabFmt.h"

static int g_fail, g_bad;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); g_fail++; } } while (0)
#if _MSC_VER >= 1900
static void __cdecl OnInvalid(const wchar_t*, const wchar_t*, const wchar_t*, unsigned, uintptr_t) { g_bad = 1; }
#endif

static unsigned int g_seed = 12345;
static unsigned int Rnd(unsigned int n) { g_seed = g_seed * 1103515245u + 12345u; return (g_seed >> 8) % n; }

static const char* const kPieces[] = { "", "-", "+", " ", "#", "0", "5", "12", ".", ".3", ".0", "h", "hh", "l", "ll",
                                       "L", "j", "z", "t", "w", "I", "I32", "I64", "N", "F", "T" };
static const char kConv[] = "diuxXocfeEgGsaAFnpSCZqk%)y ";
static const char* const kKinds[] = { "d", "f", "s", "dd", "ds", "sd", "fd", "df", "ss", "dfs", "" };
static const char* const kStr = "Type VIIC";

static int Call(char* buf, const char* f, int kind)
{
    switch (kind) {
    case 0: return sprintf(buf, f, 270);
    case 1: return sprintf(buf, f, 2.5);
    case 2: return sprintf(buf, f, kStr);
    case 3: return sprintf(buf, f, 12, -7);
    case 4: return sprintf(buf, f, 12, kStr);
    case 5: return sprintf(buf, f, kStr, 12);
    case 6: return sprintf(buf, f, -1234.5678, 9);
    case 7: return sprintf(buf, f, 9, 1e9);
    case 8: return sprintf(buf, f, kStr, kStr);
    case 9: return sprintf(buf, f, 3, 0.125, kStr);
    default: return sprintf(buf, f);
    }
}

int main()
{
#if _MSC_VER >= 1900
    _set_invalid_parameter_handler(OnInvalid);
#endif
    // the fixed cases (both CRTs: refused where a CRT would misread the arguments or end the process)
    CHECK(StabFmtNeed("%d", "d", 0) == 13);
    CHECK(StabFmtNeed("%Ns", "d", 0) == 0);
    CHECK(StabFmtNeed("%ws", "s", 5) == 0);
    CHECK(StabFmtNeed("%hhd", "d", 0) != 0);
    CHECK(StabFmtNeed("%I64d", "d", 0) == 0);
    CHECK(StabFmtNeed("%n", "d", 0) == 0);
    CHECK(StabFmtNeed("100%)", "", 0) != 0);   // an unknown conversion character: printed as it is by both CRTs
#if _MSC_VER >= 1900
    CHECK(StabFmtNeed("%lld", "d", 0) == 0);    // UCRT: long long (two slots); MSVCR71 read %lld as %ld
    CHECK(StabFmtNeed("%Fd", "d", 0) == 0);    // UCRT: %F is a conversion (a double), not a size prefix
    CHECK(StabFmtNeed("%F", "f", 0) != 0);
    CHECK(StabFmtNeed("%a", "f", 0) != 0);
    CHECK(StabFmtNeed("%Nd", "d", 0) == 0);    // invalid parameter in UCRT
    CHECK(StabFmtNeed("%Ld", "d", 0) == 0);
    CHECK(StabFmtNeed("%wd", "d", 0) == 0);
    CHECK(StabFmtNeed("%hld", "d", 0) == 0);
    CHECK(StabFmtNeed("%zd", "d", 0) != 0);
    CHECK(StabFmtNeed("%ld", "d", 0) != 0);
#else
    CHECK(StabFmtNeed("%Fd", "d", 0) != 0);    // MSVCR71: F is a (far) size prefix
#endif
    int accepted = 0, tried = 0;
    for (int it = 0; it < 200000; it++) {
        char f[64] = "";
        int n = 1 + Rnd(3);
        for (int k = 0; k < n; k++) {
            if (Rnd(3) == 0)
                strcat(f, "ab");
            strcat(f, "%");
            int m = Rnd(4);
            for (int j = 0; j < m; j++)
                strcat(f, kPieces[Rnd(sizeof kPieces / sizeof *kPieces)]);
            char c[2] = { kConv[Rnd(sizeof kConv - 1)], 0 };
            strcat(f, c);
        }
        int kind = Rnd(sizeof kKinds / sizeof *kKinds);
        unsigned int need = StabFmtNeed(f, kKinds[kind], (unsigned int)strlen(kStr));
        tried++;
        if (!need)
            continue;
        accepted++;
        static char buf[65536];
        g_bad = 0;
        buf[0] = 0;
        Call(buf, f, kind);
        unsigned int len = (unsigned int)strlen(buf);
        if (g_bad || len + 1 > need) {
            if (g_fail < 30)
                printf("FAIL format \"%s\" kinds \"%s\": need %u, wrote %u, invalid parameter %d\n", f, kKinds[kind],
                       need, len, g_bad);
            g_fail++;
        }
    }
    printf("StabFmt (%s): %d formats, %d accepted, %d failures\n", _MSC_VER >= 1900 ? "UCRT" : "MSVCR71", tried,
           accepted, g_fail);
    return g_fail ? 1 : 0;
}
