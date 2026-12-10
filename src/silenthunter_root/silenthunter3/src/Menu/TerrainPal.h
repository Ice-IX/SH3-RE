// TerrainPal.h -- the coloured terrain layer of the navigation map (TerrainPal.cpp, sh3.exe 0x4afdd0-0x4b004f;
// used by NavMap.cpp).  Class name invented.
#ifndef MENU_TERRAINPAL_H
#define MENU_TERRAINPAL_H

struct sMaterial;
class CTerrainMaps;

class CTerrainPal {
public:
    sMaterial* m_material;      // +0x00 material of the texture "Terrain"
    CTerrainMaps* m_maps;       // +0x04
    unsigned char* m_palette;   // +0x08 Terrain.act (256 RGB triples)

    void SetZoom(int level, bool force);                                    // 0x4afdd0
    void Update(float x0, float y0, float x1, float y1, float w, float h);   // 0x4aff00
    ~CTerrainPal();                                                         // 0x4afeb0
    CTerrainPal(CTerrainMaps* maps, int w, int h);                          // 0x4afde0
};

#endif
