// Locations.h - terrain object placement data: land locations (Data/Terrain/Locations.cfg),
// mine fields and anti-submarine nets taken from the mission units.  Each set is a
// std::multimap keyed by the 1/24 degree (5 km) grid cell (gridY << 16 | gridX), the same
// grid as the terrain sectors, so a sector finds its objects with one lookup.  Part of sh3.exe
// (game library; code in Locations.cpp and MineFields.cpp, placement in Terrain.cpp).
#ifndef LOCATIONS_H
#define LOCATIONS_H

#pragma warning(disable: 4530)  // try/catch in <xtree> without /EHsc (as in the original)
#include <map>
#include "../Kernel/Kernel.h"
#include "../../../lib/include/TVector.h"   // (relative: Terrain.h is also included by SH3Sim, which has no lib/include path)
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

#define LOC_GRID        5000        // grid cell size in 1/120000 degree units (map metres)
#define LOC_GRID_KEY(x, y) ((y) << 16 | (x))     // x: column from 180 W, y: row from 90 N

class COrdnanceUnit;
class CMission;

// one mine of a mine field (0x30)
struct CMineItem
{
    COrdnanceUnit *m_owner;     // +0x00 the mission unit of the field (its dates decide visibility)
    double   m_x;           // +0x08 map position (metres)
    double   m_z;           // +0x10
    double   m_radius;      // +0x18 kilometres (waypoint radius; AddLine keeps at least 15 m)
    int      m_gridX;       // +0x20
    int      m_gridY;       // +0x24
    int      m_key;         // +0x28 LOC_GRID_KEY

    CMineItem() { m_gridX = 0; m_gridY = 0; m_key = 0; m_owner = 0; }
    void Place(sObject *proto, sObject *parent, int originX, int originZ);
};

// one segment of an anti-submarine net (0x28)
struct CNetItem
{
    COrdnanceUnit *m_owner;     // +0x00 the mission unit of the net
    double   m_x;           // +0x08 map position (metres)
    double   m_z;           // +0x10
    float    m_heading;     // +0x18 radians
    int      m_gridX;       // +0x1C
    int      m_gridY;       // +0x20
    int      m_key;         // +0x24

    CNetItem() { m_gridX = 0; m_gridY = 0; m_key = 0; m_owner = 0; }
    void Place(sObject *proto, sObject *parent, int originX, int originZ);
};

// one [Location N] of Locations.cfg (0x2C)
struct CLocation
{
    float  m_long;          // +0x00 Long, degrees (east positive)
    float  m_lat;           // +0x04 Lat, degrees (north positive)
    float  m_heading;       // +0x08 Heading, degrees
    bool   m_onLand;        // +0x0C OnLand: drop each building onto the terrain (or remove it)
    bool   m_showOnMap;     // +0x0D ShowOnMap
    char  *m_name;          // +0x10 LocationName
    char  *m_file;          // +0x14 FileName (below Data/Terrain/Locations/, without ".dat")
    int    m_minObjTerrainHeight;   // +0x18 MinObjTerrainHeight, metres (default: [Config] MinBuildingTerrainHeight)
    float  m_maxObjSlope;   // +0x1C MaxObjSlope (default: [Config] MaxBuildingSlope); see CTerrain::IsFlat
    int    m_gridX;         // +0x20
    int    m_gridY;         // +0x24
    int    m_key;           // +0x28

    CLocation() { m_name = 0; m_file = 0; m_gridX = 0; m_gridY = 0; m_key = 0; }
};

// a loaded location object (8 bytes), shared by every placed clone
struct CLocationObj
{
    sObject *m_obj;         // the scene object loaded from <name>.dat (refcounted by its CLocationRefs)
    char    *m_name;        // "Data/Terrain/Locations/<FileName>"

    CLocationObj(sObject *obj, char *name);
};

typedef std::multimap<int, CMineItem *> MineMap;
typedef std::multimap<int, CNetItem *> NetMap;
typedef std::multimap<int, CLocation *> LocationMap;

// The mine fields of the mission: every mine-field unit's waypoint path, covered by a chain of
// circular patches (CMineItem); the single mines are generated when a sector is built.
class CMineFields : public MineMap
{
public: SH3_STL_PAD
    CMineFields(CMission *units);
    ~CMineFields();
    void Load(CMission *units);
    void Clear();
    void AddLine(double x0, double z0, double r0, double x1, double z1, double r1, COrdnanceUnit *owner);
};

// The anti-submarine net segments of every net unit of the mission.
class CNets : public NetMap
{
public: SH3_STL_PAD
    CNets(CMission *units);
    ~CNets();
    void Load(CMission *units);
    void Clear();
};

// The land locations (placed scene objects, typically groups of buildings) of Data/Terrain/Locations.cfg, loaded once by
// the constructor, plus the location objects loaded so far.
class CLocations : public LocationMap
{
public: SH3_STL_PAD
    int                     m_minBuildingTerrainHeight; // +0x0C [Config] MinBuildingTerrainHeight (default 3 m)
    float                   m_maxBuildingSlope;         // +0x10 [Config] MaxBuildingSlope (default 0.25)
    TVector<CLocationObj *> m_objects;                  // +0x14 loaded location objects

    CLocations();
    ~CLocations();
    void Load(char *cfg);
    void Clear();
    void ClearObjects();
    void RemoveObject(CLocationObj *obj);
    CLocationObj *FindObject(char *name);
};

#endif
