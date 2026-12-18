// SeaFFT.cpp - the 64x64 radix-2 FFT of the ocean waves, scalar and SSE (sh3.exe 0x505710-0x50604f).
// File name guessed.  Split from Sea.cpp:
// wave tables and these 16-aligned buffers 0x62f590 at an address that is 8 mod 16, so it is not in one
// .bss section with them (an object's .bss is aligned as its strictest member), and the wave tables come
// in front of it: three objects in the order waves, foam, FFT, as the code is.
// Part of sh3.exe (game library).  The 1D kernels are decimation-in-frequency radix-2 FFTs that
// leave their output in bit-reversed order (CSeaWaves::Update reads the results through
// g_seaBitRev_x5); the 2D transform runs the 1D kernel over the 64 columns, then the 64 rows.
#include <math.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include <stdio.h>
#include <string.h>
#include "Sea.h"

__declspec(align(16)) SeaComplex g_seaTmp0_g7[SEA_N];  // 0x62f590 FFT column buffers
__declspec(align(16)) SeaComplex g_seaTmp1_m2[SEA_N];  // 0x62f790
__declspec(align(16)) SeaComplex g_seaTwiddle_p0[SEA_N];   // 0x62f990
unsigned int g_seaBitRev_x5[SEA_N];                    // 0x62fb90

SeaFFTFunc g_seaFFT = SeaFFT;               // 0x541cb0
SeaFFTFunc g_seaFFTInv = SeaFFTInv;         // 0x541cb4
SeaFFT2DFunc g_seaFFT2D = SeaFFT2D;         // 0x541cb8

// FUNCTION: SH3 0x00505710
void SeaFFT(int n, SeaComplex *d)
{
    n >>= 1;
    for (int i = 0; i < n; i++) {
        int j = n + i;
        SeaComplex t = d[i];
        d[i].re = d[j].re + d[i].re;
        d[i].im = d[j].im + d[i].im;
        t.re -= d[j].re; d[j].re = t.re;   // the difference stays in t.re (on the x87 stack) for the first product
        d[j].im = t.im - d[j].im;          // .. the im difference lives in d[j].im (c2 spills its CSE into the dead `n' slot)
        t.re = t.re * g_seaTwiddle_p0[j].re + d[j].im * g_seaTwiddle_p0[j].im;
        d[j].im = d[j].im * g_seaTwiddle_p0[j].re - g_seaTwiddle_p0[j].im * d[j].re;   // d[j].re re-read: the store above killed it
        d[j].re = t.re;
    }
    if (n == 1)
        return;
    SeaFFT(n, d);
    SeaFFT(n, d + n);
}

// FUNCTION: SH3 0x005059b0
void SeaFFTInv(int n, SeaComplex *d)
{
    n >>= 1;
    for (int i = 0; i < n; i++) {
        int j = n + i;
        SeaComplex t = d[i];
        d[i].re = d[j].re + d[i].re;
        d[i].im = d[j].im + d[i].im;
        t.re -= d[j].re; d[j].re = t.re;
        d[j].im = t.im - d[j].im;
        t.re = t.re * g_seaTwiddle_p0[j].re - d[j].im * g_seaTwiddle_p0[j].im;
        d[j].im = d[j].im * g_seaTwiddle_p0[j].re + g_seaTwiddle_p0[j].im * d[j].re;
        d[j].re = t.re;
    }
    if (n == 1)
        return;
    SeaFFTInv(n, d);
    SeaFFTInv(n, d + n);
}

// 2D FFT of a 64 x 64 array in place: columns through a contiguous buffer, then rows.
// FUNCTION: SH3 0x00505c50
void SeaFFT2D(int n, SeaComplex *d, SeaFFTFunc fft)
{
    int i, j;
    for (i = 0; i < SEA_N; i++) {
        for (j = 0; j < SEA_N; j++)
            g_seaTmp0_g7[j] = d[j * SEA_N + i];
        fft(n, g_seaTmp0_g7);
        for (j = 0; j < SEA_N; j++)
            d[j * SEA_N + i] = g_seaTmp0_g7[j];
    }
    for (i = 0; i < SEA_N; i++)
        fft(n, d + i * SEA_N);
}

__declspec(align(16)) float g_sseSign[4] = { -1.0f, 1.0f, -1.0f, 1.0f };   // 0x541cc0
__declspec(align(16)) float g_sseLast[4] = { 1.0f, 1.0f, -1.0f, -1.0f };   // 0x541cd0

#if defined(_M_X64) || defined(SH3_SEAFFT_INTRINSICS)
// x64 (X3 round 2b; no inline asm there): the three SSE kernels below in intrinsics, operation for operation the
// arithmetic of the asm in the #else branch (the same loads, shuffles, products, sums and stores in the same order),
// so the results are equal bit for bit.  x86 keeps the asm; src/tests/game/run_seafft.py builds both (x86 asm,
// x86 and x64 intrinsics) and compares their outputs.  SH3_SEAFFT_INTRINSICS: the test's x86 intrinsics build.
#include <intrin.h>
#include <xmmintrin.h>

// One radix-2 pass over 2n complex values: d[i] = d[i] + d[i + n], d[i + n] = (d[i] - d[i + n]) * twiddle[n + i],
// two complex values per step.  As the asm: the product is (tw.im tw.re) * (di di) * (-1 1) + (dr dr) * tw.
static void SeaFFTPass_SSE(int n, SeaComplex *d)
{
    const __m128 sign = _mm_load_ps(g_sseSign);
    int c = 0, e = n;
    do {
        __m128 a = _mm_load_ps(&d[c].re);
        __m128 b = _mm_load_ps(&d[e].re);
        __m128 tw = _mm_load_ps(&g_seaTwiddle_p0[e].re);
        _mm_store_ps(&d[c].re, _mm_add_ps(a, b));
        __m128 diff = _mm_sub_ps(a, b);
        __m128 re = _mm_shuffle_ps(diff, diff, 0xa0);
        __m128 im = _mm_shuffle_ps(diff, diff, 0xf5);
        __m128 ts = _mm_shuffle_ps(tw, tw, 0xb1);
        _mm_store_ps(&d[e].re, _mm_add_ps(_mm_mul_ps(_mm_mul_ps(ts, im), sign), _mm_mul_ps(re, tw)));
        c += 2;
        e += 2;
    } while (c != n);
}

// The last pass (spans of 2, twiddle 1) over d[0..3]: (a + b, a - b) of the pairs (d[0], d[1]) and (d[2], d[3]).
static void SeaFFTLast_SSE(SeaComplex *d)
{
    const __m128 last = _mm_load_ps(g_sseLast);
    __m128 x1 = _mm_load_ps(&d[0].re);
    __m128 x2 = _mm_load_ps(&d[2].re);
    __m128 x3 = _mm_shuffle_ps(x1, x1, 0xee);
    __m128 x4 = _mm_shuffle_ps(x2, x2, 0xee);
    x1 = _mm_shuffle_ps(x1, x1, 0x44);
    x2 = _mm_shuffle_ps(x2, x2, 0x44);
    x3 = _mm_mul_ps(x3, last);
    x4 = _mm_mul_ps(x4, last);
    _mm_store_ps(&d[0].re, _mm_add_ps(x1, x3));
    _mm_store_ps(&d[2].re, _mm_add_ps(x2, x4));
}

// FUNCTION: SH3 0x00505cf0
void SeaFFT_SSE(int n, SeaComplex *d)
{
    for (;;) {
        n >>= 1;
        SeaFFTPass_SSE(n, d);
        if (n == 2)
            break;
        SeaFFT_SSE(n, d);
        d += n;
    }
    SeaFFTLast_SSE(d);
}

// FUNCTION: SH3 0x00505db0
void SeaFFTInv_SSE(int n, SeaComplex *d)   // (the original's SSE inverse is the forward kernel: g_sseSign, as SeaFFT_SSE)
{
    for (;;) {
        n >>= 1;
        SeaFFTPass_SSE(n, d);
        if (n == 2)
            break;
        SeaFFTInv_SSE(n, d);
        d += n;
    }
    SeaFFTLast_SSE(d);
}

// FUNCTION: SH3 0x00505e70
void SeaFFT2D_SSE(int n, SeaComplex *d, SeaFFTFunc fft)
{
    int col;
    for (col = 0; col < SEA_N; col += 2) {
        // columns col and col + 1, two rows (0x200 bytes apart) per step, into the two buffers; the row step is
        // n * 16 bytes and the count n * 8 bytes of buffer, as the asm (n is SEA_N)
        char *p = (char *)(d + col);
        int c;
        for (c = 0; c != n * 8; c += 0x10, p += n * 16) {
            __m128 x1 = _mm_load_ps((float *)p);
            __m128 x2 = _mm_load_ps((float *)(p + 0x200));
            _mm_store_ps((float *)((char *)g_seaTmp0_g7 + c), _mm_shuffle_ps(x1, x2, 0x44));
            _mm_store_ps((float *)((char *)g_seaTmp1_m2 + c), _mm_shuffle_ps(x1, x2, 0xee));
        }
        fft(n, g_seaTmp0_g7);
        fft(n, g_seaTmp1_m2);
        p = (char *)(d + col);
        for (c = 0; c != n * 8; c += 0x10, p += n * 16) {
            __m128 x1 = _mm_load_ps((float *)((char *)g_seaTmp0_g7 + c));
            __m128 x2 = _mm_load_ps((float *)((char *)g_seaTmp1_m2 + c));
            _mm_store_ps((float *)p, _mm_shuffle_ps(x1, x2, 0x44));
            _mm_store_ps((float *)(p + 0x200), _mm_shuffle_ps(x1, x2, 0xee));
        }
    }
    for (col = 0; col < SEA_N; col++)
        fft(n, d + col * SEA_N);
}

// The SSE kernels if cpuid reports SSE (edx bit 25), as the asm in InitSeaFFT (always so on x64).
static void SeaFFTSelect()
{
    int r[4];
    __cpuid(r, 0);
    if (!r[0])
        return;
    __cpuid(r, 1);
    if (!(r[3] & 0x2000000))
        return;
    g_seaFFT = SeaFFT_SSE;
    g_seaFFTInv = SeaFFTInv_SSE;
    g_seaFFT2D = SeaFFT2D_SSE;
}
#else
// FUNCTION: SH3 0x00505cf0
void SeaFFT_SSE(int n, SeaComplex *d)
{
    for (;;) {
        n >>= 1;
        __asm {
            mov edx, n
            mov eax, d
            xor ecx, ecx
            movaps xmm5, g_sseSign
        lp:
            movaps xmm1, [eax + ecx * 8]
            movaps xmm2, [eax + edx * 8]
            movaps xmm3, g_seaTwiddle_p0[edx * 8]
            movaps xmm4, xmm1
            addps xmm4, xmm2
            subps xmm1, xmm2
            movaps [eax + ecx * 8], xmm4
            add ecx, 2
            add edx, 2
            movaps xmm4, xmm1
            movaps xmm2, xmm3
            shufps xmm4, xmm4, 0xa0
            shufps xmm1, xmm1, 0xf5
            shufps xmm2, xmm2, 0xb1
            mulps xmm4, xmm3
            mulps xmm2, xmm1
            mulps xmm2, xmm5
            addps xmm2, xmm4
            movaps [eax + edx * 8 - 0x10], xmm2
            cmp ecx, n
            jne lp
        }
        if (n == 2)
            break;
        SeaFFT_SSE(n, d);
        d += n;
    }
    __asm {
        movaps xmm1, [eax]
        movaps xmm3, xmm1
        movaps xmm4, xmm2
        shufps xmm1, xmm1, 0x44
        shufps xmm2, xmm2, 0x44
        shufps xmm3, xmm3, 0xee
        shufps xmm4, xmm4, 0xee
        mulps xmm3, g_sseLast
        mulps xmm4, g_sseLast
        addps xmm1, xmm3
        addps xmm2, xmm4
        movaps [eax], xmm1
        movaps [eax + 0x10], xmm2
    }
}

// FUNCTION: SH3 0x00505db0
void SeaFFTInv_SSE(int n, SeaComplex *d)
{
    for (;;) {
        n >>= 1;
        __asm {
            mov edx, n
            mov eax, d
            xor ecx, ecx
            movaps xmm5, g_sseSign
        lp:
            movaps xmm1, [eax + ecx * 8]
            movaps xmm2, [eax + edx * 8]
            movaps xmm3, g_seaTwiddle_p0[edx * 8]
            movaps xmm4, xmm1
            addps xmm4, xmm2
            subps xmm1, xmm2
            movaps [eax + ecx * 8], xmm4
            add ecx, 2
            add edx, 2
            movaps xmm4, xmm1
            movaps xmm2, xmm3
            shufps xmm4, xmm4, 0xa0
            shufps xmm1, xmm1, 0xf5
            shufps xmm2, xmm2, 0xb1
            mulps xmm4, xmm3
            mulps xmm2, xmm1
            mulps xmm2, xmm5
            addps xmm2, xmm4
            movaps [eax + edx * 8 - 0x10], xmm2
            cmp ecx, n
            jne lp
        }
        if (n == 2)
            break;
        SeaFFTInv_SSE(n, d);
        d += n;
    }
    __asm {
        movaps xmm1, [eax]
        movaps xmm3, xmm1
        movaps xmm4, xmm2
        shufps xmm1, xmm1, 0x44
        shufps xmm2, xmm2, 0x44
        shufps xmm3, xmm3, 0xee
        shufps xmm4, xmm4, 0xee
        mulps xmm3, g_sseLast
        mulps xmm4, g_sseLast
        addps xmm1, xmm3
        addps xmm2, xmm4
        movaps [eax], xmm1
        movaps [eax + 0x10], xmm2
    }
}

// FUNCTION: SH3 0x00505e70
void SeaFFT2D_SSE(int n, SeaComplex *d, SeaFFTFunc fft)
{
    int col;
    for (col = 0; col < SEA_N; col += 2) {
        __asm {
            mov eax, d
            mov ecx, col
            mov edx, n
            lea eax, [eax + ecx * 8]
            xor ecx, ecx
            shl edx, 3
        l1:
            movaps xmm1, [eax]
            movaps xmm2, [eax + 0x200]
            movaps xmm3, xmm1
            shufps xmm1, xmm2, 0x44
            shufps xmm3, xmm2, 0xee
            movaps g_seaTmp0_g7[ecx], xmm1
            movaps g_seaTmp1_m2[ecx], xmm3
            add ecx, 0x10
            lea eax, [eax + edx * 2]
            cmp ecx, edx
            jne l1
        }
        fft(n, g_seaTmp0_g7);
        fft(n, g_seaTmp1_m2);
        __asm {
            mov eax, d
            mov ecx, col
            mov edx, n
            lea eax, [eax + ecx * 8]
            xor ecx, ecx
            shl edx, 3
        l2:
            movaps xmm1, g_seaTmp0_g7[ecx]
            movaps xmm2, g_seaTmp1_m2[ecx]
            movaps xmm3, xmm1
            shufps xmm1, xmm2, 0x44
            shufps xmm3, xmm2, 0xee
            movaps [eax], xmm1
            movaps [eax + 0x200], xmm3
            add ecx, 0x10
            lea eax, [eax + edx * 2]
            cmp ecx, edx
            jne l2
        }
    }
    for (col = 0; col < SEA_N; col++)
        fft(n, d + col * SEA_N);
}
#endif

// Static initialisation: the twiddle factors (stored per butterfly span, [span + j] =
// e^(i pi j / span); the span is taken from the float exponent of k) and the 6-bit bit-reversal
// table, then the SSE kernels are installed if cpuid reports SSE (edx bit 25).
// FUNCTION: SH3 0x00505f60
int InitSeaFFT()
{
    int i = 0;
    unsigned int *rev = g_seaBitRev_x5;
    for (int k = SEA_N - 1; k > 0; k--, rev++) {
        *rev = 0;
        float f = (float)k;
        *(unsigned int *)&f = *(unsigned int *)&f * 2 - 0x7f000000;
        int span = 1 << (*(unsigned char *)((char *)&f + 3));
        int j = (span - 1) & i;
        float a = j * 3.1415925f / span;
        g_seaTwiddle_p0[span + j].re = (float)cos(a);
        g_seaTwiddle_p0[span + j].im = (float)sin(a);
        unsigned int b = 1;
        for (int bit = SEA_N / 2; bit; bit >>= 1, b <<= 1)
            if (i & bit)
                *rev |= b;
        i++;

    }
    g_seaBitRev_x5[SEA_N - 1] = SEA_N - 1;
#if defined(_M_X64) || defined(SH3_SEAFFT_INTRINSICS)
    SeaFFTSelect();
#else
    __asm {
        push eax
        push ebx
        push ecx
        push edx
        xor eax, eax
        cpuid
        test eax, eax
        je nosse
        mov eax, 1
        cpuid
        test edx, 0x2000000
        je nosse
        mov g_seaFFT, offset SeaFFT_SSE
        mov g_seaFFTInv, offset SeaFFTInv_SSE
        mov g_seaFFT2D, offset SeaFFT2D_SSE
    nosse:
        pop edx
        pop ecx
        pop ebx
        pop eax
    }
#endif
    return 0;
}


// FUNCTION: SH3 0x0051ba90
// (dynamic initializer of g_seaFFTReady_v8, .text$yc)
int g_seaFFTReady_v8 = InitSeaFFT();          // 0x62fc90
#if _MSC_VER >= 1900   // VS2022: the alignment the movaps above need (build_exe.py checks the VC7.1 build's map for the same)
static_assert(__alignof(g_seaTmp0_g7) == 16 && __alignof(g_seaTmp1_m2) == 16 && __alignof(g_seaTwiddle_p0) == 16, "SeaFFT: movaps buffers");
static_assert(__alignof(g_sseSign) == 16 && __alignof(g_sseLast) == 16, "SeaFFT: movaps constants");
#endif
