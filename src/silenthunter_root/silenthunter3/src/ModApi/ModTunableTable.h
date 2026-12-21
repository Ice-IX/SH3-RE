// ModTunableTable.h -- the game's tunables (docs/modernization/MOD_API_DESIGN.md 11.3, MOD_API_STEP1_WORKPLAN.md WP6):
// one line per constant the game reads through SH3MOD_TUNABLE(index, def), index = its position in this list:
//   X(name, kTunableFloat or kTunableInt, 1.4b default, minimum, maximum, presentation, "meaning")
// e.g. X("Mission.SpawnRadius", kTunableFloat, 34000.0, 5000.0, 100000.0, false, "the radius units spawn in, m")
// ModGame.cpp builds the registry from it; the hook table (MOD_API_HOOKS.md) lists it.  Empty in step 1: constants
// are registered as mods ask for them.
#ifndef MODTUNABLETABLE_H
#define MODTUNABLETABLE_H

#define SH3MOD_GAME_TUNABLES(X)

#endif // MODTUNABLETABLE_H
