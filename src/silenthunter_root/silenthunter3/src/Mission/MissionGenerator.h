// MissionGenerator.h -- random single mission generator (Data/Campaigns/Campaign/Campaign_*.mis).
#ifndef MISSIONGENERATOR_H
#define MISSIONGENERATOR_H

#include "MissionBase.h"


// SimData date helpers (jmp [IAT] thunks).
void __cdecl AddMinutesToDateAndTime(long date, long time, long minutes, long* outDate, long* outTime);
void __cdecl SubstractMinutesFromDateAndTime(long date, long time, long minutes, long* outDate, long* outTime);

// The terrain tile cache of game/TerUtils.cpp (this TU's view of it; the names are the definer's, so the object links: 0x507420 / 0x507450 / 0x507480).
class CTerrainTiles {
public:
    CTerrainTiles(int maxCount);
    ~CTerrainTiles();
    void Flush();                                        // 0x507480
    virtual void _v0();
    virtual float GetHeight(double x, double z);         // slot 1
    char _t04[0x418 - 4];
};

// Random helpers living in another TU (0x417ee0 / 0x417f30).
float RandomFloat(float lo, float hi);
int RandomInt(int n);


inline bool IsSurfaceShipType(long t) { return t >= 0 && t <= 13; }
inline bool IsSmallShipType(long t) { return t >= 0 && t <= 4; }
inline bool IsSubmarineType(long t) { return t >= 100 && t <= 104; }

// Random-group definition used when picking escorts/convoys.
struct SRndUnitDef {
    char _r00[8];
    long m_eType;          // +08
    char* m_pszCountry;    // +0c
    char* m_pszClass;      // +10
    long m_nSide;          // +14
    char _r18[0x30 - 0x18];
    long m_nProbability;   // +30 (forced to 100 for the picked group)
};
// Instance (start position + waypoints) of a random group.
struct SRndGroupInst : public CEarthCoords {
    char _i20[0x28 - 0x20];
    CEarthCoords** m_ppWaypoints;   // +28
    int m_nWaypoints;               // +2c
    char _i30[0x34 - 0x30];
    int m_nCurWaypoint;             // +34
};
struct SRndGroupDef {      // CRandomUnitGroup
    char _r00[0x54];
    TVector<SRndUnitDef*> m_units;   // +54
    TVector<SRndGroupInst*> m_insts; // +64
    long m_nLeader;                  // +74 index of the leader in m_units
};
// Waypoint list part of a CUnit (CWaypointList at +0x20).
struct SUnitRoute {
    char _w00[0x28];
    CEarthCoords** m_ppWaypoints;   // +28
    int m_nWaypoints;               // +2c
    char _w30[0x34 - 0x30];
    int m_nCurWaypoint;             // +34
    char _w38[0xa4 - 0x38];
    long m_nEntryDate;              // +a4
    long m_nEntryTime;              // +a8
    long m_nExitDate;               // +ac
    long m_nExitTime;               // +b0
};
struct SZoneDef {
    char _z00[0x40];
    float m_fRadiusKm;     // +40
};
struct SRosterEntry {
    char _c00[0x0c];
    long m_eType;          // +0c
    long m_nFrom;          // +10
    long m_nTo;            // +14
};

// Views of SimData objects whose layouts SimData.h does not have yet.
struct SCountryView {
    char _c00[8];
    char* m_szName;        // +08
};
struct SClassRosterView {  // CClassRoster
    char _r00[8];
    char* m_szClass;       // +08
    long m_eType;          // +0c
    char _r10[0x18 - 0x10];
    char* m_szDefName;     // +18
    char _r1c[0x20 - 0x1c];
    SCountryView* m_pCountry;  // +20
};
inline CDefaultSideList* SimSides() { return (CDefaultSideList*)((char*)CSimData::ms_pstSimData + 8); }
inline CPlatformsLibrary* SimPlatforms() { return (CPlatformsLibrary*)((char*)CSimData::ms_pstSimData + 0x40); }

// The random (quick) mission generator: the settings of the mission setup page plus the code that
// turns the campaign layers into a one-target mission file (MissionGenerator.cpp, whose comment
// before AddEscorts describes the steps).  Part of sh3.exe.
class CMissionGenerator {
public:
    long m_nMonth;              // +00
    long m_nYear;               // +04
    long m_nTimeOfDay;          // +08 0 morning, 1 day, 2 evening, 3 night
    long m_nWeather;            // +0c 0 = random
    long m_nSeaState;           // +10 0/1/2: rolled value 0-5 / 6-10 / 10-14 (CMission +0x2778; unit not established)
    long m_n14;                 // +14
    long m_nMissionType;        // +18 target kind: 0 = group led by a type 100-104 unit, 1 = surface (0-13) group, 2 = random
    long m_nEscort;             // +1c escort count 0/1/2/3 = 4-8 / 9-15 / 15-25 / 4-25 (a quarter, min 1, for type 1)
    long m_nTraffic;            // +20 type-0..4 ship count 0/1/2/3/4 = 0 / 1-2 / 3-5 / 6-17 / 0-15
    long m_n24;                 // +24
    bool m_b28;                 // +28 true: the target must be inside enemy air cover, false: outside it
    long m_nDistance;           // +2c start distance 0/1/2 (GetSpawnDistance)
    long m_nEnabled;            // +30 number of player boats (1 = single player); 0 disables Generate
    long m_n34;                 // +34 presumably the players' side: the target side is 2 for 1, else OppositeSide(m_n34)
    char m_szCountry[0x40];     // +38 the players' country and boat class (roster names)
    char m_szSubClass[0x40];    // +78
    CTerrainTiles* m_pTerrain;      // +b8 terrain heights for the shallow-water test

    CMissionGenerator();
    ~CMissionGenerator();
    void SetDefaults();
    double GetSpawnDistance();
    void GetStartTime(int* hour, int* minute);
    bool IsGroupAcceptable(CUnitGroup* group, int);
    bool IsDefAvailable(SRndGroupDef* def, long year);
    bool IsInsideZone(CEarthCoords pos, TVector<CEarthCoords*> centers, TVector<SZoneDef*> radii);
    void ClearMission(CMission* mission, CUnitGroup* keep);
    void PlaceNear(CUnit* unit, float bearing, CEarthCoords from, double extra);
    void ApplyDates(CMission* mission);
    bool IsNearShallows(CEarthCoords center);
    void AddEscorts(CMission* mission, CUnitGroup* target, long date);
    void AddPlayerSubs(CMission* mission, CUnitGroup* target, long date);
    CUnitGroup* PickTargetGroup(CMission* mission, long date, long time);
    bool Generate(const char* file);
};

float AddAngles(float a, float b);
int OppositeSide(int side);
void GetMapSquare(double x, double z, int* lonSq, int* latSq, int* subX, int* subZ, float* offX, float* offZ);

#endif // MISSIONGENERATOR_H
