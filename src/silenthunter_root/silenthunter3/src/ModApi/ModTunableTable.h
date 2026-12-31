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
    X("AirStrike.StartDistance", sh3mod::kTunableFloat, 41000.0, 2000.0, 200000.0, false, "the aircraft start this far from the target, m") \
    X("AI.NightLight", sh3mod::kTunableFloat, 0.21, 0.0, 1.0, false, "below this light it is night for the AI: searchlights, star shells, night searches (5E)") \
    X("AI.GroupTime", sh3mod::kTunableFloat, 3600.0, 60.0, 86400.0, false, "how long a hunting or night search group stays together, s") \
    X("AI.SearchTime", sh3mod::kTunableFloat, 1200.0, 60.0, 86400.0, false, "how long a search group searches, s (its zigzag leg: twice this)") \
    X("AI.ChargeMinSpeed", sh3mod::kTunableFloat, 3.089996, 0.0, 20.0, false, "the racks drop only above this speed, m/s (6 kt)") \
    X("AI.ChargeMinWater", sh3mod::kTunableFloat, 15.0, 0.0, 1000.0, false, "the racks drop only in more water than this, m") \
    X("AI.ChargeSpacing", sh3mod::kTunableFloat, 200.0, 10.0, 5000.0, false, "a rack drops every max(this / (n * speed) - 0.5, 2) s on average, n 4 (2 for a contact older than 60 s), m") \
    X("AI.ChargeSpread", sh3mod::kTunableFloat, 25.0, 0.0, 200.0, false, "a charge's depth: the contact's, +- this, m") \
    X("AI.ChargeDepthEarly", sh3mod::kTunableFloat, 100.0, 10.0, 1000.0, false, "the deepest charge setting before AI.ChargeDepthYear, m") \
    X("AI.ChargeDepthLate", sh3mod::kTunableFloat, 500.0, 10.0, 1000.0, false, "the deepest charge setting from AI.ChargeDepthYear, m") \
    X("AI.ChargeDepthYear", sh3mod::kTunableInt, 1942.0, 1930.0, 1950.0, false, "the year the deeper charge setting comes") \
    X("AI.ShipPriority.0.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 0 (other types), target kind 0 (other types); higher first") \
    X("AI.ShipPriority.0.1", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 0 (other types), target kind 1 (types 200-203); higher first") \
    X("AI.ShipPriority.0.2", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 0 (other types), target kind 2 (types 0-4); higher first") \
    X("AI.ShipPriority.0.3", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 0 (other types), target kind 3 (types 100-104); higher first") \
    X("AI.ShipPriority.0.4", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 0 (other types), target kind 4 (types 5-13); higher first") \
    X("AI.ShipPriority.0.5", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 0 (other types), target kind 5 (aircraft, types 300-306); higher first") \
    X("AI.ShipPriority.0.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 0 (other types), target kind 6 (types 400-408); higher first") \
    X("AI.ShipPriority.1.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 1 (types 200-203), target kind 0 (other types); higher first") \
    X("AI.ShipPriority.1.1", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a ship's target priority: own kind 1 (types 200-203), target kind 1 (types 200-203); higher first") \
    X("AI.ShipPriority.1.2", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a ship's target priority: own kind 1 (types 200-203), target kind 2 (types 0-4); higher first") \
    X("AI.ShipPriority.1.3", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a ship's target priority: own kind 1 (types 200-203), target kind 3 (types 100-104); higher first") \
    X("AI.ShipPriority.1.4", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a ship's target priority: own kind 1 (types 200-203), target kind 4 (types 5-13); higher first") \
    X("AI.ShipPriority.1.5", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 1 (types 200-203), target kind 5 (aircraft, types 300-306); higher first") \
    X("AI.ShipPriority.1.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 1 (types 200-203), target kind 6 (types 400-408); higher first") \
    X("AI.ShipPriority.2.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 2 (types 0-4), target kind 0 (other types); higher first") \
    X("AI.ShipPriority.2.1", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a ship's target priority: own kind 2 (types 0-4), target kind 1 (types 200-203); higher first") \
    X("AI.ShipPriority.2.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a ship's target priority: own kind 2 (types 0-4), target kind 2 (types 0-4); higher first") \
    X("AI.ShipPriority.2.3", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a ship's target priority: own kind 2 (types 0-4), target kind 3 (types 100-104); higher first") \
    X("AI.ShipPriority.2.4", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a ship's target priority: own kind 2 (types 0-4), target kind 4 (types 5-13); higher first") \
    X("AI.ShipPriority.2.5", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a ship's target priority: own kind 2 (types 0-4), target kind 5 (aircraft, types 300-306); higher first") \
    X("AI.ShipPriority.2.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 2 (types 0-4), target kind 6 (types 400-408); higher first") \
    X("AI.ShipPriority.3.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 3 (types 100-104), target kind 0 (other types); higher first") \
    X("AI.ShipPriority.3.1", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a ship's target priority: own kind 3 (types 100-104), target kind 1 (types 200-203); higher first") \
    X("AI.ShipPriority.3.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a ship's target priority: own kind 3 (types 100-104), target kind 2 (types 0-4); higher first") \
    X("AI.ShipPriority.3.3", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a ship's target priority: own kind 3 (types 100-104), target kind 3 (types 100-104); higher first") \
    X("AI.ShipPriority.3.4", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a ship's target priority: own kind 3 (types 100-104), target kind 4 (types 5-13); higher first") \
    X("AI.ShipPriority.3.5", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a ship's target priority: own kind 3 (types 100-104), target kind 5 (aircraft, types 300-306); higher first") \
    X("AI.ShipPriority.3.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 3 (types 100-104), target kind 6 (types 400-408); higher first") \
    X("AI.ShipPriority.4.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 4 (types 5-13), target kind 0 (other types); higher first") \
    X("AI.ShipPriority.4.1", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a ship's target priority: own kind 4 (types 5-13), target kind 1 (types 200-203); higher first") \
    X("AI.ShipPriority.4.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a ship's target priority: own kind 4 (types 5-13), target kind 2 (types 0-4); higher first") \
    X("AI.ShipPriority.4.3", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a ship's target priority: own kind 4 (types 5-13), target kind 3 (types 100-104); higher first") \
    X("AI.ShipPriority.4.4", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a ship's target priority: own kind 4 (types 5-13), target kind 4 (types 5-13); higher first") \
    X("AI.ShipPriority.4.5", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 4 (types 5-13), target kind 5 (aircraft, types 300-306); higher first") \
    X("AI.ShipPriority.4.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 4 (types 5-13), target kind 6 (types 400-408); higher first") \
    X("AI.ShipPriority.5.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 5 (aircraft, types 300-306), target kind 0 (other types); higher first") \
    X("AI.ShipPriority.5.1", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a ship's target priority: own kind 5 (aircraft, types 300-306), target kind 1 (types 200-203); higher first") \
    X("AI.ShipPriority.5.2", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a ship's target priority: own kind 5 (aircraft, types 300-306), target kind 2 (types 0-4); higher first") \
    X("AI.ShipPriority.5.3", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a ship's target priority: own kind 5 (aircraft, types 300-306), target kind 3 (types 100-104); higher first") \
    X("AI.ShipPriority.5.4", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a ship's target priority: own kind 5 (aircraft, types 300-306), target kind 4 (types 5-13); higher first") \
    X("AI.ShipPriority.5.5", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a ship's target priority: own kind 5 (aircraft, types 300-306), target kind 5 (aircraft, types 300-306); higher first") \
    X("AI.ShipPriority.5.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 5 (aircraft, types 300-306), target kind 6 (types 400-408); higher first") \
    X("AI.ShipPriority.6.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 6 (types 400-408), target kind 0 (other types); higher first") \
    X("AI.ShipPriority.6.1", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 6 (types 400-408), target kind 1 (types 200-203); higher first") \
    X("AI.ShipPriority.6.2", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 6 (types 400-408), target kind 2 (types 0-4); higher first") \
    X("AI.ShipPriority.6.3", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 6 (types 400-408), target kind 3 (types 100-104); higher first") \
    X("AI.ShipPriority.6.4", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 6 (types 400-408), target kind 4 (types 5-13); higher first") \
    X("AI.ShipPriority.6.5", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 6 (types 400-408), target kind 5 (aircraft, types 300-306); higher first") \
    X("AI.ShipPriority.6.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a ship's target priority: own kind 6 (types 400-408), target kind 6 (types 400-408); higher first") \
    X("AI.GunPriority.0.0.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, AA guns, target kind 0; higher first, negative never") \
    X("AI.GunPriority.0.0.1", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, AA guns, target kind 1; higher first, negative never") \
    X("AI.GunPriority.0.0.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, AA guns, target kind 2; higher first, negative never") \
    X("AI.GunPriority.0.0.3", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, AA guns, target kind 3; higher first, negative never") \
    X("AI.GunPriority.0.0.4", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, AA guns, target kind 4; higher first, negative never") \
    X("AI.GunPriority.0.0.5", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, AA guns, target kind 5; higher first, negative never") \
    X("AI.GunPriority.0.0.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, AA guns, target kind 6; higher first, negative never") \
    X("AI.GunPriority.0.1.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, cannon with AA rounds, target kind 0; higher first, negative never") \
    X("AI.GunPriority.0.1.1", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, cannon with AA rounds, target kind 1; higher first, negative never") \
    X("AI.GunPriority.0.1.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, cannon with AA rounds, target kind 2; higher first, negative never") \
    X("AI.GunPriority.0.1.3", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, cannon with AA rounds, target kind 3; higher first, negative never") \
    X("AI.GunPriority.0.1.4", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, cannon with AA rounds, target kind 4; higher first, negative never") \
    X("AI.GunPriority.0.1.5", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, cannon with AA rounds, target kind 5; higher first, negative never") \
    X("AI.GunPriority.0.1.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, cannon with AA rounds, target kind 6; higher first, negative never") \
    X("AI.GunPriority.0.2.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, cannon without, target kind 0; higher first, negative never") \
    X("AI.GunPriority.0.2.1", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, cannon without, target kind 1; higher first, negative never") \
    X("AI.GunPriority.0.2.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, cannon without, target kind 2; higher first, negative never") \
    X("AI.GunPriority.0.2.3", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, cannon without, target kind 3; higher first, negative never") \
    X("AI.GunPriority.0.2.4", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, cannon without, target kind 4; higher first, negative never") \
    X("AI.GunPriority.0.2.5", sh3mod::kTunableInt, -5.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, cannon without, target kind 5; higher first, negative never") \
    X("AI.GunPriority.0.2.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 0, cannon without, target kind 6; higher first, negative never") \
    X("AI.GunPriority.1.0.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, AA guns, target kind 0; higher first, negative never") \
    X("AI.GunPriority.1.0.1", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, AA guns, target kind 1; higher first, negative never") \
    X("AI.GunPriority.1.0.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, AA guns, target kind 2; higher first, negative never") \
    X("AI.GunPriority.1.0.3", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, AA guns, target kind 3; higher first, negative never") \
    X("AI.GunPriority.1.0.4", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, AA guns, target kind 4; higher first, negative never") \
    X("AI.GunPriority.1.0.5", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, AA guns, target kind 5; higher first, negative never") \
    X("AI.GunPriority.1.0.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, AA guns, target kind 6; higher first, negative never") \
    X("AI.GunPriority.1.1.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, cannon with AA rounds, target kind 0; higher first, negative never") \
    X("AI.GunPriority.1.1.1", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, cannon with AA rounds, target kind 1; higher first, negative never") \
    X("AI.GunPriority.1.1.2", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, cannon with AA rounds, target kind 2; higher first, negative never") \
    X("AI.GunPriority.1.1.3", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, cannon with AA rounds, target kind 3; higher first, negative never") \
    X("AI.GunPriority.1.1.4", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, cannon with AA rounds, target kind 4; higher first, negative never") \
    X("AI.GunPriority.1.1.5", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, cannon with AA rounds, target kind 5; higher first, negative never") \
    X("AI.GunPriority.1.1.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, cannon with AA rounds, target kind 6; higher first, negative never") \
    X("AI.GunPriority.1.2.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, cannon without, target kind 0; higher first, negative never") \
    X("AI.GunPriority.1.2.1", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, cannon without, target kind 1; higher first, negative never") \
    X("AI.GunPriority.1.2.2", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, cannon without, target kind 2; higher first, negative never") \
    X("AI.GunPriority.1.2.3", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, cannon without, target kind 3; higher first, negative never") \
    X("AI.GunPriority.1.2.4", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, cannon without, target kind 4; higher first, negative never") \
    X("AI.GunPriority.1.2.5", sh3mod::kTunableInt, -5.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, cannon without, target kind 5; higher first, negative never") \
    X("AI.GunPriority.1.2.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 1, cannon without, target kind 6; higher first, negative never") \
    X("AI.GunPriority.2.0.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, AA guns, target kind 0; higher first, negative never") \
    X("AI.GunPriority.2.0.1", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, AA guns, target kind 1; higher first, negative never") \
    X("AI.GunPriority.2.0.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, AA guns, target kind 2; higher first, negative never") \
    X("AI.GunPriority.2.0.3", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, AA guns, target kind 3; higher first, negative never") \
    X("AI.GunPriority.2.0.4", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, AA guns, target kind 4; higher first, negative never") \
    X("AI.GunPriority.2.0.5", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, AA guns, target kind 5; higher first, negative never") \
    X("AI.GunPriority.2.0.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, AA guns, target kind 6; higher first, negative never") \
    X("AI.GunPriority.2.1.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, cannon with AA rounds, target kind 0; higher first, negative never") \
    X("AI.GunPriority.2.1.1", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, cannon with AA rounds, target kind 1; higher first, negative never") \
    X("AI.GunPriority.2.1.2", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, cannon with AA rounds, target kind 2; higher first, negative never") \
    X("AI.GunPriority.2.1.3", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, cannon with AA rounds, target kind 3; higher first, negative never") \
    X("AI.GunPriority.2.1.4", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, cannon with AA rounds, target kind 4; higher first, negative never") \
    X("AI.GunPriority.2.1.5", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, cannon with AA rounds, target kind 5; higher first, negative never") \
    X("AI.GunPriority.2.1.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, cannon with AA rounds, target kind 6; higher first, negative never") \
    X("AI.GunPriority.2.2.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, cannon without, target kind 0; higher first, negative never") \
    X("AI.GunPriority.2.2.1", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, cannon without, target kind 1; higher first, negative never") \
    X("AI.GunPriority.2.2.2", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, cannon without, target kind 2; higher first, negative never") \
    X("AI.GunPriority.2.2.3", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, cannon without, target kind 3; higher first, negative never") \
    X("AI.GunPriority.2.2.4", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, cannon without, target kind 4; higher first, negative never") \
    X("AI.GunPriority.2.2.5", sh3mod::kTunableInt, -5.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, cannon without, target kind 5; higher first, negative never") \
    X("AI.GunPriority.2.2.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 2, cannon without, target kind 6; higher first, negative never") \
    X("AI.GunPriority.3.0.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, AA guns, target kind 0; higher first, negative never") \
    X("AI.GunPriority.3.0.1", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, AA guns, target kind 1; higher first, negative never") \
    X("AI.GunPriority.3.0.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, AA guns, target kind 2; higher first, negative never") \
    X("AI.GunPriority.3.0.3", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, AA guns, target kind 3; higher first, negative never") \
    X("AI.GunPriority.3.0.4", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, AA guns, target kind 4; higher first, negative never") \
    X("AI.GunPriority.3.0.5", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, AA guns, target kind 5; higher first, negative never") \
    X("AI.GunPriority.3.0.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, AA guns, target kind 6; higher first, negative never") \
    X("AI.GunPriority.3.1.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, cannon with AA rounds, target kind 0; higher first, negative never") \
    X("AI.GunPriority.3.1.1", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, cannon with AA rounds, target kind 1; higher first, negative never") \
    X("AI.GunPriority.3.1.2", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, cannon with AA rounds, target kind 2; higher first, negative never") \
    X("AI.GunPriority.3.1.3", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, cannon with AA rounds, target kind 3; higher first, negative never") \
    X("AI.GunPriority.3.1.4", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, cannon with AA rounds, target kind 4; higher first, negative never") \
    X("AI.GunPriority.3.1.5", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, cannon with AA rounds, target kind 5; higher first, negative never") \
    X("AI.GunPriority.3.1.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, cannon with AA rounds, target kind 6; higher first, negative never") \
    X("AI.GunPriority.3.2.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, cannon without, target kind 0; higher first, negative never") \
    X("AI.GunPriority.3.2.1", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, cannon without, target kind 1; higher first, negative never") \
    X("AI.GunPriority.3.2.2", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, cannon without, target kind 2; higher first, negative never") \
    X("AI.GunPriority.3.2.3", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, cannon without, target kind 3; higher first, negative never") \
    X("AI.GunPriority.3.2.4", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, cannon without, target kind 4; higher first, negative never") \
    X("AI.GunPriority.3.2.5", sh3mod::kTunableInt, -5.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, cannon without, target kind 5; higher first, negative never") \
    X("AI.GunPriority.3.2.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 3, cannon without, target kind 6; higher first, negative never") \
    X("AI.GunPriority.4.0.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, AA guns, target kind 0; higher first, negative never") \
    X("AI.GunPriority.4.0.1", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, AA guns, target kind 1; higher first, negative never") \
    X("AI.GunPriority.4.0.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, AA guns, target kind 2; higher first, negative never") \
    X("AI.GunPriority.4.0.3", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, AA guns, target kind 3; higher first, negative never") \
    X("AI.GunPriority.4.0.4", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, AA guns, target kind 4; higher first, negative never") \
    X("AI.GunPriority.4.0.5", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, AA guns, target kind 5; higher first, negative never") \
    X("AI.GunPriority.4.0.6", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, AA guns, target kind 6; higher first, negative never") \
    X("AI.GunPriority.4.1.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, cannon with AA rounds, target kind 0; higher first, negative never") \
    X("AI.GunPriority.4.1.1", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, cannon with AA rounds, target kind 1; higher first, negative never") \
    X("AI.GunPriority.4.1.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, cannon with AA rounds, target kind 2; higher first, negative never") \
    X("AI.GunPriority.4.1.3", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, cannon with AA rounds, target kind 3; higher first, negative never") \
    X("AI.GunPriority.4.1.4", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, cannon with AA rounds, target kind 4; higher first, negative never") \
    X("AI.GunPriority.4.1.5", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, cannon with AA rounds, target kind 5; higher first, negative never") \
    X("AI.GunPriority.4.1.6", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, cannon with AA rounds, target kind 6; higher first, negative never") \
    X("AI.GunPriority.4.2.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, cannon without, target kind 0; higher first, negative never") \
    X("AI.GunPriority.4.2.1", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, cannon without, target kind 1; higher first, negative never") \
    X("AI.GunPriority.4.2.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, cannon without, target kind 2; higher first, negative never") \
    X("AI.GunPriority.4.2.3", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, cannon without, target kind 3; higher first, negative never") \
    X("AI.GunPriority.4.2.4", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, cannon without, target kind 4; higher first, negative never") \
    X("AI.GunPriority.4.2.5", sh3mod::kTunableInt, -5.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, cannon without, target kind 5; higher first, negative never") \
    X("AI.GunPriority.4.2.6", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 4, cannon without, target kind 6; higher first, negative never") \
    X("AI.GunPriority.5.0.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, AA guns, target kind 0; higher first, negative never") \
    X("AI.GunPriority.5.0.1", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, AA guns, target kind 1; higher first, negative never") \
    X("AI.GunPriority.5.0.2", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, AA guns, target kind 2; higher first, negative never") \
    X("AI.GunPriority.5.0.3", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, AA guns, target kind 3; higher first, negative never") \
    X("AI.GunPriority.5.0.4", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, AA guns, target kind 4; higher first, negative never") \
    X("AI.GunPriority.5.0.5", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, AA guns, target kind 5; higher first, negative never") \
    X("AI.GunPriority.5.0.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, AA guns, target kind 6; higher first, negative never") \
    X("AI.GunPriority.5.1.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, cannon with AA rounds, target kind 0; higher first, negative never") \
    X("AI.GunPriority.5.1.1", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, cannon with AA rounds, target kind 1; higher first, negative never") \
    X("AI.GunPriority.5.1.2", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, cannon with AA rounds, target kind 2; higher first, negative never") \
    X("AI.GunPriority.5.1.3", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, cannon with AA rounds, target kind 3; higher first, negative never") \
    X("AI.GunPriority.5.1.4", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, cannon with AA rounds, target kind 4; higher first, negative never") \
    X("AI.GunPriority.5.1.5", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, cannon with AA rounds, target kind 5; higher first, negative never") \
    X("AI.GunPriority.5.1.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, cannon with AA rounds, target kind 6; higher first, negative never") \
    X("AI.GunPriority.5.2.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, cannon without, target kind 0; higher first, negative never") \
    X("AI.GunPriority.5.2.1", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, cannon without, target kind 1; higher first, negative never") \
    X("AI.GunPriority.5.2.2", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, cannon without, target kind 2; higher first, negative never") \
    X("AI.GunPriority.5.2.3", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, cannon without, target kind 3; higher first, negative never") \
    X("AI.GunPriority.5.2.4", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, cannon without, target kind 4; higher first, negative never") \
    X("AI.GunPriority.5.2.5", sh3mod::kTunableInt, -5.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, cannon without, target kind 5; higher first, negative never") \
    X("AI.GunPriority.5.2.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 5, cannon without, target kind 6; higher first, negative never") \
    X("AI.GunPriority.6.0.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, AA guns, target kind 0; higher first, negative never") \
    X("AI.GunPriority.6.0.1", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, AA guns, target kind 1; higher first, negative never") \
    X("AI.GunPriority.6.0.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, AA guns, target kind 2; higher first, negative never") \
    X("AI.GunPriority.6.0.3", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, AA guns, target kind 3; higher first, negative never") \
    X("AI.GunPriority.6.0.4", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, AA guns, target kind 4; higher first, negative never") \
    X("AI.GunPriority.6.0.5", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, AA guns, target kind 5; higher first, negative never") \
    X("AI.GunPriority.6.0.6", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, AA guns, target kind 6; higher first, negative never") \
    X("AI.GunPriority.6.1.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, cannon with AA rounds, target kind 0; higher first, negative never") \
    X("AI.GunPriority.6.1.1", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, cannon with AA rounds, target kind 1; higher first, negative never") \
    X("AI.GunPriority.6.1.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, cannon with AA rounds, target kind 2; higher first, negative never") \
    X("AI.GunPriority.6.1.3", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, cannon with AA rounds, target kind 3; higher first, negative never") \
    X("AI.GunPriority.6.1.4", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, cannon with AA rounds, target kind 4; higher first, negative never") \
    X("AI.GunPriority.6.1.5", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, cannon with AA rounds, target kind 5; higher first, negative never") \
    X("AI.GunPriority.6.1.6", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, cannon with AA rounds, target kind 6; higher first, negative never") \
    X("AI.GunPriority.6.2.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, cannon without, target kind 0; higher first, negative never") \
    X("AI.GunPriority.6.2.1", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, cannon without, target kind 1; higher first, negative never") \
    X("AI.GunPriority.6.2.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, cannon without, target kind 2; higher first, negative never") \
    X("AI.GunPriority.6.2.3", sh3mod::kTunableInt, 2.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, cannon without, target kind 3; higher first, negative never") \
    X("AI.GunPriority.6.2.4", sh3mod::kTunableInt, 4.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, cannon without, target kind 4; higher first, negative never") \
    X("AI.GunPriority.6.2.5", sh3mod::kTunableInt, -5.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, cannon without, target kind 5; higher first, negative never") \
    X("AI.GunPriority.6.2.6", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a gun's target priority: own kind 6, cannon without, target kind 6; higher first, negative never") \
    X("AI.LightPriority.0", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a searchlight's priority for target kind 0; higher first") \
    X("AI.LightPriority.1", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a searchlight's priority for target kind 1; higher first") \
    X("AI.LightPriority.2", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a searchlight's priority for target kind 2; higher first") \
    X("AI.LightPriority.3", sh3mod::kTunableInt, 1.0, -10.0, 10.0, false, "a searchlight's priority for target kind 3; higher first") \
    X("AI.LightPriority.4", sh3mod::kTunableInt, 3.0, -10.0, 10.0, false, "a searchlight's priority for target kind 4; higher first") \
    X("AI.LightPriority.5", sh3mod::kTunableInt, 5.0, -10.0, 10.0, false, "a searchlight's priority for target kind 5; higher first") \
    X("AI.LightPriority.6", sh3mod::kTunableInt, 0.0, -10.0, 10.0, false, "a searchlight's priority for target kind 6; higher first") \
    X("Campaign.SpawnRange", sh3mod::kTunableFloat, 34000.0, 5000.0, 100000.0, false, "units and groups come into the 3D world within this of a player, m (5F)") \
    X("Campaign.ReleaseRange", sh3mod::kTunableFloat, 36000.0, 6000.0, 110000.0, false, "and leave it beyond this, m (at least Campaign.SpawnRange + 1000)") \
    X("Campaign.RandomGroupRange", sh3mod::kTunableFloat, 45000.0, 5000.0, 200000.0, false, "a random group's instance becomes a group within this of a player, m") \
    X("Campaign.DaysBefore", sh3mod::kTunableInt, 180.0, 0.0, 3650.0, false, "a campaign loads the layers' units from this many days before the date") \
    X("Campaign.DaysAfter", sh3mod::kTunableInt, 120.0, 0.0, 3650.0, false, "to this many days after it (SH3OV_CAMPAIGN's Load may change both)") \
    X("Crew.TickSeconds", sh3mod::kTunableFloat, 600.0, 60.0, 3600.0, false, "game seconds between the crew's watch ticks (fatigue, oxygen, healing per tick; also at each hour) (5G)") \
    X("Weather.PolarMinWind", sh3mod::kTunableFloat, 7.5, 0.0, 15.0, false, "the random weather's minimum wind beyond 60 degrees latitude, m/s; [Stiebler] FoggyStormsMinWind above 0 replaces it while FoggyStormsWeather is on (0.13)")

// (5E E2: the AI's night, group times, depth charges and the priority tables of AIShip.cpp / AIFight.cpp, the kinds
// SimAIKind's, AIUnit.cpp)
// The rows' indices, in the same order (the game's sites name them; EnvSim reads them through the host link).
enum SH3ModTunableIndex {
    SH3TUN_LIGHTNING_MIN_TIME, SH3TUN_LIGHTNING_MAX_TIME, SH3TUN_LIGHTNING_MIN_DISTANCE, SH3TUN_LIGHTNING_MAX_DISTANCE,
    SH3TUN_LIGHTNING_HEIGHT, SH3TUN_AIR_FOG_LIMIT, SH3TUN_AIR_TARGET_RADIUS, SH3TUN_AIR_SUB_GROUP_RADIUS,
    SH3TUN_AIR_START_DISTANCE,
    SH3TUN_AI_NIGHT_LIGHT, SH3TUN_AI_GROUP_TIME, SH3TUN_AI_SEARCH_TIME, SH3TUN_AI_CHARGE_MIN_SPEED,
    SH3TUN_AI_CHARGE_MIN_WATER, SH3TUN_AI_CHARGE_SPACING, SH3TUN_AI_CHARGE_SPREAD, SH3TUN_AI_CHARGE_DEPTH_EARLY,
    SH3TUN_AI_CHARGE_DEPTH_LATE, SH3TUN_AI_CHARGE_DEPTH_YEAR,
    SH3TUN_AI_SHIP_PRIORITY,                                    // [own kind 0..6][target kind 0..6]
    SH3TUN_AI_GUN_PRIORITY = SH3TUN_AI_SHIP_PRIORITY + 7 * 7,  // [own kind][gun class 0..2][target kind]
    SH3TUN_AI_LIGHT_PRIORITY = SH3TUN_AI_GUN_PRIORITY + 7 * 3 * 7,     // [target kind]
    SH3TUN_CAMPAIGN_SPAWN_RANGE = SH3TUN_AI_LIGHT_PRIORITY + 7, SH3TUN_CAMPAIGN_RELEASE_RANGE,
    SH3TUN_CAMPAIGN_RANDOM_GROUP_RANGE, SH3TUN_CAMPAIGN_DAYS_BEFORE, SH3TUN_CAMPAIGN_DAYS_AFTER,     // (5F F2)
    SH3TUN_CREW_TICK_SECONDS,                                   // (5G G1)
    SH3TUN_WEATHER_POLAR_MIN_WIND,                              // (0.13)
    SH3TUN_COUNT_
};

#endif // MODTUNABLETABLE_H
