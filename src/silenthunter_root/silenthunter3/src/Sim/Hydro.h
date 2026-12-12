// Hydro.h - obj_Hydro, the floating unit (hydrostatics) and unit_Ship (our file name and
// member names; the class names are the attested runtime names).  Code: obj_Hydro is TU 4
// (0x10004750-), unit_Ship TU 5 (0x10006790-) of the map in re/docs/sh3sim.md.  Their IsKindOf
// are inline COMDATs emitted with Airplane, the first object that uses them.
#ifndef SIM_HYDRO_H
#define SIM_HYDRO_H
#include "SimUnit.h"
#include "SimUnitNet.h"
#include "AICmdr.h"      // CUnit (SSimFound::m_p), SimUnitCmdr

#define HYDRO_CLASSID           0x2DD7AA02
#define SHIP_CLASSID            0x2DD99997

// A vector constructed zero.   // FITTED
struct SHydroV3
{
    float v[3];
    SHydroV3() { v[0] = v[1] = v[2] = 0; }
};

// Two sets of hydrodynamic coefficients (copied as one block).   // FITTED
// [0] surfaced, [1] submerged (the property groups "Surfaced"/"Submerged" of obj_HydroClass):
// m_f0 displacement (tons in the file, kg after Init), m_f4 draught (m), m_f8/m_fC/m_f10 the
// drag coefficients left-right / up-down / front-rear (F = C v^2; multiplied by the mass in Init).
struct SHydroCoef
{
    float m_f0, m_f4, m_f8, m_fC, m_f10;
};

// A flooding part of a floating body (obj_Hydro::m_p298; 20 bytes): built by Init from the zones with a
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
class obj_Hydro : public CSimUnit, public SSimFound
{
public:
    bool       m_b178, m_b179, m_b17A;      // +0x178  debug display: params, gravity center, submerged draught
    float      m_f17C;                      // +0x17C  "mass": tons in the file, kg after Init (0: the surfaced displacement)
    float      m_f180;                      // +0x180  "gc_height": gravity center above the keel (m)
    float      m_f184;                      // +0x184  "fr_ratio": gravity center along the hull (1 front, 0.5 middle, 0 rear)
    int        m_n188;                      // +0x188  (a float) hull length (m), HYD_LEN in Hydro.cpp
    int        m_n18C;                      // +0x18C  (a float) beam (m), HYD_BEAM
    bool       m_b190;                      // +0x190  "put_on_water": start at the surfaced draught
    SHydroCoef m_Coef[2];                   // +0x194
    SSimAutoList m_List;                    // +0x1BC  membership in the global list of floating units (s_p44980)
    int        m_n1CC[0x32];                // +0x1CC  hydro points: 10 records of 5 floats (HYD_PT in Hydro.cpp)
    int        m_n294;                      // +0x294  number of hydro points (1, or an even count)
    SHydroWet *m_p298;                      // +0x298  m_n29C flooding parts
    int        m_n29C;                      // +0x29C
    SHydroV3   m_v2A0;                      // +0x2A0  velocity in the body frame (m/s), set each step
    SHydroV3   m_v2AC;                      // +0x2AC  angular velocity in the body frame (rad/s)

    obj_Hydro(sRuntimeInstance **list, sObject *owner);
    obj_Hydro(obj_Hydro &other);
    virtual ~obj_Hydro()
    {
        if (m_p298)
            EngFree(m_p298);
    }
    virtual unsigned int GetClassID();                                     // 0x10004780
    virtual bool IsKindOf(unsigned int id) { return id == HYDRO_CLASSID || CSimUnit::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);       // 0x100051a0
    virtual sRuntimeInstance *Clone();                                     // 0x10004750
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10005170
    virtual void Destroy(bool detach);                                     // 21 0x10006160
    __declspec(noinline) virtual int Init();                               // 0x100051e0 (FITTED noinline: a STUB; amun_Bold::Init calls it)
    __declspec(noinline) virtual void Update(float dt);                    // 0x10005a50 (FITTED noinline: a STUB; amun_Bold::Update calls it)
    virtual void CreateNet();                                              // 0x10005180
    virtual void vf32(int, int);                                           // 0x100061a0  break up into n floating pieces (sObject *[n])
    __declspec(noinline) virtual void vf35(float);                         // 0x10005b00 (FITTED noinline: a STUB; unit_Ship::vf35 calls it)  gravity, buoyancy, drag
    virtual void vf40(sCamera *cam, int x, int y, char *buf);            // 40 0x100063c0 (debug text)
};

// The runtime class of obj_Hydro (ctor 0x100047c0, this on the stack); unit_ShipClass derives
// from it.
class obj_HydroClass : public CRuntimeProps
{
public:
    __declspec(noinline) obj_HydroClass();     // 0x100047c0 (FITTED noinline: out of line in the original)
    virtual unsigned int GetClassID() { return HYDRO_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new obj_Hydro(list, (sObject *)id0);
    }
};

// unit_Ship's members.   // FITTED
struct SShip3 { int a; union { int b; SSimAutoList *m_pGuns; }; union { int c; SSimAutoList *m_pLights; }; SShip3() { a = 0; b = c = 0; } };   // b, c: the armament's guns and searchlights (SShipBase2)
struct SShipZ16 { int v[4]; SShipZ16() { memset(v, 0, sizeof(v)); } };
struct SShip2D4
{
    char  *m_pNames[2];                     // +0x00  freed by the original instance
    int    m_n08[3];                        // +0x08
    float  m_f14, m_f18;                    // +0x14
    int    m_n1C[4];                        // +0x1C
};
// The water drag of a speed: (|v| + 1) * c * v (Ship.cpp, Submarine.cpp).   // FITTED helper
// (Quadratic drag with a linear term so that it does not vanish at low speed; sign follows v.)
inline float SimDrag(float v, float c) { return ((v < 0 ? -v : v) + 1) * c * v; }

class unit_Ship;
// The engine (unit_Ship +0x300; properties of the "Propulsion" group).
struct SShip300
{
    float *m_pOn, *m_pDamage;               // +0x00  bound game values: engine on (non-zero = running), engine damage
    void  *m_p8, *m_pC;                     // +0x08  owned: per propeller the rpm ratio, a pointer to its damage value
    float  m_f10, m_f14, m_f18;             // +0x10  eng_power (bhp -> W), eng_rpm (rpm -> rad/s), max_speed (kt -> m/s)
    int    m_n1C;                           // +0x1C  (a float) drag coefficient at which full power gives max_speed
    void Init(unit_Ship *ship);             // 0x100070b0 (Ship.cpp; this esi, ship edi)   // our name
    ~SShip300()
    {
        if (m_pC)
            EngFree(m_pC);
        if (m_p8)
            EngFree(m_p8);
    }
};
// One propeller (the "Propellers" list).
struct SShipRec                             // 0x20 bytes
{
    float     m_fOrder;                     // +0x00  the order (-1..1)
    SShip300 *m_pOwner;                     // +0x04  its engine
    float     m_fTarget, m_fRate;           // +0x08  target shaft rate, current shaft rate (rad/s)
    void     *m_p10;                        // +0x10  owned: the visual object's name, after Init its rotating part
    float     m_fEffRate, m_fAngle;         // +0x14  the effective shaft rate, the shaft angle (0..2 pi)
    bool      m_b1C;                        // +0x1C  declutched (skipped by "all propellers" orders)
};

// unit_Ship: a floating unit with propellers, rudders and an engine (vf41/vf42); base of the
// submarine and the airplane.  Member meanings are mostly unknown (our names by offset).
// vftable 0x10034590 (43 slots), 0x348 bytes.
// unit_Ship's second base (+0x2B8, constructed before unit_Ship's vptr is stored).   // FITTED
// It is the unit's armament interface (query id 0xBEFC9973, AICmdr.h's SSimArmament view:
// +0x04 the guns, +0x08 the searchlights, +0x0C the four sensors).  m_2B8.a is read as a float
// by unit_Ship::GetLight/vf35 (an extra light value that fades).
struct SShipBase2
{
    SShip3    m_2B8;                        // +0x00 (+0x2B8)
    SShipZ16  m_2C4;                        // +0x0C (+0x2C4)
};

class unit_Ship : public obj_Hydro, public SShipBase2
{
public:
    SShip2D4  m_2D4;                        // +0x2D4  the rudders as a control surface (SAirWing view): objects, "drag" +0x2E8, "prop_fact" +0x2EC, order +0x2F0
    SShip300  m_300;                        // +0x300  the engine
    SShipRec *m_pRecs;                      // +0x320  the propellers
    int       m_nRecs;                      // +0x324
    int       m_n328, m_n32C;               // +0x328  (floats) this step's total thrust (N); "max_force" (documented as tons, but Init computes value x mass x 9.81 / propellers: the thrust cap per propeller, N)
    SSimAutoList *m_pRacks, *m_pKGuns, *m_pHedgehogs;   // +0x330  the ship's depth-charge racks, K-guns and hedgehogs
                                            //         (their m_List; m_nC the weapon)
    float     m_f33C;                       // +0x33C  reference power for vf39 (W; default 2,238,000 = 3000 hp)
    int       m_n340, m_n344;               // +0x340  controllers found in Init (classes 0x2FF3EF98 on the target, 0x37C60C06 of the game; roles unknown)

    unit_Ship(sRuntimeInstance **list, sObject *owner);                    // 0x10006bc0
    unit_Ship(unit_Ship &other);                                           // 0x10006d00
    virtual ~unit_Ship();                                                  // 0x10006e30, ??_G 0x10006ce0
    virtual unsigned int GetClassID();                                     // 0x100067c0
    virtual bool IsKindOf(unsigned int id) { return id == SHIP_CLASSID || obj_Hydro::IsKindOf(id); }
    __declspec(noinline) virtual int Message(int msg, unsigned int p1, unsigned int p2);   // 0x100080e0 (FITTED noinline: its body is a STUB, LTCG would inline it)
    virtual sRuntimeInstance *Clone();                                     // 0x10006790
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10006f00
    virtual int Init();                                                    // 0x10007450
    virtual void CreateNet();                                              // 0x10006f10
    virtual void vf35(float);                                              // 0x10008070
    virtual float GetWetArea(float *dir, float lo, float hi);              // 37 0x100071d0
    virtual float GetLight(float *dir);                                    // 38 0x100071b0
    __declspec(noinline) virtual float vf39();                              // 0x100072f0 (FITTED noinline: out of line in the original; unit_Submarine::vf39 calls it and relies on ecx)
    virtual void vf40(sCamera *cam, int x, int y, char *buf);            // 0x100081a0
    virtual int vf41(float order, int prop);                               // 41 0x10007c10 (a propeller order: 0, 1 bad index, 2 engine stopped; ret 8)
    virtual void vf42(float dt);                                           // 42 0x10007d80 (called by vf35 with dt)
};

// A wing or diveplane (0x2c bytes; unit_Airplane, unit_Submarine): two visual objects (names)
// and the control surface angle.   // FITTED
struct SAirWing
{
    char  *m_pObjects[2];                   // +0x00  CArrayProp of CAllocStrProp
    float  m_f08[5];                        // +0x08
    float  m_fAngle;                        // +0x1C  radians
    float  m_f20[3];                        // +0x20

    void Attach(unit_Ship *unit, int a, int b);                   // 0x10006f40 (Ship.cpp; this edi)   // our name
    void Act(unit_Ship *unit, float speed, float dt);             // 0x10007a00 (Ship.cpp; this edi, unit esi)   // our name
};

// The runtime class of unit_Ship (ctor 0x10006800, this on the stack); unit_AirplaneClass
// derives from it.
class unit_ShipClass : public obj_HydroClass
{
public:
    __declspec(noinline) unit_ShipClass();     // 0x10006800 (FITTED noinline: out of line in the original)
    virtual unsigned int GetClassID() { return SHIP_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int);
};

#endif // SIM_HYDRO_H
