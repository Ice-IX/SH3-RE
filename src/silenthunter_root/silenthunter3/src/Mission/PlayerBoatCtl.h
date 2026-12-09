// PlayerBoatCtl.h -- SH3Sim's controller 0x2e7a6593 of the player's boat (its damage / systems controller; the
// SH3Sim class in the foreign-object step) as Mission reads it: the view of the selection (CMisSelection::m_pView,
// the scene entries and units it walks) and the tube system of the targeting.  Part of sh3.exe (Mission).
#ifndef MISSION_PLAYERBOATCTL_H
#define MISSION_PLAYERBOATCTL_H

#include "MissionBase.h"

class CTubeSystem;
class CUnit;
struct SUnitEntry;

struct SSceneEntry {                // entry of the controller's object list
    void* _vt;
    SSceneEntry* m_pNext;           // +04
    char _a[0x0c - 0x08];
    sController* m_pObject;         // +0c the entry's controller; its target is the 3d object
};

// sController's own slots end at 13 (Assign); target (+0x2c) is the player's own 3d object.
struct SPlayerBoatCtl : public sController {
    virtual void _v38(); virtual void _v3c(); virtual void _v40();
    virtual SSceneEntry* GetEntries();              // +44
    virtual void _v48(); virtual void _v4c();
    virtual SUnitEntry* GetUnitEntries();           // +50
    char _40[0xf4 - 0x40];
    float m_dir[3];                 // +f4
    char _100[0x130 - 0x100];
    CUnit* m_pOwnUnit;              // +130
    char _134[0x494 - 0x134];
    CTubeSystem* m_pTubes;          // +494
};

#endif // MISSION_PLAYERBOATCTL_H
