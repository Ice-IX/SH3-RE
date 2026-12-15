# AI commanders (SH3Sim.act)

How computer-controlled ships, aircraft and shore batteries detect, fight and manoeuvre, as
implemented in the reconstructed simulation library `SH3Sim.act`. Facts are read from the
reconstructed source; *(uncertain)* marks inferences. Reverse-engineering details are in
`re/archive/docs/sh3sim.md`. Weapon mechanics referred to here are in [weapons.md](weapons.md); the
player's own sensor model is in [sensors.md](sensors.md); the player's crew AI (sh3.exe) is in
[crew-ai.md](crew-ai.md).

Source: `src/silenthunter_root/silenthunter3/src/` (files below):

| Class | File | Role |
|---|---|---|
| `cmdr_AIUnit` | `SH3Sim/AIUnit.cpp` | base: group, waypoints, formation, hostility |
| `cmdr_AIFight` | `SH3Sim/AIFight.cpp` | sensors, contacts, gunnery, searchlights, star shells |
| `cmdr_AIShip` | `SH3Sim/AIShip.cpp` | ship handling, anti-submarine tactics, damage reaction |
| `cmdr_AIAirplane` | `SH3Sim/AIAirplane.cpp` | flying and bombing |
| `cmdr_AICostalDefense` | `SH3Sim/AICostalDefense.cpp` | shore batteries (cmdr_AIFight as is) |
| `cmdr_AIHumanSub` | `SH3Sim/AIHumanSub.cpp` | the player's boat as an AI unit |
| declarations | `Sim/AICmdr.h`, `Sim/Sensor.h` | |

Class chain: `cmdr_AIUnit <- cmdr_AIFight <- cmdr_AIShip <- cmdr_AIAirplane, cmdr_AIHumanSub`;
`cmdr_AICostalDefense <- cmdr_AIFight`.

## Configuration: `Data/Cfg/Sim.cfg`

The AI sections of Sim.cfg (`[AI Cannons]`, `[AI AA guns]`, `[AI detection]` and the four sensor
sections) are listed with their defaults in
[simulation.md](simulation.md#configuration-datacfgsimcfg). Built-in gun defaults: cannons
4000 m / 2 deg / 10 s, AA guns 500 m / 4 deg / 6 s (`Max fire range`, `Max error angle`,
`Max fire wait`); `Lost contact time` 15 minutes.

## Base commander (`cmdr_AIUnit`)

* Attached to a unit; binds to the unit's **AI group record** in sh3.exe's AI manager
  (`CGameSim + 0x7EC`): side, unit type, waypoints, formation, crew skill. Commanders run only on
  the master copy of a unit.
* **Unit kind** from the unit type (`SimAIKind`): types 0-4 -> 2, 5-13 -> 4, 100-104 -> 3,
  200-203 -> 1, 300-306 -> 5, 400-408 -> 6, else 0. By the unit type ranges
  ([README.md](README.md#conventions-used-throughout)) that is: 2 and 4 the two groups of
  warships, 3 merchants, 1 submarines, 5 aircraft, 6 land units. Kind 5 behaves accordingly (AA
  guns prefer it, secondary guns never fire at it, AA rounds get time fuses against it).
* **Skill**: the crew rating 0..4 gives a factor 0.2, 0.4, 0.6, 0.8, 1.0 (`m_fSkill`). It is used as
  the weapons' crew factor (reload speed) and scales aim errors and delays.
* **Waypoints**: a waypoint may branch to another one with a given percentage; the group's speed
  comes from the waypoint; the formation members are moved along.
* **Formation**: a unit more than 25 km from its formation leader leaves the group; when the
  leader leaves, another group is promoted or the formation is disbanded.
* **Sides and hostility**: sides 1 and 2 are enemies. When a unit of side 0 (neutral) is hit by a
  round, the shooter's commander is marked hostile for 24 h (unless both are in one formation);
  detection keeps refreshing it.
* The terrain height under the unit is kept in `m_fC0` (used for depth-charge decisions).

## Detection (`cmdr_AIFight::Detect`, `vf30`)

Each unit carries up to four sensors (`obj_Sensor`, `Sim/Sensor.h`; types 0 lookout, 1 radar,
2 hydrophone, 3 sonar) with `MinRange`/`MaxRange` (m), `MinHeight`/`MaxHeight` (the height band
they look at; negative = under water), bearing and elevation cones, `MinSurface` (m2) and an
optional own `Sensitivity`. A unit without sensors gets a default one.

**Scan**: every 0.7-1.3 s (random; x10 when no enemy is within any sensor's range) the commander
re-checks its contacts and then every enemy commander not yet a contact, sensor by sensor. The
per-sensor test (gates, the probability chain of range, height, fog, light, waves, target area,
speeds and noise, the detection rate with its x200 / x10 bonuses, the exponential draw and the
lookouts' line of sight) is written out in
[simulation.md](simulation.md#sensors-in-sh3sim).

**Contacts** (`CAIPoint`): position, heading, speed, range and bearing, a flag bit per sensor
type. A contact missed for under 3 s keeps its flags; then it is "lost" until `Lost contact time`,
dead-reckoned with its speed decaying by 0.1545 m/s per second. Contacts are moved with the world
origin shifts.

**Sharing** (`vf31`): the first contact is passed to an idle friendly fight commander of the same
formation, or to another formation's leader within 20 km (which may react through `vf32`).

**Player warning**: whenever an enemy detects the player's boat, the strongest such detection is
copied into the player's `cmdr_AIHumanSub` (`+0x198`) with a link to the detecting commander.

## Gunnery (`cmdr_AIFight::vf33`)

* Guns finished with their salvo are released. Each free gun under AI control picks among the
  contacts **seen by a lookout** the one with the highest priority in `g_aAIFirePrio`
  (`[own kind][AA gun | cannon with AA rounds | cannon without][target kind]`, negative = never),
  then the smallest traverse needed, then the nearest.
* Ammunition: AP, else HE against ships; AA rounds against kind 5 (cannons always; AA guns when
  they have them). Targets beyond `Max fire range` are not fired at.
* AA rounds get a fuse distance: the range to the target led by `dist x speed / 550`, at least
  200 m, +-30% x (1 - skill).
* Aim point: a random point on the target's hull (length and height); aim error
  `+-Max error angle x (1 - skill)` in traverse and elevation; delay
  `((1 - skill) + 0.2) x U(0, Max fire wait)` plus the reload time if the clip is empty; bursts of
  at most 10 rounds.
* **Searchlights**: only when the light level is below 0.21 (night). Each light takes the best
  contact within 2 km (`g_aAILightPrio`); a contact not seen by a lookout is swept +-45 deg
  (+-22.5 deg when another sensor holds it) at 1.5-4.5 deg/s.
* **Star shells** (`Engage`): one illumination round over a position, burst height 250-350 m, the
  fuse set to the slant distance; not within 100 m of a burning flare.

## Ships (`cmdr_AIShip`)

* **Steering** (`vf37`): without orders the group's waypoints or the formation station (the offset
  to the leader, in the leader's heading frame); otherwise the current entry of the order list:
  1 go to a position, 2 hold/search a position, 3 turn away, 4 wait, 5 zigzag, and the group orders
  follow, station and attack. Rudder and throttle go to the ship (slot 3 / slot 41).
* **Collision avoidance** (`vf38`): against other units within reach (not aircraft or hostile
  submarines) it steers off the nearest crossing and slows or backs before the earliest collision;
  it also backs off from colliders ahead and from shallow water.
* **Torpedo spotting** (`vf30`): the running torpedoes of types 0, 1, 7 (the T_I family; by
  their type, presumably the visible wake *(uncertain)*) are spotted within the visibility range
  clamped to 10-600 m when they close in; mean spotting time about
  `30 x dist / range / light x (waves + 1)` (x0.4 when the ship already has contacts). A spotted
  torpedo makes the ship evade (hard turn, full speed) and, without a contact, creates one
  1.5-2.5 km away on the torpedo's bearing.
* **Attacked by an unseen unit**: a contact of the attacker's commander between the own heading and
  the attacker's bearing, 1.5-2.5 km out; at night its guns may engage at once.
* **Target choice** (`vf35`): highest priority, then the fewest attackers already on it, then the
  nearest (100 m hysteresis); the leader of each contact is informed.
* **Anti-submarine groups** (`vf32`, `CAIShipGroup`): a new submarine contact for a formation
  leader makes it assign free escorts to a group with a randomly drawn role: hunt (up to 3 nearest,
  contact confirmed), hunt with a waiting leader, search (contact not confirmed), or a night search
  ahead of the convoy. Groups share and merge their members' contact information; a group ends when
  its timer (3600 s) runs out, its members drift off, or (for some roles) when the contact is
  confirmed or at night. Followers may fire star shells towards the group's contact at night.
* **Attack run** (`SimAIShipAttack`): aims at the contact led by `skill x speed x depth / 3`
  (the charges' sinking time); zigzags between 0.5 and 3 km; one ship at a time takes the attack
  slot 50-500 m ahead. Over the contact it drops depth charges from the racks (own speed above
  6 kt, water deeper than 15 m; one drop per `max(200 / (n x speed) - 0.5, 2)` s on average,
  n = 4, 2 for an old contact), throws with the K-guns when abreast, and fires the hedgehog at its
  range. The charge depth is the contact's depth +-25 m, limited to 100 m before 1942 and 500 m from
  1942. Approach speed: flank, except near a contact that is only heard (contact speed + 5 kt, at
  least 12 kt).
* **Damage** (`vf39`, every 0.9-1.1 s): the first damage makes a ship leave its formation; 80%
  damage or a list beyond 60 deg ends the AI control of the ship.

## Aircraft (`cmdr_AIAirplane`)

Properties: `min_height` (m, at least 50), `level_bomber`.

* With a target and bombs: attack range = 25 s of cruise flight. It climbs away when it has
  overflown the target (within 200 m), runs in from range at `tan(15 deg) x range`, dives on the
  target inside half the range (leading it by skill), or heads for it. Speed: 1.2 x cruise.
* Bomb release when the target is ahead, at least 20 m below, and within a side error of
  `50 m - (1 - skill) x height / 10`: the fall distance is `(v_y + sqrt(v_y^2 + 2 g h)) / g x
  ground speed`; along-track tolerance `500 - 450 x skill` m. A level bomber keeps its waypoint
  altitude and drops the whole stick (spaced at least 40 m or 0.25 s; +40 m tolerance per extra
  bomb); a dive bomber drops one bomb at a time.
* Without a target: the group's waypoints (300 m capture radius) at the waypoint speed.
* **Loss** (`vf39`): below 2 m, any wing part over 50% damage, or the hull records half destroyed:
  engines and controls off, the commander leaves.

## Shore batteries and the player's boat

* `cmdr_AICostalDefense` is `cmdr_AIFight` unchanged: sensors, gunnery and searchlights, no movement.
* `cmdr_AIHumanSub` (player's boat) runs only the base update (hostility, terrain height). It
  holds the "warning" contact filled by enemy detections, binds sh3.exe's crew-efficiency values
  (game info, `CGameSim + 0x83C`) into the submarine and the torpedo rooms, and derives two
  submarine values from the hydrophone sensitivity *(their use is in Submarine.cpp)*.

The default sensor added to sensor-less units is not given to the player's boat (`cmdr_AIFight::Init`
skips `cmdr_AIHumanSub`).

## Open points

* What separates warship kinds 2 (types 0-4) and 4 (types 5-13) beyond the type numbers.
* The bound damage/crew values of the weapons are named by their use (see `weapons.md`).
