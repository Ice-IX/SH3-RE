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
// Network message posted when a zone is reached (MisNet.cpp).
//------------------------------------------------------------------------------
class CLocationReachedMsg {     // view of MisNet.h's message under the definer's names (was CMsgZoneReached(int) / Set(int, SIDNet): two alias names of the exact-array link; fableL7)
public:
    CLocationReachedMsg(bool owned);                        // 0x4c6d40
    void Init(MsgNet::SIDNet to, MsgNet::SIDNet unit);      // 0x4c4bd0
    char _z[0x2c];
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

//------------------------------------------------------------------------------
// The mission manager (global g_pMissionMgr, 0x554a88).  Most of its methods live
// in MisUnitsConfig.cpp / MisFight.cpp; the trigger/objective evaluation lives here.
//------------------------------------------------------------------------------
class CTimeKeeper {
public:
    char _k0[0x34];
    long m_nDate;               // +34 yyyymmdd
    long m_nTime;               // +38 hhmm
};

class CUnitRemover {
public:
    virtual void _v00();
    virtual void _v04();
    virtual void _v08();
    virtual void _v0c();
    virtual void _v10();
    virtual void _v14();
    virtual void _v18();
    virtual void _v1c();
    virtual void _v20();
    virtual void _v24();
    virtual void _v28();
    virtual void RemoveUnit(CUnit* unit);   // +2c
};

class CMissionMgr {             // view of the CGameSim (g_pSim) as the event functions read it (name is ours)
public:
    void* _vt;
    char _p04[0x7e4 - 0x04];
    CMission* m_pMission;       // +7e4
    char _p7e8[0x7ec - 0x7e8];
    CUnitRemover* m_pRemover;   // +7ec CGameSim::m_7ec, the CMisUnitsConfig (+2c: its slot 11 ResetUnitObject; +27d8: its m_log2)
};
// View of the CMisUnitsConfig (Mission/MisUnitsConfig.h; CGameSim::m_7ec), `this` of every member below: ApplyLogicUpdate
// 0x4bbac0 calls UpdateObjectives/UpdateTriggers/ResolveEventTriggers/UpdateEvents/UpdatePatrolOrders/AreObjectivesComplete
// and ResolveKillEvent 0x4b9f90 the kill handlers with ecx = the CMisUnitsConfig; UpdateTriggers/UpdateEvents pass it on. Names and signatures as MisUnitsConfig.h declares them (field names of this view in brackets there).
class CMisUnitsConfig {
public:
    void* _vt;
    int m_nPlayerId;            // +04 (CMisNetObject::m_id)
    char _p08[0x0c - 0x08];
    CTimeKeeper* m_pTime;       // +0c (m_pEngine)
    char _p10[0x14 - 0x10];
    long m_nEntryDate;          // +14 (m_nDate)
    long m_nEntryTime;          // +18 (m_nTime)
    char _p1c[0x31 - 0x1c];
    bool m_bReached;            // +31 (m_b31) patrol grid reached
    bool m_bDone;               // +32 (m_b32) 24h spent in it
    char _p33[0x64 - 0x33];
    const char* m_pszGrid;      // +64 (m_pszPatrolArea)
    float m_fTimeInGrid;        // +68 (m_n68)
    char _p6c[0x88 - 0x6c];
    CEarthCoords* m_pPos;       // +88 (m_pPlayerUnit)
    char _p8c[0x2c2c - 0x8c];
    bool m_bIsServer;           // +2c2c (m_bServer)

    bool IsInPlayerRange(CMapZone* zone);                   // 0x4b9d00 (MisUnits.cpp)
    void CheckZoneTrigger(CZoneTrigger* trig);              // 0x4b54d0
    void CheckNameTrigger(CCountTrigger* trig, SUnitKilledEvent* ev);           // 0x4b5580
    void CheckGroupTrigger(CCountTrigger* trig, SUnitKilledEvent* ev);          // 0x4b55e0
    void DoMessageEvent(CEvent* ev, CMissionMgr* mgr);                          // 0x4b5640
    void DoObjectiveEvent(CEvent* ev, CMissionMgr* mgr);                        // 0x4b56b0
    void UpdatePatrolOrders();                                                  // 0x4b5720 (career patrol order: 24h in a grid square)
    void UpdateTonnageObjective(CDestroyObjective* obj, SUnitKilledEvent* ev);  // 0x4b5820
    void UpdateNamedObjective(CDestroyObjective* obj, SUnitKilledEvent* ev);    // 0x4b5900
    void CheckZoneObjective(CZoneObjective* obj);           // 0x4b5970
    void CheckTimeTrigger(CTimeTrigger* trig);              // 0x4b5a30
    void UpdateTonnageTrigger(CCountTrigger* trig, SUnitKilledEvent* ev);       // 0x4b5af0
    void DoUnitEntryEvent(CEvent* ev, CMissionMgr* mgr);    // 0x4b5bb0
    bool AreObjectivesComplete();                           // 0x4b5d20
    void UpdateTriggers();                                  // 0x4b5d80
    void UpdateObjectives();                                // 0x4b5e50
    void UpdateEvents();                                    // 0x4b5eb0
    bool UpdateEventTriggers(CEvent* ev);                   // 0x4b5f50
    void ResolveEventTriggers();                            // 0x4b6000
};
class CGameSim; extern CGameSim* g_pSim;   // 0x554a88 (MisUnitsConfig.cpp), read here as the CMissionMgr

char* GetGridName(CEarthCoords* pos, bool spaces);  // UnitUtils.cpp 0x4b8030



class CRadioReports {
public:
    bool AreRadioReportsOn();                                   // 0x491980 (Menu/RadioReports.cpp)
    void ShowRadioMessage(CGameSim* sim, class CLogbook* log, char* text, bool sound, char* from, char* title);   // 0x4917d0 (Menu/RadioReports.cpp)
};
extern CRadioReports* g_pRadioReports;                          // 0x55408c
#ifndef MISCONTACTS_H   // (MisEvTrigObj.cpp includes MisContacts.h first: its .rdata head 0x529e68 is that header's kContactUnknown; MisTDC.cpp does not)
struct CContactsManager {
public:
    void ForgetUnit(struct SContactUnit* unit);             // MisContacts.cpp 0x4b2ad0
};
extern CContactsManager* g_pContactsMgr;                        // 0x5546a0
#endif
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
class CTorpedo {
public:
    virtual void _v00();
    virtual void _v04();
    virtual bool IsKindOf(unsigned int id);         // +08
    virtual void _v0c(); virtual void _v10(); virtual void _v14(); virtual void _v18();
    virtual void _v1c(); virtual void _v20(); virtual void _v24(); virtual void _v28();
    virtual void _v2c(); virtual void _v30(); virtual void _v34(); virtual void _v38();
    virtual void _v3c(); virtual void _v40(); virtual void _v44(); virtual void _v48();
    virtual void _v4c(); virtual void _v50(); virtual void _v54(); virtual void _v58();
    virtual void _v5c(); virtual void _v60(); virtual void _v64(); virtual void _v68();
    virtual void _v6c();
    virtual void SetSpeedSetting(float v);          // +70
    virtual void _v74(); virtual void _v78();
    virtual void SetDepth(float v);                 // +7c
    virtual void _v80();
    virtual void SetSpread(float v);                // +84
    virtual void _v88();
    virtual void SetParam8c(float v);               // +8c
    virtual void _v90();
    virtual void SetParam94(float v);               // +94
    char _t04[0xbc - 4];
    float m_fSpeed;             // +bc
    char _tc0[0xc4 - 0xc0];
    int m_nSpeeds;              // +c4
    int m_nSpeedSetting;        // +c8
    float* m_pSpeeds;           // +cc pairs {speed, range}
    char _td0[0xe8 - 0xd0];
    struct STorpWire* m_pWire;  // +e8
    char _tec[0xf0 - 0xec];
    float m_fSpreadAngle;       // +f0 degrees
};

struct STorpWire {
    char _w[0x24];
    bool m_bActive;             // +24
};

struct STube {
    CTorpedo* m_pTorpedo;       // +00
    bool m_bOpen;               // +04
    char _s05[0x14 - 0x05];
    float m_fAngle;             // +14 < 0 for stern tubes
    char _s18[0x28 - 0x18];
    float m_fReload;            // +28
    char _s2c[0x30 - 0x2c];
    float m_fFlooding;          // +30
    char _s34[0x38 - 0x34];
};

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

// Holder of an auto pointer to a unit's tube system (no vtable of its own).
class CTargetPtr {
public:
    sAutoPointer m_ptr;
    ~CTargetPtr();
    sRuntimeInstance* Set(sRuntimeInstance* obj);
    sRefTarget* Get();
    void Clear();
};

// The torpedo data computer (TDC) of the player's boat (MisTDC.cpp).  Two sets of target data:
// the *observed* values (what the periscope/UZO and the selection measure: bearing, range,
// angle on the bow, speed; -1e10 = not observed) and the *solution inputs* (bearing, range, AoB,
// speed) that Solve() turns into gyro angles for the bow and stern tubes.  Angles in degrees,
// range in metres, speeds in knots (Solve converts with 0.515 m/s per knot).
class CTDC {
public:
    CTargetPtr m_target;        // +00 tube system of the targeted unit (sAutoPointer, 0x2c)
    CTubeSystem* m_pTubes;      // +2c
    unsigned int m_nSelected;   // +30 bit mask of selected tubes
    bool m_bManualSpeed;        // +34 manual mode: bow-tube salvos (SetManualMode); also blocks the auto-lock
    int m_nTubeData[9];         // +38 [0] current salvo 1..8, [1..8] tube masks of the salvos
    float m_f5c;                // +5c 0.0873 (5 degrees in radians) at start; settable in manual mode
    float m_fObsBearing;        // +60 observed relative bearing
    float m_fObsRange;          // +64
    float m_fObsAoB;            // +68 observed angle on the bow
    float m_fObsSpeed;          // +6c
    float m_f70;                // +70
    float m_fBearing;           // +74 solution inputs
    float m_fRange;             // +78 500 m at start
    float m_fAoB;               // +7c -180..180
    float m_fSpeed;             // +80
    float m_fTorpSpeed;         // +84
    float m_fTorpRunSpeed;      // +88 speed of the selected torpedo's speed setting
    float m_f8c;                // +8c copied from the tube system after a solution
    float m_f90;                // +90
    float m_fGyro;              // +94 gyro angle 0..360 for bow tubes
    float m_fGyro2;             // +98 the same for stern tubes
    float m_fFireAngle;         // +9c the gyro of the selected tube
    int m_nSolution;            // +a0 nonzero when ComputeFiringSolution found one
    bool m_bLocked;             // +a4 solution inputs locked (setters need `force`)
    bool m_bAuto;               // +a5 re-solve on every input change

    int GetNextTube(int t);     // 0x4b60c0, out of line in MisEvTrigObj.cpp (a header inline was never
                                // inlined, and its COMDAT came after its callers: cl then spilled the x87
                                // values that sh3.exe keeps across the call, e.g. CTDC::Solve)




    bool IsTubeSelected(int t);
    int CountSelected();
    int GetFirstTubeNumber();
    int GetTubeData0();
    void SetTubeData(int i, int v);
    void SetF5c(float v);
    float GetF5c();
    bool IsTubeReady(int t);
    bool IsTubeBusy(int t);
    bool IsTubeOpen(int t);
    int IsSternTube(int t);
    STube* GetTube(int t);
    CTorpedo* GetTorpedo(int t);
    int GetTubeCount();
    int CountTorpedoes(int* counts);
    bool Solve(bool force);
    bool SetBearing(float v, bool solve, bool force);
    bool SetRange(float v, bool solve, bool force);
    bool SetAoB(float v, bool solve, bool force);
    bool SetSpeed(float v, bool solve, bool force);
    bool SetObsBearing(float v);
    bool SetF70(float v);
    bool SetTorpSpeed(float v, bool solve);
    bool SetTorpedoFlag(int v);
    float GetSpeedTableEntry(int i);
    int FindSpeedIndex(float speed);
    bool IsWireGuided(int t);
    void SetTorpedoDepth(float v);
    void SetTorpedoSpread(float v);
    void SetTorpedoParam8c(float v);
    void SetTorpedoParam94(float v);
    void UpdateTorpedoSpeed();
    void SetObservedBearing(float v);
    void ApplyObservation(bool partial, bool relative);
    bool SetLock(int mode);
    void SetTubesSpeed(bool v, int tube);
    CTDC(CTubeSystem* tubes);
    bool IsInFiringEnvelope(bool wide);
    int SetTubeMask(unsigned int mask, bool sound);
    void SelectTubeKey(int n);
    void SelectSalvo(int i);
    int CycleTube(int dir);
    void SetManualMode(bool manual);
    void Observe(struct STdcContact* own, struct STdcContact* target, bool bearing, bool full);
    bool SetTorpRunSpeed(float v, bool solve);
    bool SelectTube(int tube, bool exclusive);
};

// Unset observation values (-1e10f) are tested on their bit pattern.
#define TDC_UNSET 0xd01502f9
inline bool TDCIsSet(const float& f) { return *(const unsigned int*)&f != TDC_UNSET; }



sRuntimeInstance* FindTubeSystem(sRuntimeInstance* obj);

#endif // MISEVTRIGOBJ_H
