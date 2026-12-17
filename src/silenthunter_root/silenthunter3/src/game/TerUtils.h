// TerUtils.h - terrain tile helpers and the terrain tile cache (.\TerUtils.cpp)
// Part of sh3.exe (game library).  A tile is a 1 x 1 degree square of the world height map,
// 601 x 601 quantised height samples, 200 map units apart (120000 map units per degree); the
// file formats and the load pipeline are described at the top of TerUtils.cpp.
#ifndef TERUTILS_H
#define TERUTILS_H

#include "../Kernel/Kernel.h"

#define TT_NO_COORD   (-999999)     // "no tile" coordinate of a fresh CTerrainTile
#define TT_TILE_SIZE  601           // samples per tile side (600 + shared border)

// One cached terrain tile (1x1 degree).  vtable 0x530ef8.
struct CTerrainTile : public sAutoList
{
    int    m_id;        // +0x0C  only used as the polar-ice random seed; never set from TT_NO_COORD in this TU
    int    m_lat;       // +0x10  integer degrees of the tile's north edge (GetMapSquare rounds latitude up)
    int    m_long;      // +0x14  integer degrees of the tile's west edge
    char  *m_data;      // +0x18  quantised heights (s_heights index), TT_TILE_SIZE^2, row 0 = north edge

    CTerrainTile(sAutoList **list);
    virtual ~CTerrainTile()
    {
        if (m_data)
            delete[] m_data;
    }
};

// Most-recently-used cache of CTerrainTile (0x418 bytes).  vtable 0x530f0c.
class CTerrainTiles
{
public:
    sAutoList *m_tiles;         // +0x04 list head (most recently used first)
    int        m_count;         // +0x08 tiles in the cache
    int        m_maxCount;      // +0x0C cache capacity (CTerrain: 24)
    int        m_sizeX;         // +0x10 samples per tile row (TT_TILE_SIZE)
    int        m_sizeY;         // +0x14 samples per tile column (TT_TILE_SIZE)
    bool       m_loaded;        // +0x18 cleared by Flush; not set in TerUtils.cpp (meaning not confirmed)
    char       m_unused_19[0x3FF];  // +0x19 no access in TerUtils.cpp / Terrain.cpp (they use the members above only)

    CTerrainTiles(int maxCount);
    ~CTerrainTiles();
    void Flush();               // drop every cached tile
    CTerrainTile *GetTile(int lon, int lat);    // cached tile, loading it (and evicting the LRU tile) on a miss
    CTerrainTile *LoadTile(int lon, int lat);
    void AddPolarIce(CTerrainTile *tile);

    // Height queries in metres.  x / z are map units (120000 per degree, z north positive).
    virtual float GetSample(int lon, int lat, int x, int y);
    virtual float GetHeight(double x, double z);    // linear on the cell's two triangles
    virtual void GetCorners(double x, double z, float *h00, float *h10, float *h11, float *h01);
};

// free helpers (TerUtils.cpp)
int RleDecode8(char *dst, char *src, int len);
int RleDecode16(char *dst, char *src, int len);
char *LoadFilePart(char *file, int offset);
float *DecodeHeights(unsigned char *src, int size);
unsigned char *EncodeHeights(float *src, int size);
void ApplyMask(float *heights, char *mask, int n);
void BezierPatch(float *ctrl, float *out, int n);
char *GetTileName(int lon, int lat);
float *UpsampleHeights(float *src, int n, int k);

#endif
