// Sea.h - FFT ocean waves (Tessendorf) and sea foam (Sea.cpp, sh3.exe 0x504720-0x50604f).
// The file name is a guess; the classes are used by WaterObject.cpp.  Part of sh3.exe (game
// library); code split over Sea.cpp (waves), SeaFoam.cpp and SeaFFT.cpp.
#ifndef GAME_SEA_H
#define GAME_SEA_H

#include "../Kernel/Kernel.h"

#define SEA_N 64                // FFT grid size

struct SeaComplex
{
    float re, im;
};

// Mesh the waves are written to (an sObject-derived geometry; only the fields used here).
struct SeaMesh
{
    char _pad_0x00[0x38];
    float (*verts)[3];          // +0x38 (SEA_N+1)^2 positions
    float (*norms)[3];          // +0x3c (SEA_N+1)^2 normals
    char _pad_0x40[0x5c - 0x40];
    sMaterial **materials;      // +0x5c [0]: normal map material
    void *_unk_0x60;            // +0x60
    unsigned int *colors;       // +0x64 (foam alpha per vertex)
};

// Wave simulation (vtable 0x530744, emitted by WaterObject.cpp; size 0x9c).
class CSeaWaves
{
public:
    CSeaWaves();                                 // 0x505090
    ~CSeaWaves() {}
    virtual void Init();                    // 0x504890 (recomputes the spectrum)

    void SetDefaults();                     // 0x504720
    float Gauss();                          // 0x504800
    void Update(float dt);                  // 0x504b30

    float m_time;           // +0x04 seconds into the loop
    float m_period;         // +0x08 loop length, 20 s
    SeaMesh *m_mesh;        // +0x0c output mesh (set by CWaterObject)
    // Uses below are from WaterObject.cpp (tile = one copy of the periodic wave patch).
    float m_heightScale;    // +0x10 despite the name: x size factor of a tile (tile width = 3 * this, scene units)
    float m_14;             // +0x14 vertical scale of the wave heights (GetHeight, foam, normals' y)
    float m_18;             // +0x18 z size factor of a tile (tile depth = 3 * this)
    float m_1c;             // +0x1c vertex shader constant c1.w (meaning unknown)
    float m_20;             // +0x20 bump map tiling, x
    float m_24;             // +0x24 bump map tiling, z
    float m_normalScale;    // +0x28 normal scaling (normals' y, shader c10.z with m_2c)
    float m_2c;             // +0x2c
    float m_30;             // +0x30 water colour A (r, g, b, a = m_30..m_3c): pixel c1 above water, c0 below
    float m_34;             // +0x34
    float m_38;             // +0x38
    float m_3c;             // +0x3c
    float m_40;             // +0x40 water colour B (m_40..m_4c): pixel c0 above water, c1 below
    float m_44;             // +0x44
    float m_48;             // +0x48
    float m_4c;             // +0x4c
    float m_50;             // +0x50 specular exponent above water (shader c8.z)
    float m_54;             // +0x54 specular exponent under water
    unsigned char m_58;     // +0x58 fill byte of the bump map at Reset
    float m_5c;             // +0x5c distance-drop radius: tiles drop by d^2 / (2 * m_5c) (presumably the earth's curvature)
    float m_60;             // +0x60 bump-env luminance scale / colour alpha (c0.a)
    float m_64;             // +0x64 bump-env luminance offset / colour alpha (c1.a)
    float m_68;             // +0x68 bump-env matrix scale (* 0.1)
    float m_6c;             // +0x6c bump scroll speed factor
    float m_amplitude;      // +0x70 Phillips constant A (default 256)
    float m_windSpeed;      // +0x74 V in L = V^2 / g (default 10; m/s presumably)
    float m_smallWaves;     // +0x78 small-wave suppression factor
    float m_cutoff;         // +0x7c low-frequency damping radius (grid units)
    float m_cutoffScale;    // +0x80 amplitude factor at the damping edge (0: low frequencies removed)
    float m_dispersion;     // +0x84 scales w = sqrt(g k) (default 0.08)
    float m_choppiness;     // +0x88 horizontal displacement factor (default 0.01)
    float m_windDir[3];     // +0x8c wind direction (x, -, z), default (0.7, 0, 0.7)
    float m_timeScale;      // +0x98 animation speed factor
};

// Foam texture animation (no vtable; size 0x7c).
class CSeaFoam
{
public:
    CSeaFoam();             // 0x5050b0
    ~CSeaFoam();            // 0x505200
    void Update(SeaMesh *mesh, float dt, bool night, float scale);  // 0x505240

    bool m_enabled;         // +0x00
    float m_04;             // +0x04 foam build-up rate factor
    float m_08;             // +0x08 (unknown)
    float m_minSlope;       // +0x0c crest threshold range, in units of 1.5 (see SeaFoam.cpp)
    float m_maxSlope;       // +0x10
    float m_14;             // +0x14 (unknown, default 40)
    float m_18;             // +0x18 (unknown)
    unsigned int m_dayColor;    // +0x1c foam colour 0xAARRGGBB (written as the vertex colour)
    unsigned int m_nightColor;  // +0x20
    float m_minWind;        // +0x24 no foam below this wind speed
    sTexture *m_frames[12]; // +0x28 data/Misc/SeaFoam01..12.tga
    sTexture *m_frame;      // +0x58 current animation frame
    sTexture *m_peak;       // +0x5c data/Misc/Peak.tga
    int m_frameCount;       // +0x60 12
    float m_fps;            // +0x64 9 frames per second
    float m_frameTime;      // +0x68 animation position in frames
    float m_scroll;         // +0x6c 0..1 texture scroll (scrolls at m_scrollSpeed per second)
    float m_scrollSpeed;    // +0x70
    bool m_active;          // +0x74 foam currently shown
    float m_wind;           // +0x78 current wind speed (set by the owner)
};

// FFT kernels (scalar defaults, replaced by the SSE versions when cpuid reports SSE).
typedef void (*SeaFFTFunc)(int n, SeaComplex *data);
typedef void (*SeaFFT2DFunc)(int n, SeaComplex *data, SeaFFTFunc fft);
extern SeaFFTFunc g_seaFFT;
extern SeaFFTFunc g_seaFFTInv;
extern SeaFFT2DFunc g_seaFFT2D;

void SeaFFT(int n, SeaComplex *d);                              // 0x505710
void SeaFFTInv(int n, SeaComplex *d);                           // 0x5059b0
void SeaFFT2D(int n, SeaComplex *d, SeaFFTFunc fft);            // 0x505c50
void SeaFFT_SSE(int n, SeaComplex *d);                          // 0x505cf0
void SeaFFTInv_SSE(int n, SeaComplex *d);                       // 0x505db0
void SeaFFT2D_SSE(int n, SeaComplex *d, SeaFFTFunc fft);        // 0x505e70
int InitSeaFFT();                                               // 0x505f60

extern SeaComplex g_seaTwiddle_p0[SEA_N];      // 0x62f990: [n + j] = e^(i*pi*j/n)
extern unsigned int g_seaBitRev_x5[SEA_N];     // 0x62fb90

#endif
