// MisFight_views.h -- the views (of engine objects, controllers and unit data) shared by MisFight.cpp and the
// two TUs split from it, CrewAI.cpp and ContactSettings.cpp (each had its own copy). Only the members used.
#ifndef MISSION_MISFIGHT_VIEWS_H
#define MISSION_MISFIGHT_VIEWS_H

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



// The crew's unit is SH3Sim's unit_Ship (Sim/Hydro.h): SSimFound::m_p (+0x130) its position (the game's
// unit record, a CEarthCoords first), SSimArmament::m_pWeapons (+0x2BC) its guns (an SSimAutoList of wpn_Cannon).





#include "../Sim/Hydro.h"   // unit_Ship: the crews' units (ours, cleanup C5)
#include "../Sim/Submarine.h"   // unit_Submarine: a target's masts (m_pParts)
#include "../Sim/Extensible.h"  // obj_Extensible::GetHeight
#include "../Sim/AICmdr.h"   // cmdr_AIShip: a contact's commander (CUnit::m_lTypeID), m_nF8 its ship
#include "../SH3Collisions/SH3ColManager.h"   // CGameSim::m_818: the terrain ray test (TerrainCollide)
#include "../SH3Collisions/SH3ZonesProps.h"   // IZonesSweep: the rangefinder's zone sweep (CGunCrewTask::m_nac)
#include "../SH3Collisions/SH3ZonesCtrl.h"    // CZoneState / CZone: the zones the sweep reports
#include "../sh3commands/InOutCmd/SubCmd.h"   // SubCmd: the crew's handler (m_sub)
#include "../Sim/Cannon.h"  // wpn_Cannon: their guns (SSimArmament::m_pWeapons, an SSimAutoList of them)

#endif
