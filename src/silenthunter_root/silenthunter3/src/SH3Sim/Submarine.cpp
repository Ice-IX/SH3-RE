// Submarine.cpp - unit_Submarine, the submarine (FITTED file name; the runtime class name
// "unit_Submarine", its description and the property names are attested).  TU 6 of the map in
// re/docs/sh3sim.md: 0x10008530-0x1000bbbf.  It opens with CSimSubNet's inline members
// (SimUnitNet.h), the first object that uses them.  Member names are FITTED.
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "Hydro.h"
#include "SimMath.h"
#include "SimParts.h"
#include "../CommunityPatches/CPInterface.h"
#include "CPSim.h"
#include "../Stability/Stability.h"
#define SUBMARINE_CLASSID       0x2E7A6593

extern float g_fSimNullRef;                 // 0x10045990 (.bss; defined in a TU not written yet)   // FITTED name

// A setting group referring to g_fSimNullRef (24 bytes).   // FITTED
struct SSub358
{
    float  m_f0, m_f4, m_f8, m_fC;
    int    m_n10;
    float *m_p14;
};

// The battery/air group: two owned buffers at +0x08/+0x0C (40 bytes).   // FITTED
struct SSub370
{
    int    m_n0, m_n4;
    void  *m_p8, *m_pC;                     // freed by the original instance
    float  m_f10, m_f14, m_f18;
    int    m_n1C, m_n20, m_n24;
};

// 32 bytes.   // FITTED
struct SSub398
{
    float  m_f0, m_f4, m_f8, m_fC;
    int    m_n10;
    float *m_p14, *m_p18;
    int    m_n1C;
};

class unit_Submarine;

// A tank (20 bytes): volume, flood rate, level, ordered level, a blowing flag (m_f10's first
// byte).  Volume in kg of water (displacement difference share), level and order 0..1.
// Vent floods through the vents at (p - 1) / p x rate: nothing at the surface.  The fill steps are out of line in the original (this ecx, the submarine edx).   // FITTED
struct SSub41C
{
    float  m_f0, m_f4, m_f8, m_fC, m_f10;

    bool Blow(unit_Submarine *s, float p, float dt, float lim);    // 0x1000a690
    __declspec(noinline) bool Pump(unit_Submarine *s, float p, float dt);   // 0x1000a770 (FITTED noinline: out of line in the original)
    __declspec(noinline) bool Flood(unit_Submarine *s, float p, float dt);  // 0x1000a7d0 (FITTED noinline: out of line in the original)
    // flood through the vents by the pressure p (inline; FITTED helper: the original does not share
    // the level's address with the tests around it)
    void Vent(float p, float dt) { SimApproach(&m_f8, m_fC, (p - 1.0f) * m_f4 / (p * m_f0), dt); }
};

// 40 bytes.   // FITTED
struct SSub444
{
    float  m_f0, m_f4, m_f8, m_fC, m_f10, m_f14, m_f18, m_f1C, m_f20, m_f24;
};

// A reference with two values (12 bytes).   // FITTED
struct SSubRef
{
    float *m_p0;
    float  m_f4, m_f8;
};

// 16 bytes.   // FITTED
struct SSub478
{
    float  m_f0, m_f4, m_f8, m_fC;
};

// The player's (or an AI) U-boat: a ship with two engines (diesels m_300, electric motors m_370),
// fuel and battery energy stores, ballast/dive/trim tanks driven by compressed air and a pump,
// diveplanes and an automatic depth keeper.  Most state is reached by raw offsets (SUB_F etc.
// below); meanings from the code, names FITTED:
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
//   +0x4B8 extra noise added to vf39 (the noise the enemy's hydrophones hear) unless +0x4BC is
//          set (message 0x900FDE93); AIHumanSub.cpp sets it from the hydrophone sensitivity
// Pressure: 1 + depth x 0.09677637 atm (10.33 m of sea water per atmosphere).
// vftable 0x10034988 (45 slots), 0x4c0 bytes.
class unit_Submarine : public unit_Ship
{
public:
    float    m_f348, m_f34C, m_f350, m_f354;    // +0x348
    SSub358  m_358;                         // +0x358
    SSub370  m_370;                         // +0x370
    SSub398  m_398;                         // +0x398
    int      m_n3B8;                        // +0x3B8
    SAirWing m_Planes[2];                   // +0x3BC  front and back diveplanes
    int      m_n414, m_n418;                // +0x414
    SSub41C  m_41C;                         // +0x41C
    SSub41C  m_430;                         // +0x430
    SSub444  m_444;                         // +0x444
    SSubRef  m_46C;                         // +0x46C
    SSub478  m_478;                         // +0x478
    SSubRef  m_488;                         // +0x488
    int      m_n494, m_n498, m_n49C;        // +0x494
    CSimUnitBase *m_p4A0[6];                // +0x4A0  (FITTED type: slot 29 is called on them)
    float    m_f4B8;                        // +0x4B8
    bool     m_b4BC;                        // +0x4BC

    unit_Submarine(sRuntimeInstance **list, sObject *owner) : unit_Ship(list, owner)
    {
        m_b178 = true;
        m_f180 = 3.0f;
        m_f184 = 0.6f;
        m_Coef[0].m_f0 = 1144.0f;
        m_Coef[0].m_f4 = 4.7f;
        m_Coef[1].m_f0 = 1257.0f;
        m_Coef[1].m_f4 = 6.4f;
        m_f350 = 600.0f;
        m_f354 = 2.0f;
        m_f34C = 1.5f;
        m_f348 = 1.0f;
        m_358.m_f0 = 8500.0f;
        m_358.m_f8 = 10.0f;
        m_358.m_p14 = &g_fSimNullRef;
        m_358.m_n10 = 0;
        memset(&m_370, 0, sizeof(m_370));
        m_370.m_f10 = 500.0f;
        m_370.m_f18 = 7.3f;
        m_370.m_f14 = 296.0f;
        m_398.m_f0 = 80.0f;
        m_398.m_f8 = 4.0f;
        m_398.m_n10 = 0;
        m_398.m_p18 = &g_fSimNullRef;
        m_398.m_p14 = &g_fSimNullRef;
        m_n3B8 = 0;
        memset(m_Planes, 0, sizeof(m_Planes));
        m_Planes[0].m_f08[4] = 0;
        m_Planes[1].m_f08[4] = 0.05f;
        m_n414 = 0;
        m_n418 = 0;
        m_Planes[1].m_f08[3] = m_Planes[0].m_f08[3] = 0.005f;
        memset(&m_41C, 0, sizeof(m_41C));
        m_41C.m_f4 = 10000.0f;
        memset(&m_430, 0, sizeof(m_430));
        m_430.m_f4 = 1000.0f;
        memset(&m_444, 0, sizeof(m_444));
        m_444.m_f4 = m_444.m_f18 = 20.0f;
        memset(&m_46C, 0, sizeof(m_46C));
        m_46C.m_p0 = &g_fSimNullRef;
        m_46C.m_f8 = 25.0f;
        m_46C.m_f4 = 180.0f;
        memset(&m_478, 0, sizeof(m_478));
        m_478.m_f0 = 80.0f;
        m_478.m_fC = 100.0f;
        memset(&m_488, 0, sizeof(m_488));
        m_488.m_p0 = &g_fSimNullRef;
        m_488.m_f8 = 1.0f / 6;
        m_488.m_f4 = 205.0f;
        m_n494 = 0;
        m_n498 = 0;
        m_n49C = 0;
        memset(m_p4A0, 0, sizeof(m_p4A0));
        m_b4BC = false;
        m_f4B8 = 0;
    }
    unit_Submarine(unit_Submarine &other) : unit_Ship(other)
    {
        m_f350 = other.m_f350;
        m_f354 = other.m_f354;
        m_f34C = other.m_f34C;
        m_f348 = other.m_f348;
        m_358 = other.m_358;
        m_370 = other.m_370; STAB_DO(m_370.m_p8 = m_370.m_pC = 0)   // SIM-13: the copy must not share the owned arrays
        m_398 = other.m_398;
        m_n3B8 = other.m_n3B8;
        memcpy(m_Planes, other.m_Planes, sizeof(m_Planes));
        m_n414 = other.m_n414;
        m_n418 = other.m_n418;
        m_41C = other.m_41C;
        m_430 = other.m_430;
        m_444 = other.m_444;
        m_46C = other.m_46C;
        m_478 = other.m_478;
        m_488 = other.m_488;
        m_n494 = 0;
        m_n498 = 0;
        m_n49C = 0;
        memset(m_p4A0, 0, sizeof(m_p4A0));
        m_b4BC = other.m_b4BC;
        m_f4B8 = other.m_f4B8;
    }
    virtual ~unit_Submarine()
    {
        if (m_pRoot == this) {
            for (int i = 0; i < 2; i++)
                for (int j = 0; j < 2; j++)
                    if (m_Planes[i].m_pObjects[j])
                        EngFree(m_Planes[i].m_pObjects[j]);
        }
        if (m_370.m_pC)
            EngFree(m_370.m_pC);
        if (m_370.m_p8)
            EngFree(m_370.m_p8);
    }
    virtual unsigned int GetClassID() { return SUBMARINE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SUBMARINE_CLASSID || unit_Ship::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);       // 0x1000b370
    virtual sRuntimeInstance *Clone() { return new unit_Submarine(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x100091f0
    virtual int Init();                                                    // 0x10009230
    virtual void CreateNet();                                              // 0x10009200
    virtual void vf35(float);                                              // 0x1000ad20
    virtual float GetWetArea(float *dir, float lo, float hi);              // 37 0x10009b20
    virtual float vf39();                                                  // 0x10009d50
    virtual void vf40(sCamera *cam, int x, int y, char *buf);            // 0x1000b450
    virtual void vf42(float dt);                                           // 0x10009f20
    virtual void vf43(float depth, bool on);                               // 43 0x1000abb0 (the ordered depth)
    virtual void vf44(bool charge);                                        // 44 0x10009e00

    void SetEngines(SShip300 *e);                                          // 0x10009d70 (this eax, e edi)   // FITTED name
    float Vent(SSub41C *t, float p, float dt);                             // 0x1000a830 (this ecx, t edx)   // FITTED name
    void DepthCtl(float depth);                                            // 0x1000a8d0   // FITTED name
};

class unit_SubmarineClass : public unit_ShipClass
{
public:
    __declspec(noinline) unit_SubmarineClass();    // 0x10008710 (FITTED noinline: out of line in the original)
    virtual unsigned int GetClassID() { return SUBMARINE_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new unit_Submarine(list, (sObject *)id0);
    }
};

static unit_SubmarineClass s_SubmarineClass;

// The inline members of CSimSubNet (SimUnitNet.h) and of this TU's classes.
// FUNCTION: SH3SIM 0x10008530 ??0CSimSubNet@@QAE@PAVCSimController@@@Z
// FUNCTION: SH3SIM 0x100085c0 CSimSubNet::GetClassID
// FUNCTION: SH3SIM 0x100085d0 CSimSubNet::IsKindOf
// FUNCTION: SH3SIM 0x10008620 ??_GCSimSubNet@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x1000ba50 ??_ECSimSubNet@@WEA@AEPAXI@Z
// FUNCTION: SH3SIM 0x1000ba60 ??_ECSimSubNet@@WEE@AEPAXI@Z
// FUNCTION: SH3SIM 0x1000ba70 ??_ECSimSubNet@@WHM@AEPAXI@Z
// FUNCTION: SH3SIM 0x10008650 unit_Submarine::IsKindOf
// FUNCTION: SH3SIM 0x100086a0 unit_Submarine::Clone
// FUNCTION: SH3SIM 0x100086d0 unit_Submarine::GetClassID
// FUNCTION: SH3SIM 0x100086e0 unit_SubmarineClass::CreateInstance
// FUNCTION: SH3SIM 0x10008ce0 ??0unit_Submarine@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x10008f60 ??_Gunit_Submarine@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10008f80 ??0unit_Submarine@@QAE@AAV0@@Z
// FUNCTION: SH3SIM 0x10009160 ??1unit_Submarine@@UAE@XZ

// FUNCTION: SH3SIM 0x10008710
unit_SubmarineClass::unit_SubmarineClass()
{
    ExportClass("unit_Submarine", "Submarine Render Controller.", (RuntimeCategory)1001,
        new CGroupProp("Front_diveplane", "Front diveplane settings.", 0,
            new CArrayProp("Objects", "Visual front diveplane objects.", (void *)0x3BC, 2, 4,
                new CAllocStrProp("", "", 0,0),
            new CCopyProp("drag", "float", "Diveplane's efficiency coeficient.", (void *)0x3D0, 4,
            new CCopyProp("prop_fact", "float", "Propulsion (propeller) influence factor (should be 0).", (void *)0x3D4, 4,0))),
        new CGroupProp("Rear_diveplane", "Rear diveplane settings.", 0,
            new CArrayProp("Objects", "Visual rear diveplane objects.", (void *)0x3E8, 2, 4,
                new CAllocStrProp("", "", 0,0),
            new CCopyProp("drag", "float", "Diveplane's efficiency coeficient.", (void *)0x3FC, 4,
            new CCopyProp("prop_fact", "float", "Propulsion (propeller) influence factor.", (void *)0x400, 4,0))),
        new CGroupProp("E_propulsion", "Electric propulsion settings.", 0,
            new CCopyProp("max_speed", "float", "Max submerged speed [kt].", (void *)0x388, 4,
            new CCopyProp("eng_power", "float", "Engine's max power [shp].", (void *)0x380, 4,
            new CCopyProp("eng_rpm", "float", "Engine's max turation [rpm].", (void *)0x384, 4,0))),
        new CGroupProp("Ranges", "Range settings.", 0,
            new CGroupProp("Surfaced", "Surfaced range.", 0,
                new CCopyProp("miles", "float", "Surfaced max range [miles].", (void *)0x358, 4,
                new CCopyProp("knots", "float", "Surfaced speed for the given range [kt].", (void *)0x360, 4,0)),
            new CGroupProp("Submerged", "Submerged range.", 0,
                new CCopyProp("miles", "float", "Submerged max range [miles].", (void *)0x398, 4,
                new CCopyProp("knots", "float", "Submerged speed for the given range [kt].", (void *)0x3A0, 4,0)),0)),
        new CGroupProp("Ballast", "Ballast tanks settings.", 0,
            new CCopyProp("ManBT_flood_speed", "float", "Max main ballast tanks flood  speed [l/s].", (void *)0x420, 4,0),0))))));
}

// FUNCTION: SH3SIM 0x100091f0
sRuntimeClass *unit_Submarine::GetRuntimeClass()
{
    return &s_SubmarineClass;
}

// FUNCTION: SH3SIM 0x10009200
void unit_Submarine::CreateNet()
{
    new CSimSubNet(this);
}

// Raw offsets of the submarine's state (+0x358..+0x4BC: the fuel and battery doubles, the tanks, the
// compressed air).   // FITTED
#define SUB_F(o) (*(float *)((char *)this + (o)))
#define SUB_D(o) (*(double *)((char *)this + (o)))
#define SUB_B(o) (*(bool *)((char *)this + (o)))
#define SUB_P(o) (*(float **)((char *)this + (o)))
#define SUBP_F(s, o) (*(float *)((char *)(s) + (o)))   // FITTED (the tanks reach the submarine)
#define SUBP_P(s, o) (*(float **)((char *)(s) + (o)))

// The provider of the bound values (class id 0x1d477b17; as SimLabel.cpp): slot 11 gives the
// number of its 0x68-byte records at +0x38.   // FITTED
class CSimValueSrc : public sRefTarget
{
public:
    int   m_n28, m_n2C, m_n30, m_n34;
    char *m_p38;
    virtual int IsValid();                                                 // 11
};


// The first sub-object or controller of obj of a class (forceinline: inlined twice in the original).   // FITTED helper
__forceinline sRuntimeInstance *SubFind(sObject *obj, unsigned int id)
{
    if (obj) {
        sRuntimeInstance *c;
        for (c = obj->subObjects; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = (sRuntimeInstance *)obj->_unk_0xa0; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
    }
    return 0;
}

// A record's value object: its kind at +8, slot 7 its value (slots 0-6 unknown).   // FITTED
class CSimValueObj
{
public:
    virtual void Slot0() = 0;
    virtual void Slot1() = 0;
    virtual void Slot2() = 0;
    virtual void Slot3() = 0;
    virtual void Slot4() = 0;
    virtual void Slot5() = 0;
    virtual void Slot6() = 0;
    virtual float *Value() = 0;             // 7
    int m_n04;                              // +0x04
    int m_nKind;                            // +0x08
};

// The submarine's start: the fuel and battery ranges into energies (doubles), the electric engine,
// the diveplanes, the four tanks as hydro elements (main ballast, dive tank, the two trim tanks),
// the compressed air, the start depth and speed, the folded front planes, then the bindings of the
// engines, gauges and tanks to the game's values.
// Fuel and battery are stored as the energy needed to cover the given range at the given speed:
// fuel energy = the hull drag force at that speed (SimDrag(v, C), N) x the range in metres
// (1853.9948 m per nautical mile), i.e. joules; the battery's adds a factor for the motor's
// efficiency at that power.  So the "range at speed" settings come out of the physics.
// The gauge kinds bound below (0x15.. 0x7B) are the game's value ids; their names are not
// known here.
// FUNCTION: SH3SIM 0x10009230
int unit_Submarine::Init()
{
    int r = unit_Ship::Init();
    if (r)
        return r;
    m_n340 = (int)SimFindCtl((sObject *)target, 0x2F93727A, false);
    m_f34C += m_Coef[1].m_f4;
    m_358.m_p14 = &g_fSimNullRef;
    // the fuel: the range at the given speed as the energy for it
    double v = SUB_F(0x360) * 0.51499933f;
    SUB_D(0x360) = v;
    double d = SUB_F(0x358) * 1853.9948f;
    SUB_D(0x358) = d;
    SUB_D(0x360) = SUB_D(0x358) = SimDrag(v, *(float *)&m_300.m_n1C) * d;
    ((SShip300 *)&m_370)->Init(this);                                       // FITTED cast (the same engine record)
    m_398.m_p18 = &g_fSimNullRef;
    m_398.m_p14 = &g_fSimNullRef;
    if (*(float *)&m_370.m_n1C != 0)
        m_Coef[1].m_f10 = *(float *)&m_370.m_n1C;
    if (m_300.m_f10 != 0)
        m_370.m_f14 = (float)pow(m_370.m_f10 / m_300.m_f10, 1.0f / 3) * m_300.m_f14;
    // the battery: the range at the given speed as the energy for it
    double bv = SUB_F(0x3A0) * 0.51499933f;
    SUB_D(0x3A0) = bv;
    double bd = SUB_F(0x398) * 1853.9948f;
    SUB_D(0x398) = bd;
    float p = bv * SimDrag(bv, *(float *)&m_370.m_n1C);
    SUB_D(0x3A0) = SUB_D(0x398) = ((float)pow(p / m_370.m_f10, 1.0f / 3) + 1) * p / bv * bd;
    for (int i = 0; i < 2; i++)
        m_Planes[i].Attach(this, 1, 2);
    // the tanks
    char *old = m_p298;
    m_p298 = (char *)EngAlloc((m_n29C + 4) * 20, 0, 0);
    memcpy(m_p298, old, m_n29C * 20);
    EngFree(old);
    float *e = (float *)(m_p298 + m_n29C++ * 20);
    e[3] = 0.1f;
    e[0] = e[1] = e[2] = 0;
    *(float **)(e + 4) = &SUB_F(0x438);
    float h = (m_Coef[1].m_f0 - m_Coef[0].m_f0) * 0.1f;
    SUB_F(0x43C) = 0.5f;
    SUB_F(0x438) = 0.5f;
    SUB_F(0x430) = h;
    m_f17C -= h * 0.5f;
    for (int j = 0; j != 2; j++) {                      // FITTED !=: with < cl unrolls the loop, the original keeps it
        e = (float *)(m_p298 + m_n29C++ * 20);
        float f = (j ? 1.0f - m_f184 : m_f184) * 0.1f;
        e[3] = f;
        e[2] = ((float)j - m_f184) * *(float *)&m_n188 * 0.4f;
        e[1] = e[0] = 0;
        *(float **)(e + 4) = &SUB_F(0x44C + j * 20);
        SUB_F(0x450 + j * 20) = 0.5f;
        SUB_F(0x44C + j * 20) = 0.5f;
        SUB_F(0x444 + j * 20) = (m_Coef[1].m_f0 - m_Coef[0].m_f0) * f;
        m_f17C -= *(volatile float *)&SUB_F(0x444 + j * 20) * 0.5f;     // (P8: reloaded as a float, as the original)
    }
    e = (float *)(m_p298 + m_n29C++ * 20);
    e[3] = 1.0f;
    e[0] = e[1] = e[2] = 0;
    *(float **)(e + 4) = &SUB_F(0x424);
    SUB_F(0x41C) = m_Coef[1].m_f0 - m_Coef[0].m_f0;
    SUB_F(0x47C) = 205.0f;
    SUB_F(0x480) = 205.0f;
    SUB_F(0x428) = 0;
    SUB_F(0x424) = 0;
    // the compressed air: its volume at the tanks' pressure, and the crush depth as a pressure
    float ca = SUB_F(0x478);
    if (!(ca > 0))
        ca = 0;
    SUB_F(0x478) = SUB_F(0x41C) / (205.0f / (ca * 0.09677637f + 1) - 1);
    float cd = SUB_F(0x470);
    if (!(cd > 0))
        cd = 0;
    SUB_F(0x470) = cd * 0.09677637f + 1;
    // a submerged start: the depth and speed of the game's record
    float *rec = (float *)m_p;
    if (rec && rec[6] < -1.0f) {
        float depth = -rec[6];
        Message(2, *(unsigned int *)&depth, 0);
        SUB_F(0x424) = SUB_F(0x428);
        m_fMass = 1.0f / (SUB_F(0x424) * SUB_F(0x41C) + m_f17C);
        m_vP[0] = m_vP[1] = 0;
        m_vP[2] = ((float *)m_p)[31] * m_f17C * 0.51499933f;
        SimMul(m_vP, m_Frame.r, m_vP);
        SimScale(m_vV, m_vP, m_fMass);
        m_Frame.t[1] = ((float *)m_p)[6] + m_f180;
        ToTarget(false);
    }
    // the front diveplanes fold while surfaced with the planes at zero
    if (m_Planes[0].m_pObjects[1]) {
        float a = (float)(SUB_F(0x424) == 0 && SUB_F(0x3DC) == 0) * 1.4137166f;
        SUB_F(0x414) = a;
        sObject *o = (sObject *)((CSimRotLink *)m_Planes[0].m_pObjects[0])->target;
        if (o)
            SimRotate(o->local.m, 2, 0, (float)sin(a), (float)cos(a));
        o = (sObject *)((CSimRotLink *)m_Planes[0].m_pObjects[1])->target;
        if (o)
            SimRotate(o->local.m, 0, 2, (float)sin(SUB_F(0x414)), (float)cos(SUB_F(0x414)));
        ((CSimRotLink *)m_Planes[0].m_pObjects[1])->running = ((CSimRotLink *)m_Planes[0].m_pObjects[0])->running =
            SUB_F(0x414) == 0;
    }
    // the bindings
    sRuntimeInstance *gauges = SubFind((sObject *)m_pGame, 0x346F3CD1);
    CSimValueSrc *src = (CSimValueSrc *)SubFind((sObject *)target, 0x1D477B17);
    if (gauges && src) {
        for (int k = 0; k < src->IsValid(); k++) {
            char *q = src->m_p38 + k * 0x68;
            SShip300 *g = &m_300;
            switch ((*(CSimValueObj **)(q + 0x10))->m_nKind) {
            case 0x16:
            case 0x38:
                g = (SShip300 *)&m_370;
            case 0x15:
            case 0x37: {
                unsigned int n = *(*(CSimValueObj **)(q + 0x10))->Value() > 0;
                if ((int)n >= m_nRecs || ((float **)g->m_pC)[n] != &g_fSimNullRef)
                    for (n = 0; (int)n < m_nRecs && ((float **)g->m_pC)[n] != &g_fSimNullRef; n++)
                        ;
                if ((int)n < m_nRecs)
                    ((float **)g->m_pC)[n] = (float *)(q + 0x14);
                break;
            }
            case 0x17:
                m_398.m_p14 = (float *)(q + 0x14);
                break;
            case 0x1D:
                m_300.m_n4 = (int)(q + 0x1C);
                break;
            case 0x1E:
                m_370.m_n4 = (int)(q + 0x1C);
                break;
            case 0x35:
            case 0x75:
                m_46C.m_p0 = (float *)(q + 0x14);
                break;
            case 0x36:
            case 0x7B:
                m_358.m_p14 = (float *)(q + 0x14);
                break;
            case 0x39:
                m_488.m_p0 = (float *)(q + 0x14);
                break;
            case 0x3B:
                m_398.m_p18 = (float *)(q + 0x14);
                break;
            }
        }
    }
    return 0;
}

// A sub-object's geometry box (the target's geometry at +0x28: min +0x70, max +0x7C).   // FITTED
#define SUB_GEO(obj, o) (*(float *)(*(char **)((char *)(obj) + 0x28) + (o)))

// The submarine's parts at +0x4A0 (six; slot 28 gives the part's top over the hull, slot 29 is
// Message 3's impulse) and the controller at +0x49C: views with the target at +0x2C.   // FITTED
class CSimSubPart
{
public:
    virtual void S00() = 0; virtual void S01() = 0; virtual void S02() = 0; virtual void S03() = 0;
    virtual void S04() = 0; virtual void S05() = 0; virtual void S06() = 0; virtual void S07() = 0;
    virtual void S08() = 0; virtual void S09() = 0; virtual void S10() = 0; virtual void S11() = 0;
    virtual void S12() = 0; virtual void S13() = 0; virtual void S14() = 0; virtual void S15() = 0;
    virtual void S16() = 0; virtual void S17() = 0; virtual void S18() = 0; virtual void S19() = 0;
    virtual void S20() = 0; virtual void S21() = 0; virtual void S22() = 0; virtual void S23() = 0;
    virtual void S24() = 0; virtual void S25() = 0; virtual void S26() = 0; virtual void S27() = 0;
    virtual float Top(int) = 0;                                            // 28
    char  _04[0x28];
    void *target;                                                          // +0x2C
};

// The wetted area: the hull from its keel to its top (the box of the controller at +0x49C), then
// the parts above it, each from the level reached so far to its top; plus CSimUnit's.
// FUNCTION: SH3SIM 0x10009b20
float unit_Submarine::GetWetArea(float *dir, float lo, float hi)
{
    float y = m_Frame.t[1] - m_f180 + m_Coef[1].m_f4;
    float area = 0;
    float fx = 1.0f - (float)fabs(dir[0]);
    float fy = 1.0f - (float)fabs(dir[1]);
    float fz = 1.0f - (float)fabs(dir[2]);
    CSimSubPart *hull = (CSimSubPart *)m_n49C;                             // FITTED cast
    if (hull && hull->target) {
        float top = (SUB_GEO(hull->target, 0x80) - SUB_GEO(hull->target, 0x74)) * 10.0f;
        if (top > 0) {
            float y1 = top + y;
            float h = (y1 < lo ? lo : (y1 > hi ? hi : y1)) - (y < lo ? lo : (y > hi ? hi : y));
            if (h > 0)
                area = (((fz * 2 + fx) * fy) * ((SUB_GEO(hull->target, 0x7C) - SUB_GEO(hull->target, 0x70)) * 10.0f)) * h;   // (P8: the original's product order)
            y = y1;
        }
    }
    y = y < lo ? lo : (y > hi ? hi : y);
    for (int k = 0; k < 6; k++) {
        CSimSubPart *p = (CSimSubPart *)m_p4A0[k];                         // FITTED cast
        if (p && p->target) {
            float t = p->Top(1) + (m_Frame.t[1] - m_f180);
            float h = (t < lo ? lo : (t > hi ? hi : t)) - y;
            if (h > 0)
                area += ((((SUB_GEO(p->target, 0x84) - SUB_GEO(p->target, 0x78)) * 10.0f) * fz +
                          ((SUB_GEO(p->target, 0x7C) - SUB_GEO(p->target, 0x70)) * 10.0f) * fx) * fy) * h;   // (P8: no factoring)
        }
    }
    return CSimUnit::GetWetArea(dir, lo, hi) + area;
}

// The submarine's noise: the propellers' load (unit_Ship::vf39) plus m_f4B8 unless m_b4BC.
// FUNCTION: SH3SIM 0x10009d50
float unit_Submarine::vf39()
{
    float r = unit_Ship::vf39();
    if (!m_b4BC)
        r += m_f4B8;
    return r;
}

// The propellers' records (SShipRec, 0x20 bytes): +0x08 the order, +0x0C the turn rate, +0x10
// the propeller part (a CSimAttached), +0x14 the shaft's rate, +0x18 its angle, +0x1C declutched.
// The engine mode of each propeller at +0x390 (m_370.m_n20..: 0 diesel, 1 diesel charging, 2
// charging only).   // FITTED
#define REC_F(r, o) (*(float *)((char *)(r) + (o)))
#define SUB_MODE(i) ((&m_370.m_n20)[i])
#define SUB_TB(t) (*(bool *)&(t).m_f10)       // a tank's blowing flag   // FITTED

// Put every propeller on the engine e (the diesels or the electric motors), the battery charge
// mode, and tell the controller found by Init (6: electric).
// FUNCTION: SH3SIM 0x10009d70
void unit_Submarine::SetEngines(SShip300 *e)
{
    STAB_DO(if (m_nRecs > 1) m_pRecs[1].m_n0 = m_pRecs[0].m_n0) STAB_ORIG(m_pRecs[1].m_n0 = m_pRecs[0].m_n0)   // SIM-11: one-screw boats
    for (int i = 0; i < m_nRecs; i++)
        m_pRecs[i].m_pOwner = e;
    vf44(SUB_D(0x3A0) < SUB_D(0x398));
    if (m_n340)
        ((sRefTarget *)m_n340)->Message(6, e != &m_300, 0);
}

// The engine modes: every propeller on its engine with the order of the first; when charging,
// the last diesel propeller that is not damaged charges, and the one before it is declutched.
// FUNCTION: SH3SIM 0x10009e00
void unit_Submarine::vf44(bool charge)
{
    int i;
    for (i = 0; i < m_nRecs; i++) {
        m_pRecs[i].m_b1C = false;
        SUB_MODE(i) = m_pRecs[i].m_pOwner != &m_300;
        vf41(*(float *)&m_pRecs->m_n0, i);
    }
    if (charge)
        for (i = m_nRecs; i-- > 0;)
            if (m_pRecs[i].m_pOwner == &m_300 && *((float **)m_300.m_pC)[i] < 0.5f) {
                SUB_MODE(i) = 2;
                if (i > 0 && *((float **)m_300.m_pC)[i - 1] < 0.5f) {
                    m_pRecs[i].m_b1C = true;
                    vf41(1.0f, i);
                }
                break;
            }
}

// The game's sea at +0x2A8 of CGameSim: slot 17 the water height at (x, z).   // FITTED
class CSimSea
{
public:
    virtual void S00() = 0; virtual void S01() = 0; virtual void S02() = 0; virtual void S03() = 0;
    virtual void S04() = 0; virtual void S05() = 0; virtual void S06() = 0; virtual void S07() = 0;
    virtual void S08() = 0; virtual void S09() = 0; virtual void S10() = 0; virtual void S11() = 0;
    virtual void S12() = 0; virtual void S13() = 0; virtual void S14() = 0; virtual void S15() = 0;
    virtual void S16() = 0;
    virtual float Height(float x, float z) = 0;                            // 17
};

// The engines' step: per propeller the order (none without fuel or charge, less with damage, the
// diesels only with air), the turn rate, the power needed and the battery charge, the thrust
// while the propeller is in the water (limited by m_f32C), the shaft angle; then the fuel and
// the battery used, both kept when the realism settings say so.
// (GameplaySettings switch 0 off: the battery stays full; switch 3 off: the fuel stays full;
// switch 1 off, in vf35: the compressed air stays full.  Thrust astern is x -0.6.)
// FUNCTION: SH3SIM 0x10009f20
void unit_Submarine::vf42(float dt)
{
    *(float *)&m_n328 = 0;
    SUB_F(0x3A8) = 0;
    SUB_F(0x368) = 0;
    for (int i = 0; i < m_nRecs; i++) {
        SShipRec *r = &m_pRecs[i];
        SShip300 *e = r->m_pOwner;
        if (e) {
            float order;
            if (*(float *)e->m_n0 != 0 &&
                (e == &m_300 ? SUB_D(0x358) == 0 || SUB_D(0x360) != 0 : SUB_D(0x398) == 0 || SUB_D(0x3A0) != 0))
                order = REC_F(r, 0x08);
            else
                order = 0;
            float *dmg = ((float **)e->m_pC)[i];
            if (*dmg != 0 || *(float *)e->m_n4 != 0) {
                float k = (*(float *)e->m_n4 - 0.2f) * 2;
                k = k < 0 ? 0 : (k > 1.0f ? 1.0f : k);
                float d = *dmg;
                k = d > k ? d : k;
                order = (1.0f - k) * order;
            }
            ((float *)e->m_p8)[i] = (float)fabs(REC_F(r, 0x0C)) / e->m_f14;
            float rel = ((float *)r->m_pOwner->m_p8)[i];
            if (rel != 0) {
                float bat = SUB_D(0x398) != 0 ? (float)(SUB_D(0x3A0) / SUB_D(0x398)) : 1.0f;
                float avail = (2.0f - *SUB_P(0x3AC) - *SUB_P(0x3B0)) * (2.0f - bat) * bat;
                float chg = 0;
                float inv = 1.0f / m_nRecs;
                float pw = inv * r->m_pOwner->m_f10;
                float need;
                if (r->m_pOwner == &m_300) {
                    float f = m_f348 * 2 - 1.0f;
                    if (!(f > 0))
                        f = 0;
                    order = f * order;
                    need = (3.0f - rel * 2) * pw * rel * rel;
                    if (SUB_MODE(i)) {
                        float x = (float)fabs(REC_F(r, 0x0C)) / SUB_F(0x384);
                        if (SUB_MODE(i) == 1) {
                            float pe = inv * SUB_F(0x380);
                            float c = (avail - x) * pe * x;
                            if (c > 0) {
                                need += c;
                                SUB_F(0x3A8) += (c / (pe * x * x) + 1.0f) * c;
                            }
                        } else if (SUB_D(0x3A0) < SUB_D(0x398)) {
                            double b = SUB_D(0x3A0) / SUB_D(0x398);
                            float c = (x - b * b) * (inv * SUB_F(0x380)) * x;
                            if (c > 0) {
                                chg = c;
                                SUB_F(0x3A8) -= c;
                            }
                        } else
                            SetEngines(&m_300);
                    }
                } else
                    need = (avail - rel) * pw * rel;
                if (!r->m_b1C && ((CSimSubPart *)r->m_p10)->target) {
                    float rpm = REC_F(r, 0x0C);
                    REC_F(r, 0x14) = rpm;
                    if (rpm != 0) {
                        float pmax = r->m_pOwner->m_f10 / m_nRecs;
                        float use = (1.0f - *((CSimAttached *)r->m_p10)->m_pA4) * pmax * rel * rel * rel;
                        chg += use;
                        if (chg > need) {
                            use -= chg - need;
                            if (!(use > 0))
                                use = 0;
                            float sg = -1.0f;
                            if (!(order < 0))
                                sg = 1.0f;
                            float lim = (float)pow(use / pmax, 1.0f / 3) * r->m_pOwner->m_f14 * sg;
                            if (lim < order)
                                order = lim;
                        }
                        float s = rpm >= 0 ? 1.0f : -0.6f;
                        float v = (float)fabs(m_v2A0.v[2]);
                        if (!(v > 0.1f))
                            v = 0.1f;
                        need = s / v * use;
                        if (*(float *)&m_n32C != 0 && fabs(need) > *(float *)&m_n32C)
                            need = (need < 0 ? -1.0f : (need > 0 ? 1.0f : 0.0f)) * *(float *)&m_n32C;
                        float *w = ((sObject *)((CSimSubPart *)r->m_p10)->target)->world.t;
                        *(float *)&m_n328 += ((CSimSea *)((char *)m_pGame + 0x2A8))->Height(w[0], w[2]) < w[1] ? 0.0f : need;
                    }
                } else
                    REC_F(r, 0x14) -= dt * REC_F(r, 0x14);
                float da = dt * REC_F(r, 0x14);
                if (!(da < 0.75f))
                    da = 0.75f;
                REC_F(r, 0x18) += da;
                SimWrap(&REC_F(r, 0x18), 0, 6.283185f);
                if (r->m_pOwner == &m_300) {
                    float f = m_300.m_f10 * 0.1f / m_nRecs;
                    if (chg > f)
                        f = chg;
                    SUB_F(0x368) += f;
                } else
#ifdef SH3SIM_CP     // hsie.battery_min_drain: the smallest drain of the electric motors.  GWX's cave 0x1004d20e
                     // (hook 0x1000a508) works on the 64-bit sum in st0 before it is stored: from 1 W on at least
                     // BatteryMinDrainW (`fld1; fcompi; ja` keeps a smaller sum; `fcomi; fcmovb` keeps a larger one
                     // and a NaN).  The option is tested here so that with it off (or no interface) the original
                     // statement runs (F-CORE-02); the sum is a local so that it stays on the x87 stack.
                if (g_cpSim && g_cpSim->options->batteryFullDrain) {
                    double s = SUB_F(0x3A8) + (chg / (r->m_pOwner->m_f10 / m_nRecs * rel * rel) + 1.0f) * chg;
                    float m = g_cpSim->options->batteryMinDrainW;
                    SUB_F(0x3A8) = (float)(1.0f > s ? s : m >= s ? m : s);
                } else
                    SUB_F(0x3A8) += (chg / (r->m_pOwner->m_f10 / m_nRecs * rel * rel) + 1.0f) * chg;
#else
                    SUB_F(0x3A8) += (chg / (r->m_pOwner->m_f10 / m_nRecs * rel * rel) + 1.0f) * chg;
#endif
            }
            REC_F(r, 0x0C) += (order - REC_F(r, 0x0C)) * dt;
        }
    }
    m_vF[2] = *(float *)&m_n328 + m_vF[2];
    float f = (float)(SUB_D(0x360) - (1.0f - *SUB_P(0x36C)) * SUB_D(0x358)) * 0.1f;
    if (!(f > 0))
        f = 0;
    SUB_F(0x368) += f;
    double max = SUB_D(0x358);
    double fuel = SUB_D(0x360) - SUB_F(0x368) * dt;
    SUB_D(0x360) = fuel < 0.0 ? 0.0 : (fuel > max ? max : fuel);
    max = (2.0f - *SUB_P(0x3AC) - *SUB_P(0x3B0)) * 0.5f * SUB_D(0x398);
    double bat = SUB_D(0x3A0) - dt * SUB_F(0x3A8);
    SUB_D(0x3A0) = bat < 0.0 ? 0.0 : (bat > max ? max : bat);
    if (m_pSettings) {
        if (!m_pSettings->m_bSwitch[0]) {
            SUB_F(0x3A8) = 0;
            SUB_D(0x3A0) = SUB_D(0x398);
        }
        if (!m_pSettings->m_bSwitch[3]) {
            SUB_F(0x368) = 0;
            SUB_D(0x360) = SUB_D(0x358);
        }
    }
}

// Blow the tank with compressed air down to the pressure p (at most to lim, 0: the bottle's
// pressure): the water out within the bottle's flow, the air used; false when it cannot.
// FUNCTION: SH3SIM 0x1000a690
bool SSub41C::Blow(unit_Submarine *s, float p, float dt, float lim)
{
    if (lim <= 0 || lim > SUBP_F(s, 0x480))
        lim = SUBP_F(s, 0x480);
    if (lim < p)
        return false;
    float m = (m_f8 - m_fC) * m_f0;
    float ip = 1.0f / p;
    float a = (ip * lim - 1.0f) * SUBP_F(s, 0x484) * dt;
    if (a < m)
        m = a;
    float c = m / SUBP_F(s, 0x478) * p;
    float d = lim - p;
    if (c > d) {
        c = d;
        m = c * SUBP_F(s, 0x478) * ip;
    }
    SUBP_F(s, 0x480) -= c;
    m_f8 -= m / m_f0;
    return true;
}

// Pump the tank out against the pressure p (none below the crush depth), by the pump's rate and
// condition; false when it cannot.
// FUNCTION: SH3SIM 0x1000a770
bool SSub41C::Pump(unit_Submarine *s, float p, float dt)
{
    if (SUBP_F(s, 0x470) < p)
        return false;
    m_f8 -= (1.0f - p / SUBP_F(s, 0x470)) * (1.0f - *SUBP_P(s, 0x46C)) * (SUBP_F(s, 0x474) / m_f0) * dt;
    if (m_f8 <= m_fC)
        m_f8 = m_fC;
    return true;
}

// Flood the tank by the pump (as Pump, the other way).
// FUNCTION: SH3SIM 0x1000a7d0
bool SSub41C::Flood(unit_Submarine *s, float p, float dt)
{
    if (SUBP_F(s, 0x470) < p)
        return false;
    m_f8 += (1.0f - p / SUBP_F(s, 0x470)) * (1.0f - *SUBP_P(s, 0x46C)) * (SUBP_F(s, 0x474) / m_f0) * dt;
    if (m_f8 >= m_fC)
        m_f8 = m_fC;
    return true;
}

// Blow the main ballast with the diesels' exhaust (above the depth m_f354 as a pressure): the
// rate by the diesel propellers' orders; returns it.
// FUNCTION: SH3SIM 0x1000a830
float unit_Submarine::Vent(SSub41C *t, float p, float dt)
{
    if (m_f354 < p)
        return 0;
    float q = (STAB_SEL(m_nRecs > 0 ? (float)(m_pRecs[0].m_pOwner == &m_300) * *(float *)&m_pRecs[0].m_n8 : 0.0f, (float)(m_pRecs[0].m_pOwner == &m_300) * *(float *)&m_pRecs[0].m_n8) +
               STAB_SEL(m_nRecs > 1 ? (float)(m_pRecs[1].m_pOwner == &m_300) * *(float *)&m_pRecs[1].m_n8 : 0.0f, (float)(m_pRecs[1].m_pOwner == &m_300) * *(float *)&m_pRecs[1].m_n8)) / m_300.m_f14   /* SIM-11 */ * (m_f354 / p) *
              m_f350 * 0.5f;
    t->m_f8 -= q / t->m_f0 * dt;
    if (t->m_f8 <= t->m_fC)
        t->m_f8 = t->m_fC;
    return q;
}

inline float SimClamp1(float x) { return x < -1.0f ? -1.0f : (x > 1.0f ? 1.0f : x); }    // FITTED helper

// The depth keeping towards the ordered depth (m_f418): at the surface everything stops; else the
// dive tank by the depth error and the dive speed, the planes by the error, the dive speed and
// the pitch (the front and rear planes swap when going astern).
// A proportional-derivative keeper: dive tank order = 0.5 + 0.5 x clamp(e/20 + v_y x 0.97)
// when diving fast, else clamp((e/12 + v_y x 0.194) x 10 / max(depth, 10)) / (1 + speed x 3.88)
// (e = ordered - actual depth, m; v_y vertical speed, m/s); planes up to 30 deg.
// FUNCTION: SH3SIM 0x1000a8d0
void unit_Submarine::DepthCtl(float depth)
{
    if (SUB_F(0x418) <= m_Coef[1].m_f4 &&
        depth - (float)fabs(m_Frame.r.m[1][2]) * *(float *)&m_n188 * 0.4f < m_Coef[1].m_f4) {
        SUB_F(0x418) = 0;
        m_Planes[1].m_fAngle = 0;
        m_Planes[0].m_fAngle = 0;
        SUB_F(0x43C) = 0.5f;
        SUB_F(0x464) = 0.5f;
        SUB_F(0x450) = 0.5f;
        return;
    }
    float e = SUB_F(0x418) - depth;
    float k;
    if (SUB_B(0x440)) {
        k = SimClamp1(e * 0.05f + m_vV[1] * 0.970875f);
        if (fabs(k) < 0.1f)
            k = 0;
    } else {
        float d = depth > 10.0f ? depth : 10.0f;
        k = SimClamp1((e * 0.083333336f + m_vV[1] * 0.194175f) * (10.0f / d));
        k /= (float)fabs(m_v2A0.v[2] * 3.8835f) + 1.0f;
        if (fabs(k) < 0.05f)
            k = 0;
    }
    SUB_F(0x43C) = (k + 1.0f) * 0.5f;
    int i = m_v2A0.v[2] < 0;
    m_Planes[i].m_fAngle = (m_v2A0.v[2] < 0 ? -1 : 1) * SimClamp1(-0.25f * e - m_vV[1] * 3.8835f) * 0.52359873f;
    m_Planes[i ^ 1].m_fAngle = SimClamp1((m_Frame.r.m[1][2] - sin(0.24434608f) * (m_v2A0.v[2] < 0 ? -1 : 1) * SimClamp1(e * -0.05f)) * 13.333333f +
                                         m_v2AC.v[0] * 100.0f) * 0.52359873f;
}

// Order a depth (at least 0.1 m) and whether to dive fast: at periscope depth or above the main
// ballast stays as it is; at the current depth the dive tank is trimmed; else the ballast is
// ordered by the depth between the surfaced and 1.2 times the submerged draught.
// FUNCTION: SH3SIM 0x1000abb0
void unit_Submarine::vf43(float depth, bool on)
{
    float d = depth > 0.1f ? depth : 0.1f;
    SUB_F(0x418) = d;
    float cur = m_f180 - m_Frame.t[1];
    SUB_B(0x42C) = SUB_B(0x440) = on;
    if (on && d < m_Coef[1].m_f4) {
        SUB_F(0x428) = 0;
        if (SUB_F(0x43C) > 0.5f)
            SUB_F(0x43C) = 0.5f;
        SUB_B(0x440) = false;
        return;
    }
    if (cur == d) {
        SUB_F(0x428) = d < m_Coef[1].m_f4 ? SUB_F(0x424) : 1.0f;
        SUB_F(0x43C) = 0.5f;
        if (fabs(0.5f - SUB_F(0x438)) > 0.2f)
            SUB_B(0x440) = true;
        return;
    }
    float f = (d - m_Coef[0].m_f4) / (m_Coef[1].m_f4 * 1.2f - m_Coef[0].m_f4);
    SUB_F(0x428) = f < 0 ? 0 : (f > 1.0f ? 1.0f : f);
    SUB_F(0x43C) = (float)(cur - d < 0);
}

// The submarine's step: the depth keeping, the air intake (surfaced or snorkel depth) and the
// engines it allows, the main ballast, the dive tank and the trim tanks, the compressor, the
// front planes folding at the surface, the planes, the depth alarms; then the ship's step.
// Tank levels are fractions 0..1 of the tank volume (kg of water); a flooded tank adds its
// weight through obj_Hydro's flooding parts.  The diveplanes turn at 3 deg/s, the front planes
// fold at 10 deg/s.  The controller found in Init (class 0x2F93727A) gets message 4 or 5 when
// a hull end is below the submerged draught while the ballast is flooded (an alarm: which of
// the two depends on the ordered depth), and 6 (p1 1: electric) on an engine switch.
// FUNCTION: SH3SIM 0x1000ad20
void unit_Submarine::vf35(float dt)
{
    float depth = m_f180 - m_Frame.t[1];
    if (*(float *)&m_n418 != 0)
        DepthCtl(depth);
    float *air = &m_f348;
    SimApproach(air, (float)(depth < m_f34C), 0.125f, dt);
    if (*air == 0) {
        if (STAB_SEL(m_nRecs != 0 && m_pRecs->m_pOwner != (SShip300 *)&m_370, m_pRecs->m_pOwner != (SShip300 *)&m_370) && *(float *)&m_n3B8 != 0 && (*(float *)&m_n3B8 -= dt) <= 0) {
            *(float *)&m_n3B8 = 0;
            SetEngines((SShip300 *)&m_370);                                 // FITTED cast (the same engine record)
        }
    } else {
        *(float *)&m_n3B8 = 5.0f;
        if (*air == 1.0f && STAB_SEL(m_nRecs != 0 && m_pRecs->m_pOwner != &m_300, m_pRecs->m_pOwner != &m_300))   // SIM-11: no propellers
            SetEngines(&m_300);
    }
    float p = (depth > 0 ? depth : 0) * 0.09677637f + 1.0f;
    // the main ballast
    if (m_41C.m_fC != m_41C.m_f8) {
        if (m_41C.m_fC > m_41C.m_f8)
            m_41C.Vent(p, dt);
        else if (!SUB_TB(m_41C)) {
            if (Vent(&m_41C, p, dt) < 300.0f && depth < m_Coef[1].m_f4 * 2.5f)
                m_41C.Blow(this, p, dt, 12.0f);
        } else {
            float old = m_41C.m_f8;
            m_41C.Blow(this, p, dt, 0);
            if (old >= 0.9f && m_41C.m_f8 <= 0.9f)
                SUB_TB(m_41C) = false;
        }
    }
    if (m_41C.m_f8 == m_41C.m_fC)
        SUB_TB(m_41C) = false;
    // the dive tank
    if (m_430.m_fC != m_430.m_f8) {
        if (m_430.m_fC > m_430.m_f8) {
            if (SUB_TB(m_430) || !m_430.Flood(this, p, dt))
                m_430.Vent(p, dt);
        } else if (!SUB_TB(m_430) || !m_430.Blow(this, p, dt, 0))
            m_430.Pump(this, p, dt);
    }
    if (m_430.m_f8 == 0.5f)
        SUB_TB(m_430) = false;
    // the trim tanks
    SSub41C *t = (SSub41C *)&m_444;                                         // FITTED cast (two tanks)
    for (int k = 0; k < 2; k++, t++)
        if (t->m_fC != t->m_f8) {
            if (t->m_fC > t->m_f8)
                t->Flood(this, p, dt);
            else
                t->Pump(this, p, dt);
            if (t->m_f8 == 0.5f)
                SUB_TB(*t) = false;
        }
    // the compressor (with air), or full air without the realism setting
    if (m_478.m_f8 < m_478.m_f4 && m_f348 != 0) {
        m_478.m_f8 += ((1.0f - *m_488.m_p0) * m_488.m_f8 * dt) / m_478.m_f0 * m_478.m_f4;
        if (m_478.m_f8 > m_478.m_f4)
            m_478.m_f8 = m_478.m_f4;
    }
    if (m_pSettings && !m_pSettings->m_bSwitch[1])
        m_478.m_f8 = m_478.m_f4;
    // the front planes fold at the surface with the planes at zero
    if (m_Planes[0].m_pObjects[1] && (*(float *)&m_n414 != 0 || (m_41C.m_f8 == 0 && m_Planes[0].m_f20[0] == 0))) {
        float *a = (float *)&m_n414;
        if (SimApproach(a, (float)(m_41C.m_f8 == 0 && m_Planes[0].m_f20[0] == 0) * 1.4137166f, 0.17453292f, dt)) {
            sObject *o = (sObject *)((CSimRotLink *)m_Planes[0].m_pObjects[0])->target;
            if (o)
                SimRotate(o->local.m, 2, 0, (float)sin(*a), (float)cos(*a));
            o = (sObject *)((CSimRotLink *)m_Planes[0].m_pObjects[1])->target;
            if (o)
                SimRotate(o->local.m, 0, 2, (float)sin(*a), (float)cos(*a));
            ((CSimRotLink *)m_Planes[0].m_pObjects[0])->running = ((CSimRotLink *)m_Planes[0].m_pObjects[1])->running =
                *a == 0;
        }
    }
    if (*(float *)&m_n414 == 0)
        m_Planes[0].Act(this, 0.052359875f, dt);
    m_Planes[1].Act(this, 0.052359875f, dt);
    // the depth alarms: the hull's ends under the submerged draught
    if (m_n340 && m_41C.m_f8 != 0) {
        float h = depth - m_Coef[1].m_f4;
        if ((h - m_Frame.r.m[1][2] * *(float *)&m_n188 * m_f184) *                    // FITTED operand order (cl reorders the product)
            ((1.0f - m_f184) * m_Frame.r.m[1][2] * *(float *)&m_n188 + h) <= 0) {
            if (*(float *)&m_n418 > 1.0f)
                ((sRefTarget *)m_n340)->Message(4, 0, 0);
            else
                ((sRefTarget *)m_n340)->Message(5, 0, 0);
        }
    }
    unit_Ship::vf35(dt);
}

// Orders: 1 diveplanes (p1 0 front / 1 rear, p2 the angle as float radians, +-30 deg);
// 2 depth (p1 the depth in m as float, p2 non-zero: dive fast, see vf43); 3 an impulse (p2
// float[3]) on hull part p1; 0x900FDE93 sets m_b4BC.
// FUNCTION: SH3SIM 0x1000b370
int unit_Submarine::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case 1:
        if (!p1 || p1 == 1)
            m_Planes[p1].m_fAngle = SimClamp(*(float *)&p2, -0.52359873f, 0.52359873f);   // (P8: 0x3F060A91, the original's)
        return 1;
    case 2:
        vf43(*(float *)&p1, p2 != 0);
        return 1;
    case 3:
        if (p1 < 6 && m_p4A0[p1])
            m_p4A0[p1]->ApplyImpulse((float *)p2, 0);   // FITTED: slot 29 of an unknown class
        return 1;
    case 0x900FDE93:
        m_b4BC = p1 != 0;
        break;
    }
    return unit_Ship::Message(msg, p1, p2);
}

// The submarine's debug text: the time below periscope depth, the dive speed and angle, the
// compressed air, the ballast tanks (red while blowing), the dive planes, the engine, the battery
// and fuel with their endurance, the power and rpm per knot, then the ship's lines.  Raw offsets
// of the submarine's state (+0x358..+0x480; SUB_F etc. above Init).   // FITTED
// FUNCTION: SH3SIM 0x1000b450
void unit_Submarine::vf40(sCamera *cam, int x, int y, char *buf)
{
    static float s_fT;
    if (SUB_F(0x418) == 0)
        s_fT = 0;
    else if (m_f180 - m_Frame.t[1] < 15.0f)
        s_fT += SUB_F(0xF0);
    sprintf(buf, "T: %.1f s", s_fT);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "Divespeed: %.1f m/min", m_vV[1] * -60.0f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "Diveangle: %.1f deg", asin(m_Frame.r.m[1][2]) * 57.295784f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "CA: %.1f atm (%.1f l)", SUB_F(0x480), SUB_F(0x478));
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "MainBT: %.1f (%.1f)", SUB_F(0x424) * SUB_F(0x41C) * 0.00098420645f, SUB_F(0x428) * SUB_F(0x41C) * 0.00098420645f);
    cam->WriteText(x, y += 10, 0, buf, SUB_B(0x42C) ? 0xFF0000FF : -1, -1);
    sprintf(buf, "DiveBT: %.2f (%.2f)", SUB_F(0x438) * SUB_F(0x430) * 0.00098420645f, SUB_F(0x43C) * SUB_F(0x430) * 0.00098420645f);
    cam->WriteText(x, y += 10, 0, buf, SUB_B(0x440) ? 0xFF0000FF : -1, -1);
    if (SUB_F(0x3DC) != 0 || SUB_F(0x408) != 0) {
        sprintf(buf, "Diveplanes: r=%.1f f=%.1f deg", SUB_F(0x408) * 57.295784f, SUB_F(0x3DC) * 57.295784f);
        cam->WriteText(x, y += 10, 0, buf, -1, -1);
    }
    if (m_nRecs) {
        const char *e = "Diesel";
        if (m_pRecs->m_pOwner != &m_300)
            e = "Electric";
        sprintf(buf, "%s: %i rpm", e, (int)(*(float *)&m_pRecs->m_nC * 9.5492973f));
        cam->WriteText(x, y += 10, 0, buf, -1, -1);
    }
    if (SUB_D(0x398) != 0.0) {
        sprintf(buf, "Battery: %.1f%%", SUB_D(0x3A0) / SUB_D(0x398) * 100.0);
        if (fabs(SUB_F(0x3A8)) > 0.1f) {
            unsigned int t = (unsigned int)(SUB_F(0x3A8) > 0 ? SUB_D(0x3A0) / SUB_F(0x3A8) : (SUB_D(0x3A0) - SUB_D(0x398)) / SUB_F(0x3A8));
            if (t < 60)
                sprintf(buf + strlen(buf), " (%u s)", t);
            else if ((t /= 60) < 1440)
                sprintf(buf + strlen(buf), " (%uh:%um)", t / 60, t % 60);
            else {
                t /= 60;
                sprintf(buf + strlen(buf), " (%ud:%uh)", t / 24, t % 24);
            }
            sprintf(buf + strlen(buf), " (%.1f nm)", fabs(m_v2A0.v[2]) / SUB_F(0x3A8) * SUB_D(0x3A0) * 0.0005393758528567925);
        }
        cam->WriteText(x, y += 10, 0, buf, -1, -1);
    }
    if (SUB_D(0x358) != 0.0) {
        sprintf(buf, "Fuel: %.1f%%", SUB_D(0x360) / SUB_D(0x358) * 100.0);
        if (SUB_F(0x368) > 0.1f)
            sprintf(buf + strlen(buf), " (%.1f nm)", fabs(m_v2A0.v[2]) / SUB_F(0x368) * SUB_D(0x360) * 0.0005393758528567925);
        cam->WriteText(x, y += 10, 0, buf, -1, -1);
    }
    float a = m_v2A0.v[2];
    sprintf(buf, "Power: %.1f%, %.1f", SUB_F(0x368) * 0.0013404826f,
            ((a < 0 ? -a : a) + 1.0f) * *(float *)&m_pRecs->m_pOwner->m_n1C * m_v2A0.v[2] * a * 0.0013404826f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    if (m_v2A0.v[2] > 0.1f) {
        sprintf(buf, "rpm/kt=%.1f", *(float *)&m_pRecs->m_nC * 9.5492973f / (m_v2A0.v[2] * 1.94175f));
        cam->WriteText(x, y += 10, 0, buf, -1, -1);
    }
    unit_Ship::vf40(cam, x, y, buf);
}

// Set a plane rotation (axes a, b) of a 3x3 matrix (m edx, b eax, a ecx in the original; called by
// the turrets, inlined in CSimRotLink/CSimRotAngle::Action).   // FITTED name
// FUNCTION: SH3SIM 0x1000ba80
void SimRotate(float (*m)[3], int a, int b, float s, float c)
{
    m[b][b] = c;
    m[a][a] = c;
    m[a][b] = s;
    m[b][a] = -s;
}
