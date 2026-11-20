// Env.h - sea environment types (Data/Env/Env.cfg) and terrain types
// (Data/Terrain/Terrain.cfg, TerrainTypes.raw).  File name guessed.  Part of sh3.exe (game
// library, code in Env.cpp).
//
// Both maps cover the whole globe as an equirectangular raster (longitude -180..180 across
// m_dimX, latitude 90..-90 down m_dimY).  The sea type selects which colour tables
// (EnvColorsNN.dat / SkyColorsNN.dat) the scene loader uses for water and sky; the terrain type
// selects the textures and forest of a terrain sector for a given date.
#ifndef ENV_H
#define ENV_H

#include <TVector.h>

class CIniFile;

// Sea type map and colour tables (Env.cfg [Environment], [EnvColors], [SkyColors]).  The scene
// loader builds one on its stack, passes the mission's weather/sea type and loads the returned
// colour-table files.
class CSeaEnv
{
public:
    int  m_seaTypesNo;      // +0x00 SeaTypesNo (number of sea types, default 1)
    int  m_dimX;            // +0x04 SeaTypeImageDimX (default 4320 = 12 cells per degree)
    int  m_dimY;            // +0x08 SeaTypeImageDimY (default 2160)
    char m_landIdx;         // +0x0C LandIDX: the map value that marks land (default 255)
    char m_defaultSeaType;  // +0x0D DefaultSeaType
    char m_path[512];       // +0x0E (0x200: the scene loaders' frames hold a 0x210-byte CSeaEnv) result buffer of the Get*Colors calls

    CSeaEnv();
    ~CSeaEnv();             // empty, out of line (ICF-folded to 0x4c4d80); called by the scene TU
    // "Data/Env/<file>" of the [EnvColors] / [SkyColors] key SeaTypeNN, else the NN=00 default
    // file.  Returns m_path (overwritten by the next call).
    char *GetEnvColors(unsigned char seaType);
    char *GetSkyColors(unsigned char seaType);
};

// One [TerrainTypeDefNN] section of Terrain.cfg (0x24): the textures and forest used for one
// terrain type during a date range.  vtable 0x531bac.
class CTerrainType
{
public:
    char   m_type;          // +0x04 TerrainType: the type number the type map yields
    int    m_startDate;     // +0x08 StartDate (default 0x41 = 65); compared with year * 100 + month of the mission (CTerrainSector::Build)
    int    m_endDate;       // +0x0C EndDate (default 0x4cf = 1231)
    char  *m_tex[4];        // +0x10 Tex01..Tex04 (texture file names, heap copies)
    char  *m_forest;        // +0x20 ForestName

    CTerrainType()
    {
        m_type = 0;
        m_startDate = 0x41;
        m_endDate = 0x4CF;
        for (int i = 0; i < 4; i++)
            m_tex[i] = 0;
        m_forest = 0;
    }
    ~CTerrainType();
    virtual void Load(CIniFile *ini, char *section);
};

// Terrain type map (0x138): Terrain.cfg [Terrain] settings, the IdxConversion table and the
// raw byte raster Data/Terrain/TerrainTypes.raw (one byte per cell, m_dimX x m_dimY).
// Owned by CTerrain (Terrain.cpp).
class CTerrainTypes
{
public:
    int            m_typesNo;           // +0x000 TerrTypesNo
    int            m_dimX;              // +0x004 TypeImageDimX (default 2160 = 6 cells per degree)
    int            m_dimY;              // +0x008 TypeImageDimY (default 1080)
    char           m_default;           // +0x00C DefaultTerrType (also fills the map when the .raw is missing)
    int            m_texTilesPerKM;     // +0x010 TexTilesPerKM (texture repeats per km, default 5)
    int            m_detailTileFactor;  // +0x014 DetailTextureTileFactor (default 25)
    unsigned char  m_idx[256];          // +0x018 IdxConversion: raw map byte -> terrain type number
    unsigned char *m_map;               // +0x118 the TerrainTypes.raw raster
    TVector<CTerrainType *> m_types;    // +0x11C the [TerrainTypeDef01..] sections, in file order
    float          m_maxHeightForTex01; // +0x12C MaxHeightForTex01 (default 5; presumably metres: height below which Tex01 is used)
    float          m_minGradient;       // +0x130 MinGradientValue (default 0.4) - slope blend range of the textures
    float          m_maxGradient;       // +0x134 MaxGradientValue (default 0.6)

    CTerrainTypes();
    ~CTerrainTypes();
    // Terrain type number at world position (x, z), both scaled so that 120000 units = 1 degree
    // (x: longitude, east positive; z: latitude, north positive).  The row counts down from
    // 90 N (10800000), the column from 180 W (21600000).
    unsigned char GetType(int x, int z);
    // First definition of `type` whose date range contains `date`; else the first definition of
    // the default type; else 0.
    CTerrainType *Find(int date, char type);
};

#endif
