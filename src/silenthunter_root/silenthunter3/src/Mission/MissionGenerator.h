// MissionGenerator.h -- random single mission generator (Data/Campaigns/Campaign/Campaign_*.mis).
#ifndef MISSIONGENERATOR_H
#define MISSIONGENERATOR_H

#include "MissionBase.h"


// SimData date helpers (jmp [IAT] thunks).
void __cdecl AddMinutesToDateAndTime(long date, long time, long minutes, long* outDate, long* outTime);
void __cdecl SubstractMinutesFromDateAndTime(long date, long time, long minutes, long* outDate, long* outTime);

#include "../game/TerUtils.h"   // CTerrainTiles: the terrain tile cache (m_pTerrain)

// Random helpers living in another TU (0x417ee0 / 0x417f30).
float RandomFloat(float lo, float hi);
int RandomInt(int n);


inline bool IsSurfaceShipType(long t) { return t >= 0 && t <= 13; }
inline bool IsSmallShipType(long t) { return t >= 0 && t <= 4; }
inline bool IsSubmarineType(long t) { return t >= 100 && t <= 104; }

// The random groups, their unit templates and instances, the air groups and the class rosters are SimData's
// CRandomUnitGroup, CRandomUnit, CRandomUnitGroupInst, CAirGroup and CClassRoster (SimData.h).

inline CDefaultSideList* SimSides() { return &CSimData::ms_pstSimData->m_sides; }
inline CPlatformsLibrary* SimPlatforms() { return &CSimData::ms_pstSimData->m_platforms; }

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
    long m_unused_14;           // +14 0 by the constructor, never read
    long m_nMissionType;        // +18 target kind: 0 = group led by a type 100-104 unit, 1 = surface (0-13) group, 2 = random
    long m_nEscort;             // +1c escort count 0/1/2/3 = 4-8 / 9-15 / 15-25 / 4-25 (a quarter, min 1, for type 1)
    long m_nTraffic;            // +20 type-0..4 ship count 0/1/2/3/4 = 0 / 1-2 / 3-5 / 6-17 / 0-15
    long m_nEscortExperience;   // +24 the settings page's list 0x5900000e, strings 0xc94..0xc96 (menu text "low",
                                //     "average", "high" under 0xc93 "Escort Experience"); AddEscorts: per merchant 2 (0),
                                //     1 (1) or no Random32 draws whose results are dropped, then the crew rating is
                                //     set to 4 (1 by the constructor)
    bool m_bInAirCover;         // +28 true: the target must be inside enemy air cover, false: outside it
    long m_nDistance;           // +2c start distance 0/1/2 (GetSpawnDistance)
    long m_nEnabled;            // +30 number of player boats (1 = single player); 0 disables Generate
    long m_nPlayerSide;                 // +34 presumably the players' side: the target side is 2 for 1, else OppositeSide(m_nPlayerSide)
    char m_szCountry[0x40];     // +38 the players' country and boat class (roster names)
    char m_szSubClass[0x40];    // +78
    CTerrainTiles* m_pTerrain;      // +b8 terrain heights for the shallow-water test

    CMissionGenerator();
    ~CMissionGenerator();
    void SetDefaults();
    double GetSpawnDistance();
    void GetStartTime(int* hour, int* minute);
    bool IsGroupAcceptable(CUnitGroup* group, int);
    bool IsDefAvailable(CRandomUnitGroup* def, long year);
    bool IsInsideZone(CEarthCoords pos, TVector<CEarthCoords*> centers, TVector<CAirGroup*> radii);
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
