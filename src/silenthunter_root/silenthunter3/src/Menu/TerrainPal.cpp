// TerrainPal.cpp -- sh3.exe 0x4afdd0-0x4b004f (TU boundaries: Menu/TU_MAP.md).
// The coloured terrain layer of the navigation map: CTerrainMaps' height samples are mapped
// through the palette Data/Terrain/Pal/Terrain.act into a texture (all four functions are
// called only from NavMap).  Class name invented.
#include <stdlib.h>
#include "../Kernel/Kernel.h"
#include "../game/TerrainMaps.h"
#include "../game/TerUtils.h"
#ifdef STAB_ENABLED                         // stage-2 fixes (Stability/Stability.h)
#include "../Stability/Stability.h"
#include "../FileManager/FileManager.h"    // GetFileSize (FileManager.dll, already imported)
#else                                       // the byte-identical build: the original tokens (no include: it takes a $L number)
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)         stmt;
#define STAB_SEL(fixed, orig)   orig
#endif
#line 10
class CTerrainPal {
public:
    sMaterial* m_material;      // +0x00 material of the texture "Terrain"
    CTerrainMaps* m_maps;       // +0x04
    unsigned char* m_palette;   // +0x08 Terrain.act (256 RGB triples)

    void SetZoom(int level, bool force);
    CTerrainPal(CTerrainMaps* maps, int w, int h);
    ~CTerrainPal();
    void Update(float x0, float y0, float x1, float y1, float w, float h);
};

// Passes the map zoom level on to the terrain sampler (it picks the height map resolution).
// FUNCTION: SH3 0x004afdd0
void CTerrainPal::SetZoom(int level, bool force)
{
    m_maps->SetZoom(level, force);
}

// Creates the w x h 32-bit dynamic texture "Terrain" (pixels owned here) and loads the palette.
// FUNCTION: SH3 0x004afde0
CTerrainPal::CTerrainPal(CTerrainMaps* maps, int w, int h)
{
    m_maps = maps;
    sTexture* tex = Tex.AddTexture("Terrain", new char[w * h * 4], (MatFlag)9, (TexFormat)4, w, h,
                                   (DataFormat)0, (TexType)0, 1, true);
    m_material = tex ? new sMaterial(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 0, tex, 0) : 0;
    if (m_material) {
        tex->Update(0, 0, tex->width, tex->height, 0, 0, tex->width, 0, 0);
        m_material->refcount++;
    }
    m_palette = (unsigned char*)LoadFilePart("Data/Terrain/Pal/Terrain.act", 0); STAB_DO(if (m_palette && StabFileSize("Data/Terrain/Pal/Terrain.act") < 768) { EngFree(m_palette); m_palette = 0; })   // UI-36: 256 RGB triples or none
}

// FUNCTION: SH3 0x004afeb0
CTerrainPal::~CTerrainPal()
{
    if (m_material) {
        EngFree(m_material->textures[0]->pixels);
        m_material->textures[0]->pixels = 0;
        m_material->DeleteMe();
        m_material = 0;
    }
    if (m_palette)
        EngFree(m_palette);
}

// Re-samples the terrain for the visible map rectangle (x0..x1, y0..y1, centre passed to CTerrainMaps)
// at fw x fh pixels and colours each sample: the sample byte indexes the palette's RGB triple, written
// as opaque ARGB.  Only the part that fits the texture is updated.
// FUNCTION: SH3 0x004aff00
//   (the pixel store indexed as pixels[dst + x]: a hoisted row pointer local gave other registers)
void CTerrainPal::Update(float x0, float y0, float x1, float y1, float fw, float fh)
{
    sTexture* tex;
    if (STAB_SEL(m_material && (tex = m_material->textures[0]) != 0 && m_maps && m_palette, m_material && (tex = m_material->textures[0]) != 0 && m_maps)) {   // UI-36: no palette, no terrain colours
        unsigned int* pixels = (unsigned int*)tex->pixels;
        int h = (int)fh;
        int w = (int)fw;
        m_maps->SetViewSize(w, h);
        m_maps->Update((int)(x0 + x1) / 2, (int)(y0 + y1) / 2);
        int cw = __min(tex->width, w);
        int ch = __min(tex->height, h);
        int dst = 0;
        int src = 0;
        for (int y = 0; y < ch; y++) {
            for (int x = 0; x < cw; x++) {
                unsigned char* c = &m_palette[(unsigned char)m_maps->m_buffer[src + x] * 3];
                pixels[dst + x] = ((c[2] | 0xffffff00) << 8 | c[1]) << 8 | c[0];
            }
            src += m_maps->m_bufW;
            dst += tex->width;
        }
        tex->Update(0, 0, cw, ch, 0, 0, tex->width, 0, 0);
    }
}
