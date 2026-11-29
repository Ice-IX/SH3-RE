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
static void dr_fpu64() { _controlfp(_PC_64 | _RC_NEAR, _MCW_PC | _MCW_RC); }
static void dr_fpu53() { _controlfp(_PC_53 | _RC_NEAR, _MCW_PC | _MCW_RC); }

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
