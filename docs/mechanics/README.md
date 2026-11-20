# How Silent Hunter III works

An overview of the game's mechanics for modders and programmers, as read from the reconstructed
source; each section links to the page that has the details.

For players: [PLAYER_GUIDE.md](PLAYER_GUIDE.md) explains the mechanics you meet when you play, in
player terms with the real numbers and tips.

Source: `src/silenthunter_root/silenthunter3/src/` (one folder per image or static library). All
pages of this folder are listed in the [documentation index](../README.md).

Everything here is read from the reconstructed code. Class, member and file names are mostly
reconstructions; property names, configuration keys and runtime class names are the game's own.
Points the code does not settle are marked as open on the detailed pages.

## Conventions used throughout

**Coordinates.** The world map is flat and wraps. Map positions are metres, x east and z north,
with 120,000 m (120 km) per degree in both directions, so the world is 43,200 km around and
21,600 km pole to pole and x wraps at +-21,600,000 ([simdata.md](simdata.md),
[terrain.md](terrain.md)). The 3D scene works at 1/10 scale: one scene unit is 10 m, and the
code converts with x10 / x0.1 wherever the simulation, the sound or the maps meet the scene
([simulation.md](simulation.md), [sound.md](sound.md), [menu.md](menu.md)). y is up; the sea
surface is y = 0 plus the waves. The scene keeps the player near the origin by shifting the
world in whole water tiles ("floating origin", [scene.md](scene.md)).

**Other units.** Headings are degrees, 0 = north (+z), 90 = east. Speeds in data files are
knots, converted with 0.515 m/s per knot (0.51499933 in the mission engine, 1.94175 knots per
m/s the other way). Tons are long tons (1016.047 kg). Time is seconds of game time; `dt` is the
frame time. Dates are integers `yyyymmdd`, times `hhmm`. Colours are `0xRRGGBBAA`.

**Unit types.** Every unit class has a numeric type. The ranges are:

| Types | Kind |
|---|---|
| 0..13 | warships (the AI splits them into 0..4 and 5..13) |
| 100..104 | merchants |
| 200..203 | submarines |
| 300..306 | aircraft |
| 400..408 | land units and bases (406 air base) |
| 500, 501 | mine field, anti-submarine net (mission objects, not simulated) |

The values 105, 203, 306 and 408 close their ranges and are skipped by several code paths
(tonnage counts, sensor targets, map symbols, air strike targets). Earlier versions of these
pages, and some comments in the source, named the ranges differently (for example
"100..104 submarines" or "200..203 aircraft"). The numbering above is settled by strings that
are in the original binaries:

* `Utils.dll` writes the realism setting `AlwaysAutotargeting` with a comment string that names
  its five values, in order, as warships, merchants, U-boats, air and land targets
  (`Utils/GameplaySettings.cpp`), and sh3.exe's `GetUnitCategory`
  (`SH3/Pages/PageLayout.cpp`) indexes it 0..4 by the ranges 0..13, 100..104, 200..203,
  300..306, 400..408 in that order.
* The end-of-patrol code (`game/gameinfo.cpp`, `UpdateRenownInPatrol`) adds the tonnage of
  types 100..104 to the saved key `MerchantTonnageSunk`, that of types 0..13 to
  `WarshipTonnageSunk`, and counts types 300..306 in `PlanesDownNb`.
* The crew orders `CMD_WP_Target_nearest_merchant` (0xe5) and `CMD_WA_Target_nearest_merchant`
  (0xf2), named in the command name list of sh3.exe (`sh3commands/CommandList.h`), select the
  nearest unit of types 100..104 (`Mission/CrewAI.cpp`).
* SimData.dll's `CPlatformsLibrary::FindPlatform` looks types 200..203 up in its submarine list
  and 400..408 in its land list (`SimData/Platforms.cpp`); an air strike reads the air group of
  a base of types 400..408 as a land unit (`CLand`) and picks its own loadout kind for targets
  of types 200..203 (`Mission/MisFight.cpp`); the sonar decoy registers itself as a unit of
  type 200 ([weapons.md](weapons.md)); flak crews get the targets of types 300..306
  ([commands.md](commands.md)).

Source comments that still use other names, kept because comment text can change compiled
objects: `SimData/SimExternalData.h` (the range table and the predicate names), the predicate
names in `SH3/Pages/PageMuseum.cpp`, `Menu/RadioReports.cpp` and `Mission/MisContacts.cpp`, and
the class-filter comment in `Mission/MisEvTrigObj.h` ("100-104 submarines, 200-203 merchants").

**Realism switches.** The 17 gameplay switches of Utils.dll are indexed in this order:
0 LimitedBatteries, 1 LimitedCompressedAir, 2 LimitedO2, 3 LimitedFuel,
4 RealisticVulnerability, 5 RealisticRepairTime, 6 RealisticShipSinkingTime,
7 ManualTargetingSystem, 8 NoMapUpdate, 9 RealisticSensors, 10 DudTorpedoes,
11 RealisticReload, 12 NoEventCamera, 13 NoExternalView, 14 NoStabilizeView, 15 NoNoiseMeter,
16 NoWeaponOfficerAssist ([utils.md](utils.md)). Pages that name a switch by number use this
list.

**Game modes** (`g_gameMode`): 0 single mission, multiplayer or quick start; 1 career;
2 academy exam; 3 museum; 4 replay of a mission replay; 5 replay from the player directory;
6 loaded single-mission save; 7 loaded career save ([career-campaign.md](career-campaign.md),
[menu-pages.md](menu-pages.md)).

## The executable and its plugins

`sh3.exe` is the game: the window and frame loop, the menu pages, the career, the mission
logic, the player's sensors, contacts and TDC, the crew, the terrain and the sea. It is built
from several source folders (`SH3`, `game`, `Menu`, `menubase`, `Mission`, `Sensors`,
`sh3commands`). Around it are the engine DLLs, which sh3.exe imports, and the `.act` plugins,
ordinary DLLs that sh3.exe loads at start-up from the game folder and its parent
([game-loop.md](game-loop.md)). A plugin registers runtime classes (controllers, user data)
that the 3D data files attach to objects by name; it is never unloaded.

| Image | Role | Page |
|---|---|---|
| Kernel.dll | the 3D engine ("3D-GDS Engine"): object model, scene graph, Direct3D 9 renderer, math | [kernel.md](kernel.md) |
| property.dll | property descriptions: how controllers are edited, saved and loaded by name | [property.md](property.md) |
| FileManager.dll | paths, virtual folders, archives, `.BFI/.BFD` big files, ini files, user folders | [filemanager.md](filemanager.md) |
| MessageNet.dll | messages between objects, network IDs and the packet format | [messagenet.md](messagenet.md) |
| SimData.dll | unit classes, rosters and the in-memory mission | [simdata.md](simdata.md) |
| MissionEngine.dll | moves mission units along their routes in game time | [missionengine.md](missionengine.md) |
| StateMachine.dll | the generic state-machine engine of the crew and interior scripts | [statemachine.md](statemachine.md) |
| Utils.dll | time compression, realism settings, languages, variable sets, helpers | [utils.md](utils.md) |
| DrawLib.dll | retained-mode 2D drawing (the navigation map) | [drawlib.md](drawlib.md) |
| SH3Sim.act | unit physics, weapons and the AI commanders | [simulation.md](simulation.md), [weapons.md](weapons.md), [ai.md](ai.md) |
| SH3Collisions.act | damage zones, hits, flooding, sinking, collisions | [sh3collisions.md](sh3collisions.md) |
| SH3Controllers.act | small object controllers: floating, dials, lights, sensor parameters, guns | [sh3controllers.md](sh3controllers.md) |
| EnvSim.act | clock, sun and moon, weather, wind, waves, wakes, hull decals | [envsim.md](envsim.md) |
| CameraManager.act, CameraBehavior.act, EventCamera.act | the views and the cinematic event camera | [camera.md](camera.md) |
| Particles.act | smoke, spray and fire particles | [particles.md](particles.md) |
| EffectManagers.act | interior effects and light effects driven by the interior state machine | [effectmanagers.md](effectmanagers.md) |
| StateMachineCtl.act | state machines on crew figures: animation, speech, eyes, variables | [statemachine.md](statemachine.md) |
| LipsSync.act | crew faces: lip sync, expressions, eyes | [lipssync.md](lipssync.md) |
| anim.act | keyframe clips, value-driven clips (gauges, levers) | [anim.md](anim.md) |
| BezierWaypoint.act | smooth waypoint paths (camera paths) | [bezierwaypoint.md](bezierwaypoint.md) |
| movietex.act | movie and flip-book textures | [movietex.md](movietex.md) |
| Sound.act, SH3Sound.act | the sound layer and the game's sound logic | [sound.md](sound.md) |
| Multiplayer.act | sessions, lobbies, transport, replays | [multiplayer.md](multiplayer.md) |

`sh3.dll` is the StarForce copy protection and is out of scope, as are mod files such as
`hsie.act` ([PROJECT_STATUS.md](../PROJECT_STATUS.md)). sh3.exe also uses `Intro.dll` (the
intro movies) and `VoiceCommand.dll` (speech recognition), and looks for a menu editor plugin
and a `GameConsole` runtime class, which are used only when present.

**How the pieces talk.** Engine objects answer `Message(code, p1, p2)` with 32-bit codes
chosen per class, and find each other through the scene graph by class ID ([kernel.md](kernel.md)).
Game objects that must be replicated or saved are MessageNet objects with network IDs
([messagenet.md](messagenet.md)). Plugins reach sh3.exe's state through the scene root object
(`CGameSim`), whose fields they read at fixed offsets ([scene.md](scene.md)).

## Game loop, pages and commands

`WinMain` keeps the game single-instance, loads the `.act` plugins, copies `main.cfg` to the
user folder on the first start, plays the intro movies, starts the engine and creates `CGame`,
the root of the menu tree. Each frame measures `dt` (1/60 s when 0, at most 1/6 s), updates the
input, the sound system, the menus, the multiplayer master (32 sub-steps), MessageNet and the
animated materials, then renders. Without window focus a 16 ms timer keeps the simulation
running without rendering ([game-loop.md](game-loop.md)).

Everything on screen is a **menu page**: the main menu, the career screens, the in-game
stations and the HUD bar. Pages are registered by id (the top byte of every control id on the
page, for example 0x63000000 main menu, 0x6b000000 the game, 0x67000000 the barracks) and built
either from built-in defaults or from a menu editor layout file `data/menu/menu_<w>_<h>.ini`.
The widget toolkit (items, buttons, lists, sliders, fonts, the string table) is the `menubase`
library ([menubase.md](menubase.md)); the game-specific screens are in the `Menu` library
(maps, periscopes, dials, radio reports; [menu.md](menu.md)) and in `SH3/Pages`
([menu-pages.md](menu-pages.md), [stations.md](stations.md)). Menu space is 1024 x 768 with y
up.

Every player action is a **command** (`CMD_...`, 299 of them). Keys, menu buttons, voice
phrases and the crew orders all post commands; a command is accepted only in the current input
context ("Game", "Pause", "Console", ...), queued (32 per frame) and offered to every handler
family (boat, camera, menus, sound, reports, crew orders). Key bindings and contexts come from
`data/cfg/Commands_<language>.cfg` ([commands.md](commands.md)).

## Career and campaign

A career is a sequence of patrols. The player picks a start year and a flotilla
(`data/cfg/Flotilla.cfg`: bases with date ranges, boats per year, start renown); the boat type
is 0 type II, 1 VII, 2 IX, 3 XXI. Between patrols the boat stays at least `[TIME]
NbDaysInBase` days in port (`data/cfg/basic.cfg`); refits, transfers and boat changes cost days
as well. No patrol starts at the end of the war (the test is against 8 May 1945, field by
field). The patrol area is one of five random names of the flotilla's table for the date
([career-campaign.md](career-campaign.md)).

At the end of a patrol the **renown** of each destroyed unit is the side factor
(`[RENOWN] NEUTRAL / ALLIED / AXIS`) times the class's renown value times a realism factor
`0.25 + 0.0075 x realism %`, plus objective bonuses. The boat docks at a friendly base within
25,000 map units (25 km); at 100 % realism a boat that ends a patrol away from a base ends the career. The career
also ends when the patrol renown falls below `[RENOWN] EndCampaign` or the war is over. The
player's **rank** follows renown thresholds (`[PLAYER_RENOWN] RankLevel%d`); player **medals**
follow the summed patrol experience (`MedalScore0..6`) and patrol records (tonnage, hull
integrity, crew losses). The career state of all patrols is one large object, `CGameInfo`,
saved to `Patrols.cfg`, `Careers.cfg` and `Crew_Career_<n>.cfg` in the player's folder under
`<My Documents>\SH3\data\cfg\Careers\` ([career.md](career.md)).

Between patrols the player spends renown on the boat: a new boat class, conning tower, guns
(mounts M01, A01, A02, S01..S03), torpedoes per tube and reload slot, equipment and hull
coatings; each purchase advances the calendar ([uboat-upgrades-equipment.md](uboat-upgrades-equipment.md)).
A flotilla transfer is granted after `NbPatrolsInFlotilla` patrols or `NbMonthsInFlotilla`
months in the current flotilla. The naval academy runs exam missions graded 1..4; the museum
shows the unit classes; single missions and the U-boat aces table are on the same pages.

## The crew

The boat carries up to 121 crew records: 13 officer posts and 108 crew slots, in grades 0..2
seamen, 3..5 petty officers and 6..8 officers. Each has morale, fatigue, health, experience,
up to three specialisations and medals. The barracks page (0x67000000) is both the crew screen
and the crew simulation: every game day or 600 s of game time it updates fatigue and morale,
heals the wounded when a medic is in the quarters, and rates each station (bridge, sonar and
radio rooms, diesel and electric rooms, torpedo rooms, deck gun, flak, damage control) at
efficiency level 0, 0.33, 0.66 or 1 from the effectiveness of the men there against the
`[COMPARTMENT]` thresholds of `basic.cfg`. The efficiency feeds the sensors, the reload times
and the repair rate. Hits on a compartment wound or kill its crew; a compartment is repaired at
`crew strength x 0.2` (damage per minute, as the time display reads it)
([crew-barracks.md](crew-barracks.md)).

At the end of a patrol each man gains `1 + ships sunk + aircraft / 3 + tonnage / 10000`
experience; promotions (up to 4 per patrol by renown steps) and crew medals (by tonnage steps)
are handed out in the barracks ([career-campaign.md](career-campaign.md)).

During a patrol the crew speaks and writes the log: messages are queued per station category
(6 categories, 100 templates each) by priority and dropped after their timeout, and a report
state machine checks the damage, the depth, new contacts and the danger range of enemy ships
every 10 s of game time ([career.md](career.md)). The officers also carry out standing orders
(attack turns, gun targets, torpedo target choice, manning the guns) through the crew AI tasks
([crew-ai.md](crew-ai.md)). The 3D crew figures stand at dummy nodes of the boat models and
are animated by state machines ([statemachine.md](statemachine.md), [lipssync.md](lipssync.md)).

## The simulation

**Units.** Ships, submarines, aircraft and shore batteries are controllers of SH3Sim.act on
scene objects ([simulation.md](simulation.md)). Each is a rigid body (inverse mass and box
inertia) integrated in sub-steps of at most 1/30 s. Floating units (`obj_Hydro`) have 6 hydro
points by default with buoyancy and quadratic drag per point against the moving sea surface; a
unit below 500 m is destroyed. A ship's hull drag is derived so that full engine power balances
it at `max_speed`; the shaft follows the order with a lag and rudders turn at 10 deg/s. The
submarine adds diesel and electric drive (the diesels need the air intake, open above the
submerged draught + 1.5 m or at snorkel depth), fuel and battery stored as energy so that the
configured ranges come out of the physics, ballast, dive and trim tanks, compressed air and an
automatic depth keeper. Realism switches 0, 1 and 3 turn the battery, compressed air and fuel
limits on.

**Damage.** SH3Collisions.act owns the damage model ([sh3collisions.md](sh3collisions.md)).
A ship model has damage zones (spheres and boxes) whose types come from `Data\Zones.cfg`
(multiplier, armour, hit points, flooding time, cargo). A shot is rolled (explosive force
between MinEF and MaxEF, armour penetration +-`Penetration Threshold`), damages the zone it
hits and, with a splash radius, the zones around it (full force to MinRadius, falling to 1/16 at
MaxRadius). The hull loses hit points; a hull at 0 hit points sinks and is removed 30 s later.
Below crush depth (zones from 80 %, the hull from 70 %) pressure damage grows to `CrashSpeed`
hit points per second. Leaking zones flood at `1/FloodingTime x leak` per second; destroyed
ammunition or fuel cargo explodes and can damage nearby ships; a heavy hit near the waterline can
break a ship in two. Collisions with other ships and grounding on the terrain (200 m cells)
turn the lost kinetic energy into damage. Sinking ships shed floating debris.

**Replication.** Each unit has a master machine that posts its state (position every 4-5 s,
faster after changes); the other machines run the same physics and blend towards the master.

## Sensors and detection

There are two detection models.

The **player's side** (sh3.exe, [sensors.md](sensors.md)) reads the sensor parameters of each
`SensorData` controller (SH3Controllers.act, [sh3controllers.md](sh3controllers.md)): type
(visual, radar, sonar, hydrophone, radar warning, radio direction finding), ranges, height
windows, bearing and elevation sectors and the sweep. Per frame and sensor the detection rate
starts at `1 / sweepPeriod` and is multiplied by fog, light, waves, range, aspect, own and target
speed, noise, sensor height and crew efficiency terms whose factors come from
`Data/Cfg/Sensors.cfg`; most terms apply only with the realistic sensors switch. A sensor
detects when `rate x dt >= random(0, 1)`. Other units and the terrain can block the line of
sight. A sensor with 60 % damage or more is useless.

The **AI units** (SH3Sim.act, [ai.md](ai.md)) carry up to four `obj_Sensor` coverages (lookout,
radar, hydrophone, sonar). Every 0.7-1.3 s each enemy is tested: a probability from range and
sensitivity, multiplied by height, fog, light, waves, target area, target and own speed and
noise terms (factors in `Data/Cfg/Sim.cfg`), drives an exponential random draw; a contact
already held is redetected 200 times faster. Contacts are kept as "lost" for `Lost contact time`
(15 minutes by default) and dead-reckoned.

Everything the player's side detects or hears on the radio becomes a **contact** in sh3.exe's
contact list: up to three samples, a sensor-flag set, a lifetime (60 s for visual or radar
reports, 600 s for imprecise sensors, up to 48 h for radio reports; `Data/Cfg/Contacts.cfg`)
and, unless seen or reported by radio, only the guess "warship" or "merchant"
([contacts-targeting.md](contacts-targeting.md)).

## Weapons

**Torpedoes** ([weapons.md](weapons.md)) come in 11 types (`T_I` .. `T_XI`, including the FAT
and LUT variants), run by straight, pattern (LUT, FAT) and acoustic runner classes. A torpedo runs at its depth setting (1..25 m), turns
onto its gyro course after 10 m with a 95 m turn radius (gyro limit 95 degrees before May 1941,
135 after), and stops as a dud past the range of its speed setting. The pistol arms after
150-400 m depending on the type; a contact hit is a dud with a probability that rises with the
impact angle; the magnetic pistol fires when the torpedo passes its closest point to a hull;
premature detonations depend on the sea state. With the dud-torpedo switch off these
probabilities are a quarter. LUT and FAT torpedoes zig-zag in legs (800 m, or the FAT's
`Ladder` lengths).

**The TDC** ([contacts-targeting.md](contacts-targeting.md), [stations.md](stations.md)) holds
the observed bearing, range, angle on the bow and speed and the solution inputs; it computes
the gyro angle per tube for the selected torpedo speed. Without manual targeting the solution
locks automatically inside the envelope 300-1000 m, gyro +-15 degrees, AoB 45-100 degrees. With
manual targeting the player measures range with the stadimeter (mast height / tan of the
angle, at most 9000 m) and speed with the stopwatch ([menu.md](menu.md)). The tube system loads
tubes from the internal reloads and transfers external torpedoes, slower with realistic reload.

**Guns** fire shells with linear air drag, solved per gun so that a shell fired at the gun's
`Range` angle lands at its range. The deck gun (AP, HE, star shells) and the flak (AA rounds
with time fuses) are manned by crew stations and aimed by the crew AI or the player.
**Depth charges** sink at their fall speed to a set depth (+-5 m by default) and push units
inside their range (30 m by default); escorts drop them from racks, throw them with K-guns and
fire hedgehog salvos of 24 bombs. Aircraft drop bombs that behave like depth charges. The
U-boat's sonar decoy (Bold) floats for 15 minutes with a large apparent sonar surface.

## AI

**Ships** ([ai.md](ai.md)) follow their group's waypoints and formation stations, avoid
collisions and shallow water, spot torpedo wakes and evade, and choose targets by a priority
table, the number of attackers and the range. A submarine contact makes a formation leader form
an anti-submarine group (hunt, search, or a night search ahead of the convoy) for up to an hour;
the attack run leads the contact by the charges' sinking time and drops patterns over it (charge
depth limited to 100 m before 1942, 500 m from 1942). The crew rating 0..4 gives a skill factor
0.2..1.0 that scales aim errors, delays and reload speed. A ship with 80 % damage or a list
beyond 60 degrees stops acting.

**Aircraft** attack with bombs from 25 s of cruise flight out, as level or dive bombers, and
otherwise fly their waypoints. **Gunners** pick visual targets by a priority table and fire
with errors and delays scaled by the skill; searchlights and star shells are used at night
(light level below 0.21).

The **player's crew** is not SH3Sim AI: see "The crew" above.

## Missions

A mission file (`.mis`) holds units, groups, random groups, waypoints, map zones, objectives,
triggers and events ([simdata.md](simdata.md)). **MissionEngine.dll** moves the units and groups
along their waypoints in game time (branching with a probability), deletes them after their exit
date and spawns instances of random groups every `DelayMinInterv` minutes with
`SpawnProbability` ([missionengine.md](missionengine.md)). SimData lays a convoy out as a grid
of merchants with the escorts (types 0..4) on a circle around it ([simdata.md](simdata.md)).

In sh3.exe the **mission manager** ([mission-logic.md](mission-logic.md)) turns units into 3D
objects within 34 km of a player boat and releases them beyond 36 km. Every 91 s of game time
it runs the logic step: it advances the mission engine, evaluates triggers, events and
objectives (or, in a career, the patrol orders: reach the grid square and stay 24 h), plays the
scripted campaign radio messages, spawns and despawns units and runs the **air strikes**: odds
against each side that rise when the player sends radio or contact reports or is detected, and
strikes from air bases and carriers within range (1500 km by default, `Data/Cfg/AirStrike.cfg`).

A **career patrol** is a mission built from the campaign layers (`Data/Campaigns/Campaign/`).
A **random (quick) mission** ([random-missions.md](random-missions.md)) is generated from the
same layers: the generator steps the campaign forward a day at a time (at most 186 days) until
it finds an enemy merchant convoy or warship group that fits the settings, trims the escorts
and traffic to the chosen counts, places the player boats 2-6 km ahead of it and writes the
result as an ordinary mission file.

## Environment

EnvSim.act ([envsim.md](envsim.md)) runs a GMT clock with a calendar and computes the sun, moon
(16 phases) and 500 stars for the camera's position. Weather is three cloud types, four fog
levels and rain; it changes every `WeatherRndInterval` hours by random steps scaled by the
mission's variation, and the wind turns and changes speed towards its target. In multiplayer the
master generates seasonal weather. The sea's wave parameters (scales, bump, amplitude,
reflections) are interpolated from four entries keyed by wind speed. EnvSim also draws the ship
wakes and paints damage decals on hulls.

**Time compression** is a Utils.dll manager: the player's choice is clamped every frame by the
most restrictive active cause (15 causes, limits from `main.cfg [TIME COMPRESSION]`: enemy
detected, radio report, land proximity, critical damage, 3D view and so on;
[utils.md](utils.md)). Game time advances in sub-steps of at most 1 s ([scene.md](scene.md)).

## Terrain, water and the view

The **terrain** ([terrain.md](terrain.md)) is stored as 1 x 1 degree tiles of 126 x 126 height
bytes (RLE, in the big file `Data/Terrain/Data/TerrainData.BFI`), upsampled to one sample every
200 m and corrected by a coastline mask (water at most -16 m, land at least 4 m). A 7 x 7 window
of 5 km sectors around the player is meshed, textured by a terrain-type raster and decorated
with forests, the harbours and towns of `Data/Terrain/Locations.cfg`, and the mine fields and
nets of the mission.

The **sea** ([water.md](water.md)) is a Tessendorf FFT wave patch (64 x 64, repeating every
20 s) tiled around the camera with 5 levels of detail, with crest foam, a reflection pass, an
under-water pass with its own fog and a horizon line where the camera crosses the surface. The
sun halo uses occlusion queries; water drops, blur and glare are full-screen post effects.

The **cameras** ([camera.md](camera.md)) are 28 camera types (command room, periscopes, UZO,
bridge, guns, free and external views, museum...), each a behaviour object of controllers
(free move, orbit, restricted rotation, zoom, pendulum sway, paths). The event camera shows
torpedo launches, hits and sinkings in a picture-in-picture view. Particles ([particles.md](particles.md)),
interior effects ([effectmanagers.md](effectmanagers.md)) and the controllers of
SH3Controllers.act ([sh3controllers.md](sh3controllers.md)) complete the scene.

## Sound and speech

Sound.act ([sound.md](sound.md)) plays wave, Ogg Vorbis and MP3 files through DirectSound 8
with EAX reverb; files up to 16 s are decoded whole, longer ones stream. Every sound is an entry
of the sound library `Data/Sound/SH3.sdl` (file, 3D or not, volume, pitch, range, category) and
volumes are per category (music, menu, ambient, speech, effects). SH3Sound.act chooses the
ambience by where the camera is (above or under water, interior, hydrophone), plays the engines
by shaft rpm, hull creaks by depth, sonar pings by the echo time (1482 m/s), the hydrophone along
a 10-degree beam, and the music by the boat's situation (`data/sound/music/music.cfg`). Crew
speech plays `<voice folder><phrase>.ogg`, and the same phrase name drives the lip-sync keys of
the speaker's face ([lipssync.md](lipssync.md)).

## Multiplayer

Multiplayer.act ([multiplayer.md](multiplayer.md)) contains the ubi.com game-service library
(client, server, LAN and Internet lobbies) and the SH3 layer on top: the master object, the
session state machine, barriers that start all machines together, file exchange (each player's
`PlayerSettings.cfg` and the host's mission) and replay recording. Sessions are LAN (discovery
by broadcast on UDP 18799/18798, game port 18800) or through ubi.com, for up to 8 players. Game
objects are replicated by MessageNet: the mission manager on the server posts spawns, kills and
its 91 s logic step with a random seed, so all machines compute the same mission. The menu
pages of sh3.exe (lobbies, host setup, session room, chat, results) are in
[multiplayer-pages.md](multiplayer-pages.md).

## Data files

All configuration and data files are ini-style text read through FileManager.dll's `CIniFile`
(case-sensitive sections and keys; a file starting with byte 0xAE is scrambled,
[filemanager.md](filemanager.md)). The main ones:

| File | Read by | Page |
|---|---|---|
| `<My Documents>\SH3\data\cfg\main.cfg` | settings, video, sound, time compression limits, player | [game-loop.md](game-loop.md), [scene.md](scene.md) |
| `data/cfg/basic.cfg` | renown, ranks, medals, crew, compartments, boats, torpedoes, guns, equipment | [career.md](career.md), [crew-barracks.md](crew-barracks.md), [uboat-upgrades-equipment.md](uboat-upgrades-equipment.md) |
| `data/cfg/Flotilla.cfg`, `UboatAces.cfg`, `medals.cfg`, `submarine.cfg` | the campaign | [career.md](career.md) |
| `Data/Cfg/GameplaySettings.cfg` | realism presets and weights | [utils.md](utils.md) |
| `Data/Cfg/Sim.cfg`, `Sensors.cfg`, `Contacts.cfg`, `CrewAI.cfg`, `AirStrike.cfg` | AI and player detection, contacts, crew AI, air strikes | [simulation.md](simulation.md), [sensors.md](sensors.md), [contacts-targeting.md](contacts-targeting.md), [crew-ai.md](crew-ai.md), [mission-logic.md](mission-logic.md) |
| `Data\Zones.cfg` | damage zone types | [sh3collisions.md](sh3collisions.md) |
| `data/cfg/Commands_<language>.cfg` | commands and keys | [commands.md](commands.md) |
| `Data/<Kind>/<Class>/<Class>.cfg` (+ `.eqp`, `.sns`), `Data/Roster/` | unit classes, equipment, sensors, named units | [simdata.md](simdata.md) |
| `*.mis` | missions and campaign layers | [simdata.md](simdata.md) |
| `data/Library/*.dat`, `.sim`, `.dsd`, `.zon`, `.cam`, `.val` | 3D objects and their controllers | [scene.md](scene.md) |
| `Data/Terrain/...`, `Data/Env/Env.cfg` | terrain and sea types | [terrain.md](terrain.md), [scene.md](scene.md) |
| `data/menu/...` | menu layouts, maps, dials, fonts, strings | [game-loop.md](game-loop.md), [menu.md](menu.md), [menubase.md](menubase.md) |

The 3D object files (`.dat`, `.sim`, `.zon`, ...) attach controllers to objects by runtime class
name and store their properties as named records, so a controller's property names in these
pages are the names a data file uses ([property.md](property.md)).
