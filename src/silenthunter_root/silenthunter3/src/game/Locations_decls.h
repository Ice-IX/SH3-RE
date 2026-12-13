// Locations_decls.h - SimData unit layouts read directly by Locations.cpp (fields not in
// ../SimData/SimData.h yet; offsets from 0x50cb00 / 0x50c6c0).  sh3.exe, game library; also
// used by Terrain.cpp and MineFields.cpp.
#ifndef LOCATIONS_DECLS_H
#define LOCATIONS_DECLS_H

#define SIM_UNIT_MINEFIELD  500
#define SIM_UNIT_NET        501

// The mine fields and nets are the mission's ordnance units (CMission::m_ordnance, SimData's COrdnanceUnit of
// type SIM_UNIT_MINEFIELD / SIM_UNIT_NET): position, waypoints (CWaypoint, m_fRadius), density, depth range and
// the entry / exit dates.
#include "../SimData/SimData.h"

#endif
