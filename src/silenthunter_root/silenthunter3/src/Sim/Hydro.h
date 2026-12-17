// Hydro.h - obj_Hydro, the floating unit (hydrostatics) and unit_Ship (our file name and
// member names; the class names are the attested runtime names).  Code: obj_Hydro is TU 4
// (0x10004750-), unit_Ship TU 5 (0x10006790-) of the map in re/archive/docs/sh3sim.md.  Their IsKindOf
// are inline.
#ifndef SIM_HYDRO_H
#define SIM_HYDRO_H
#include "SimUnit.h"
#include "SimUnitNet.h"
#include "AICmdr.h"      // CUnit (SSimFound::m_p), SimUnitCmdr

#define HYDRO_CLASSID           0x2DD7AA02
#define SHIP_CLASSID            0x2DD99997

// A vector constructed zero.
struct SHydroV3
{
    float v[3];
    SHydroV3() { v[0] = v[1] = v[2] = 0; }
};

// Two sets of hydrodynamic coefficients (copied as one block).
// [0] surfaced, [1] submerged (the property groups "Surfaced"/"Submerged" of obj_HydroClass):
// m_fDisplacement displacement (tons in the file, kg after Init), m_fDraught draught (m), m_fDragSide/m_fDragVert/m_fDragLong the
// drag coefficients left-right / up-down / front-rear (F = C v^2; multiplied by the mass in Init).
struct SHydroCoef
{
    float m_fDisplacement, m_fDraught, m_fDragSide, m_fDragVert, m_fDragLong;
};

// A flooding part of a floating body (obj_Hydro::m_pWet; 20 bytes): built by Init from the zones with a
// flotability (unit_Submarine::Init adds its tanks).   // our names
struct SHydroWet
{
    float  m_vPos[3];                       // +0x00  the point (body frame, metres)
    float  m_fShare;                        // +0x0C  its share of the flooded mass (flotability %)
    float *m_pLevel;                        // +0x10  the flood level (0..1; the zone state's m_fFlood, a tank's level)
};

// The floating body: gravity, buoyancy and water drag computed at a few "hydro points" along
// the hull against the sea surface of _SimMan::WaveHeight, plus the weight of flooded
// compartments.  Base of unit_Ship (and through it the submarine), unit_Airplane and amun_Bold.  vftable 0x10033e28 (41 slots), 0x2b8 bytes.  The SSimFound base (+0x130) is the
// SIMMSG_IID_TARGET interface: m_p is the game's record of the unit (position, heading, speed).
// A hydro point of obj_Hydro (5 floats): the submerged draught at the point, the point in the body frame,
// its share of the displacement.
struct SHydroPoint
{
    float m_fDraught;                       // +0x00
    float m_vPos[3];                        // +0x04
    float m_fShare;                         // +0x10
};

class obj_Hydro : public CSimUnit, public SSimFound
{
public:
    bool       m_bShowParams, m_bShowGC, m_bShowDraught; // +0x178  debug display: params, gravity center, submerged draught
    float      m_fMassKg;                   // +0x17C  "mass": tons in the file, kg after Init (0: the surfaced displacement)
    float      m_fGCHeight;                 // +0x180  "gc_height": gravity center above the keel (m)
    float      m_fFrRatio;                  // +0x184  "fr_ratio": gravity center along the hull (1 front, 0.5 middle, 0 rear)
    union { int m_nLengthBits; float m_fLength; }; // +0x188  hull length (m)
    union { int m_nBeamBits; float m_fBeam; };   // +0x18C  beam (m)
    bool       m_bPutOnWater;               // +0x190  "put_on_water": start at the surfaced draught
    SHydroCoef m_Coef[2];                   // +0x194
    SSimAutoList m_List;                    // +0x1BC  membership in the global list of floating units (s_p44980)
    union { int m_anPointsBits[0x32]; SHydroPoint m_Points[10]; };   // +0x1CC  the hydro points (m_nPoints used)
    int        m_nPoints;                   // +0x294  number of hydro points (1, or an even count)
    SHydroWet *m_pWet;                      // +0x298  m_nWet flooding parts
    int        m_nWet;                      // +0x29C
    SHydroV3   m_vBodyVel;                  // +0x2A0  velocity in the body frame (m/s), set each step
    SHydroV3   m_vBodyAngVel;               // +0x2AC  angular velocity in the body frame (rad/s)

    obj_Hydro(sRuntimeInstance **list, sObject *owner);
    obj_Hydro(obj_Hydro &other);
    virtual ~obj_Hydro()
    {
        if (m_pWet)
            EngFree(m_pWet);
    }
    virtual unsigned int GetClassID();                                     // 0x10004780
    virtual bool IsKindOf(unsigned int id) { return id == HYDRO_CLASSID || CSimUnit::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);       // 0x100051a0
    virtual sRuntimeInstance *Clone();                                     // 0x10004750
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10005170
    virtual void Destroy(bool detach);                                     // 21 0x10006160
    virtual int Init();                               // 0x100051e0 (amun_Bold::Init calls it)
    // 0x10005a50 (amun_Bold::Update calls it).  noinline keeps 1.4b's float rounding on x86 (a float
    // returned in st(0) would otherwise stay unrounded); not needed on x64.
    __declspec(noinline) virtual void Update(float dt);
    virtual void CreateNet();                                              // 0x10005180
    virtual void BreakUp(sObject **parts, int n);                             // 0x100061a0  break up into n floating pieces (sObject *[n])
    virtual void ComputeForces(float);                         // 0x10005b00 (unit_Ship::ComputeForces calls it)  gravity, buoyancy, drag
    virtual void DrawDebugText(sCamera *cam, int x, int y, char *buf);            // 40 0x100063c0 (debug text)
};

// The runtime class of obj_Hydro (ctor 0x100047c0); unit_ShipClass derives
// from it.
class obj_HydroClass : public CRuntimeProps
{
public:
    obj_HydroClass();     // 0x100047c0
    virtual unsigned int GetClassID() { return HYDRO_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new obj_Hydro(list, (sObject *)id0);
    }
};

// The water drag of a speed: (|v| + 1) * c * v (Ship.cpp, Submarine.cpp).
// (Quadratic drag with a linear term so that it does not vanish at low speed; sign follows v.)
inline float SimDrag(float v, float c) { return ((v < 0 ? -v : v) + 1) * c * v; }

class unit_Ship;
// A wing or diveplane (0x2c bytes; unit_Airplane, unit_Submarine): two visual objects (names)
// and the control surface angle.
struct SAirWing
{
    char  *m_pObjects[2];                   // +0x00  CArrayProp of CAllocStrProp
    float  m_vPos[3];                       // +0x08  the surface's point in the unit's frame (m; Attach: the first object's z, Act: the lever of its force)
    float  m_fDrag;                         // +0x14  "drag" (props; x the unit's mass after Attach)
    float  m_fPropFact;                     // +0x18  "prop_fact": the propeller wash factor (Act: x thrust x sine)
    float  m_fAngle;                        // +0x1C  the ordered angle (radians)
    float  m_fCurAngle, m_fSin, m_fCos;     // +0x20  the current angle (Act moves it towards the ordered m_fAngle) and its sine and cosine (the rotating parts' bound values)

    void Attach(unit_Ship *unit, int a, int b);                   // 0x10006f40 (Ship.cpp)   // our name
    void Act(unit_Ship *unit, float speed, float dt);             // 0x10007a00 (Ship.cpp)   // our name
};
// The engine (unit_Ship +0x300; properties of the "Propulsion" group).
struct SShip300
{
    float *m_pOn, *m_pDamage;               // +0x00  bound game values: engine on (non-zero = running), engine damage
    void  *m_pRpmRatios, *m_pPropDamage;    // +0x08  owned: per propeller the rpm ratio, a pointer to its damage value
    float  m_fEngPower, m_fEngRpm, m_fMaxSpeed; // +0x10  eng_power (bhp -> W), eng_rpm (rpm -> rad/s), max_speed (kt -> m/s)
    union { int m_nDragBits; float m_fDrag; };    // +0x1C  drag coefficient at which full power gives max_speed
    void Init(unit_Ship *ship);             // 0x100070b0 (Ship.cpp)   // our name
    ~SShip300()
    {
        if (m_pPropDamage)
            EngFree(m_pPropDamage);
        if (m_pRpmRatios)
            EngFree(m_pRpmRatios);
    }
};
// One propeller (the "Propellers" list).
struct SShipRec                             // 0x20 bytes
{
    float     m_fOrder;                     // +0x00  the order (-1..1)
    SShip300 *m_pOwner;                     // +0x04  its engine
    float     m_fTarget, m_fRate;           // +0x08  target shaft rate, current shaft rate (rad/s)
    void     *m_pProp;                      // +0x10  owned: the visual object's name, after Init its rotating part
    float     m_fEffRate, m_fAngle;         // +0x14  the effective shaft rate, the shaft angle (0..2 pi)
    bool      m_bDeclutched;                // +0x1C  declutched (skipped by "all propellers" orders)
};

// unit_Ship: a floating unit with propellers, rudders and an engine (OrderPropeller/UpdateEngines); base of the
// submarine and the airplane.  Member meanings are mostly unknown (our names by offset).
// vftable 0x10034590 (43 slots), 0x348 bytes.
// unit_Ship's second base (+0x2B8, constructed before unit_Ship's vptr is stored) is the unit's armament
// interface (AICmdr.h's SSimArmament).
class unit_Ship : public obj_Hydro, public SSimArmament
{
public:
    SAirWing  m_Rudders;                    // +0x2D4  the rudders, a control surface: objects, "drag" +0x2E8, "prop_fact" +0x2EC, order +0x2F0
    SShip300  m_Engine;                     // +0x300  the engine
    SShipRec *m_pRecs;                      // +0x320  the propellers
    int       m_nRecs;                      // +0x324
    union { int m_nThrust; float m_fThrust; };     // +0x328  (the int view: the constructors' zeroing)
    union { int m_nMaxForce; float m_fMaxForce; }; // +0x32C
                                            //         m_fThrust this step's total thrust (N); m_fMaxForce "max_force" (documented as tons, but Init computes value x mass x 9.81 / propellers: the thrust cap per propeller, N)
    SSimAutoList *m_pRacks, *m_pKGuns, *m_pHedgehogs;   // +0x330  the ship's depth-charge racks, K-guns and hedgehogs
                                            //         (their m_List; m_nMember the weapon)
    float     m_fRefPower;                  // +0x33C  reference power for GetNoise (W; default 2,238,000 = 3000 hp)
    int       m_nSoundCtl, m_nEventCamera;  // +0x340  controllers found in Init: the unit's sound controller (SdShipCtl 0x2FF3EF98 on the target; unit_Submarine 0x2F93727A, unit_Airplane SdAirplane 0x39D3571B: engine messages 4/5/6), the game's event camera (EVENTCAMERA_CLASSID 0x37C60C06: launch and hedgehog events)

    unit_Ship(sRuntimeInstance **list, sObject *owner);                    // 0x10006bc0
    unit_Ship(unit_Ship &other);                                           // 0x10006d00
    virtual ~unit_Ship();                                                  // 0x10006e30, ??_G 0x10006ce0
    virtual unsigned int GetClassID();                                     // 0x100067c0
    virtual bool IsKindOf(unsigned int id) { return id == SHIP_CLASSID || obj_Hydro::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);   // 0x100080e0
    int SetRudder(float angle) { return Message(0, *(unsigned int *)&angle, 0); }   // message 0: the rudder angle (rad, +-40 deg; our name)
    virtual sRuntimeInstance *Clone();                                     // 0x10006790
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10006f00
    virtual int Init();                                                    // 0x10007450
    virtual void CreateNet();                                              // 0x10006f10
    virtual void ComputeForces(float);                                              // 0x10008070
    virtual float GetWetArea(float *dir, float lo, float hi);              // 37 0x100071d0
    virtual float GetLight(float *dir);                                    // 38 0x100071b0
    virtual float GetNoise();                              // 0x100072f0 (unit_Submarine::GetNoise calls it)
    virtual void DrawDebugText(sCamera *cam, int x, int y, char *buf);            // 0x100081a0
    virtual int OrderPropeller(float order, int prop);                               // 41 0x10007c10 (a propeller order: 0, 1 bad index, 2 engine stopped; ret 8)
    virtual void UpdateEngines(float dt);                                           // 42 0x10007d80 (called by ComputeForces with dt)
};

// The runtime class of unit_Ship (ctor 0x10006800); unit_AirplaneClass
// derives from it.
class unit_ShipClass : public obj_HydroClass
{
public:
    unit_ShipClass();     // 0x10006800
    virtual unsigned int GetClassID() { return SHIP_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int);
};

#endif // SIM_HYDRO_H
