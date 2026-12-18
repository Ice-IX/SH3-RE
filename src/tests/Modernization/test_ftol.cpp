// test_ftol.cpp - D13 (Modernization/Ftol.h): one program, built for x86 and for x64 by run_ftol.py, writes the
// conversions of the same inputs to a file; the runner compares the two files.
//
// x86: each conversion is the cast as the images write it, of a value that arrives on the x87 stack (the result of a
// noinline function returning double or float, as floor(x) does), so cl calls ftol_compat.cpp's helpers (the runner
// checks that with vs\ftol_sites.py on this program's map). x64: the same casts through SH3_FTOL & co.
// Inputs: the edge cases below and N random values (xorshift64*, the same sequence on both): raw double bit
// patterns, values spread over each binade from 2^-2 to 2^66 with either sign, and values near the int, unsigned,
// short and __int64 limits. Output: per input the double's bits, then (int), (short), (unsigned), (__int64),
// (unsigned __int64) of the double and of the value rounded to float (both through the x87 path on x86).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../../silenthunter_root/silenthunter3/src/Modernization/Ftol.h"

static unsigned __int64 s_rng = 0x9E3779B97F4A7C15ull;
static unsigned __int64 Next()
{
    s_rng ^= s_rng >> 12;
    s_rng ^= s_rng << 25;
    s_rng ^= s_rng >> 27;
    return s_rng * 2685821657736338717ull;
}

static double FromBits(unsigned __int64 b) { double d; memcpy(&d, &b, 8); return d; }

// The value on the x87 stack on x86 (a double / float return, as floor(x) leaves it), from test_ftol_ret.cpp (another
// TU, so that cl does not see a plain load). cl calls the helper when the result is stored to memory, as in the
// images (`m_nZone = (int)floor(...)`, `*x = (int)floor(...)`); a converted value that is returned at once it stores
// and converts inline (cvttsd2si), so each conversion below stores through a pointer.
extern "C" double __cdecl RetD(volatile double *p);
extern "C" float __cdecl RetF(volatile float *p);

struct Row { unsigned __int64 bits; int i; short s, pad1; unsigned u; __int64 ll; unsigned __int64 ull;
             int fi; short fs, pad2; unsigned fu; __int64 fll; unsigned __int64 full;
             int floor; int pad; };

__declspec(noinline) static void CvI(volatile double *p, Row *r) { r->i = SH3_FTOL(RetD(p)); }
__declspec(noinline) static void CvS(volatile double *p, Row *r) { r->s = SH3_FTOS(RetD(p)); }
__declspec(noinline) static void CvU(volatile double *p, Row *r) { r->u = SH3_FTOUL(RetD(p)); }
__declspec(noinline) static void CvLL(volatile double *p, Row *r) { r->ll = SH3_FTOLL(RetD(p)); }
__declspec(noinline) static void CvULL(volatile double *p, Row *r) { r->ull = SH3_FTOULL(RetD(p)); }
__declspec(noinline) static void CvFI(volatile float *p, Row *r) { r->fi = SH3_FTOL(RetF(p)); }
__declspec(noinline) static void CvFS(volatile float *p, Row *r) { r->fs = SH3_FTOS(RetF(p)); }
__declspec(noinline) static void CvFU(volatile float *p, Row *r) { r->fu = SH3_FTOUL(RetF(p)); }
__declspec(noinline) static void CvFLL(volatile float *p, Row *r) { r->fll = SH3_FTOLL(RetF(p)); }
__declspec(noinline) static void CvFULL(volatile float *p, Row *r) { r->full = SH3_FTOULL(RetF(p)); }
// the images' own form: (int)floor(x) (EnvSim SetZoneFromLongitude, SH3Collisions CCellGrid::Locate, ...)
__declspec(noinline) static void CvFloor(volatile double *p, Row *r) { r->floor = SH3_FTOL(floor(*p)); }

static void Emit(FILE *f, double d)
{
    volatile double vd = d;
    volatile float vf = (float)d;
    Row r;
    memset(&r, 0, sizeof(r));
    memcpy(&r.bits, (const void *)&vd, 8);
    CvI(&vd, &r); CvS(&vd, &r); CvU(&vd, &r); CvLL(&vd, &r); CvULL(&vd, &r); CvFloor(&vd, &r);
    CvFI(&vf, &r); CvFS(&vf, &r); CvFU(&vf, &r); CvFLL(&vf, &r); CvFULL(&vf, &r);
    fwrite(&r, sizeof(r), 1, f);
}

static const double EDGES[] = {
    0.0, 0.5, 0.999999, 1.0, 1.5, 2.5, 32767.0, 32767.9, 32768.0, 65535.7, 65536.0, 2147483647.0, 2147483647.5,
    2147483648.0, 2147483648.5, 3e9, 4294967295.0, 4294967295.9, 4294967296.0, 4294967301.0, 1e10, 1e15,
    4503599627370496.0, 9007199254740993.0, 9223372036854774784.0, 9223372036854775808.0, 1.8446744073709552e19,
    1e19, 1e20, 1e300, 1.7976931348623157e308, 4.9406564584124654e-324, 2.2250738585072014e-308, 3.4028234663852886e38,
};

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: test_ftol OUT N\n");
        return 2;
    }
    FILE *f = fopen(argv[1], "wb");
    if (!f)
        return 2;
    long n = atol(argv[2]);
    for (size_t k = 0; k < sizeof(EDGES) / sizeof(EDGES[0]); k++) {
        Emit(f, EDGES[k]);
        Emit(f, -EDGES[k]);
    }
    Emit(f, FromBits(0x7FF0000000000000ull));   // +inf
    Emit(f, FromBits(0xFFF0000000000000ull));   // -inf
    Emit(f, FromBits(0x7FF8000000000000ull));   // NaNs: quiet, negative quiet, signalling, with payloads
    Emit(f, FromBits(0xFFF8000000000000ull));
    Emit(f, FromBits(0x7FF0000000000001ull));
    Emit(f, FromBits(0x7FFFFFFFFFFFFFFFull));
    Emit(f, FromBits(0xFFF0123456789ABCull));
    for (int e = -2; e <= 66; e++)              // every power of two and its neighbours
        for (int sgn = 0; sgn < 2; sgn++) {
            double p = sgn ? -1.0 : 1.0;
            for (int k = 0; k < e; k++) p *= 2.0;
            for (int k = 0; k > e; k--) p *= 0.5;
            unsigned __int64 b;
            memcpy(&b, &p, 8);
            for (int d = -3; d <= 3; d++)
                Emit(f, FromBits(b + d));
        }
    static const double LIMITS[] = { 32768.0, 65536.0, 2147483648.0, 4294967296.0, 9223372036854775808.0,
                                     18446744073709551616.0 };
    for (long k = 0; k < n; k++) {
        unsigned __int64 r = Next();
        switch (k % 4) {
        case 0:                                  // any bit pattern
            Emit(f, FromBits(r));
            break;
        case 1: {                                // a value in [2^e, 2^(e+1)), e in -2..66, either sign
            int e = (int)(r % 69) - 2;
            unsigned __int64 b = ((unsigned __int64)(e + 1023) << 52) | (Next() & 0xFFFFFFFFFFFFFull);
            Emit(f, FromBits(b | ((r >> 40) & 1 ? 0x8000000000000000ull : 0)));
            break;
        }
        case 2: {                                // near a limit: +-(limit + d), |d| < 2^12, fractional
            double lim = LIMITS[r % 6];
            double d = ((double)(__int64)(Next() % 8192) - 4096.0) + (double)(Next() % 1024) / 1024.0;
            Emit(f, ((r >> 40) & 1) ? -(lim + d) : lim + d);
            break;
        }
        default: {                               // small values with fractions
            double d = (double)(__int64)(Next() % 200001) - 100000.0 + (double)(Next() % 65536) / 65536.0;
            Emit(f, d);
            break;
        }
        }
    }
    fclose(f);
    printf("%ld rows\n", n);
    return 0;
}
