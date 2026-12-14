// MisFightSim.h -- the engine classes (SH3Sim, SH3Collisions, sh3commands) that MisFight.cpp and the two TUs
// split from it, CrewAI.cpp and ContactSettings.cpp, read.  (Was MisFight_views.h; its views went in cleanup C5.)
#ifndef MISSION_MISFIGHTSIM_H
#define MISSION_MISFIGHTSIM_H

#include "../game/UnitInstance.h"   // CUnitInstance: CCrewAI::m_pInstance (its m_unit, the route's CUnit)

// The crew's unit is SH3Sim's unit_Ship (Sim/Hydro.h): SSimFound::m_p (+0x130) its position (the game's
// unit record, a CEarthCoords first), SSimArmament::m_pWeapons (+0x2BC) its guns (an SSimAutoList of wpn_Cannon).
#include "../Sim/Hydro.h"   // unit_Ship: the crews' units
#include "../Sim/Submarine.h"   // unit_Submarine: a target's masts (m_pParts); SubCmd::m_sub
#include "../Sim/Extensible.h"  // obj_Extensible::GetHeight
#include "../Sim/AICmdr.h"   // cmdr_AIShip: a contact's commander (CUnit::m_lTypeID), m_nShip its ship
#include "../Sim/AIHumanSub.h"   // cmdr_AIHumanSub: the player's commander (UpdateAirStrikeOdds)
#include "../Sim/Cannon.h"  // wpn_Cannon: their guns (SSimArmament::m_pWeapons, an SSimAutoList of them)
#include "../SH3Collisions/SH3ColManager.h"   // CGameSim::m_colManager: the terrain ray test (TerrainCollide)
#include "../SH3Collisions/SH3ZonesProps.h"   // IZonesSweep: the rangefinder's zone sweep (CGunCrewTask::m_nac)
#include "../SH3Collisions/SH3ZonesCtrl.h"    // CZoneState / CZone: the zones the sweep reports
#include "../sh3commands/InOutCmd/SubCmd.h"   // SubCmd: the crew's handler (m_sub)
#include "../SH3Controllers/RadarView.h"   // CRadarView: the radar screen (CRadarStation::m_pScreen); needs Stability.h first

#endif
