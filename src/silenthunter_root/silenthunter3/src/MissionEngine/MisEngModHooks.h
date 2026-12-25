// MisEngModHooks.h -- MissionEngine's side of the mod API (docs/modernization/MOD_API_STEP5_WORKPLAN.md 5A, A5): the
// include that gives this module's code the hook macros of ModFilterHooks.h (in the VS2022 build SH3MOD_DLL: the host
// in sh3.exe, found once through its export; in VC7.1 the plain values).  No hook uses it yet: the campaign role
// (5F, SH3OV_CAMPAIGN) puts its Evolve and RandomSpawn hooks in MissionEngine.cpp.  A site tests SH3MOD_LINKED (or
// its role) first, so a run without the host reads nothing 1.4b doesn't.
#ifndef MISSIONENGINE_MISENGMODHOOKS_H
#define MISSIONENGINE_MISENGMODHOOKS_H

#include "../ModApi/ModFilterHooks.h"

#endif // MISSIONENGINE_MISENGMODHOOKS_H
