// MisFight_views.h -- the views (of engine objects, controllers and unit data) shared by MisFight.cpp and the
// two TUs split from it, CrewAI.cpp and ContactSettings.cpp (each had its own copy). Only the members used.
#ifndef MISSION_MISFIGHT_VIEWS_H
#define MISSION_MISFIGHT_VIEWS_H

#include "../game/UnitInstance.h"   // CUnitInstance: CCrewAI::m_p128 (its m_unit, the route's CUnit)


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
#include "../Sim/AIHumanSub.h"   // cmdr_AIHumanSub: the player's commander (UpdateAirStrikeOdds)
#include "../Sim/Cannon.h"  // wpn_Cannon: their guns (SSimArmament::m_pWeapons, an SSimAutoList of them)

#endif
