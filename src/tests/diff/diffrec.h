// diffrec.h - the recorder of the exe-side differential tests (src/tests/diff; STAGE3A_WORKPLAN 6.3).
// Compiled by VC7.1 (C++98, MSVCR71) and by VS2022 (3a flags, UCRT) alike: integer code only, no <stdint.h>.
//
// A table is one function under test.  dr_table("name", "K:col K:col ...") opens <out>\<name>.bin and writes
// <out>\<name>.cols; then each row is the values in column order (dr_f / dr_d / dr_i / dr_u / dr_b).  Column
// kinds: upper case = an input (echoed so run_diff.py can check that both builds saw the same inputs), lower
// case = an output: f float (ulp budget), d double (ulp budget), i int / u unsigned / b bool (equal),
// q 64-bit integer (equal).  A column named "step" makes the table an iterated one (drift report).
#ifndef SH3_DIFFREC_H
#define SH3_DIFFREC_H
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <float.h>

typedef unsigned __int64 dr_u64;

struct DrTable {
    FILE* f;
    long rows;
};

__declspec(selectany) char g_drDir[512] = { 0 };   // one copy for all TUs
__declspec(selectany) int g_drQuick = 0;

static void dr_init(const char* dir, int quick)
{
    strncpy(g_drDir, dir, sizeof g_drDir - 1);
    g_drQuick = quick;
}

static DrTable dr_table(const char* name, const char* cols)
{
    char p[700];
    DrTable t;
    sprintf(p, "%s\\%s.cols", g_drDir, name);
    FILE* c = fopen(p, "w");
    if (!c) { printf("cannot write %s\n", p); exit(2); }
    fprintf(c, "%s\n", cols);
    fclose(c);
    sprintf(p, "%s\\%s.bin", g_drDir, name);
    t.f = fopen(p, "wb");
    if (!t.f) { printf("cannot write %s\n", p); exit(2); }
    setvbuf(t.f, 0, _IOFBF, 1 << 18);
    t.rows = 0;
    return t;
}

static void dr_close(DrTable& t) { fclose(t.f); t.f = 0; }
static void dr_f(DrTable& t, float v) { fwrite(&v, 4, 1, t.f); }
static void dr_d(DrTable& t, double v) { fwrite(&v, 8, 1, t.f); }
static void dr_i(DrTable& t, int v) { fwrite(&v, 4, 1, t.f); }
static void dr_u(DrTable& t, unsigned v) { fwrite(&v, 4, 1, t.f); }
static void dr_q(DrTable& t, dr_u64 v) { fwrite(&v, 8, 1, t.f); }
static void dr_b(DrTable& t, bool v) { unsigned char c = v ? 1 : 0; fwrite(&c, 1, 1, t.f); }

// the game's per-frame FPU state (SH3\Main.cpp DoFrame: _controlfp(_PC_64, _MCW_PC)), round to nearest
#if defined(_M_X64)     // x64 (stage 3c X4): no x87 precision control; SSE2 rounds every operation to its type
static void dr_fpu64() { _controlfp(_RC_NEAR, _MCW_RC); }
static void dr_fpu53() { _controlfp(_RC_NEAR, _MCW_RC); }
#else
static void dr_fpu64() { _controlfp(_PC_64 | _RC_NEAR, _MCW_PC | _MCW_RC); }
static void dr_fpu53() { _controlfp(_PC_53 | _RC_NEAR, _MCW_PC | _MCW_RC); }
#endif

// The game's float state per build (STAGE3_PLAN 3b, the 2026-12-08 comparison run): the VC7.1 build's DoFrame sets
// 64-bit x87 precision; the VS2022 build's 53-bit (SH3_X87_PC, Modernization/FloatState.h) and MXCSR 0x1F80.
// run_diff sets SH3DIFF_GAME_FPU=vs2022 for every VS2022-side run (game_env); the programs built once by VS2022 that
// load either build's images (imgdrv, the drivers) and the ones compiled by both compilers read it the same way.
static int dr_vs_fpu()
{
    static int v = -1;
    if (v < 0) {
        const char *e = getenv("SH3DIFF_GAME_FPU");
        v = e && !strcmp(e, "vs2022");
    }
    return v;
}
#if _MSC_VER >= 1900
#include <xmmintrin.h>
static void dr_mxcsr() { _mm_setcsr(0x1F80); }
#else
static void dr_mxcsr() {}
#endif
// a control word as the game's build would have it (the PC bits); the MXCSR too
static unsigned short dr_game_cw(unsigned short cw)
{
    if (!dr_vs_fpu())
        return cw;
    dr_mxcsr();
    return (unsigned short)((cw & ~0x300) | 0x200);
}
// reported control word: 53-bit back to the requested PC bits, so that the VS2022 build's own precision is not a diff
static unsigned short dr_report_cw(unsigned short after, unsigned short requested)
{
    if (dr_vs_fpu() && (after & 0x300) == 0x200)
        return (unsigned short)((after & ~0x300) | (requested & 0x300));
    return after;
}
static void dr_fpu_game()
{
    if (dr_vs_fpu()) { dr_fpu53(); dr_mxcsr(); }
    else dr_fpu64();
}

// ---------------------------------------------------------------- inputs: integer-only generation
// splitmix64 (exact integer arithmetic: the same sequence under both compilers)
struct DrRng {
    dr_u64 s;
    explicit DrRng(unsigned seed) { s = (dr_u64)seed * 0x9E3779B97F4A7C15ui64 + 0x1234567ui64; }
    dr_u64 next()
    {
        dr_u64 z = (s += 0x9E3779B97F4A7C15ui64);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ui64;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBui64;
        return z ^ (z >> 31);
    }
    unsigned u32() { return (unsigned)(next() >> 32); }
    int range(int lo, int hi) { return lo + (int)(u32() % (unsigned)(hi - lo + 1)); }   // [lo, hi]
};

static float dr_bits_f(unsigned u) { float f; memcpy(&f, &u, 4); return f; }
static unsigned dr_f_bits(float f) { unsigned u; memcpy(&u, &f, 4); return u; }
static double dr_bits_d(dr_u64 u) { double d; memcpy(&d, &u, 8); return d; }

// a double on the grid lo + k * 2^-bits in [lo, hi) (lo, hi multiples of 2^-bits): exact, no rounding
static double dr_grid(DrRng& r, double lo, double hi, int bits)
{
    double scale = ldexp(1.0, bits);
    __int64 a = (__int64)(lo * scale), b = (__int64)(hi * scale);
    dr_u64 span = (dr_u64)(b - a);
    __int64 k = a + (__int64)(span ? r.next() % span : 0);
    return ldexp((double)k, -bits);
}
// a float in [lo, hi): a grid double with at most 24 significant bits is converted exactly
static float dr_gridf(DrRng& r, double lo, double hi)
{
    double m = fabs(lo) > fabs(hi) ? fabs(lo) : fabs(hi);
    int e;
    frexp(m, &e);
    return (float)dr_grid(r, lo, hi, 24 - e);
}
// any finite float with a random sign and exponent in [emin, emax] (powers of two)
static float dr_logf(DrRng& r, int emin, int emax)
{
    unsigned e = (unsigned)(r.range(emin, emax) + 127);
    unsigned u = (r.u32() & 0x807fffffu) | (e << 23);
    return dr_bits_f(u);
}
static double dr_logd(DrRng& r, int emin, int emax)
{
    dr_u64 e = (dr_u64)(r.range(emin, emax) + 1023);
    dr_u64 u = (r.next() & 0x800fffffffffffffui64) | (e << 52);
    return dr_bits_d(u);
}

#endif
