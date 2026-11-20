// Unit tests for the FFT part of Sea.cpp: the table initializer (InitSeaFFT, run as a
// dynamic initializer), the scalar radix-2 kernels against a naive DFT, and the SSE
// kernels (picked when cpuid reports SSE) against the scalar ones.
// Built and run by run_tests.py with the original toolchain.
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "Sea.h"

extern int g_seaFFTReady_v8;

static int s_failed, s_run;

#define CHECK(cond)                                                          \
    do {                                                                     \
        s_run++;                                                             \
        if (!(cond)) {                                                       \
            s_failed++;                                                      \
            printf("FAILED line %d: %s\n", __LINE__, #cond);                 \
        }                                                                    \
    } while (0)

static unsigned Rev6(unsigned i)
{
    unsigned r = 0;
    for (int b = 0; b < 6; b++)
        if (i & (1u << b))
            r |= 1u << (5 - b);
    return r;
}

static void TestTables()
{
    CHECK(g_seaFFTReady_v8 == 0);
    int bad = 0;
    for (unsigned i = 0; i < 63; i++)
        if (g_seaBitRev_x5[i] != Rev6(i))
            bad++;
    CHECK(bad == 0);
    CHECK(g_seaBitRev_x5[63] == 63);
    double maxErr = 0;
    for (int span = 1; span < SEA_N; span <<= 1)
        for (int j = 0; j < span; j++) {
            double a = 3.14159265358979 * j / span;
            maxErr = __max(maxErr, fabs(g_seaTwiddle_p0[span + j].re - cos(a)));
            maxErr = __max(maxErr, fabs(g_seaTwiddle_p0[span + j].im - sin(a)));
        }
    CHECK(maxErr < 1e-5);
}

__declspec(align(16)) static SeaComplex s_a[SEA_N * SEA_N];
__declspec(align(16)) static SeaComplex s_b[SEA_N * SEA_N];
static SeaComplex s_in[SEA_N];

static void Fill(SeaComplex *d, int n, unsigned seed)
{
    for (int i = 0; i < n; i++) {
        seed = seed * 1103515245u + 12345u;
        d[i].re = ((seed >> 8) & 0xffff) / 32768.0f - 1.0f;
        seed = seed * 1103515245u + 12345u;
        d[i].im = ((seed >> 8) & 0xffff) / 32768.0f - 1.0f;
    }
}

// out[bitrev(k)] = sum_j in[j] * e^(sign * 2 pi i j k / N)
static double DftError(const SeaComplex *out, const SeaComplex *in, int sign)
{
    double maxErr = 0;
    for (int k = 0; k < SEA_N; k++) {
        double re = 0, im = 0;
        for (int j = 0; j < SEA_N; j++) {
            double a = sign * 2 * 3.14159265358979 * j * k / SEA_N;
            re += in[j].re * cos(a) - in[j].im * sin(a);
            im += in[j].re * sin(a) + in[j].im * cos(a);
        }
        const SeaComplex &o = out[Rev6(k)];
        maxErr = __max(maxErr, fabs(o.re - re));
        maxErr = __max(maxErr, fabs(o.im - im));
    }
    return maxErr;
}

static double MaxDiff(const SeaComplex *a, const SeaComplex *b, int n)
{
    double m = 0;
    for (int i = 0; i < n; i++) {
        m = __max(m, fabs(a[i].re - b[i].re));
        m = __max(m, fabs(a[i].im - b[i].im));
    }
    return m;
}

static void TestScalarKernels()
{
    Fill(s_in, SEA_N, 7);
    memcpy(s_a, s_in, sizeof(s_in));
    SeaFFT(SEA_N, s_a);
    CHECK(DftError(s_a, s_in, -1) < 1e-3);        // forward: b * conj(w)
    memcpy(s_a, s_in, sizeof(s_in));
    SeaFFTInv(SEA_N, s_a);
    CHECK(DftError(s_a, s_in, +1) < 1e-3);        // inverse: b * w
}

static void TestSSEKernels()
{
    bool sse = g_seaFFT == SeaFFT_SSE;
    printf("SSE kernels %s\n", sse ? "selected" : "not selected (no SSE?)");
    if (!sse)
        return;
    Fill(s_a, SEA_N, 11);
    memcpy(s_b, s_a, SEA_N * sizeof(SeaComplex));
    SeaFFTInv(SEA_N, s_a);
    SeaFFT_SSE(SEA_N, s_b);
    // Original quirk: the two SSE kernels are byte-identical, so the "forward" SSE
    // kernel computes the inverse transform (only the inverse is ever used, by Update).
    CHECK(MaxDiff(s_a, s_b, SEA_N) < 1e-4);
    Fill(s_a, SEA_N, 13);
    memcpy(s_b, s_a, SEA_N * sizeof(SeaComplex));
    SeaFFTInv(SEA_N, s_a);
    SeaFFTInv_SSE(SEA_N, s_b);
    CHECK(MaxDiff(s_a, s_b, SEA_N) < 1e-4);

    Fill(s_a, SEA_N * SEA_N, 17);
    memcpy(s_b, s_a, sizeof(s_a));
    SeaFFT2D(SEA_N, s_a, SeaFFTInv);
    SeaFFT2D_SSE(SEA_N, s_b, SeaFFTInv_SSE);
    CHECK(MaxDiff(s_a, s_b, SEA_N * SEA_N) < 1e-3);
}

static void TestGauss()
{
    CSeaWaves sea;
    double sum = 0, sum2 = 0;
    const int n = 20000;
    for (int i = 0; i < n; i++) {
        double g = sea.Gauss();
        sum += g;
        sum2 += g * g;
    }
    double mean = sum / n, var = sum2 / n - mean * mean;
    CHECK(fabs(mean) < 0.05);
    CHECK(fabs(var - 1.0) < 0.1);
}

int main()
{
    TestTables();
    TestScalarKernels();
    TestSSEKernels();
    TestGauss();
    printf("%d/%d checks passed\n", s_run - s_failed, s_run);
    return s_failed ? 1 : 0;
}
