# Mission engine: moving units over time (MissionEngine.dll)

`MissionEngine.dll` advances a mission (`CMission`, from SimData.dll) in game time. It moves
units, groups and random groups along their waypoints, spawns random-group instances, and
removes units whose time is over. It knows nothing about 3D objects. sh3.exe uses it in two
places:

* `Mission/MisUnits.cpp` (`CMisUnitsConfig::ApplyLogicUpdate`) calls `Evolve(dt)` every
  logic step of a running mission. Before each call it sets the seed, so that networked
  machines compute the same result. Its `m_pfnUnitRemoved` callback hears about every deletion.
* `Mission/MissionGenerator.cpp` (random missions) runs a whole campaign layer forward one day
  (`Evolve(86400)`) at a time, until it finds a suitable target group.

Source: `src/silenthunter_root/silenthunter3/src/MissionEngine/MissionEngine.h` and
`MissionEngine.cpp`. Notes: `re/archive/docs/missionengine.md`. The unit, group and waypoint fields
are declared in `SimData/SimData.h`.

## Units and constants

* Positions: map coordinates in metres (x east-west, z north-south, y height). x wraps at
  +-21,600,000 and z at +-10,800,000 (`CEarthCoords::NormalizeCoords`).
* Headings: degrees 0..360, 0 = +z (north), 90 = +x (east). Movement uses `dx = sin(h) d`,
  `dz = cos(h) d`.
* Speeds: knots. Distance per second = `speed * 0.51499933` m (the game's knot factor).
* Time: `Evolve(dt)` takes game seconds. Dates are held as `yyyymmdd` and times as `hhmm`
  integers; the clock itself is a `SYSTEMTIME` advanced in milliseconds.

## Clock

`Init(mission, seed)`:

1. Sets the clock to the mission's start date and time.
2. Runs `DoInitialEvolve`.
3. Updates the mission's sides (`UpdateSides`) and unit configuration.

`Evolve(dt)`:

1. Swaps its own random seed into the global generator. The engine's random choices therefore
   form their own sequence.
2. Advances the clock by `dt`.
3. Moves all objects.
4. Updates the sides when the date has changed.
5. Saves the seed for the next call and restores the caller's seed.

## Units and groups (`EvolveUnit`)

* Units that are not spawned, and units with commander 1 or 2 (human players), are skipped.
* Past its exit date/time a unit is deleted. A unit in a group deletes the whole group, and
  the callback is called for each member and then for the group.
* Outside its entry..exit period a unit does not move.
* Movement: the unit heads for its current waypoint at its current speed. When it reaches the
  waypoint within the step:
  * the waypoint's speed becomes the unit's speed;
  * the leftover time carries on to the next leg;
  * the next waypoint is the waypoint's `Loop` target with `LoopProbability` percent chance,
    otherwise the following one.
* Turning: a lone unit takes the new bearing as its heading. A group turns as a formation,
  pivoting around its leader by the heading difference.
* After the last waypoint the unit keeps going straight along its heading. With
  `DeleteOnLastWaypoint` it is deleted when it reaches the last waypoint instead.
* A group is moved through its leader only.

## Random groups (`EvolveRandomGroup`)

A random group spawns instances over time. From its entry time on, a spawn attempt is made
every `SpawnInterval` minutes. Each attempt succeeds with `SpawnProbability` percent.

A new instance copies from the group:

* position, speed and heading;
* report settings: interval and chance. The report timer starts at interval x 60 s.
* waypoints, randomised by `RandStartRadius`.

The new instance is then moved forward by the time elapsed since its spawn attempt.

* Instances follow the same movement rules as units. They are deleted at the last waypoint
  when the group's "delete at last waypoint" flag is set.
* Past its exit time, a group with no instances left is deleted.
* Nothing is spawned while the clock has not changed (same date and time as the previous step).

## Mission start (`DoInitialEvolve`)

* Every unit and group leader gets its random waypoints and start-position randomisation.
* Units and groups with `EvolveFromEntryDate` that are inside their period are moved forward
  by the time since their entry, as if the mission had been running since then.
* Random groups inside their period are replayed from as far back as their travel time to the
  last waypoint allows (21 days when it cannot be computed), but not before their entry time.
  This spreads their instances along the route.

## Open points

* `GetInGameTime` (time since entering or leaving a period) is exported but has no caller in
  this module.
* The exact meaning of the unit's `m_bSpawned` is defined by sh3.exe: it is set and cleared
  when the unit's 3D object is created and removed.
