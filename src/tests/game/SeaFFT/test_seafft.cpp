// test_seafft.cpp OUT TRIALS: game/SeaFFT.cpp's SSE kernels (x86: the asm; x64, or x86 with
// /DSH3_SEAFFT_INTRINSICS: the intrinsics) over random 64 x 64 grids.  Writes, per trial, an FNV-1a 64 hash of the
// output of each transform (1D forward / inverse at n = 64, 32, 16, 8, 4 over the rows, 2D forward / inverse), and
// the complete outputs of the first trial; run_seafft.py compares the files of the builds byte for byte.
#include "../../../silenthunter_root/silenthunter3/src/game/SeaFFT.cpp"
#include <stdlib.h>

// Kernel.h's operator new / delete import EngAlloc / EngFree (not called here): stand-ins without Kernel.dll
static void *TestAlloc(size_t size, const char *, int) { return malloc(size); }
static void TestFree(void *p) { free(p); }
extern "C" void *test_pEngAlloc = (void *)TestAlloc;
extern "C" void *test_pEngFree = (void *)TestFree;
#if defined(_M_X64)
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPEAX_KPEBDH@Z=test_pEngAlloc")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPEAX@Z=test_pEngFree")
#else
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_test_pEngAlloc")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_test_pEngFree")
#endif

static unsigned int s_seed = 0x2468ace1u;
static unsigned int Next() { s_seed = s_seed * 1664525u + 1013904223u; return s_seed; }

// a random float: random sign and mantissa, exponent mostly in 2^-12 .. 2^12, now and then far out, zero or
// denormal (the kernels must agree on every input the game could hand them, and on more)
static float RandFloat()
{
    unsigned int r = Next(), k = Next() % 1000;
    unsigned int e;
    if (k < 5) e = 0;                           // zero / denormal
    else if (k < 15) e = 1 + Next() % 254;      // anywhere
    else e = 115 + Next() % 25;                 // 2^-12 .. 2^12
    unsigned int bits = (r & 0x807fffffu) | (e << 23);
    float f;
    memcpy(&f, &bits, 4);
    return f;
}

static unsigned long long Hash(const void *p, size_t n)
{
    unsigned long long h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < n; i++)
        h = (h ^ ((const unsigned char *)p)[i]) * 0x100000001b3ull;
    return h;
}

__declspec(align(16)) static SeaComplex s_in[SEA_N * SEA_N];
__declspec(align(16)) static SeaComplex s_work[SEA_N * SEA_N];

int main(int argc, char **argv)
{
    if (argc < 3)
        return 2;
    if (g_seaFFT != SeaFFT_SSE || g_seaFFTInv != SeaFFTInv_SSE || g_seaFFT2D != SeaFFT2D_SSE) {
        printf("the SSE kernels were not installed\n");
        return 3;
    }
    FILE *f = fopen(argv[1], "wb");
    if (!f)
        return 4;
    int trials = atoi(argv[2]);
    for (int t = 0; t < trials; t++) {
        for (int i = 0; i < SEA_N * SEA_N; i++) {
            s_in[i].re = RandFloat();
            s_in[i].im = RandFloat();
        }
        unsigned long long h[12];
        int k = 0;
        for (int inv = 0; inv < 2; inv++) {
            SeaFFTFunc fft = inv ? SeaFFTInv_SSE : SeaFFT_SSE;
            for (int n = SEA_N; n >= 4; n >>= 1) {      // 1D over each row (n complex values per call)
                memcpy(s_work, s_in, sizeof(s_in));
                for (int r = 0; r < SEA_N * SEA_N; r += SEA_N)
                    fft(n, s_work + r);
                h[k++] = Hash(s_work, sizeof(s_work));
                if (t == 0)
                    fwrite(s_work, sizeof(s_work), 1, f);
            }
            memcpy(s_work, s_in, sizeof(s_in));         // 2D
            SeaFFT2D_SSE(SEA_N, s_work, fft);
            h[k++] = Hash(s_work, sizeof(s_work));
            if (t == 0)
                fwrite(s_work, sizeof(s_work), 1, f);
        }
        fwrite(h, sizeof(h), 1, f);
    }
    fclose(f);
#if defined(_M_X64) || defined(SH3_SEAFFT_INTRINSICS)
    printf("kernels: intrinsics, %d trials\n", trials);
#else
    printf("kernels: asm, %d trials\n", trials);
#endif
    return 0;
}
