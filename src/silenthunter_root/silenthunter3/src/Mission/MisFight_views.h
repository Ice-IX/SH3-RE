// MisFight_views.h -- the views (of engine objects, controllers and unit data) shared by MisFight.cpp and the
// two TUs split from it, CrewAI.cpp and ContactSettings.cpp (each had its own copy). Only the members used.
#ifndef MISSION_MISFIGHT_VIEWS_H
#define MISSION_MISFIGHT_VIEWS_H

// The unit's object as seen by the crew AI (CCrewAI::m_pHandler+0x84).
struct SCrewObjNode { char _a[0x20]; sRuntimeInstance* m_pSubObjects; char _b[0xa0 - 0x24]; sRuntimeInstance* m_pParts; };

struct SCrewObj { char _a[0x2c]; SCrewObjNode* m_pNode; };

struct SSideInfo { char _a[0x5c]; int m_nSide; };

struct SSensorRoot { char _a[0x28]; SSideInfo* m_pSide; };

// Steering interface of the unit (crew unit +0x84 -> +0x118 handler's +0x84).
struct SHelm {
    virtual void _v00(); virtual void _v04(); virtual void _v08();
    virtual void SetRudder(int mode, float rate, int flags);     // +0c
};

// Damage model of the player's boat (crew unit object), as read by the attack task.
struct SCompDamageNode { char _a[0xa4]; float* m_pDamage; };        // +a4 (a compartment's damage node; not gameinfo_decls.h's SDamageNode)

struct SCompartment { char _a[0x10]; SCompDamageNode* m_pNode; char _b[0x20 - 0x14]; };

struct SDamageUnit {
    char _a[0x2d4];
    SCompDamageNode* m_pEngines[2];     // +2d4, +2d8
    char _b[0x320 - 0x2dc];
    SCompartment* m_pCompartments;  // +320
    int m_nCompartments;            // +324
    char _c[0x37c - 0x328];
    float** m_ppFlooding;           // +37c
};

#include "../game/UnitInstance.h"   // CUnitInstance: CCrewAI::m_p128 (its m_unit, the route's CUnit)

struct SAircraftView {              // an aircraft controller (class 0x3880b761)
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60();
    virtual float GetVisibility();  // +64
};

struct SAirWatch {
    char _a[0x10];
    SAircraftView* m_pCtl;          // +10
};

struct SAirBaseInfo {
    char _a[0x5c];
    int m_nSide;                    // +5c
};

struct SAirBaseList {
    char _a[0x88];
    SAirBaseInfo* m_pDefault;       // +88
    char _b[0x1b8 - 0x8c];
    SAirBaseInfo* m_pBases[32];     // +1b8
};


struct SDetectorView {
    char _a[0x1a4];
    unsigned int m_nDetectFlags;    // +1a4
};

//////////////////////////////////////////////////////////////////////////////
// Weapon stations: per-frame update
//////////////////////////////////////////////////////////////////////////////
#include "TerrainRay.h"   // STerrainRay, STerrainProbe


struct SSimTerrain { char _a[0x818]; STerrainProbe* m_pTerrain; };

struct SAimTargetInfo { char _a[8]; int m_nType; };

struct SAimTarget {
    virtual void Refresh();
    char _a[0x10 - 4];
    SAimTargetInfo* m_pInfo;        // +10
    float m_fIntegrity;             // +14
};

struct SDiveAlarm { char _a[0x2c]; int m_bSurfaced; char _b[0x34 - 0x30]; int m_nState; };

struct SAlarmSource { char _a[0x28]; SDiveAlarm* m_pAlarm; };

// The crew's unit is SH3Sim's unit_Ship (Sim/Hydro.h): SSimFound::m_p (+0x130) its position (the game's
// unit record, a CEarthCoords first), SSimArmament::m_pWeapons (+0x2BC) its guns (an SSimAutoList of wpn_Cannon).


// The tracked unit's controller (sUnitContact::m_pUnit's CTypeID::m_lTypeID) as the gun crews' sAutoPointer
// sees it: +f8 the target they aim at.
struct SContactUnitObj { char _a[0xf8]; sRefTarget* m_pTarget; };

// Aim point of the target sub-object and its speed (vtable of SAimTarget::m_pInfo).
struct SAimInfoV {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18();
    virtual float* GetAimPoint();               // +1c
    virtual float GetSpeed(int mode);           // +20
};

struct SAimSweeper { virtual void _v00(); virtual void Sweep(void* list, void* cb, void* ctx); };

struct SDeckGunObj {
    char _a[0x2c];
    void* m_pTargets;               // +2c
    char _b[0x8c - 0x30];
    Transform3D m_xform;            // +8c
    char _c[0x180 - 0x8c - sizeof(Transform3D)];
    float m_fElevBase;              // +180
    char _d[0x188 - 0x184];
    float m_fSpread;                // +188
    char _e[0x198 - 0x18c];
    float m_fElevNear;              // +198
    char _f[0x1ac - 0x19c];
    float m_fElevFar;               // +1ac
};

#include "../Sim/Hydro.h"   // unit_Ship: the crews' units (ours, cleanup C5)
#include "../Sim/Submarine.h"   // unit_Submarine: a target's masts (m_pParts)
#include "../Sim/Extensible.h"  // obj_Extensible::GetHeight
#include "../Sim/Cannon.h"  // wpn_Cannon: their guns (SSimArmament::m_pWeapons, an SSimAutoList of them)

#endif
