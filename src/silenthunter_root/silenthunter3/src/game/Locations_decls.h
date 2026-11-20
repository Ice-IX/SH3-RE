// Locations_decls.h - SimData unit layouts read directly by Locations.cpp (fields not in
// ../SimData/SimData.h yet; offsets from 0x50cb00 / 0x50c6c0).  sh3.exe, game library; also
// used by Terrain.cpp and MineFields.cpp.
#ifndef LOCATIONS_DECLS_H
#define LOCATIONS_DECLS_H

#define SIM_UNIT_MINEFIELD  500
#define SIM_UNIT_NET        501

struct SimWaypoint
{
    char   _pad0[8];
    double m_x;             // +0x08
    double m_z;             // +0x10
    char   _pad18[0x24 - 0x18];
    float  m_radius;        // +0x24 km
};

struct SimUnit
{
    char          _pad0[8];
    double        m_x;              // +0x08 position (nets: start of the first segment)
    double        m_z;              // +0x10
    float         m_y;              // +0x18 (CEarthCoords::m_fY)
    char          _pad1c[0x28 - 0x1c];
    SimWaypoint **m_waypoints;      // +0x28
    int           m_numWaypoints;   // +0x2C
    char          _pad30[0x38 - 0x30];
    int           m_type;           // +0x38
    char          _pad3c[0x64 - 0x3c];
    float         m_mineDensity;    // +0x64 mines per square kilometre (mine fields; CMineItem::Place uses 1 / sqrt as the spacing in km)
    float         m_minDepth;       // +0x68 mine depth range (CEarthCoords y, metres)
    float         m_maxDepth;       // +0x6C
};

// the unit list of the mission data (+0x2820 units, +0x2824 count)
struct SimUnitList
{
    char      _pad0[0x2820];
    SimUnit **m_units;      // +0x2820
    int       m_count;      // +0x2824
};

#endif
