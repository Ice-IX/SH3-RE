// MisEvTrigObj.h -- mission events, triggers and objectives (MisEvTrigObj.cpp).
#ifndef MISEVTRIGOBJ_H
#define MISEVTRIGOBJ_H

#include "MissionBase.h"

// Engine-heap objects are built with placement new on EngAlloc(size, __FILE__, __LINE__).

//------------------------------------------------------------------------------
// Typed views of the SimData mission objects (class ids returned by CTypeID::GetTypeID(); sh3.exe keeps
// the resolved target (zone/objective) in CTypeID::m_lTypeID, +0x04).
//------------------------------------------------------------------------------
enum {
    OBJECTIVE_REACH_ZONE    = 0x20002002,
    TRIGGER_UNIT_IN_ZONE    = 0x20003002,
    TRIGGER_TIME            = 0x20003003,
    TRIGGER_OBJECTIVE       = 0x20003004,
    EVENT_DISPLAY_MESSAGE   = 0x20004001,
    EVENT_SET_OBJECTIVE     = 0x20004002,
    EVENT_UNIT_ENTRY        = 0x20004003,
};

// Objective "reach map zone".
class CZoneObjective : public CObjective {   // (+0x24 is CObjective::m_nRenown)
public:
    const char* m_pszZone;      // +28
};

// Objective "destroy units": a named unit/group N times, or a tonnage of a side.
class CDestroyObjective : public CObjective {   // (+0x24 is CObjective::m_nRenown)
public:
    int m_nArg;                 // +28 unit name (char*) or required tonnage
    int m_nArg2;                // +2c required count or side filter
    int m_nCount;               // +30 destroyed so far
};

// Trigger "unit in zone".
class CZoneTrigger : public CTrigger {
public:
    const char* m_pszZone;      // +20
};

// Trigger "absolute time".
class CTimeTrigger : public CTrigger {
public:
    long m_nMinutes;            // +20 minutes after mission start
    long m_nTime;               // +24 hhmm (computed)
    long m_nDate;               // +28 yyyymmdd (computed)
};

// Trigger "objective complete / failed".
class CObjectiveTrigger : public CTrigger {
public:
    const char* m_pszObjective; // +20
    int m_nWanted;              // +24 0 complete, 1 failed
};

// Trigger "unit/group destroyed (N times)" / "tonnage sunk".
class CCountTrigger : public CTrigger {
public:
    int m_nArg;                 // +20 unit/group name (char*) or required tonnage
    int m_nArg2;                // +24 required count or side filter
    int m_nCount;               // +28
};

//------------------------------------------------------------------------------
// Game event fed to the destruction triggers/objectives.
//------------------------------------------------------------------------------
struct SUnitKilledEvent {
    char _k0[0x0c];
    const char* m_pszName;      // +0c
    const char* m_pszGroup;     // +10
    int m_nTonnage;             // +14
    int m_nClass;               // +18
};

// The trigger / objective / event evaluation (CMisUnitsConfig members, Mission/MisUnitsConfig.h) reads the
// simulation g_pSim (0x554a88): its mission (m_mission) and the units config (m_units).
#include "MisUnitsConfig.h"   // CMisUnitsConfig; game/GameSim.h CGameSim, g_pSim

char* GetGridName(CEarthCoords* pos, bool spaces);  // UnitUtils.cpp 0x4b8030



#include "../Menu/RadioReports.h"
extern CRadioReports* g_pRadioReports;                          // 0x55408c
#include "MisContacts.h"      // CContactsManager, g_pContactsMgr
// Unit class filters (game unit type ids: 0-13 warships, 100-104 submarines, 200-203 merchants,
// 300-306 aircraft, 400-408 land units; names as in sh3commands MisCmd).  The 300-306 = aircraft
// reading agrees with the gun code (MisTargeting.cpp: AA guns for 300-306); other files of the
// reconstruction name some ranges differently (PageMuseum.cpp, MissionGenerator.h).
inline bool IsSubmarineClass(int cls) { if (cls >= 100 && cls <= 104) return true; return false; }  // folds with 0x4672e0
inline bool IsWarshipClass(int cls) { if (cls >= 0 && cls <= 13) return true; return false; }       // folds with 0x467300
#define IsMerchantClass IsAirType   // SimExternalData.h's predicate itself (PageMuseum.cpp 0x467320, called by name: same code; fableL13). An inline twin here left IsAirType unreferenced in a link from the objects (dropped), with the twin live in RadioReports' range.
inline bool IsAircraftClass(int cls) { return cls >= 300 && cls <= 306; }
inline bool IsLandClass(int cls) { return cls >= 400 && cls <= 408; }
__forceinline bool IsExcludedBySide(int cls, int side)
{
    if (side == 2 && IsSubmarineClass(cls))
        return true;
    if (side == 1 && (IsWarshipClass(cls) || IsMerchantClass(cls)))
        return true;
    return false;
}

//
//
//
//
//
//
//
//
//
//
//
//
//
//


void RemoveUnitContact(void* unit);         // MisContacts.cpp (0x4b2ad0)


//------------------------------------------------------------------------------
// Torpedo data computer of the player's submarine (0x4b6050-0x4b77d0).
//------------------------------------------------------------------------------
#include "Torpedo.h"           // CTorpedo, STorpWire, STube

struct STorpedoStorage {
    int m_nSlots;
    CTorpedo** m_ppSlots;
    char _r[0x20 - 8];
};

class CTubeSystem {
public:
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60(); virtual void _v64(); virtual void _v68(); virtual void _v6c();
    virtual void SetTubeSpeed(int tube, bool v);    // +70
    char _u04[0xac - 4];
    STube* m_pTubes;            // +ac
    int m_nTubes;               // +b0
    STorpedoStorage m_storage[2];   // +b4
    char _uf4[0x12c - 0xf4];
    float m_fF12c;              // +12c
    float m_fF130;              // +130
};

int ComputeFiringSolution(CTubeSystem* tubes, float bearing, float range, float aob, float speed,
                          float torpSpeed, float f84, float* gyro, float* gyro2);  // 0x4b82c0

// The torpedo data computer (CTDC) and its target holder (CTargetPtr).
#include "TDC.h"

// Unset observation values (-1e10f) are tested on their bit pattern.
#define TDC_UNSET 0xd01502f9
inline bool TDCIsSet(const float& f) { return *(const unsigned int*)&f != TDC_UNSET; }



sRuntimeInstance* FindTubeSystem(sRuntimeInstance* obj);

#endif // MISEVTRIGOBJ_H
