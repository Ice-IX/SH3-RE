// TDC.h -- the torpedo data computer of the player's boat (MisTDC.cpp) and its target holder (MisEvTrigObj.cpp).
// One declaration for every module of sh3.exe that uses them (cleanup C5; there were 14 partial copies).
#ifndef MISSION_TDC_H
#define MISSION_TDC_H

#include "../Kernel/Kernel.h"

class wpn_SubTorpedoSys;   // Sim/SubTorpedoSys.h
class amun_Torpedo;        // Sim/Torpedo.h
struct STorpTube;
struct sUnitContact;

// Holder of an auto pointer to a unit's tube system (no vtable of its own).
class CTargetPtr {
public:
    sAutoPointer m_ptr;         // +00
    ~CTargetPtr();
    sRuntimeInstance* Set(sRuntimeInstance* obj);   // 0x4b6fa0
    sRefTarget* Get();          // 0x4b6080: sh3.exe's own `return m_ptr.Get();` (Kernel.h's sAutoPointer::Get is
                                // dllimport)
    void Clear();               // 0x4b6090
};

// The torpedo data computer (TDC) of the player's boat (MisTDC.cpp).  Two sets of target data:
// the *observed* values (what the periscope/UZO and the selection measure: bearing, range,
// angle on the bow, speed; -1e10 = not observed) and the *solution inputs* (bearing, range, AoB,
// speed) that Solve() turns into gyro angles for the bow and stern tubes.  Angles in degrees,
// range in metres, speeds in knots (Solve converts with 0.515 m/s per knot).
class CTDC {
public:
    CTargetPtr m_target;        // +00 tube system of the targeted unit (sAutoPointer, 0x2c)
    wpn_SubTorpedoSys* m_pTubes;   // +2c the boat's torpedo system
    unsigned int m_nSelected;   // +30 bit mask of selected tubes
    bool m_bManualSpeed;        // +34 manual mode: bow-tube salvos (SetManualMode); also blocks the auto-lock;
                                //     FireTorpedo fires every selected tube, fanned
    int m_nTubeData[9];         // +38 [0] current salvo 1..8, [1..8] tube masks of the salvos
    float m_f5c;                // +5c 0.0873 (5 degrees in radians) at start; settable in manual mode (the spread
                                //     angle of a salvo)
    union {
        // The values from +60 are also read as an indexed array: NavMap's DrawAttackView (0x4a7190) and
        // SubCmd's FireTorpedo (0x511eb4, 0x51222e) read the run time as m_fParams[stern ? 12 : 11] (evidence:
        // the dead `add r,0xb` after `setne`).  FITTED union.
        float m_fParams[13];    // +60
        struct {
            float m_fObsBearing;    // +60 observed relative bearing
            float m_fObsRange;      // +64
            float m_fObsAoB;        // +68 observed angle on the bow
            float m_fObsSpeed;      // +6c
            float m_f70;            // +70 value being edited
            float m_fBearing;       // +74 solution inputs
            float m_fRange;         // +78 500 m at start
            float m_fAoB;           // +7c -180..180
            float m_fSpeed;         // +80
            float m_fTorpDepth;     // +84 the torpedo depth setting (m; CMD_Set_torpedo_depth)
            float m_fTorpRunSpeed;  // +88 speed of the selected torpedo's speed setting
            float m_fRunTime[2];    // +8c bow / stern: the torpedo run time [s], copied from the tube system
                                    //     after a solution
        };
    };
    float m_fGyro;              // +94 gyro angle 0..360 for bow tubes
    float m_fGyro2;             // +98 the same for stern tubes
    float m_fFireAngle;         // +9c the gyro of the selected tube
    int m_nSolution;            // +a0 nonzero when ComputeFiringSolution found one (bit 0 bow, bit 1 stern)
    bool m_bLocked;             // +a4 solution inputs locked (setters need `force`)
    bool m_bAuto;               // +a5 re-solve on every input change

    CTDC(wpn_SubTorpedoSys* tubes);   // 0x4b77d0
    void Destroy();             // 0x4b6f80, the destructor: a plain member (no ??_G anywhere); the TDC's only member
                                // with a destructor is m_target (MisTargeting.cpp)
    int GetNextTube(int t);     // 0x4b60c0, out of line in MisEvTrigObj.cpp (a header inline was never
                                // inlined, and its COMDAT came after its callers: cl then spilled the x87
                                // values that sh3.exe keeps across the call, e.g. CTDC::Solve)
    bool IsTubeSelected(int t);                 // 0x4b60a0
    int CountSelected();                        // 0x4b6100
    int GetFirstTubeNumber();                   // 0x4b6140
    int GetTubeData0();                         // 0x4b6180
    void SetTubeData(int i, int v);             // 0x4b6190
    void SetF5c(float v);                       // 0x4b61b0
    float GetF5c();                             // 0x4b61d0
    bool IsTubeReady(int t);                    // 0x4b61e0
    bool IsTubeBusy(int t);                     // 0x4b6230
    bool IsTubeOpen(int t);                     // 0x4b6280
    int IsSternTube(int t);                     // 0x4b62a0
    STorpTube* GetTube(int t);                  // 0x4b62e0
    amun_Torpedo* GetTorpedo(int t);            // 0x4b6310
    int GetTubeCount();                         // 0x4b6350
    int CountTorpedoes(int* counts);            // 0x4b6370
    bool Solve(bool force);
    bool SetBearing(float v, bool solve, bool force);   // 0x4b6510
    bool SetRange(float v, bool solve, bool force);     // 0x4b65a0
    bool SetAoB(float v, bool solve, bool force);       // 0x4b65f0
    bool SetSpeed(float v, bool solve, bool force);     // 0x4b6640
    bool SetObsBearing(float v);                // 0x4b4520 (MisContacts: m_pTDC->SetObsBearing)
    bool SetF70(float v);                       // 0x4b6700
    bool SetTorpDepth(float v, bool solve);     // 0x4b6730
    bool SetTorpedoFlag(int v);                 // 0x4b67d0
    float GetSpeedTableEntry(int i);            // 0x4b6820
    int FindSpeedIndex(float speed);
    bool IsWireGuided(int t);                   // 0x4b6940
    void SetStraightRun(float v);               // 0x4b6990
    void SetTorpedoSpread(float v);             // 0x4b6a10
    void SetTorpedoParam8c(float v);            // 0x4b6a90
    void SetTorpedoParam94(float v);            // 0x4b6b10
    void UpdateTorpedoSpeed();
    void SetObservedBearing(float v);           // 0x4b4510 (MisContacts: m_pTDC->SetObservedBearing)
    void ApplyObservation(bool partial, bool relative); // 0x4b6c50
    bool SetLock(int mode);                     // 0x4b6d30
    void SetTubeDoors(bool v, int tube);        // 0x4b6d90 opens / closes
    bool IsInFiringEnvelope(bool wide);         // 0x4b6df0
    int SetTubeMask(unsigned int mask, bool sound);
    void SelectTubeKey(int n);                  // 0x4b72c0
    void SelectSalvo(int i);                    // 0x4b7380
    int CycleTube(int dir);                     // 0x4b73b0
    void SetManualMode(bool manual);            // 0x4b7510
    void Observe(sUnitContact* own, sUnitContact* target, bool bearing, bool full);   // 0x4b7600
    bool SetTorpRunSpeed(float v, bool solve);  // 0x4b7710
    bool SelectTube(int tube, bool exclusive);  // 0x4b6ff0

    bool IsManualSpeed() { return m_bManualSpeed; }
    bool IsLocked() { return m_bLocked; }
};

#endif
