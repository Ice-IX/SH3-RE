// SimAIHost.h - cmdr_AIUnit::AIHost: sh3.exe's AI manager, the mission's CMisUnitsConfig (CGameSim::m_units).
// Its slots 5..9 (OnWaypointReached, OnUnitDestroyed, DisbandGroup, DetachFromGroup, SetGroupLeader) were the
// CSimAIHost stand-in's SetWaypoint, Detach, Disband, Leave, Promote.  Included only by the commanders that call it.
#ifndef SH3SIM_SIMAIHOST_H
#define SH3SIM_SIMAIHOST_H
#include "../Sim/AICmdr.h"
#include "../Sim/SimScene.h"
#include "../Mission/MisUnitsConfig.h"

inline CMisUnitsConfig *cmdr_AIUnit::AIHost() { return m_pGame->m_units; }

#endif // SH3SIM_SIMAIHOST_H
