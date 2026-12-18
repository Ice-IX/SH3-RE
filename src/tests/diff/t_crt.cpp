// t_crt.cpp - differential tests of the CRT behaviours the 3a switch changes (STAGE3A_WORKPLAN 3, 6.3):
// the float-to-integer helpers (VC7.1's _ftol2 against vs\shared\ftol_compat.cpp's six helpers), the casts as
// each compiler emits them, the math functions as compiled (inline x87 or CRT call) with the SSE2 switch on
// (the default on an SSE2 CPU) and off (what the asin / acos wrappers of 3.2 would give), atof on every numeric
// data-file token, qsort with equal keys and rand.
#include "diffrec.h"
#include <math.h>
#include <float.h>

#if !defined(_M_X64)     // x64 (stage 3c X4): no x87 helpers; its casts are the compiler's own (cvttsd2si)
extern "C" void __cdecl _ftol2(void);
#endif
#if _MSC_VER >= 1900 && !defined(_M_X64)
extern "C" void __cdecl _ftol2_sse(void);
extern "C" void __cdecl _ftol2_sse_excpt(void);
extern "C" void __cdecl _ftoui2(void);
extern "C" void __cdecl _ftoul2(void);
extern "C" void __cdecl _ftoul2_legacy(void);
#endif
typedef void (__cdecl *Helper)(void);

#if !defined(_M_X64)
// ST0 = x, call the helper, edx:eax
static dr_u64 CallHelper(Helper h, double x)
{
    unsigned lo, hi;
    __asm {
        fld     x
        call    h
        mov     lo, eax
        mov     hi, edx
    }
    return ((dr_u64)hi << 32) | lo;
}

#endif

static const double kCastEdge[] = {
    0.0, 0.0 /* -0.0: from its bits below (VC7.1 folds the literal to +0.0) */, 0.5, -0.5, 0.99999999, -0.99999999, 1.0, -1.0, 2147483647.0, 2147483647.5, 2147483648.0,
    -2147483648.0, -2147483648.5, -2147483649.0, 3e9, -3e9, 4294967295.0, 4294967296.0, 4294967301.0, -4294967301.0,
    9.2233720368547748e18, 9.2233720368547758e18, -9.2233720368547758e18, 1.8446744073709552e19, 1e20, -1e20, 1e300,
    -1e300, 32767.0, 32768.0, -32768.0, -32769.0, 65535.0, 65536.0, 70000.7, -70000.7, 255.9, 256.0, 1e-300,
    4.9406564584124654e-324 };

static double CastInput(DrRng& r, int k)
{
    const int ne = sizeof kCastEdge / sizeof kCastEdge[0];
    if (k == 1)
        return dr_bits_d(0x8000000000000000ui64);
    if (k < ne)
        return kCastEdge[k];
    if (k == ne)
        return dr_bits_d(0x7ff8000000000000ui64);       // NaN
    if (k == ne + 1)
        return dr_bits_d(0x7ff0000000000000ui64);       // +Inf
    if (k == ne + 2)
        return dr_bits_d(0xfff0000000000000ui64);       // -Inf
    if (k & 1)
        return dr_logd(r, -3, 70);
    return dr_grid(r, -70000.0, 70000.0, 4);
}

static void RunFtol(int n)
{
    DrRng r(0xF701);
#if !defined(_M_X64)     // the x87 helper tables: x86 only (run_diff_x64.py compares the tables of both)
    DrTable t = dr_table("crt.ftol helpers (VC7.1 _ftol2 = ftol_compat)",
                         "D:x q:_ftol2 q:_ftol2_sse q:_ftol2_sse_excpt q:_ftoui2 q:_ftoul2 q:_ftoul2_legacy");
    for (int k = 0; k < n; k++) {
        double x = CastInput(r, k);
        dr_fpu64();
        dr_d(t, x);
#if _MSC_VER >= 1900
        Helper hs[6] = { _ftol2, _ftol2_sse, _ftol2_sse_excpt, _ftoui2, _ftoul2, _ftoul2_legacy };
#else
        Helper hs[6] = { _ftol2, _ftol2, _ftol2, _ftol2, _ftol2, _ftol2 };      // VC7.1 calls _ftol2 for every cast
#endif
        for (int i = 0; i < 6; i++)
            dr_q(t, CallHelper(hs[i], x));
    }
    dr_close(t);

    // the same helpers on ST0 values with more than 53 significant bits (x + y computed at _PC_64 in ST0, as
    // a cast of an expression is): near +-2^31, 2^32, 2^62, 2^63 with fractions .25 .5 .75
    DrTable e = dr_table("crt.ftol helpers on 64-bit ST0 values",
                         "D:x D:y q:_ftol2 q:_ftol2_sse q:_ftol2_sse_excpt q:_ftoui2 q:_ftoul2 q:_ftoul2_legacy");
    static const double bases[] = { 2147483648.0, 4294967296.0, 4611686018427387904.0, 9223372036854775808.0,
                                    18446744073709551616.0, 1e18, 1e19 };
    for (int k = 0; k < n; k++) {
        double x = bases[k % 7] * ((k / 7) & 1 ? -1.0 : 1.0);
        double y = (double)(r.range(-8, 8)) * 0.25;
        if (k % 3 == 2)
            y += (double)r.range(-1000, 1000);
        dr_fpu64();
        dr_d(e, x); dr_d(e, y);
#if _MSC_VER >= 1900
        Helper hs[6] = { _ftol2, _ftol2_sse, _ftol2_sse_excpt, _ftoui2, _ftoul2, _ftoul2_legacy };
#else
        Helper hs[6] = { _ftol2, _ftol2, _ftol2, _ftol2, _ftol2, _ftol2 };
#endif
        for (int i = 0; i < 6; i++) {
            Helper h = hs[i];
            unsigned lo, hi;
            __asm {
                fld     x
                fadd    y
                call    h
                mov     lo, eax
                mov     hi, edx
            }
            dr_q(e, ((dr_u64)hi << 32) | lo);
        }
    }
    dr_close(e);
#else
    for (int k = 0; k < 2 * n; k++)     // the x86 tables' draws, so that the casts table sees the same inputs
        if (k < n) CastInput(r, k); else { r.range(-8, 8); if ((k - n) % 3 == 2) r.range(-1000, 1000); }
#endif

    DrTable c = dr_table("crt.casts as compiled", "D:x F:a F:b i:int(float) i:int(double) u:unsigned(double) "
                         "q:int64(double) q:uint64(double) i:short(float) i:uchar(float) i:int(a*b) u:unsigned(a*b) "
                         "i:int(xf+0.5)");
    for (int k = 0; k < n; k++) {
        volatile double x = CastInput(r, k);
        volatile float xf = (float)x;
        volatile float a = dr_gridf(r, -65536.0, 65536.0), b = (k & 1) ? dr_gridf(r, -65536.0, 65536.0) : dr_logf(r, -10, 30);
        dr_fpu64();
        int v1 = (int)xf;
        int v2 = (int)x;
        unsigned v3 = (unsigned)x;
        __int64 v4 = (__int64)x;
        unsigned __int64 v5 = (unsigned __int64)x;
        short v6 = (short)xf;
        unsigned char v7 = (unsigned char)xf;
        int v8 = (int)(a * b);
        unsigned v9 = (unsigned)(a * b);
        int v10 = (int)(xf + 0.5f);
        dr_d(c, x); dr_f(c, a); dr_f(c, b);
        dr_i(c, v1); dr_i(c, v2); dr_u(c, v3); dr_q(c, (dr_u64)v4); dr_q(c, v5); dr_i(c, v6); dr_i(c, v7);
        dr_i(c, v8); dr_u(c, v9); dr_i(c, v10);
    }
    dr_close(c);
}

// ------------------------------------------------------------------ math as compiled
typedef double (*Fn1)(double);
static double f_sin(double x) { return sin(x); }
static double f_cos(double x) { return cos(x); }
static double f_tan(double x) { return tan(x); }
static double f_atan(double x) { return atan(x); }
static double f_exp(double x) { return exp(x); }
static double f_log(double x) { return log(x); }
static double f_log10(double x) { return log10(x); }
static double f_sqrt(double x) { return sqrt(x); }
static double f_asin(double x) { return asin(x); }
static double f_acos(double x) { return acos(x); }
static double f_floor(double x) { return floor(x); }
static double f_ceil(double x) { return ceil(x); }
static double f_sinh(double x) { return sinh(x); }
static double f_cosh(double x) { return cosh(x); }
static double f_tanh(double x) { return tanh(x); }
static double f_fabs(double x) { return fabs(x); }

static double MathInput(DrRng& r, int kind, int k)
{
    switch (kind) {
    case 0: return (k & 1) ? dr_grid(r, -1000.0, 1000.0, 30) : dr_grid(r, -7.0, 7.0, 40);  // trig
    case 1: return dr_grid(r, -60.0, 60.0, 40);                                            // exp
    case 2: return (k & 1) ? dr_logd(r, -40, 40) : dr_grid(r, 0.0, 4.0, 48);               // log, sqrt
    case 3: {                                                                               // asin / acos
        if (k < 9) {
            if (k == 3)
                return dr_bits_d(0x8000000000000000ui64);   // -0.0 (see kCastEdge)
            static const double e[9] = { 1.0, -1.0, 0.0, 0.0, 0.5, -0.5, 1.0000000000000002, -1.0000000000000002,
                                         0.99999999999999989 };
            return e[k];
        }
        return (k & 1) ? dr_grid(r, -1.0, 1.0, 52) : dr_grid(r, 0.99, 1.0, 52);
    }
    default: return (k & 1) ? dr_logd(r, -20, 40) * (r.u32() & 1 ? 1 : -1) : dr_grid(r, -50.0, 50.0, 40);   // floor..
    }
}

static void RunMathTables(int n, const char* suffix)
{
    struct M { const char* name; Fn1 f; int kind; } ms[] = {
        { "sin", f_sin, 0 }, { "cos", f_cos, 0 }, { "tan", f_tan, 0 }, { "atan", f_atan, 4 }, { "exp", f_exp, 1 },
        { "log", f_log, 2 }, { "log10", f_log10, 2 }, { "sqrt", f_sqrt, 2 }, { "asin", f_asin, 3 },
        { "acos", f_acos, 3 }, { "floor", f_floor, 4 }, { "ceil", f_ceil, 4 }, { "sinh", f_sinh, 1 },
        { "cosh", f_cosh, 1 }, { "tanh", f_tanh, 1 }, { "fabs", f_fabs, 4 } };
    for (unsigned m = 0; m < sizeof ms / sizeof ms[0]; m++) {
        char name[128];
        sprintf(name, "crt.%s%s", ms[m].name, suffix);
        DrRng r(0x3A7 + m);
        DrTable t = dr_table(name, "D:x d:ret f:retf");
        for (int k = 0; k < n; k++) {
            double x = MathInput(r, ms[m].kind, k);
            float xf = (float)x;
            if (suffix[0] == '@')
                dr_fpu53();
            else
                dr_fpu64();
            double y = ms[m].f(x);
            float yf = (float)ms[m].f((double)xf);      // the game's (float)f((double)float) form
            dr_d(t, x); dr_d(t, y); dr_f(t, yf);
        }
        dr_close(t);
    }
    {
        char name[128];
        sprintf(name, "crt.pow%s", suffix);
        DrRng r(0x9A0);
        DrTable t = dr_table(name, "D:x D:y d:ret");
        for (int k = 0; k < n; k++) {
            double x = (k & 3) ? dr_grid(r, 0.0, 1000.0, 40) : -(double)r.range(0, 20);
            double y = (k & 1) ? dr_grid(r, -20.0, 20.0, 40) : (double)r.range(-10, 10);
            if (suffix[0] == '@') dr_fpu53(); else dr_fpu64();
            double v = pow(x, y);
            dr_d(t, x); dr_d(t, y); dr_d(t, v);
        }
        dr_close(t);
    }
    {
        char name[128];
        sprintf(name, "crt.atan2+fmod%s", suffix);
        DrRng r(0x9A1);
        DrTable t = dr_table(name, "D:y D:x d:atan2 d:fmod");
        for (int k = 0; k < n; k++) {
            double y = dr_grid(r, -1000.0, 1000.0, 30), x = (k & 7) ? dr_grid(r, -1000.0, 1000.0, 30) : 0.0;
            if (suffix[0] == '@') dr_fpu53(); else dr_fpu64();
            double a = atan2(y, x), f = fmod(y, x == 0.0 ? 7.0 : x);
            dr_d(t, y); dr_d(t, x); dr_d(t, a); dr_d(t, f);
        }
        dr_close(t);
    }
}

static void RunMath(int n)
{
    RunMathTables(n, "");                   // the shipped state: SSE2 enabled in both CRTs (on an SSE2 CPU)
    RunMathTables(n / 4, "@pc53");          // the CRT default precision (outside DoFrame)
#if !defined(_M_X64)     // (x64: no x87 paths in the CRT)
    _set_SSE2_enable(0);                    // the x87 paths of both CRTs: what the asin / acos wrappers would select
    RunMathTables(n / 4, " (SSE2 off)");
    _set_SSE2_enable(1);
#endif
}

// ------------------------------------------------------------------ atof on the data-file tokens
static void RunAtof(const char* tokens)
{
    FILE* f = fopen(tokens, "rb");
    if (!f)
        return;
    DrTable t = dr_table("crt.atof (data-file tokens)", "d:atof f:(float)atof");
    static char line[4096];
    while (fgets(line, sizeof line, f)) {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r'))
            line[--n] = 0;
        dr_fpu64();
        double v = atof(line);
        float vf = (float)atof(line);
        dr_d(t, v); dr_f(t, vf);
    }
    fclose(f);
    dr_close(t);
}

// ------------------------------------------------------------------ qsort with equal keys, rand
struct QItem { int key, id; };
static int __cdecl QCmp(const void* a, const void* b)
{
    return ((const QItem*)a)->key - ((const QItem*)b)->key;
}

static void RunQsortRand(int n)
{
    DrRng r(0x5047);
    DrTable t = dr_table("crt.qsort equal keys", "I:case I:n I:pos i:id i:key");
    QItem items[200];
    for (int c = 0; c < n / 20; c++) {
        int len = c < 40 ? c : r.range(0, 200);
        int span = (c % 3 == 0) ? 1 : (c % 3 == 1) ? 3 : 20;
        for (int i = 0; i < len; i++) {
            items[i].key = (c % 7 == 6) ? (len - i) / 4 : r.range(0, span - 1);    // also: reverse-sorted runs
            items[i].id = i;
        }
        qsort(items, len, sizeof(QItem), QCmp);
        for (int i = 0; i < len; i++) {
            dr_i(t, c); dr_i(t, len); dr_i(t, i); dr_i(t, items[i].id); dr_i(t, items[i].key);
        }
    }
    dr_close(t);
    DrTable u = dr_table("crt.rand", "U:seed I:i i:value");
    static const unsigned seeds[] = { 1, 0, 12345, 0xffffffffu, 0x7fffffffu, 1943, 0x80000000u };
    for (unsigned s = 0; s < sizeof seeds / sizeof seeds[0]; s++) {
        srand(seeds[s]);
        for (int i = 0; i < 1000; i++) {
            int v = rand();
            dr_u(u, seeds[s]); dr_i(u, i); dr_i(u, v);
        }
    }
    dr_close(u);
}

// a compiler (not CRT) difference found by the harness: VC7.1 folds a -0.0 literal to +0.0 (static data and
// code alike), VS2022 keeps the sign.  No game source has such a literal (grep: 0 sites).
static const float kNegZeroF[1] = { -0.0f };
static const double kNegZeroD[1] = { -0.0 };
static void RunLiterals()
{
    DrTable t = dr_table("cc.literal -0.0 (no game site)", "u:static_float u:static_double_hi u:code_float");
    volatile float z = -0.0f;
    dr_u(t, dr_f_bits(kNegZeroF[0]));
    dr_u(t, (unsigned)(*(const dr_u64*)&kNegZeroD[0] >> 32));
    dr_u(t, dr_f_bits(z));
    dr_close(t);
}

void RunCrt(int n, const char* tokens)
{
    RunLiterals();
    RunFtol(n);
    RunMath(n);
    RunAtof(tokens);
    RunQsortRand(n);
}
