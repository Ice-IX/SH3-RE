// PlayerBoatCtl.h -- SH3Sim's controller 0x2e7a6593 of the player's boat (unit_Submarine) as
// Mission reads it: the view of the selection (CMisSelection::m_pView,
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

// The controller itself is SH3Sim's unit_Submarine (Sim/Submarine.h): slot 17 (Get44980) the list of
// floating units (SSceneEntry), slot 20 (Get45988) the unit entries, +0xF4 m_vV its velocity, +0x130
// SSimFound::m_p the game's CUnit, +0x494 m_pWeapons the tube system.
#include "../Sim/Submarine.h"

#endif // MISSION_PLAYERBOATCTL_H
