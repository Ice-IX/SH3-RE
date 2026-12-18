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

// The mesh the waves are written to is the water object's sGeometry: vertices, normals, materials[0] (the normal
// map in textures[0]'s pixels; the foam in textures[2] / [3]) and vertexColors, a colour per vertex (the foam alpha).
// Wave simulation (vtable 0x530744, emitted by WaterObject.cpp; size 0x9c).
class CSeaWaves
{
public:
    CSeaWaves();                                 // 0x505090
    ~CSeaWaves() {}
    virtual void Init();                    // 0x504890 (recomputes the spectrum)

    void SetDefaults();                     // 0x504720
    x87float Gauss();                        // 0x504800
    void Update(float dt);                  // 0x504b30

    float m_time;           // +0x04 seconds into the loop
    float m_period;         // +0x08 loop length, 20 s
    sGeometry *m_mesh;        // +0x0c output mesh (set by CWaterObject)
    // Uses below are from WaterObject.cpp (tile = one copy of the periodic wave patch).
    float m_heightScale;    // +0x10 despite the name: x size factor of a tile (tile width = 3 * this, scene units)
    float m_scaleY;         // +0x14 EnvData ScaleY: vertical scale of the wave heights (GetHeight, foam, normals' y)
    float m_scaleZ;         // +0x18 EnvData ScaleZ: z size factor of a tile (tile depth = 3 * this)
    float m_vsC1W;          // +0x1c vertex shader constant c1.w (the constructor sets 1; CWaterObject passes it; meaning unknown)
    float m_bumpU;          // +0x20 bump map tiling, x (EnvData BumpU)
    float m_bumpV;          // +0x24 bump map tiling, z (EnvData BumpV)
    float m_normalScale;    // +0x28 normal scaling (normals' y, shader c10.z with m_scaleNormal)
    float m_scaleNormal;    // +0x2c EnvData ScaleNormal
    float m_lightColorR;    // +0x30 water colour A, EnvData LightColor (r, g, b, a): pixel c1 above water, c0 below
    float m_lightColorG;    // +0x34
    float m_lightColorB;    // +0x38
    float m_lightColorA;    // +0x3c
    float m_darkColorR;     // +0x40 water colour B, EnvData DarkColor: pixel c0 above water, c1 below
    float m_darkColorG;     // +0x44
    float m_darkColorB;     // +0x48
    float m_darkColorA;     // +0x4c
    float m_fresnel;        // +0x50 EnvData Fresnel: specular exponent above water (shader c8.z)
    float m_fresnelUW;      // +0x54 EnvData FresnelUW: specular exponent under water
    unsigned char m_waterOpacity; // +0x58 EnvData WaterOpacity: fill byte of the bump map at Reset
    float m_earthRadius;    // +0x5c EnvData EarthRadius: tiles drop by d^2 / (2 * m_earthRadius)
    float m_reflIntensity;  // +0x60 EnvData ReflIntensity: bump-env luminance scale / colour alpha (c0.a)
    float m_reflBias;       // +0x64 EnvData ReflBias: bump-env luminance offset / colour alpha (c1.a)
    float m_reflDeformation; // +0x68 EnvData ReflDeformation: bump-env matrix scale (* 0.1)
    float m_bumpScrollSpeed; // +0x6c bump scroll speed factor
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
    void Update(sGeometry *mesh, float dt, bool night, float scale);  // 0x505240

    bool m_enabled;         // +0x00
    float m_buildUpRate;    // +0x04 foam build-up rate factor
    float m_decreaseRate;   // +0x08 SEnvMgr FoamDecreaseSpeed
    float m_minSlope;       // +0x0c crest threshold range, in units of 1.5 (see SeaFoam.cpp)
    float m_maxSlope;       // +0x10
    float m_textureScale;   // +0x14 SEnvMgr FoamTextureScale (default 40)
    float m_maskTextureScale; // +0x18 SEnvMgr FoamMaskTextureScale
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
