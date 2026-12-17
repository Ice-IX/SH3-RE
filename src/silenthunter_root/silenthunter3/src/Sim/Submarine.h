// Submarine.h - SH3Sim's submarine unit (unit_Submarine) and its records, moved out of SH3Sim/Submarine.cpp
// (cleanup C5: shared SH3Sim headers) so that sh3.exe and the other modules can use the class instead of
// their offset views.  The file name is ours.
#ifndef SIM_SUBMARINE_H
#define SIM_SUBMARINE_H
#include "Hydro.h"
#include "SimParts.h"
#include "SimMath.h"
#include "../Stability/Stability.h"

#define SUBMARINE_CLASSID       0x2E7A6593

extern float g_fSimNullRef;                 // 0x10045990 (.bss; defined in a TU not written yet)   // our name

// A setting group referring to g_fSimNullRef (24 bytes).
// The first 16 bytes hold the properties as loaded (m_fRangeMiles the range in miles, m_fRangeKnots the speed for it in
// knots) until Init turns them into two doubles: the capacity and what is left (J).  +0x10 the
// current use (W; the int view is the constructor's), +0x14 -> the store's damage value.
struct SSub358
{
    union {
        struct { float m_fRangeMiles, m_unused_4, m_fRangeKnots, m_unused_C; };   // "miles", "knots" (props); +0x04 / +0x0C: no property loads them and nothing reads them as floats
        struct { double m_dCapacity, m_dLeft; };
    };
    union { int m_nUseBits; float m_fUse; };
    float *m_pDamage;
};

// The battery/air group: two owned buffers at +0x08/+0x0C (40 bytes).
struct SSub370
{
    float *m_pOn, *m_pDamage;               // +0x00  bound game values (as SShip300): motors on, motor damage
    void  *m_pRpmRatios; float **m_pPropDamage;     // +0x08  owned, as SShip300's (freed by the original instance); m_pPropDamage: per propeller, its bound damage value
    float  m_fEngPower, m_fEngRpm, m_fMaxSpeed;
    union { int m_nDragBits; float m_fDrag; };    // +0x1C  as SShip300's (the int view: the net copy, SimNet.cpp)
    union {                                 // +0x20  per propeller its engine mode (0 diesel, 1 diesel charging, 2 charging only)
        int m_nMode[2];
    };
};

// 32 bytes.
// The battery, as SSub358: the loaded properties, after Init the capacity and the charge (J); +0x10 the
// drain (W, < 0 charging).
struct SSub398
{
    union {
        struct { float m_fRangeMiles, m_unused_4, m_fRangeKnots, m_unused_C; };   // "miles", "knots" (props); +0x04 / +0x0C as SSub358's
        struct { double m_dCapacity, m_dLeft; };
    };
    union { int m_nUseBits; float m_fUse; };
    float *m_pDamage, *m_pDamage2;
    int    _pad_1C;                         // +0x1C  tail padding to 32 bytes (8-byte aligned); nothing reads or writes it
};

class unit_Submarine;
class wpn_SubTorpedoSys;
class wpn_BoldsLauncher;
class obj_Extensible;

// A tank (20 bytes): volume, flood rate, level, ordered level, a blowing flag (m_bBlowing, the
// first byte of m_fBlowingWord).  Volume in kg of water (displacement difference share), level and order 0..1.
// Vent floods through the vents at (p - 1) / p x rate: nothing at the surface.
struct SSub41C
{
    float  m_fVolume, m_fRate, m_fLevel, m_fOrder;
    union { float m_fBlowingWord; bool m_bBlowing; };   // +0x10  (the float view of m_bBlowing's word: nothing reads it as a float)

    bool Blow(unit_Submarine *s, float p, float dt, float lim);    // 0x1000a690
    bool Pump(unit_Submarine *s, float p, float dt);   // 0x1000a770
    bool Flood(unit_Submarine *s, float p, float dt);  // 0x1000a7d0
    // flood through the vents by the pressure p
    void Vent(float p, float dt) { SimApproach(&m_fLevel, m_fOrder, (p - 1.0f) * m_fRate / (p * m_fVolume), dt); }
};

// A reference with two values (12 bytes).
struct SSubRef
{
    float *m_pDamage;
    float  m_fMaxPressure, m_fRate;         // +0x04  the pump: the crush depth (m, default 180), after Init as a pressure (atm) the pump works against; the compressor: 205, not read
};

// 16 bytes.
struct SSub478
{
    float  m_fVolume, m_fMaxPressure, m_fPressure, m_fFlow;
};

// The player's (or an AI) U-boat: a ship with two engines (diesels m_Engine, electric motors m_Motors),
// fuel and battery energy stores, ballast/dive/trim tanks driven by compressed air and a pump,
// diveplanes and an automatic depth keeper.  Most state is reached by raw offsets (SUB_F etc.
// below); meanings from the code, names are ours:
//   +0x348 air intake 0..1 (1 while above the snorkel/air depth +0x34C; diesels need it)
//   +0x34C air depth (m below the waterline, + submerged draught after Init)
//   +0x350 exhaust blow rate, +0x354 the pressure (atm) below which the diesels can blow ballast
//   +0x358 fuel: double capacity and double remaining (J: drag force x range, see Init),
//          +0x368 the current fuel use (W), +0x36C -> the fuel tank damage value
//   +0x370 the electric engine (SShip300 layout: power +0x380, rpm +0x384, max speed +0x388),
//          +0x390.. per propeller the engine mode (0 diesel, 1 diesel charging, 2 charging only)
//   +0x398 battery: double capacity, double charge, +0x3A8 drain (W, < 0 charging),
//          +0x3AC/+0x3B0 -> two battery damage values (they also cap the usable charge)
//   +0x3B8 delay (s) before switching to the motors after the air intake closes (5 s)
//   +0x414 front planes fold angle (0..81 deg), +0x418 the ordered depth (m; 0 = keeper off)
//   +0x41C main ballast, +0x430 dive tank, +0x444/+0x458 front/rear trim tanks (SSub41C)
//   +0x46C pump: -> damage, crush pressure (from the crush depth, 180 m default), rate
//   +0x478 compressed air: volume, max pressure (205 atm), pressure, bottle flow
//   +0x488 compressor: -> damage, (205), rate
//   +0x49C the hull part's controller, +0x4A0 six further hull parts (wet area, impulses)
//   +0x4B8 extra noise added to GetNoise (the noise the enemy's hydrophones hear) unless +0x4BC is
//          set (message 0x900FDE93); AIHumanSub.cpp sets it from the hydrophone sensitivity
// Pressure: 1 + depth x 0.09677637 atm (10.33 m of sea water per atmosphere).
// vftable 0x10034988 (45 slots), 0x4c0 bytes.
class unit_Submarine : public unit_Ship
{
public:
    float    m_fAirIntake, m_fAirDepth, m_fExhaustBlow, m_fBlowPressure; // +0x348
    SSub358  m_Fuel;                        // +0x358
    SSub370  m_Motors;                      // +0x370
    SSub398  m_Battery;                     // +0x398
    int      m_nMotorDelay;                 // +0x3B8
    SAirWing m_Planes[2];                   // +0x3BC  front and back diveplanes
    float    m_fPlanesFold, m_fOrderedDepth; // +0x414  the front planes' fold angle, the ordered depth (m; 0 = keeper off)
    SSub41C  m_MainBallast;                 // +0x41C
    SSub41C  m_DiveTank;                    // +0x430
    SSub41C  m_Trim[2];                     // +0x444  the front and rear trim tanks
    SSubRef  m_Pump;                        // +0x46C
    SSub478  m_Air;                         // +0x478
    SSubRef  m_Compressor;                  // +0x488
    // The attached systems register themselves here (their Init sets CSimAttached::m_ppSelf).
    wpn_SubTorpedoSys *m_pWeapons;          // +0x494  the torpedo system (Sim/SubTorpedoSys.h)
    wpn_BoldsLauncher *m_pDecoys;           // +0x498  the decoy launcher (Sim/BoldsLauncher.h)
    CSimAttached   *m_pHull;                // +0x49C  the conning tower (obj_ConningTower, Extensible.cpp): its box is the hull's wet area
    obj_Extensible *m_pParts[6];            // +0x4A0  the masts by type (Sim/Extensible.h): [0] attack periscope, [1] observation
                                            //         periscope, [5] snorkel; Message 3 (index, height) is SetHeight
    float    m_fExtraNoise;                 // +0x4B8
    bool     m_bNoExtraNoise;               // +0x4BC

    unit_Submarine(sRuntimeInstance **list, sObject *owner) : unit_Ship(list, owner)
    {
        m_bShowParams = true;
        m_fGCHeight = 3.0f;
        m_fFrRatio = 0.6f;
        m_Coef[0].m_fDisplacement = 1144.0f;
        m_Coef[0].m_fDraught = 4.7f;
        m_Coef[1].m_fDisplacement = 1257.0f;
        m_Coef[1].m_fDraught = 6.4f;
        m_fExhaustBlow = 600.0f;
        m_fBlowPressure = 2.0f;
        m_fAirDepth = 1.5f;
        m_fAirIntake = 1.0f;
        m_Fuel.m_fRangeMiles = 8500.0f;
        m_Fuel.m_fRangeKnots = 10.0f;
        m_Fuel.m_pDamage = &g_fSimNullRef;
        m_Fuel.m_nUseBits = 0;
        memset(&m_Motors, 0, sizeof(m_Motors));
        m_Motors.m_fEngPower = 500.0f;
        m_Motors.m_fMaxSpeed = 7.3f;
        m_Motors.m_fEngRpm = 296.0f;
        m_Battery.m_fRangeMiles = 80.0f;
        m_Battery.m_fRangeKnots = 4.0f;
        m_Battery.m_nUseBits = 0;
        m_Battery.m_pDamage2 = &g_fSimNullRef;
        m_Battery.m_pDamage = &g_fSimNullRef;
        m_nMotorDelay = 0;
        memset(m_Planes, 0, sizeof(m_Planes));
        m_Planes[0].m_fPropFact = 0;
        m_Planes[1].m_fPropFact = 0.05f;
        m_fPlanesFold = 0;
        m_fOrderedDepth = 0;
        m_Planes[1].m_fDrag = m_Planes[0].m_fDrag = 0.005f;
        memset(&m_MainBallast, 0, sizeof(m_MainBallast));
        m_MainBallast.m_fRate = 10000.0f;
        memset(&m_DiveTank, 0, sizeof(m_DiveTank));
        m_DiveTank.m_fRate = 1000.0f;
        memset(m_Trim, 0, sizeof(m_Trim));
        m_Trim[0].m_fRate = m_Trim[1].m_fRate = 20.0f;
        memset(&m_Pump, 0, sizeof(m_Pump));
        m_Pump.m_pDamage = &g_fSimNullRef;
        m_Pump.m_fRate = 25.0f;
        m_Pump.m_fMaxPressure = 180.0f;
        memset(&m_Air, 0, sizeof(m_Air));
        m_Air.m_fVolume = 80.0f;
        m_Air.m_fFlow = 100.0f;
        memset(&m_Compressor, 0, sizeof(m_Compressor));
        m_Compressor.m_pDamage = &g_fSimNullRef;
        m_Compressor.m_fRate = 1.0f / 6;
        m_Compressor.m_fMaxPressure = 205.0f;
        m_pWeapons = 0;
        m_pDecoys = 0;
        m_pHull = 0;
        memset(m_pParts, 0, sizeof(m_pParts));
        m_bNoExtraNoise = false;
        m_fExtraNoise = 0;
    }
    unit_Submarine(unit_Submarine &other) : unit_Ship(other)
    {
        m_fExhaustBlow = other.m_fExhaustBlow;
        m_fBlowPressure = other.m_fBlowPressure;
        m_fAirDepth = other.m_fAirDepth;
        m_fAirIntake = other.m_fAirIntake;
        m_Fuel = other.m_Fuel;
        m_Motors = other.m_Motors; STAB_DO(m_Motors.m_pRpmRatios = m_Motors.m_pPropDamage = 0) // SIM-13: the copy must not share the owned arrays
        m_Battery = other.m_Battery;
        m_nMotorDelay = other.m_nMotorDelay;
        memcpy(m_Planes, other.m_Planes, sizeof(m_Planes));
        m_fPlanesFold = other.m_fPlanesFold;
        m_fOrderedDepth = other.m_fOrderedDepth;
        m_MainBallast = other.m_MainBallast;
        m_DiveTank = other.m_DiveTank;
        memcpy(m_Trim, other.m_Trim, sizeof(m_Trim));
        m_Pump = other.m_Pump;
        m_Air = other.m_Air;
        m_Compressor = other.m_Compressor;
        m_pWeapons = 0;
        m_pDecoys = 0;
        m_pHull = 0;
        memset(m_pParts, 0, sizeof(m_pParts));
        m_bNoExtraNoise = other.m_bNoExtraNoise;
        m_fExtraNoise = other.m_fExtraNoise;
    }
    virtual ~unit_Submarine()
    {
        if (m_pRoot == this) {
            for (int i = 0; i < 2; i++)
                for (int j = 0; j < 2; j++)
                    if (m_Planes[i].m_pObjects[j])
                        EngFree(m_Planes[i].m_pObjects[j]);
        }
        if (m_Motors.m_pPropDamage)
            EngFree(m_Motors.m_pPropDamage);
        if (m_Motors.m_pRpmRatios)
            EngFree(m_Motors.m_pRpmRatios);
    }
    virtual unsigned int GetClassID() { return SUBMARINE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SUBMARINE_CLASSID || unit_Ship::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);       // 0x1000b370
    virtual sRuntimeInstance *Clone() { return new unit_Submarine(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x100091f0
    virtual int Init();                                                    // 0x10009230
    virtual void CreateNet();                                              // 0x10009200
    virtual void ComputeForces(float);                                              // 0x1000ad20
    virtual float GetWetArea(float *dir, float lo, float hi);              // 37 0x10009b20
    virtual float GetNoise();                                                  // 0x10009d50
    virtual void DrawDebugText(sCamera *cam, int x, int y, char *buf);            // 0x1000b450
    virtual void UpdateEngines(float dt);                                           // 0x10009f20
    virtual void OrderDepth(float depth, bool on);                               // 43 0x1000abb0 (the ordered depth)
    virtual void SetChargeMode(bool charge);                                        // 44 0x10009e00

    void SetEngines(SShip300 *e);                                          // 0x10009d70   // our name
    float Vent(SSub41C *t, float p, float dt);                             // 0x1000a830   // our name
    void DepthCtl(float depth);                                            // 0x1000a8d0   // our name
};

#endif // SIM_SUBMARINE_H
