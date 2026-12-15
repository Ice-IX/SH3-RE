// Turret.h - obj_Turret, the rotating mount of the guns (file and member names are ours; the class
// name "obj_Turret" and the property names are attested).  Its out-of-line members are TU 14
// (Turret.cpp, 0x10013b10-); wpn_Cannon (and the other gun weapons) derive from it, and its
// IsKindOf is emitted with Cannon, the first object that uses it.  re/archive/docs/sh3sim.md.
//
// Image: SH3Sim.act.  In game terms the traverse/elevation mechanics of every gun mount (deck
// guns, flak, ship and coastal guns, searchlights); see SH3Sim/Turret.cpp.
#ifndef SIM_TURRET_H
#define SIM_TURRET_H
#include "SimAttached.h"
#include "SimUnitNet.h"
#include "../property/property.h"
#include "SimMath.h"

#define TURRET_CLASSID          0x3663F640
#define SIMTURRETNET_CLASSID    0x25572193

// The net side of a turret (0xcc bytes, vftable 0x100351c8): the turret angles message.  Ctor
// 0x1000c0d0, emitted with Cannon; ??_G 0x1000c190 (ICF survivor).
class CSimTurretNet : public CSimNetCtl
{
public:
    sTurretAnglesMsg m_Angles;              // +0x84

    CSimTurretNet(CSimController *ctl) : CSimNetCtl(ctl), m_Angles(false) { SimNetSetup(&m_Angles, 60.0f, this); }
    virtual unsigned int GetClassID() { return SIMTURRETNET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMTURRETNET_CLASSID || CSimNetCtl::IsKindOf(id); }
    virtual void Action(float dt);
    virtual int OnNetMessage(CSimMsg *msg);
    virtual void Refresh();
    virtual void SerializeState(CMsgStream *s);
};

// A rotation axis (28 bytes): angle, speed and limits.
// By their use in Turret.cpp (radians): m_fZero the offset of the model part's own zero, m_fRest the
// rest angle that ordered angles are relative to, m_fOrdered the ordered angle before clamping, m_fTarget
// the clamped target angle, m_fAngle the current angle; m_fStart the start angle.
struct STurretAxis
{
    float m_fStart, m_fZero, m_fRest, m_fOrdered, m_fTarget, m_fAngle;
    float m_fSpeed;                         // +0x18  deg/s ("speed"), rad/s after Init
};

// A record of the turret's list (16 bytes).
// A "Fire" sector: trav_min, trav_max, elev_min, elev_max (floats; deg, radians after Init).
struct STurretRec
{
    int m_nTravMin, m_nTravMax, m_nElevMin, m_nElevMax;
};

// vftable 0x10036308 (28 slots), 0x11c bytes.
class obj_Turret : public CSimAttached
{
public:
    bool        m_bShowRestr;               // +0xAC  "Debug/show_restr"
    float       m_fRestrDist;               // +0xB0  200: "Debug/restr_dist" (m)
    char       *m_pTrain;                   // +0xB4  owned; "Train" object name, the train sObject after Init
    char       *m_pBarrel;                  // +0xB8  owned; "Barrel" object name, the barrel sObject after Init
    int         m_nTravMin;                 // +0xBC  (a float) "Traverse/min" (deg; rad after Init)
    float       m_fTravMax;                 // +0xC0  360: "Traverse/max"
    float       m_fElevMin, m_fElevMax;     // +0xC4  -90, 90: "Elevation/min", "Elevation/max"
    STurretAxis m_Yaw;                      // +0xCC  traverse
    STurretAxis m_Pitch;                    // +0xE8  elevation
    char       *m_pObj104[2];               // +0x104  owned; "anm_train"/"anm_human" names, then their animation parts
    char       *m_pObj10C[2];               // +0x10C  owned; "anm_barel"/"anm_human" names, then their animation parts
    STurretRec *m_pRecs;                    // +0x114  owned; the "Fire" sectors
    int         m_nRecs;                    // +0x118

    obj_Turret(sRuntimeInstance **list, sObject *owner);                   // 0x100141a0
    obj_Turret(obj_Turret &other);                                         // 0x100142c0
    virtual ~obj_Turret();                                                 // 0x100143f0, ??_G 0x100142a0
    virtual unsigned int GetClassID();                                     // 0x10013b40
    virtual bool IsKindOf(unsigned int id) { return id == TURRET_CLASSID || CSimAttached::IsKindOf(id); }
    virtual sRuntimeInstance *Clone();                                     // 0x10013b10
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x100144a0
    virtual int Init();                               // 0x100144b0
    virtual void Update(float dt);                                         // 0x100152c0
    virtual bool CanBear(float yaw, float pitch);                             // 26 0x10015070 (can bear on yaw/pitch; the AI calls it)
    virtual bool IsAimInSector();                                                   // 27 0x100151e0 (the current aim is in a sector)

    void TurnYaw(float d);                                                 // 0x10014fa0
    void TurnPitch(float d);                          // 0x10014ff0 (8 callers)
};

// The runtime class of obj_Turret (ctor 0x10013b80: called by the derived
// weapons' class ctors).
class obj_TurretClass : public CRuntimeProps
{
public:
    obj_TurretClass();    // 0x10013b80
    virtual unsigned int GetClassID() { return TURRET_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int);
};

float SimClampAngle(float a, float lo, float hi);                          // 0x10015640 (Turret.cpp)

#endif // SIM_TURRET_H
