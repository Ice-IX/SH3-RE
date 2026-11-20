# Mission logic: units, scripting, air strikes, radio (sh3.exe)

While a mission runs, sh3.exe's **mission manager** `CMisUnitsConfig` (one object, reached through
the game object) sits on top of the `CMissionEngine` (MissionEngine.dll, see
[missionengine.md](missionengine.md)), which moves all mission units along their routes in game
time. The manager decides which units exist as 3D objects, evaluates the mission script
(objectives, triggers, events), runs air strikes and radio traffic, books kills and, in a network
game, replicates all of it from the server to the clients. Facts are read from the reconstructed
code; *(uncertain)* marks inferences.

Source: `src/silenthunter_root/silenthunter3/src/Mission/` (files below):

| File | Contents |
|------|----------|
| `MisUnitsConfig.h` | the manager class and the views of the objects it uses |
| `MisUnitsConfig.cpp` | player boat setup from PlayerSettings.cfg, unit textures, name registration |
| `MisUnits.cpp` | the rest of the manager: spawning, despawning, kills, the logic step, gun helper |
| `MisEvTrigObj.cpp/.h` | objectives, triggers, events, patrol orders |
| `MisFight.cpp`, `MisUnitsDestroyed.cpp/.h` | air strikes and their settings, the kill lists |
| `CampaignRadioMessages.cpp/.h` | scripted campaign radio messages, radio contact reports |
| `MisNet.cpp/.h` | the network messages 0x6f-0x7d |
| `MisConsole.cpp/.h` | developer console commands `showall`, `minspawnradius` |
| `Logging.cpp/.h` | the log books |
| `SM_Mission.cpp` | the state-machine action `IsContactTarget` |

## Start of a mission (Init)

* This machine is the server unless the Multiplayer.Master plug-in reports mode 2 or 3. The
  manager and its periodic logic message get network IDs in the server slot's world.
* The mission engine is initialised; human-commanded units get player slots (`AssignPlayerSlots`:
  slot order = mission order, the local slot stays commander 1, the others become remote
  players, surplus player units are deleted).
* `<user>/Data/Cfg/PlayerSettings.cfg` (single player) and `PlayerSettings%d.cfg` per player slot
  (multiplayer) supply the boats' class, name and equipment/texture choices (`GetUnitTexture`:
  keys `K` flotilla emblem, `FLG`/`FLS` flags, `TXR` hull texture, `E` emblems, `SNK` snorkel, sensors
  and equipment). In a career patrol the same file gives the start date and time, the patrol
  area and the departure point.
* The campaign radio messages are loaded from `Data/Campaigns/Campaign/messages_en.txt` (or
  `messages_de.txt` for German).

## Spawning and despawning

The mission engine only moves abstract units. A unit (or a group, by its leader) inside its
entry/exit time window becomes a 3D object when it is closer than **34 km** to a player boat and
farther than the minimum spawn radius (console `minspawnradius`, metres; 0 by default); player
boats always exist. A spawned unit farther than **36 km** from all player boats is released again
(the unit stays in the mission). Random-group instances within **45 km** of a player are turned into
real groups. Bases (types 400-408) are placed on the terrain height. On a network client every
3D object except the own boat is created inactive; the server spawns/despawns and tells the
clients.

## The logic step (every 91 s of game time)

`UpdateLogic` accumulates frame time; every 91 s the server posts the logic message (with a fresh
random tick) and runs `ApplyLogicUpdate(91)`; a client runs the same step when the message
arrives, with the server's random seed, so all machines compute the same result. The step:

1. advance the mission engine by 91 s;
2. career patrol (mission flag at CMission+0x08): patrol orders; otherwise objectives, triggers,
   event triggers, events;
3. campaign radio messages; when all objectives are complete, one "orders" log entry;
4. units (random groups, despawning, spawning);
5. air strike odds and air strikes;
6. with `showall`, a radio contact report of every unit; the periodic radio contact reports;
7. the radio report display.

The random generator is re-seeded with the step's seed before each block.

## Mission scripting (MisEvTrigObj.cpp)

Objects of the mission file, identified by their SimData class ids:

* **Triggers** (once triggered, stay so): unit in zone 0x20003002 (a player boat inside a map zone:
  radius in km and a depth band; evaluated on the server and replicated), time 0x20003003 (minutes
  after the mission start), objective 0x20003004 (complete or failed), unit/group destroyed
  (0x20003006/0x20003007, N times) and tonnage sunk (0x20003008).
* **Events** fire once all of their triggers are triggered and then run until done: display a
  radio message 0x20004001 (shown if radio reports are on or the event forces it; drops time
  compression), change an objective 0x20004002 (flag 1 reveal, 4 complete, 2 fail), unit entry
  0x20004003 (flag 1: the unit or group enters now; flag 2: remove it).
* **Objectives**: reach a zone 0x20002002, destroy a named unit/group N times 0x20002001, sink a
  tonnage 0x20002004. State 0 open, 1 complete, 2 failed. Types 0 and 2 must be complete for the
  mission to count as accomplished; 2 and 3 are hidden versions of 0 and 1 (SimData's `ObjType`:
  0 primary, 1 secondary, 2/3 hidden, see [simdata.md](simdata.md#missions-cmission); the reveal
  turns 2 into 0 and 3 into 1; hidden ones ignore kills and zones).
* Tonnage counts skip aircraft (300-306), land units (400-408), the range ends 105 and 203, and
  mine fields and nets (500-501); a filter value of 2 skips merchants (100-104), 1 skips warships
  and submarines (0-13 and 200-203). Unit types are numbered as in
  [README.md](README.md#conventions-used-throughout).
* **Patrol orders** (career): reach the ordered grid square, then stay 24 h in it (counted in 91 s
  steps).

## Kills

When the engine reports a destroyed unit, the tonnage comes from the platform data; the killer is
found from the net ID kept by the killer object's controller. The kill goes to the destroyed-names
and used-names tables, removes the contact, is booked on the killer's player slot and, for the
local player, on the patrol's destroyed-units list (per category tonnage), the kill objectives and
triggers and the radio reports. A merchant (type 100-104) victim's tonnage gets a name-seeded extra of up to
5%.

## Air strikes (MisFight.cpp)

Settings: `Data/Cfg/AirStrike.cfg`, section `[AirStrikeSettings]` (defaults in brackets):
Maximum Aircraft Range (1500 km), Poor/Novice/Competent/Veteran/Elite Airbase Modifier
(0.2/0.4/0.5/0.7/1.0, by the base's crew rating), Night Modifier (0.5), Default Air Strike
Probability (3), increases on radio messages sent (15), contact reports sent (45) and player
detection (45), Atenuation Factor (1), Logic Steps Between Air Sessions (10).

* Two odds values, against the player's side and for it, fall by the attenuation every session
  but not below the default; detection, radio messages and contact reports raise them to at least
  default + the increase.
* A session runs every N logic steps on the server, not in bad weather (mission weather value > 1).
  Bases: air bases and carriers (types 406, 8, 9) within the maximum range of a player boat.
  Targets: spawned units within 10 km of a player (not types 300-306, 105, 203, 408); type 407
  units only mark that a side has one within 50 km, which limits the strike to type-301 squadrons
  and 8-12 planes.
* For each base and enemy target inside the air group's range:
  `odds = side odds * sum(planes * crew modifier * 1e8 / r^2) * sum((r - d) / r + 1) * share of
  bases of the base's side`, times the night modifier in darkness (camera visibility < 0.21);
  `r` = aircraft range in metres, `d` = distance. A strike is launched when a uniform random number
  in [0, 1) is below the odds.
* Size: half the target's group size clamped to 4-12, times `ceil((r - d) / r * 3 + 1)` times the
  crew modifier (times the night modifier), then a random count of that, 1..squadron size.
* The planes appear 41 km from the target on the line towards the base, fly at 80% of their speed
  to the target (altitude 100 m) and back out (1500 m); loadout by target type; pairs offset by
  350 m / 150 m and 100 m up; positions jittered by the strike's seed (clients rebuild the same
  strike from `CCreateAirStrikeMsg`).

## Radio

* **Campaign radio messages** (`CRadioMessageList`): one per line,
  `year month day hour flag chance minute [@from@] [^title^] text` (`|` = new line, `#` = comment),
  sorted by date. A message is played when its time comes, with the given chance (percent);
  messages more than 5 minutes late are skipped. Flag 1 keeps a message for later when the radio
  reports are off. Playing a message drops time compression.
* **Radio contact reports**: every 20 logic steps each unit, group and random-group instance counts
  down its report timer (report interval in minutes from the mission file); when it expires the
  unit is reported with its report chance (percent) if radio reports are on and it is within the
  display range of Contacts.cfg (important range for types 0-13, opportunity range otherwise, km).
  Not on network clients.

## Network replication (MisNet.h)

The server posts one message per change; clients apply it in `CMisUnitsConfig::HandleMessage`.

| Id | Message | Meaning |
|----|---------|---------|
| 0x6f | CUpdateLogicMsg | the 91 s logic step and its random tick |
| 0x70 | CCreateRndGrpInstMsg | random group instanced (with seed) |
| 0x71 | CRemove3DInstMsg | unit/group despawned, with its final position and state |
| 0x72 | CCreate3DInstMsg | unit/group spawned |
| 0x73-0x75 | CDisbandGroupMsg, CDetachFromGroupMsg, CSetGroupLeaderMsg | group changes |
| 0x76 | CWPReachedMsg | waypoint reached |
| 0x77 | CUnitDestroyedMsg | kill: unit, killer, cause, tonnage |
| 0x78 | CLocationReachedMsg | zone objective done / zone trigger fired |
| 0x79 | CCreateAirStrikeMsg | air strike |
| 0x7a-0x7d | CMissLogicSaveMsg, CUnitsReportTimeISMsg, CEventsStateISMsg, C3DUnitsDataMsg | mission state for a save ("instant save"): logic state and the four log files (`.clg .rms .rmr .crp`), report timers, event flags, 3D data |

All but 0x6f are posted reliable, remote only, addressed by type (see `messagenet.md`).

## Console

`showall 0|1` reports every unit as a radio contact each step; `minspawnradius <m>` sets the
minimum spawn distance.
