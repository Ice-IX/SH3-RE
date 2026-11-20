// SeaFoam.cpp - the sea foam (CSeaFoam, sh3.exe 0x5050b0-0x50570f).  File name guessed.
// Split from Sea.cpp (fableS7 / fableL7).  Evidence that it is an object of its own: sh3.exe has three
// plain constants 0.8f / 0.25f / 1.5f at 0x5309fc-0x530a07, behind the wave code's literals and in front of
// this code's (an object's plain .rdata heads its contribution); CSeaFoam::Update reads 0.8f and 1.5f
// there, while CSeaWaves::Update (Sea.cpp) reads the pooled 1.5f literal 0x52aaac: in one translation unit
// both would use the same one.  0.25f is read by no code: its only use is negated (`dt * -s_fFoamFade`),
// which folds to the -0.25f literal 0x530a44, and the constant stays in the plain section.
//
// Foam model: every wave-crest vertex whose height times its local curvature (the mean of the
// four height differences over horizontal distances) exceeds 1.5 accumulates foam
// (0.8 * m_04 per second, ramped between m_minSlope and m_maxSlope times 1.5); elsewhere foam
// fades at 0.25 per second.  The foam amount becomes the vertex alpha of the sea mesh; the
// material's texture slots 2 / 3 get Peak.tga and the current frame of the 12-frame animated
// SeaFoamNN.tga (9 frames per second).  Below m_minWind (default 9; wind speed set by
// CWaterObject) the foam is switched off and the vertex alphas cleared.  Part of sh3.exe.
#include <math.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include <stdio.h>
#include <string.h>
#include "Sea.h"
#ifdef CP_ENABLED                           // community-patch options (docs/community-patches/PLAN.md, WP2)
#include "../CommunityPatches/CPTycho.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_TYCHO(field, vanilla)            vanilla
#endif
#line 23
inline unsigned int FtoU(float f)
{
    f += 8388608.0f;
    return *(unsigned int *)&f & 0x7fffff;
}

static const float s_fFoamGain = 0.8f;     // 0x5309fc
static const float s_fFoamFade = 0.25f;    // 0x530a00
static const float s_fFoamSlope = 1.5f;    // 0x530a04

float g_seaFoam_d9[SEA_N * SEA_N];                     // 0x62b588 foam amount per vertex (the object's only .bss: 8-aligned, so the FFT buffers, 16-aligned at 0x62f590, are a third object's)

// FUNCTION: SH3 0x005050b0
CSeaFoam::CSeaFoam()
{
    memset(g_seaFoam_d9, 0, sizeof(g_seaFoam_d9));
    m_peak = LoadTgaTexture("data/Misc/Peak.tga", 0xd, 9, "Peak.tga");
    if (m_peak)
        m_peak->refcount++;
    m_04 = 1.0f;
    m_08 = 1.0f;
    m_minSlope = 1.0f;
    m_18 = 1.0f;
    m_dayColor = 0xffffffff;
    m_nightColor = 0xffffffff;
    m_enabled = true;
    m_maxSlope = 1.33f;
    m_14 = 40.0f;
    m_minWind = CP_TYCHO(seaFoamMinWind, 9.0f);
    for (int i = 0; i < 12; i++) {
        char name[128];
        char path[128];
        sprintf(name, "SeaFoam%02i.tga", i + 1);
        strcpy(path, "data/Misc/");
        strcat(path, name);
        m_frames[i] = LoadTgaTexture(path, 0xc, 9, name);
        if (m_frames[i])
            m_frames[i]->refcount++;
    }

    m_frameTime = 0.0f;
    m_frame = 0;
    m_scroll = 0.0f;
    m_wind = 0.0f;
    m_frameCount = 12;
    m_fps = 9.0f;
    m_scrollSpeed = 0.1f;
    m_active = true;
}

// FUNCTION: SH3 0x00505200
CSeaFoam::~CSeaFoam()
{
    if (m_peak)
        ((sRefTarget *)m_peak)->DeleteMe();
    for (int i = 0; i < 12; i++)
        if (m_frames[i])
            ((sRefTarget *)m_frames[i])->DeleteMe();
}

// FUNCTION: SH3 0x00505240 (body checked in pass 11)
void CSeaFoam::Update(SeaMesh *mesh, float dt, bool night, float scale)
{
    if (m_active) {
        if (m_wind < m_minWind) {
            m_active = false;
            int k = 0;
            for (int a = 0; a < SEA_N + 1; a++)
                for (int b = 0; b < SEA_N + 1; b++)
                    mesh->colors[k++] = 0;
            ((sMaterial **)mesh->materials)[0]->textures[2] = 0;
            ((sMaterial **)mesh->materials)[0]->textures[3] = 0;
            return;
        }
    } else {
        if (m_wind < m_minWind)
            return;
        m_active = true;
    }
    float (*verts)[3] = mesh->verts;
    int z, x;
    for (z = 0; z < SEA_N; z++) {
        float (*v)[3] = verts + z * (SEA_N + 1);
        float (*r0)[3] = verts + ((z - 1) & 63) * (SEA_N + 1);
        float (*r1)[3] = verts + ((z + 1) & 63) * (SEA_N + 1);
        for (x = 0; x < SEA_N; x++) {
            float (*c)[3] = v + x;
            float d0 = (float)((*c)[0] - v[(x - 1) & 63][0]); // FITTED (tc2 pass): code-neutral (float) on d0..d3 schedules the (x+1) row lea before the d0 fstp (item 97)
            float d1 = (float)((*c)[0] - v[(x + 1) & 63][0]); // FITTED (tc2 pass): see d0
            float d2 = (float)((*c)[2] - r0[x][2]); // FITTED (tc2 pass): see d0
            float d3 = (float)((*c)[2] - r1[x][2]); // FITTED (tc2 pass): see d0
            float curv = 3.0f;
            if (d3 * d2 * d1 * d0 != 0.0f)
                curv = ((*c)[1] - r1[x][1]) / d3 + ((*c)[1] - v[(x - 1) & 63][1]) / d0 +
                       ((*c)[1] - v[(x + 1) & 63][1]) / d1 + ((*c)[1] - r0[x][1]) / d2;
            float f = curv * scale * (*c)[1];
            float add;
            if (f > s_fFoamSlope) {
                float t = 1.0f;
                if (m_maxSlope > m_minSlope) {
                    t = (f - m_minSlope * s_fFoamSlope) / (m_maxSlope * s_fFoamSlope - m_minSlope * s_fFoamSlope);
                    if (1.0f < t)
                        t = 1.0f;
                }
                add = t * m_04 * dt * s_fFoamGain;
            } else {
                add = dt * -s_fFoamFade;
            }
            g_seaFoam_d9[z * SEA_N + x] = add + g_seaFoam_d9[z * SEA_N + x];
        }
    }
    for (z = 0; z < SEA_N * SEA_N; z += SEA_N)
        for (x = 0; x < SEA_N; x++)
            if (g_seaFoam_d9[z + x] < 0.0f)
                g_seaFoam_d9[z + x] = 0.0f;

    int old = (int)floor(m_frameTime);
    m_frameTime += dt * m_fps;
    int frame = (int)floor(m_frameTime);
    if (frame > old && frame >= m_frameCount) {
        m_frameTime -= m_frameCount * (frame / m_frameCount);
        frame %= m_frameCount;
    }
    m_frame = m_frames[frame];
    m_scroll += dt * m_scrollSpeed;
    if (m_scroll > 1.0f)
        m_scroll -= 1.0f;

    unsigned int col = night ? m_nightColor : m_dayColor;
    col = ((col & 0xff0000) | (col >> 16)) >> 8 | (col & 0xff00) << 8;
    int k = 0;
    for (z = 0; z <= SEA_N; z++) {
        for (x = 0; x <= SEA_N; x++) {
            unsigned int a = (unsigned short)FtoU(g_seaFoam_d9[(z & 63) * 64 + (x & 63)] * 255.0f);
            if (a > 0xff)
                a = 0xff;
            mesh->colors[k++] = a << 24 | col;
        }
    }
    mesh->materials[0]->textures[2] = m_peak;
    mesh->materials[0]->textures[3] = m_frame;
}
