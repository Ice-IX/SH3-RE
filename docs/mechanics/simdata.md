# Mission and unit data (SimData.dll)

`SimData.dll` holds the game's static unit data and the in-memory form of a mission file. It reads
and writes the ini-style data files under `Data\`, and it gives `sh3.exe`, the mission editor and
`MissionEngine.dll` one shared object model: units, groups, random groups, waypoints, objectives,
triggers and events. It runs no simulation itself: moving, spawning and judging the objects at run
time is `MissionEngine.dll`'s and `sh3.exe`'s job.

* Source: `src/silenthunter_root/silenthunter3/src/SimData/`. `SimData.h` is the public header;
  `TU_MAP.md` gives the per-file address ranges.
* Reverse-engineering notes: `re/archive/docs/simdata.md`.
* All files are read through FileManager.dll's `CIniFile`. Sections and keys are listed below in
  the form the code uses.

## Conventions

* Dates are `long`s of the form yyyymmdd. Times are hhmm. The defaults span the war,
  19380101-19451231. Date arithmetic goes through the Windows FILETIME
  (`AddMinutesToDateAndTime`, `MinutesBetweenDates`, `SubstractMinutesFromDateAndTime`).
* Positions (`CEarthCoords` / `CMapPos`) are metres on a flat, wrapping world map:
  * x runs east (key `Long`), z runs north (key `Lat`), y is height/depth (key `Height`);
  * the world is 43,200 km around and 21,600 km pole to pole, which makes one arc minute 2 km;
  * `NormalizeCoords` wraps a position that leaves the map;
  * `AngleTo` returns a compass bearing in degrees (0 = north).
* Speeds are knots. `ComputeTravelTimeToLastWP` converts with 0.515 m/s per knot.
* Unit types (`EUnitType`):

  | Range | Kind | Platform list (`FindPlatform`) |
  |---|---|---|
  | 0..13 | warships | sea (0..105) |
  | 100..104 | merchants | sea |
  | 200..203 | submarines | submarines |
  | 300..306 | aircraft | air |
  | 400..408 | land units and bases | land |

  The names are settled in [README.md](README.md#conventions-used-throughout). The range table
  in the comment of `SimExternalData.h` ("submarines 100..104, aircraft 200..203, land units
  300..306, ordnance 400..408") and its predicate names (`IsSubmarineType`, `IsAirType`,
  `IsLandType`, `IsOrdnanceType`) are older reconstruction names and do not match the code's use;
  the source comment is left as it is.

  Some functions treat these ranges differently (see "Uncertain").
* Names are matched through a hash, h = h * 33 + c, plus a string compare.
* Every persistent object derives from `CTypeID`, which carries a type tag and virtual
  `Load`/`Save` of one ini section. A numbered list (`[Unit 1]`, `[Unit 2]`, ...) is always read
  until the first missing number.

## Static data (loaded once, `CSimData::Deserialize`)

| What | Files | Classes |
|---|---|---|
| Default sides | `Data\Roster\DefSide.cfg`: `[SideEntry n]` with Country, Side, StartDate, EndDate | `CDefaultSideList`, `CDefSideEntry` |
| Cargo list | `Data\Sea\CargoDef.cfg`: `[CargoEntry n]` (equipment layout) | `CCargoList` |
| Unit classes ("platforms") | every `Data\<Kind>\<Class>\<Class>.cfg`, where Kind is Sea, Submarine, Air, Land or Ordnance | `CPlatformsLibrary`, `CPlatform`, `CSea`, `CSubmarine`, `CAir`, `CLand`, `COrdnance` |
| Roster | every `Data\Roster\<Country>\<Kind>\*.cfg` | `CUnitsRoster`, `CCountry`, `CClassRoster`, `CName` |
| Display names | `Data\<Kind>\<language>Names.cfg`, `Data\Roster\<language>.cfg` `[ClassNames]` | `CDisplayNames` |

The load order is: sides, cargo, platforms (air first, so that the ship and land air groups can
find their aircraft), roster, English names. Then the platforms are sorted and every roster class
is linked to its platform by name. A class with no platform is reported.

### A unit class (`[Unit]` of `<Class>.cfg`)

* Common keys: `ClassName`, `UnitType`, `MaxSpeed`, `Length`, `Width`, `Mast`, `Displacement`,
  `RenownAwarded`, `HumanPlayable`, `Interior`, plus `[Loadout n]` (Name, StartDate, EndDate,
  Type).
* Companion files:
  * `<Class>.eqp` holds `[Equipment n]`: the object `LinkName` mounted at model node `NodeName`
    from `StartDate` to `EndDate`, with optional `CargoType` and `Loadout`. A class's weapons can
    therefore change over the war. `GetEquipment` matches the first 3 characters of the node name.
  * `<Class>.sns` holds `[Sensor n]`, in the same date-ranged form.
  * Skins `<Class>_T01.tga`, `_T02.tga`, and so on are counted (99 at most).
* Submarines (`CSubmarine`):
  * `MaxSpeedSubmerged`;
  * `[Properties]`: `PeriscopeDepth`, `SnorkelDepth`, `MaxDepth`, `CrashDepth`, `SurfaceDepth`,
    `TorpLaunchMaxDepth`, and `StormConditions = wind,rain` (maximum wind in m/s, default 7, and
    the maximum rain intensity 0..1 for staying surfaced);
  * `[EngineProperties]`: the speed of each engine order, from `BackEmergency` to `AheadFlank`.
* Aircraft (`CAir`): `MinSpeed`, `MaxRadius`. The first service date is the earliest start of its
  radar ("r..." node) sensors.
* Ships and land bases (`CSea`, `CLand`): `[AirGroup n]` with StartDate, EndDate and up to 10
  `Squadron<k>Class` / `Squadron<k>No` pairs.

### The roster

Each country directory holds per-kind class files with:

* `ClassName`, `UnitType`, `AppearanceDate`, `DisappearanceDate`, `DisplayName`;
* the named units `[Unit n]`: `Name`, `DOC` (commissioned) and `DOD` (decommissioned).

Classes are sorted per kind by a fixed type order and then by display name.

## Missions (`CMission`)

A mission file has a `[Mission]` header:

* `Title`, `Briefing` (up to 10,000 characters), `MissionType`, `MissionDataType`;
* the start `Year/Month/Day/Hour/Minute`;
* weather: `Fog`, `Clouds` and `Precip`, each with a `*Rand` variation, plus `WindHeading`,
  `WindSpeed` (default 5), `WindRand` and `WeatherRndInterval` (default 5);
* `SeaType`.

The objects follow in numbered sections:

| Section | Class | Main keys |
|---|---|---|
| `[Group n]`, `[Group n.Unit m]` | `CUnitGroup`, `CUnit` | GroupName, CommandUnitName, Category (0 convoy, 1/2 column formations), RandStartRadius, DeleteOnLastWaypoint, EvolveFromEntryDate |
| `[Unit n]` | `CUnit` | Name, Class, Type, Origin (country), Side, Commander (1 = the player), CargoExt, CargoInt, CfgDate, Loadout, GameEntryDate/Time, GameExitDate/Time, position, Heading, Speed, CrewRating (default 2), DelayMin, ReportPosMin, ReportPosProbability, SecondsUntilReport, RandStartRadius, DockedShip, In3D, waypoints |
| `[RndGroup n]` (+ `.RndUnit m`, `.RndInst m`) | `CRandomUnitGroup`, `CRandomUnit`, `CRandomUnitGroupInst` | see below |
| `[MapNote n]`, `[MapZone n]` | `CMapNote`, `CMapZone` | Title/Text; Name, Radius (km), MaxHeight/MinHeight (defaults 1000/-1000) |
| `[Objective n]` | `CObjective` + kinds | ObjName, Obj, ObjType (0 primary, 1 secondary, 2/3 hidden), ObjStatus, RenownAwarded; destroy-class (ClassName, No), reach-zone (ZoneName), tonnage |
| `[Trigger n]` | `CTrigger` + kinds | TrigName, Type: 0 reach zone, 1 time, 2 objective state, 3 unit destroyed, 4 class destroyed (ClassName, No), 5 tonnage |
| `[Event n]` | `CEvent` + kinds | EventName, Type (0 message, 1 command to a unit/group, 2 command to a random-group instance), TriggersNo, Trigger1.. |
| `[OrdnanceUnit n]` | `COrdnanceUnit` | Class, position, Density, HeightIntervalMin/Max, entry/exit dates |
| `[DestroyedUnit n]` | name map | Name, Class, Country, Type: units already sunk in the campaign |
| `[EditorParams]` | `CMEditorParams` | the editor's map offset and zoom |

Waypoints are written as sub-sections of their owner. Each waypoint has a position plus:

* `Speed` (knots, from this waypoint on);
* `Radius` (the waypoint is moved randomly within it once, by `UpdateRandomWaypoints`);
* `Loop` and `LoopProbability` (continue at another waypoint with this chance).

In a group, only the leader stores waypoints; the others follow it.

### Random groups

A random group is a template from which the mission engine spawns real groups during the game:

* `DelayMin` is the first delay; `DelayMinInterv` is the time between spawn attempts (default
  1440 minutes, one a day); `SpawnProbability` is the percent chance per attempt.
* `CommandEntry` selects the template that provides the leader.
* `ColumnsNo` and `Spacing` (m) set the formation; `Heading`, `Speed`, `ReportPos*` and
  `DeleteOnLastWaypoint` are copied to the spawned units.
* Each `[RndUnit m]` gives Type, Origin, Class (or none: any class of that type), Side, cargo,
  CrewRating, CfgDate, Loadout, `No` (the maximum count), `SpawnProbability` per unit and
  `Escort`.

`CMission::CreateRndGroupInst` builds a group from the template:

1. The command entry supplies at least one unit, the leader. The leader's class service period
   clamps its entry and exit dates.
2. Each other entry adds between 0 and `No` units. Each unit is rolled against the entry's
   probability.
3. Each unit gets a random class of the right country and type that is in service, and a free
   name of the form `<class display name>#<n>`. `CUsedNamesMap` tracks the names already used in
   the mission, destroyed units included.
4. The formation is arranged, and the leader gets the template's waypoints.

`CreateGroupFromRndGroupInst` turns a spawned instance (for example, from a saved game) into a
permanent group at the instance's position, heading, speed and route progress.

### Formations (`CUnitGroup::ArrangeGroupUnits`)

The formation is built facing north around the leader and then rotated to the leader's heading.

* **Column groups** (categories 1 and 2) put the units in `cols` columns, rows `spacing` metres
  apart astern.
* **Convoys** (category 0) put the merchant types in a grid behind the leader. The grid is sorted
  by a fixed type rank, and its columns alternate right and left of the centre line. The escorts
  (types 0..4) are spread on a circle around the grid at the half-diagonal plus 1000 m. Types
  300..306 go on a circle at plus 2000 m.
* **Defaults** (`AutoArrangeGroupUnits`): a convoy gets about 1.5 x sqrt(merchants) columns 500 m
  apart; a column group gets two rows 300 m apart.

### Campaign helpers

* `FilterMissionByDates(from, to)` removes every object that is never in the game during the
  window. Human-commanded units always stay.
* `UpdateSides(date)` is applied on a date when some country changes side
  (`CDefaultSideList::SideChangedDate`). Every unit then takes its country's side for that date.
* `UpdateUnitsConfiguration` moves each unit's configuration date (`CfgDate`, which selects the
  dated equipment) to at most 180 days before the mission start, but never before 1938-01-01. It
  uses a random generator seeded with the mission date, so the result is repeatable.

## Network identity

Each mission object that derives from `CMissObjID` registers with a MessageNet ID manager that the
`CSimData` constructor creates, and the ID is released when the object is deleted. The ID manager
writes a trace file named `SimData_ID_<user>.trace` in the current directory.

## Open points

* Unit-type ranges (resolved): `CPlatformsLibrary::FindPlatform` looks up submarines as
  200..203, aircraft as 300..306 and land as 400..408 (the "sic" in `SimData.h` refers to the
  older names), and the formation and random-group code treats 300..306 as aircraft (outer
  circle, height 500, speed 90). This agrees with the numbering in
  [README.md](README.md#conventions-used-throughout); only the `SimExternalData.h` comment
  disagrees.
* What the `Data\Sea\CargoDef.cfg` entries are used for in the game.
* The meaning of `MissionDataType`, of several `CUnit` members and of the objective/event command
  codes is not decided by this DLL's code.
