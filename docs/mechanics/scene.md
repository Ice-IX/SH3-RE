# The game world: CGameSim, scene loading, simulation step, environment (sh3.exe)

`CGameSim` is sh3.exe's 3D game world: the object the menus show in their 3D views and that
runs the simulation while a mission is played. This note covers it and the smaller pieces of the
sh3.exe game library that hang off it. Names are reconstruction guesses unless stated.

Source: `src/silenthunter_root/silenthunter3/src/game/` (files below):

| File | Contents |
|------|----------|
| `scene.h`, `scene.cpp`, `scene_decls.h` | `CGameSim`, the scene loader `CSceneLoader`, unit model library, crew figures, sky set-up, render passes |
| `Env.h/.cpp` | `CSeaEnv` (sea types, `Data/Env/Env.cfg`) and the terrain types |
| `GameInfoSensor.h/.cpp` | controllers that feed torpedo and detection state into `CGameInfo` |
| `ConfigureMan.h/.cpp` | crew figures' rank decorations (`Ranks.ini`) |
| `font.h/.cpp` | bitmap fonts |
| Terrain, locations, mine fields | see [terrain.md](terrain.md); sea, sky, sun halo, post effects: [water.md](water.md) |

How `CGame` creates `CGameSim`, the frame loop and the menu pages are described in
[game-loop.md](game-loop.md); the career / game-state object `CGameInfo` in
[career.md](career.md); the simulation units (SH3Sim.act) in [simulation.md](simulation.md).

## Units

Scene positions are in units of 10 m (mission unit positions in metres are multiplied by 0.1;
terrain map units are metres with 120000 per degree, see `terrain.md`). Headings in the mission
data are degrees.

## Construction

`CGameSim::CGameSim` (called once by the game):

* reads `[VIDEO]` of the main config: `TextureResolutionHigh` (default yes), `ParticleDensity`
  (0..100, default 100, kept as 0..1), `HideParticlesNearView` (default no; toggled in game with
  Ctrl+P and written back to the config by the destructor);
* creates the scene loader and installs the engine's file-loader hook, loads the **object
  library** (`LoadObjectLibrary`: every `*.dat`, `*.dsd`, `*.sim`, `*.zon`, `*.cam`, `*.val` in
  `data/Library`, then `data/Animations/*.anm`; the loaded objects, geometries and materials are
  kept apart from the engine's global lists; load problems are collected and reported once in a
  message box, details in `Game.log`);
* creates SimData (platforms etc.), the mission object, the terrain (`CTerrain`), the mission
  unit configuration, the crew AI, the collision manager `SH3ColManager`, `CGameInfo`, the
  network id manager and messenger;
* loads the post-effect textures and the 15 time-compression factors from `[TIME COMPRESSION]`
  of the main config.

## Loading a mission scene (`LoadScene`)

1. `DynamicShadow` objects are suppressed while loading unless `[VIDEO] DynamicShadows` is on
   (the runtime class is renamed for the duration).
2. `data/scene.dat` (objects without an owner are an error), `data/scene.sim`, `data/scene.dsd`.
3. The mission is cleared and loaded into `CGameInfo`; the player unit is set up; the game clock
   is set from the mission's start date and time.
4. Units are initialised (random seed), crew names applied.
5. If the player is more than 20 water tiles from the origin, the world node is moved by whole
   water tiles (keeps coordinates small; see below).
6. The player submarine's interior: `<class>_CR`, `<class>_RR`, `<class>_CT` with `.dat`, `.sim`,
   `.dsd`, `.cam` each (loaded unlit).
7. `data/IntroCam.dat`; two `CSiblingSwitch` nodes; the last one, `LastAction`, separates the
   objects updated in each simulation sub-step (everything behind it) from the rest.
8. Sea and sky colour tables for the mission's sea type (`CSeaEnv`, below); `SkyColor` is moved
   under the sky.
9. Terrain cleared and reset (mine fields and nets from the mission units), crew AI started,
   units spawned.
10. The camera starts at the player; a 3 s colour fade overlay starts (unless one is running); the terrain sector node is
    created at the world origin and the first terrain window is built.

`LoadMuseumScene` is the same without the submarine interior (used by the museum pages).
`CreateUnitObject` clones a unit's class model, places it (position * 0.1, heading), replaces the
`cfg#<key>` equipment nodes and materials with the configured equipment / textures, gives the
player unit the sensors render controller and links a `CUnitInstance` back to the mission unit.
`LoadUnit` loads a unit class (`<file>` with the six extensions above) into the model library;
units of types 0..13, 100..104, 300..306, 400..408 can get a `GameInfoMonitoringSensors`
controller (below).

## The simulation step (`CGameSim::Action(dt)`)

* Nothing happens while the current time compression equals that of level 0 *(presumably the
  pause)* and dt is not 0, unless the scene is marked dirty.
* **Floating origin.** When the player is more than 20 water tiles from the world origin, the
  world node is moved in whole water tiles (so the periodic sea stays continuous) and every
  object is told the offset (scene messages 3 / 4, object message 0x4a342cbd).
* **Sub-steps.** The game time to simulate is `dt * time compression`. It is cut into steps of at
  most 1 s (a remainder under 0.01 s is merged into the last step). Each step updates the crew
  AI, every object behind `LastAction`, the collision manager, the mission units' logic, the depth
  reports of `CGameInfo`, the time-compression manager and the network messenger.
* After the steps: terrain (`CTerrain::Update`, see `terrain.md`), all objects, material
  animations, the game clock (`SYSTEMTIME`, advanced by the simulated milliseconds), and
  `CGameInfo::UpdateReports`. Optional object statistics are gathered.

Scene messages answered by `CGameSim::Message`: 10 = camera under water, 11 = current time
compression factor, 12 = compression above level 3, 13 = particle density, 14 = hide particles
near the view, `'merg'` = merge (load) a scene file.

## Rendering

`DrawMuseum` (the main scene render, also used by the museum pages) orders terrain node, sky and
water last, computes the water horizon (under-water test), renders the reflection texture, draws
one or two passes (under water / above water, see `water.md`), the sun halo, the fade overlay
(`m_848` countdown between two colours, cubic), optional statistics text, then the post effect.
Fog: above / under water ranges from the sky's environment data, relative to the fog distance; in
an interior sector the sector's own `FogParameters` user data is used.

## Sea types (`Data/Env/Env.cfg`)

`CSeaEnv` reads `[Environment]` `SeaTypesNo` (1), `SeaTypeImageDimX` / `SeaTypeImageDimY`
(4320 / 2160), `LandIDX` (255), `DefaultSeaType` (0). `GetEnvColors(type)` / `GetSkyColors(type)`
return `Data/Env/<file>` from `[EnvColors]` / `[SkyColors]` key `SeaTypeNN`, or the defaults
`Data/Env/EnvColors00.dat` / `SkyColors00.dat`. `LoadScene` passes the mission's weather / sea type
byte (`CMission` +0x2784). The sea-type map dimensions are read but no map lookup is in this
code *(uncertain where it is used)*.

## Game-state monitors (`GameInfoSensor.cpp`)

Two controllers report simulation events to `CGameInfo` (the career / mission state, see
[career.md](career.md)); both stop updating when `CGameInfo` +0x1fea58, the report and patrol
state, reaches 0x4e (from 0x4e on the boat is lost; see
[career.md](career.md#crew-messages-and-reports)):

* **`GameInfoTorpedo`** is the torpedo controller (attached by code outside this directory;
  each instance follows one torpedo). It counts torpedoes in the water (`CGameInfo`
  +0x1fea68), those still running at a known target (+0x1fea6c, peak in +0x1fea78), keeps a list
  of live torpedoes ordered by target range (torpedoes without a target after them, by running
  time) and replicates itself over the network (message type 0x8ca0: target id and running time).
* **`GameInfoMonitoringSensors`** sits on unit models loaded with sensor monitoring. Each frame
  it looks for the unit's detection of the player boat in its sensors node and sets the
  "detected" flags in `CGameInfo` (detection bit 1 = visual, 8 = active sensor; surface ships,
  i.e. warships 0..13 and merchants 100..104, set different flags from the other units, and their
  active detection also requires sensor 3 within its maximum range).

## Crew figures and rank decorations (`ConfigureMan.cpp`)

`CGameSim::CreateFigure` builds a 3D crew member from a body model (its `Body` part), a head
model under the body's `DMY_Head` dummy and an optional extra model (headgear), each with its
texture (and a bump map `...B.tga` next to it). A body material without texture becomes a
256 x 32 render target for the rank decoration. `InitRanks(dir)` loads `<dir>/Ranks.ini` and its
`[RANKS] TgaFile` (must be 256 x 128). `DrawRank(rank, crop)` paints section `RANK n` into the
figure's target: `SDim` and `SCropN` give the source size and origin in the rank texture, `DDim` /
`DCrop` the destination (fractions of the target), `Rot` quarter turns. `SetLight` copies the
game's light set into the figure parts' lighting controllers.

## Fonts (`font.cpp`)

A font is a TGA texture plus a binary `.off` table with the same name: int glyph count, int
spacing, int line height, then per glyph a character code and int x, y, w, h in texels
(characters 0x20..0xff). The space glyph is derived from character 0x7f, else `0`, else half the
widest glyph. Text may contain markup between backticks: `` `C0xAARRGGBB` `` sets the colour
(`` `C` `` restores the base colour), `` `Tn` `` sets a tab position in pixels. `Render` wraps
text into a box (character or word wrap, at most 1024 lines), aligns it (centre / right /
vertical centre / bottom) and can start at any line.

## Open points

* Many `CGameSim` members (`m_7e8`, `m_7f0`, `m_820`, `m_930`, `m_940`) are known only by how
  they are used.
* `IsInRange` compares an object's floats at +0xb0 / +0xb4 with the mission value +0x2778 (career)
  or the sea's `m_windSpeed` field; what this tests is not established.
