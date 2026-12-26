// ModTunableTable.h -- the game's tunables (docs/modernization/MOD_API_DESIGN.md 11.3, MOD_API_STEP1_WORKPLAN.md WP6):
// one line per constant the game reads through SH3MOD_TUNABLE(index, def), index = its position in this list:
//   X(name, kTunableFloat or kTunableInt, 1.4b default, minimum, maximum, presentation, "meaning")
// e.g. X("Mission.SpawnRadius", sh3mod::kTunableFloat, 34000.0, 5000.0, 100000.0, false, "the radius units spawn in, m")
// ModGame.cpp builds the registry from it; the hook table (MOD_API_HOOKS.md) lists it.  Constants are registered as
// mods ask for them.  A tunable nobody set gives the game the value its site passes (the lightning's come from the
// scene file's Flash controller: the default here is the class's own, for the hook table and GetTunable).
#ifndef MODTUNABLETABLE_H
#define MODTUNABLETABLE_H

#define SH3MOD_GAME_TUNABLES(X) \
    X("Lightning.MinTime", sh3mod::kTunableFloat, 2.0, 0.5, 3600.0, false, "the shortest time between two strikes, s (5B)") \
    X("Lightning.MaxTime", sh3mod::kTunableFloat, 5.0, 0.5, 3600.0, false, "the longest time between two strikes, s") \
    X("Lightning.MinDistance", sh3mod::kTunableFloat, 1200.0, 100.0, 30000.0, false, "the nearest strike, m from the player") \
    X("Lightning.MaxDistance", sh3mod::kTunableFloat, 1800.0, 100.0, 30000.0, false, "the farthest strike, m") \
    X("Lightning.Height", sh3mod::kTunableFloat, 200.0, 0.0, 5000.0, false, "the height a strike is placed at, m") \
    X("AirStrike.FogLimit", sh3mod::kTunableInt, 1.0, 0.0, 4.0, false, "no air session in more fog than this (0..3) (5D)") \
    X("AirStrike.TargetRadius", sh3mod::kTunableFloat, 10000.0, 1000.0, 100000.0, false, "targets within this of a player, m") \
    X("AirStrike.SubGroupRadius", sh3mod::kTunableFloat, 50000.0, 0.0, 500000.0, false, "a submarine group within this of a target: only type-301 squadrons, 8..12 planes, m") \
    X("AirStrike.StartDistance", sh3mod::kTunableFloat, 41000.0, 2000.0, 200000.0, false, "the aircraft start this far from the target, m")

// The rows' indices, in the same order (the game's sites name them; EnvSim reads them through the host link).
enum SH3ModTunableIndex {
    SH3TUN_LIGHTNING_MIN_TIME, SH3TUN_LIGHTNING_MAX_TIME, SH3TUN_LIGHTNING_MIN_DISTANCE, SH3TUN_LIGHTNING_MAX_DISTANCE,
    SH3TUN_LIGHTNING_HEIGHT, SH3TUN_AIR_FOG_LIMIT, SH3TUN_AIR_TARGET_RADIUS, SH3TUN_AIR_SUB_GROUP_RADIUS,
    SH3TUN_AIR_START_DISTANCE, SH3TUN_COUNT_
};

#endif // MODTUNABLETABLE_H
