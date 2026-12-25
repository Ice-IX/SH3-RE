// ColModHooks.h -- SH3Collisions' side of the mod API (docs/modernization/MOD_API_STEP5_WORKPLAN.md 5A, A5): the
// include that gives this module's code the hook macros of ModFilterHooks.h (in the VS2022 build SH3MOD_DLL: the host
// in sh3.exe, found once through its export; in VC7.1 the plain values).  No hook uses it yet: the damage role
// (5E, SH3OV_DAMAGE, SH3EV_DAMAGE, SH3F_DAMAGE, SH3F_COLLISION_DAMAGE) puts its hooks in ColisionableObject.cpp,
// DamageEffects.cpp and SH3CollisionEffects.cpp.  A site tests SH3MOD_LINKED (or its filter or role) first, so a run
// without the host reads nothing 1.4b doesn't.
#ifndef SH3COLLISIONS_COLMODHOOKS_H
#define SH3COLLISIONS_COLMODHOOKS_H

#include "../ModApi/ModFilterHooks.h"

#endif // SH3COLLISIONS_COLMODHOOKS_H
