# Random (quick) mission generation (sh3.exe)

The random single mission is built by `CMissionGenerator` in sh3.exe. It takes the settings of
the mission setup page, builds a mission from the campaign layers and writes it as a normal
mission file (`CMission::Serialize`), which the game then loads like any other mission. Facts
are read from the reconstructed code; *(uncertain)* marks inferences.

Source: `src/silenthunter_root/silenthunter3/src/Mission/MissionGenerator.cpp`, `.h`. The
multiplayer page that drives it is in [multiplayer-pages.md](multiplayer-pages.md); the mission
engine it steps in [missionengine.md](missionengine.md).

## Inputs

* Campaign layers, loaded in this order into one `CMission`:
  `Data/Campaigns/Campaign/Campaign_RND.mis`, `Campaign_LND.mis`, `Campaign_SRC.mis`.
* SimData's rosters (classes, service dates, names), platforms (air groups of bases and
  carriers), side tables.
* The terrain height cache (shallow-water test).

## Settings (CMissionGenerator members)

| Member | Meaning | Default |
|--------|---------|---------|
| `m_nMonth`, `m_nYear` | start month/year (the day is the 1st) | June 1943 |
| `m_nTimeOfDay` | 0 morning (05-08 h), 1 day (09-17), 2 evening (18-21), 3 night (22-08) | 1 |
| `m_nWeather` | 0 random; otherwise fixed values are used | 0 |
| `m_nSeaState` | 0/1/2: rolled value 0-5 / 6-10 / 10-14 stored in the mission's weather block (unit not established) | 0 |
| `m_nMissionType` | target kind: 0 a convoy, a group led by a merchant (type 100-104) with more than two merchants; 1 a warship group, led by a type 0-13 unit (not 0-4) with at least one type 5-13 unit; 2 random of the two | 0 |
| `m_nEscort` | escort count 0/1/2/3 = 4-8 / 9-15 / 15-25 / 4-25 (for type 1 a quarter of it, at least 1) | 3 |
| `m_nTraffic` | count of type 0-4 ships 0/1/2/3/4 = 0 / 1-2 / 3-5 / 6-17 / 0-15 | 4 |
| `m_b28` | true: the target must be inside enemy air cover, false: outside | false |
| `m_nDistance` | start distance of the players 0/1/2 = 2-3 / 3-5 / 5-6 km (plus the group's radius) | 1 |
| `m_nEnabled` | number of player boats; 1 = single player, >1 = multiplayer mission, 0 disables the generator | 8 |
| `m_nPlayerSide` | *(uncertain)* the players' side; the target side is 2 for 1, else the opposite side | 2 |
| `m_nEscortExperience` | "Escort Experience" low / average / high (strings 0xc94..0xc96); per merchant 2 / 1 / 0 dropped random draws, then crew rating 4 | 1 |
| `m_szCountry`, `m_szSubClass` | roster country and class of the players' boats | German, SSTypeIIA |

Unit type numbers: 0-13 warships, 100-104 merchants, 200-203 submarines, 300-306 aircraft,
400-408 land units (406 = air base); the evidence for these names is in
[README.md](README.md#conventions-used-throughout).

## Algorithm (Generate)

1. Load the three layers; set month/year, day 1; roll weather: random cloud/precipitation values
   when `m_nWeather` is 0, fixed ones otherwise, and the sea-state value by `m_nSeaState`.
2. `ApplyDates`: delete every loose unit except air bases (type 406); filter the mission to what is
   active from 180 days before to 246 days after the start date.
3. Create a `CMissionEngine` on the mission and step it one day (86400 s) at a time, at most 186
   days, until `PickTargetGroup` returns a group. No group: the generator fails.
4. `PickTargetGroup` (enemy side only):
   * air cover: active enemy air bases (type 406, loose or in enemy groups) with the radius (km) of
     their current air group;
   * candidates: existing groups of more than two units, and every instance of a random group whose
     units exist in the roster that year; the leader type must fit the mission type; with traffic
     on, the group must contain a type 0-4 unit; inside or outside air cover according to `m_b28`;
     not within 100 km of its last waypoint;
   * one candidate is drawn uniformly; it is rejected (no target this day) if there is terrain
     higher than -20 m within a 10 x 10 km square around it (200 m grid). A random-group instance
     is turned into a real group with all unit probabilities forced to 100%.
5. `ClearMission`: delete all other units, groups, random groups, ordnance, objectives, triggers
   and events.
6. `AddEscorts`: split the group (without its leader) into type 0-4 units and the rest; draw the
   target counts from `m_nTraffic` and `m_nEscort`; delete random surplus units, clone random
   units for the missing ones (new names from the mission's used-names table). The leader counts as
   an escort source if there is none. The type 0-4 units get crew rating 4.
7. `AddPlayerSubs`: create `max(1, m_nEnabled)` boats of the chosen class (player commander,
   depth -16 m, crew rating 3) and place them on bearings relative to the group leader's heading:
   a single boat within 45 degrees either side of ahead; several boats each get a slice of the
   90-degree sector ahead (the code also has rings astern and on the beams, for boats beyond the
   player count, which cannot occur since one boat is made per player); then the positions are
   shuffled. Each boat faces the group (heading +-15 degrees random).
8. Start time: an hour from the time-of-day setting and a random minute, shifted to local solar
   time by the target leader's longitude (one hour per 15 degrees = 1.8e6 map units of x).
9. Write the mission file.

## Coordinates and units

Map coordinates are metre-like map units, 120000 per degree: x is +-21600000 at 180 degrees E/W,
z is +-10800000 at the poles. Headings and bearings are degrees 0-360 (x = sin, z = cos). Dates
are `yyyymmdd`, times `hhmm`, date arithmetic in minutes.
