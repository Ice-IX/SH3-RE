// Terrain_decls.h - sh3.exe-side things Terrain.cpp uses that are owned by other TUs or
// pieces (names are guesses; sh3match infers the addresses from the relocations).  Part of
// the sh3.exe game library sources (Terrain.cpp only).
#ifndef TERRAIN_DECLS_H
#define TERRAIN_DECLS_H

class CGameSim;
class CMission;
struct SimUnit;
struct sCamera;

// ---- piece E (sh3.exe's own objects) ----
float RandomFloat(float lo, float hi);  // 0x417ee0
float AddAngles(float a, float b);      // 0x4bc400 (degrees, wrapped)

// ---- fields read directly (views of classes declared elsewhere) ----
// sCamera +0xf0..+0xfc: projection scale x, y, z and z offset (not named in Kernel.h)
struct CCameraProjection
{
    char  _pad[0xf0];
    float x, y, z, w;   // +0xf0
};
inline CCameraProjection *CameraProjection(sCamera *cam) { return (CCameraProjection *)cam; }

// CMission (SimData) +0x2794 / +0x2798: campaign year and month
struct CMissionDate
{
    char _pad[0x2794];
    int  m_year;    // +0x2794
    int  m_month;   // +0x2798
};

// SimUnit +0x54..+0x60: availability window of a mine field / net (YYYYMMDD, HHMM)
struct SimUnitDates
{
    char _pad[0x54];
    int  m_startDate;   // +0x54
    int  m_startTime;   // +0x58
    int  m_endDate;     // +0x5C
    int  m_endTime;     // +0x60
};

#endif
