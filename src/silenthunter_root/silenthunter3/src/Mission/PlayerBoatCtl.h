// PlayerBoatCtl.h -- SH3Sim's controller 0x2e7a6593 of the player's boat (unit_Submarine) as
// Mission reads it: the view of the selection (CMisSelection::m_pView,
// the scene entries and units it walks) and the tube system of the targeting.  Part of sh3.exe (Mission).
#ifndef MISSION_PLAYERBOATCTL_H
#define MISSION_PLAYERBOATCTL_H

#include "MissionBase.h"

// The controller is SH3Sim's unit_Submarine (Sim/Submarine.h): slot 17 (Get44980) the list of floating
// units, slot 20 (Get45988) the commanders (both SSimAutoList, m_nMember the controller / the cmdr_AIUnit), +0xF4 m_vV its velocity, +0x130
// SSimFound::m_p the game's CUnit, +0x494 m_pWeapons the tube system.
#include "../Sim/Submarine.h"

#endif // MISSION_PLAYERBOATCTL_H
