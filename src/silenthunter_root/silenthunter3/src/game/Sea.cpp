// Sea.cpp - FFT ocean waves and sea foam (sh3.exe 0x504720-0x50604f).
// File name guessed. Statistical wave model after Tessendorf: a Phillips spectrum
// h0(k) is built once (Init), animated each frame (Update) and transformed back with
// a 64x64 radix-2 FFT. The FFT kernels have scalar and SSE (inline asm) versions;
// InitSeaFFT (a dynamic initializer) picks the SSE set when cpuid reports SSE.
// Part of sh3.exe (game library); the waves feed the sea surface of WaterObject.cpp.
//
// Result per frame: a 65 x 65 vertex patch covering [-1.5, 1.5] x [-1.5, 1.5] mesh units
// (0.046875 per cell; the patch is periodic, WaterObject tiles and scales it), with heights,
// horizontal "choppy" displacement and normals, and the normals' x / z packed into the 64 x 64
// normal map of the water material.  The animation loops every m_period = 20 s: every
// frequency w(k) is rounded to a multiple of pi / 10 rad/s.
#include <math.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include <stdio.h>
#include <string.h>
#include "Sea.h"

inline unsigned int FtoU(float f)   // (plain `inline`, as Rand01 / FtoB: a `static inline` helper's local COMDAT counts in the object's code span, fullcheck)
{
    f += 8388608.0f;
    return *(unsigned int *)&f & 0x7fffff;
}

inline float Rand01()
{
    return (float)(Random32() * (1.0 / 4294967296.0));
}

inline unsigned char FtoB(float f)
{
    f += 8388608.0f;
    return *(unsigned char *)&f;
}

// Wave tables (.bss 0x5ff180-0x62fc93).
// The three tables SeaFFT2D_SSE / SeaFFTInv_SSE transform use movaps (SeaFFT.cpp), which faults on an address that is
// not 16-aligned: in the original they are 16-aligned only by their place in the image; a freely linked build must
// ask for it (the stage-2 builds crashed in mission load once a layout change put g_seaHeight_a7 at ...8).
float g_seaOmega[SEA_N][SEA_N];                     // 0x5ff180 dispersion w(k)
__declspec(align(16)) SeaComplex g_seaDisp[SEA_N][SEA_N];                 // 0x603180 horizontal displacement (x + iz)
__declspec(align(16)) SeaComplex g_seaSlope_b2[SEA_N][SEA_N];                // 0x60b180 slope (x + iz)
__declspec(align(16)) SeaComplex g_seaHeight_a7[SEA_N][SEA_N];               // 0x613180 height (two-dimensional: sh3.exe forms (row * 64 + col) << 3)
SeaComplex g_seaH0_k6[SEA_N + 1][SEA_N + 1];           // 0x61b180 initial spectrum
float g_seaK_j4[SEA_N][SEA_N][2];                      // 0x623588 scaled wave vectors
// (fableS7 / fableL7: this object ends with the wave tables.  The foam table 0x62b588 is SeaFoam.cpp's,
//  the FFT buffers 0x62f590.., the bit-reversal table and the three function pointers 0x541cb0 are
//  SeaFFT.cpp's (Sea.h declares what Update uses): sh3.exe's Sea "object" is three objects, see the
//  heads of those two files.  With the foam's own 1.5f constant out of this translation unit,
//  CSeaWaves::Update reads the pooled literal as sh3.exe does.)
//
//
//
//

// Built-in defaults of the wave and water-look parameters.  CGameSim::SetupSky (scene.cpp)
// replaces most of them with the environment data attached to the scene's "Sky" object, and
// uses these defaults only when the sky has none.  Most m_XX members are only read by
// WaterObject.cpp (see Sea.h).
// FUNCTION: SH3 0x00504720
void CSeaWaves::SetDefaults()
{
    m_heightScale = 4.0f;
    m_18 = 4.0f;
    m_14 = 0.08f;
    m_1c = 1.0f;
    m_20 = 27.0f;
    m_24 = 33.0f;
    m_normalScale = 1.0f;
    m_2c = 1.0f;
    m_30 = 0.2647f;
    m_34 = 0.5f;
    m_38 = 0.54706f;
    m_3c = 1.0f;
    m_40 = 0.141176f;
    m_44 = 0.3f;
    m_48 = 0.364706f;
    float &dispersion = m_dispersion; dispersion = 0.08f;   // through a reference: the store stays in place
    m_4c = 1.0f;
    m_5c = 337813.0f;
    m_58 = 0xf8;
    m_50 = 8.0f;
    m_54 = 3.0f;
    m_amplitude = 256.0f;
    m_windSpeed = 10.0f;
    m_smallWaves = 0.00005f;
    m_choppiness = 0.01f;
    m_windDir[0] = 0.7f;
    m_windDir[1] = 0.0f;
    m_windDir[2] = 0.7f;
    m_cutoff = 3.0f;
    m_cutoffScale = 0.0f;
    m_timeScale = 1.0f;
    m_60 = 1.0f;
    m_64 = 0.0f;
    m_68 = 1.0f;
    m_6c = 5.0f;
}

// FUNCTION: SH3 0x00504800 (fableX7: one product, u1 through a reference; was STUB, pop esi / fxch order)
float CSeaWaves::Gauss()
{
    // Box-Muller.  FITTED: u1 through a reference (its temporary has a home, so c2 sinks the radius behind the call
    // and uses fastcos's result in place; a plain u1 is forwarded and pins the logarithm in front of the call, a `c`
    // local makes a copy of fastcos's result that is scheduled in front of `pop esi`; codegen-recipes item 190).
    const float &u1 = (float)(Rand01() * 0.9999900000002526) + 0.00001f;   // exact double sh3.exe loads
    return fastcos((float)(Rand01() * 6.283175005188241) + 0.00001f) * (float)sqrt(-2.0f * (float)log(u1));   // exact double
}

// Build the initial spectrum h0(k) on the 65 x 65 wave-vector grid (k = 2 pi (x, z), x, z in
// -32..32).  Phillips spectrum: L = V^2 / g (V = m_windSpeed, g = 9.8),
//   |h0(k)| = sqrt(A / 2 * exp(-1 / (k L)^2 - (k l)^2) * (k^ . w)^2 / k^4),  l = L * m_smallWaves,
// times two independent Gaussian randoms (real, imaginary).  Wave vectors with |x|, |z| <=
// m_cutoff are damped linearly towards the centre (by m_cutoffScale; the default 0 removes them).
// Also stores the choppiness-scaled wave vectors and the dispersion w = sqrt(g k) * m_dispersion,
// rounded to a multiple of pi / 10.
// FUNCTION: SH3 0x00504890
void CSeaWaves::Init()
{
    m_period = 20.0f;
    float L = m_windSpeed * m_windSpeed * (1.0f / 9.8f);
    float l = L * m_smallWaves;
    for (int z = -32; z <= 32; z++) {
        float kz = z * 6.283185f;
        int az = abs(z);
        for (int x = -32; x <= 32; x++) {
            float k[3];
            k[0] = x * 6.283185f;
            k[1] = 0.0f;
            k[2] = kz;
            float kl = Normalize(k, k);
            if (kl < 1e-8f)
                kl = 1e-8f;
            float kL = kl * L;
            float kw = kl * l;
            float dot = (k[0] * m_windDir[0] + k[2] * m_windDir[2]) / (kl * kl);
            float amp = (float)sqrt((float)(exp(-1.0f / (kL * kL) - kw * kw) * dot * dot) * m_amplitude * 0.5f);
            if ((float)az <= m_cutoff && (float)abs(x) <= m_cutoff) {
                int ax = abs(x);
                amp = (float)(__max(az, ax) * m_cutoffScale) / m_cutoff * amp;
            }
            SeaComplex h;
            h.re = Gauss() * amp;
            h.im = Gauss() * amp;
            g_seaH0_k6[z + 32][x + 32] = h;
            if (z < 32 && x < 32) {
                g_seaK_j4[z + 32][x + 32][0] = k[0] * m_choppiness * 3.0f;
                g_seaK_j4[z + 32][x + 32][1] = k[2] * m_choppiness * 3.0f;
                g_seaOmega[z + 32][x + 32] =
                    FtoU((float)sqrt(kl * 9.8f) * m_dispersion * 3.1830990f) * 0.31415924f;
            }
        }
    }
    m_time = 0.0f;
}

inline void SetVector(float *v, float x, float y, float z) { v[0] = x; v[1] = y; v[2] = z; }
// Advance the waves by dt (times m_timeScale): h(k, t) = h0(k) e^(iwt) + conj(h0(-k)) e^(-iwt),
// the slope (i k h) and the horizontal displacement from it, three inverse 2D FFTs, then the
// mesh vertices (height negated into y), the normals and the normal map texels.
// FUNCTION: SH3 0x00504b30 (MATCH since the foam is an object of its own, fableL7: the 2 relocation errors were the 1.5f of the foam's plain constant; fableS2: the three tables two-dimensional, the row index
//   outside the inner loop, the mesh through SetVector and a vertex index: the second and third loop are sh3.exe's);
//   fableS7: c1 numbers a local at its FIRST REFERENCE and the operand keys follow the numbers (fx < s < c < re < im < fz),
//   x is derived from the counter (its increment stands with the induction updates), xi a local (one rotation pick).
//   Left: sh3.exe reads the pooled 1.5f 0x52aaac here and CSeaFoam::Update Sea's own 0x530a04: two objects (link level))
void CSeaWaves::Update(float dt)
{
    m_time += dt * m_timeScale;
    while (m_time > m_period)
        m_time -= m_period;
    int z, x;
    float fx = 0.0f, s = 0.0f, c = 0.0f;   // FITTED: dead initialisers, they number fx / s / c in front of re / im (operand order of the products)
    z = -32;
    for (int iz = 0; iz < SEA_N; iz++, z++) {
        int zi = z & 63;
        for (int ix = 0; ix < SEA_N; ix++) {
            x = ix - 32;
            float wt = g_seaOmega[z + 32][ix] * m_time;
            c = fastcos(wt);
            s = fastsin(wt);
            int xi = x & 63;
            SeaComplex *b = &g_seaH0_k6[32 - z][SEA_N - ix];
            SeaComplex *a = &g_seaH0_k6[z + 32][ix];
            float re = (b->re + a->re) * c - (b->im + a->im) * s;
            g_seaHeight_a7[zi][xi].re = re;
            float im = (a->im - b->im) * c + (a->re - b->re) * s;
            g_seaHeight_a7[zi][xi].im = im;
            fx = (float)x;
            float fz = (float)z;
            g_seaSlope_b2[zi][xi].re = (-(im * fx) - fz * re) * 6.283185f;
            g_seaSlope_b2[zi][xi].im = (re * fx - fz * im) * 6.283185f;
            g_seaDisp[zi][xi].re = im * g_seaK_j4[z + 32][ix][0] + re * g_seaK_j4[z + 32][ix][1];
            g_seaDisp[zi][xi].im = im * g_seaK_j4[z + 32][ix][1] - re * g_seaK_j4[z + 32][ix][0];
        }
    }
    g_seaFFT2D(SEA_N, g_seaHeight_a7[0], g_seaFFTInv);
    g_seaFFT2D(SEA_N, g_seaSlope_b2[0], g_seaFFTInv);
    g_seaFFT2D(SEA_N, g_seaDisp[0], g_seaFFTInv);

    float (*norms)[3] = m_mesh->norms;
    float (*verts)[3] = m_mesh->verts;
    float ny = m_heightScale * 3.0f / (m_normalScale * m_14);
    for (z = 0; z <= SEA_N; z++) {
        int rz = g_seaBitRev_x5[z & 63];
        float fz = z * 0.046875f - 1.5f;
        for (x = 0; x <= SEA_N; x++) {
            int rx = g_seaBitRev_x5[x & 63];
            int k = z * (SEA_N + 1) + x;
            SetVector(verts[k], x * 0.046875f - 1.5f + g_seaDisp[rz][rx].re, -g_seaHeight_a7[rz][rx].re, fz + g_seaDisp[rz][rx].im);
            SetVector(norms[k], g_seaSlope_b2[rz][rx].re, ny, g_seaSlope_b2[rz][rx].im);
            Normalize(norms[k], norms[k]);
        }
    }
    unsigned char *p = (unsigned char *)*(void **)((char *)m_mesh->materials[0]->textures[0] + 0x3c);
    float (*row)[3] = norms;
    for (z = 0; z < SEA_N; z++) {
        for (x = 0; x < SEA_N; x++) {
            p[0] = FtoB(row[x][0] * 1275.0f + 127.55f);
            p[1] = FtoB(row[x][2] * 1275.0f + 127.55f);
            p += 4;
        }
        row += SEA_N + 1;
    }
}

// FUNCTION: SH3 0x00505090
CSeaWaves::CSeaWaves()
{
    SetDefaults();
    m_mesh = 0;
}

// (CSeaFoam 0x5050b0-0x50570f: SeaFoam.cpp.  The FFT 0x505710-0x50604f: SeaFFT.cpp.)
#if _MSC_VER >= 1900   // VS2022: the alignment SeaFFT.cpp's movaps need (build_exe.py checks the VC7.1 build's map for the same)
static_assert(__alignof(g_seaDisp) == 16 && __alignof(g_seaSlope_b2) == 16 && __alignof(g_seaHeight_a7) == 16, "Sea: movaps buffers");
#endif
