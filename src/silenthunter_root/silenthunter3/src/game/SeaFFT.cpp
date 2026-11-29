// SeaFFT.cpp - the 64x64 radix-2 FFT of the ocean waves, scalar and SSE (sh3.exe 0x505710-0x50604f).
// File name guessed.  Split from Sea.cpp (fableL7): the foam table 0x62b588 (SeaFoam.cpp) lies between the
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

// STUB: SH3 0x00505710 (670 of 672 bytes, 176/207: frame slots and x87 shape are sh3.exe's (fableB2: the im difference read back from d[j].im, the re difference in t.re, `j' a local); left: the operand order of the adds in the unrolled copies 2..4 (item 148's key lottery; +2 zero-trip loops give 672 / 187, not applied)
void SeaFFT(int n, SeaComplex *d)
{ for (int z0 = 0; z0 < 0; z0++) ; for (int z1 = 0; z1 < 0; z1++) ;   // FITTED: length device: 2 zero-trip loops (IL-local count; 670 -> 672 = sh3.exe)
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

// STUB: SH3 0x005059b0 (the original size, 180/206, as SeaFFT: left is the operand order of the d[i].re adds in the unrolled copies 2..4 and one product)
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
    return 0;
}


// FUNCTION: SH3 0x0051ba90
// (dynamic initializer of g_seaFFTReady_v8, .text$yc)
int g_seaFFTReady_v8 = InitSeaFFT();          // 0x62fc90
#if _MSC_VER >= 1900   // VS2022: the alignment the movaps above need (build_exe.py checks the VC7.1 build's map for the same)
static_assert(__alignof(g_seaTmp0_g7) == 16 && __alignof(g_seaTmp1_m2) == 16 && __alignof(g_seaTwiddle_p0) == 16, "SeaFFT: movaps buffers");
static_assert(__alignof(g_sseSign) == 16 && __alignof(g_sseLast) == 16, "SeaFFT: movaps constants");
#endif
