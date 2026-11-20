// Terrain.h - the terrain object of the scene (CGameSim +0x79c): 7x7 terrain sectors
// built from the cached terrain tiles (TerUtils), forests, land locations, mine
// fields and anti-submarine nets (Locations), terrain types (Env) and the low
// resolution navigation maps (TerrainMaps).  File name guessed.  Part of sh3.exe (game
// library, code in Terrain.cpp).
//
// Units: "map units" are integer metres with 120000 per degree (x = longitude east, z = latitude
// north); scene positions are 10 m units (map * 0.1).  The sector grid has 24 x 24 sectors per
// degree (8640 x 4320 for the globe); grid row 0 is the north pole.
#ifndef TERRAIN_H
#define TERRAIN_H

#include "../Kernel/Kernel.h"
#include "Locations.h"

class CTerrainTiles;
class CTerrainTypes;
class CTerrainMaps;
class CSceneLoader;
class CGameSim;
class CTerrainType;

#define TERRAIN_SECTORS_X   7
#define TERRAIN_SECTORS     (TERRAIN_SECTORS_X * TERRAIN_SECTORS_X)

// forest material set of a terrain type (0x18)
struct CForest
{
    char        m_type;         // +0x00 terrain type number (CTerrainType::m_type)
    sTexture   *m_tex[4];       // +0x04 Tex01..Tex04 of the type definition
    sRefTarget *m_object;       // +0x14 forest object (Data/Terrain/Forests/<name>.dat)

    CForest(CTerrainType *def, CGameSim *scene, sRefTarget *object);
};

#define SECTOR_CELLS    25                      // cells per sector side
#define SECTOR_VERTS    (SECTOR_CELLS + 1)      // vertices per sector side
#define SECTOR_SAMPLES  (SECTOR_VERTS + 2)      // height samples per side (1 sample border)
#define SECTOR_SIZE     5000                    // sector side in map units (1/120000 degree)
#define SECTOR_STEP     (SECTOR_SIZE / SECTOR_CELLS)

// edge flags of a sector (m_edges)
#define SECTOR_NORTH    1
#define SECTOR_SOUTH    2
#define SECTOR_WEST     4
#define SECTOR_EAST     8

// one terrain sector object (0xd1c bytes): a 5 x 5 km mesh of 25 x 25 cells (200 m), rebuilt
// by Build when the player's window moves.  vtable 0x531908.
class CTerrainSector : public sObject
{
public:
    float           m_minHeight;    // +0x0B4 metres, over the sector's vertices
    float           m_maxHeight;    // +0x0B8 (< 0: all under water, not drawn above the surface)
    float           m_avgHeight;    // +0x0BC
    class CTerrain *m_terrain;      // +0x0C0
    int             m_gridX;        // +0x0C4 sector grid cell (longitude)
    int             m_gridY;        // +0x0C8 sector grid cell (latitude, from the north)
    int             m_originX;      // +0x0CC north west corner in map units
    int             m_originZ;      // +0x0D0
    unsigned short  m_edges;        // +0x0D4 SECTOR_NORTH...
    char            m_type;         // +0x0D6 terrain type
    bool            m_hasLocations; // +0x0D7 a land location was placed (then no forest is planted)
    float           m_heights[SECTOR_SAMPLES][SECTOR_SAMPLES];  // +0x0D8 metres, row 0 = north, with a 1-sample border for the normals
    CForest        *m_forest;       // +0xD18 textures/forest of m_type (shared, owned by CTerrain)

    CTerrainSector(class CTerrain *terrain);
    // WORKAROUND: __forceinline (the original ??_G inlines it; the other use is not known)
    virtual __forceinline ~CTerrainSector()
    {
        sObject *c;
        while ((c = child) != 0)
            sObject::RemoveChild(c, false, true);
    }
    virtual unsigned int GetClassID();          // both out of line in Terrain.cpp, at their addresses (0x508430 / 0x508440 behind IsFlat; fableL15)
    virtual bool IsKindOf(unsigned int id);
    virtual bool Render(sCamera *cam, Transform3D *tr, bool);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool);

    void AddForestObjects();
    void UpdateHeights(int n);
    void UpdateNormals(int n);
    void PlaceLocations();
    void PlaceMines();
    void PlaceNets();
    void Build(int x, int z);
};

// reference to a placed location object (0x30).  vtable 0x531968.
class CLocationRef : public sRefTarget
{
public:
    CLocationObj *m_loc;        // +0x28
    CLocations   *m_locations;  // +0x2C

    // FITTED (emission order, fableL15; re/docs/cl-emission-order.md): the constructor is an inline of Terrain.cpp,
    // defined behind CTerrainSector's constructor, and the destructor a __forceinline defined on that file's last
    // lines.  sh3.exe has ??_GCLocationRef 0x5096c0 right behind ??_GCTerrainSector 0x509670 (not at the head of the
    // object, where an in-class constructor puts it): the vftable's first user was compiled behind that
    // constructor and ??_G waited one end sweep (for the late destructor body it expands).
    CLocationRef(sRuntimeInstance **list, CLocationObj *loc, CLocations *locations);
    //
    //
    //

    // WORKAROUND: __forceinline (the original ??_G inlines it; the other use is not known)
    virtual ~CLocationRef();    // the __forceinline body stands on the last lines of Terrain.cpp (FITTED, see above)
    //
    //
    //
    //
    //
    virtual unsigned int GetClassID();          // both out of line in Terrain.cpp (0x508ef0 / 0x508f00 behind the CForest constructor; fableL15)
    virtual bool IsKindOf(unsigned int id);
};

// The terrain of the scene (embedded in CGameSim at +0x79c).
class CTerrain
{
public:
    CTerrainSector **m_sectors;     // +0x00 [TERRAIN_SECTORS]
    int              m_numSectors;  // +0x04
    CTerrainTiles   *m_tiles;       // +0x08 height tile cache (24 tiles)
    CTerrainTypes   *m_types;       // +0x0C Terrain.cfg / TerrainTypes.raw
    float            m_purgeTimer;  // +0x10 seconds since the last PurgeForests
    CGameSim        *m_scene;       // +0x14
    sObject         *m_ambient;     // +0x18 "Ambient" light (its colour feeds the terrain shader)
    sObject         *m_sun;         // +0x1C "SunLight" (direction and colour)
    CLocations       m_locations;   // +0x20 land locations (Locations.cfg)
    CMineFields     *m_mines;       // +0x44 from the mission units, rebuilt per scene
    CNets           *m_nets;        // +0x48
    int              m_4c;          // +0x4C unknown
    TVector<CForest *> m_forests;   // +0x50 one per terrain type in use
    int              m_curX;        // +0x60 sector-grid centre of the current window (10000: none yet)
    int              m_curZ;        // +0x64
    int              m_gridW;       // +0x68 sector grid columns (360 * 24)
    int              m_gridH;       // +0x6C sector grid rows (180 * 24)
    CTerrainMaps    *m_maps;        // +0x70 navigation map images (TerMaps.cfg)

    CTerrain(CGameSim *scene);
    ~CTerrain();
    void Reset(int unused);
    void ClearForests();
    void PurgeForests();
    sRefTarget *FindForest(char *name);
    CForest *GetForest(char type)
    {
        for (int i = 0; i < m_forests.size(); i++)
        {
            CForest *f = m_forests[i];
            if (f->m_type == type)
                return f;
        }
        return 0;
    }
    // the sector at grid cell (x, y), 0 when the window has none
    CTerrainSector *GetSector(int x, int y)
    {
        for (int i = 0; i < m_numSectors; i++)
            if (m_sectors[i]->m_gridX == x && m_sectors[i]->m_gridY == y)
                return m_sectors[i];
        return 0;
    }
    // column distance on the wrapping grid
    int DistX(int a, int b)
    {
        a %= m_gridW;
        if (a < 0)
            a += m_gridW;
        b %= m_gridW;
        if (b < 0)
            b += m_gridW;
        int dx = __max(a, b) - __min(a, b);
        dx = __min(dx, m_gridW - dx);
        return dx;
    }
    void Clear();
    void CreateSectors(sObject *parent);
    void Update(float dt);          // per frame: lights, forest purge, move the sector window
    bool IsFlat(int x, int z, int minHeight, float slope);
};

sObject *LoadSceneFile(char *file, CSceneLoader *loader);  // load <file> + its .dsd, return the detached object
void GetPlayerPos(CGameSim *scene, int *x, int *z);         // player position in map units

#endif
