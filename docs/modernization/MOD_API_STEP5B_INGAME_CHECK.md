# Mod API step 5B: the in-game check

Step 5B (API 0.5) added fog in rain and the rain's intensity for a weather provider, snow, the sea (`SeaHeight`,
`GetSeaPatch`, `SH3F_WAVE_PARAMS`), the optics (`GetOptics`, `SH3EV_VIEW_CHANGED`, `SH3EV_MAST_MOVED`,
`SH3F_GAME_LENS_EFFECT`), the sky (the sun's and moon's bearings, `SH3F_STARS`, `SH3F_CLOUD_LIGHT`,
`SH3F_SUN_VISIBILITY`) and the lightning (`SH3F_LIGHTNING_STRIKE`, `SH3EV_LIGHTNING`, the `Lightning.*` tunables)
(MOD_API_STEP5_WORKPLAN.md). The tests cover what they can without the game:

* the ModApi test (`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) runs the host and the sample mods against a
  fake game: the new calls, events and filters, the tunables, and the new sample `sky_sample`;
* the pass-through test (`src/tests/ModApi/run_passthrough.py --vs2022`, also `--teeth`, `--effects` and the new
  `--provider`) runs every hooked function of the x86 build in an emulator. `--provider` adds a weather provider
  that gives the game's own targets back with the fog-in-rain and intensity flags set: the game must not change.

The fake game cannot show the real values: what the optics see, the sea's height, the drawn sky, the rain. This
check does, with two samples:

* `sky_sample` (presentation): Ctrl+Shift+6 logs the optics, the sea and the sky; Ctrl+Shift+7 turns a sky demo
  on and off (off at the start); it logs the view changes, the masts and the lightning strikes.
* `weather_sample` with its new mode `drizzle`: a light rain (intensity 0.25) under fog 1, where the game would
  have fog 3 while it rains.

Part A: a state dump with `sky_sample` is bit-identical to one without mods, its demo on or off. Part B: the
optics and the sea. Part C: the events. Part D: the sky demo. Part E: the drizzle. Part F: the lightning.

Do part A on the x86 and the x64 build; parts B to F on one of them. Results go into MOD_API_STEP5_WORKPLAN.md's
B7 entry.

## What you need

* **A game folder** with the VS2022 build of the branch SH3-Modding-API (`build_vs.cmd`, x86 or x64; the whole set
  of images of one build), as in the earlier checks.
* **The sample mods of the same machine type** (`python -I src\mods\samples\build_samples.py <out> [--x64]`).
  `<out>` now also holds `sky_sample.sh3mod.dll` (no settings file). Each part says which mods go next to
  `sh3.exe`.
* **`communitypatches.ini`** with the state dump switches for part A, as in step 2 (`[Debug] StateDump=1`,
  `StateDumpSeconds=60`, `StateDumpPause=1`).

## Part A: the state dump with the sample loaded

As step 2's part A: a **new single mission** with ships near the start, started the same way every time, nothing
touched until `statedump_1.txt` appears (except the keys in the table); then quit and rename the dump.

| Run | Mod files next to sh3.exe | Dump |
|---|---|---|
| A1 | none | `A1.txt` |
| A2 | none (a second time: the build repeats itself) | `A2.txt` |
| A3 | `sky_sample.sh3mod.dll`, no key pressed | `A3.txt` |
| A4 | `sky_sample.sh3mod.dll`, **Ctrl+Shift+7** (the demo on) right after the mission starts, **Ctrl+Shift+6** pressed three or four times before the dump | `A4.txt` |

```
python re\tools\statedump_compare.py A1.txt A2.txt
python re\tools\statedump_compare.py A1.txt A3.txt
python re\tools\statedump_compare.py A1.txt A4.txt
```

All three must give 0 differences: the demo changes only what is drawn (the stars' twinkle by day comes from the
host's own random numbers), and the reads change nothing.

## Part B: the optics and the sea

`StateDump=0`, only `sky_sample.sh3mod.dll` next to `sh3.exe`. A patrol or a single mission, surfaced, some
waves. Press **Ctrl+Shift+6** in each of these and note the `optics:` line:

1. **The bridge**: `bridge (5)`, zoom 1.0, the eye a few metres above the water.
2. **The binoculars**, then the **UZO**: `binoculars (6)` / `UZO (18)`, the zoom the game's (the binoculars' and
   the UZO's power).
3. **The attack periscope**, at periscope depth, raised fully, then zoomed (the periscope's zoom key): `attack
   periscope (2)`, `attack periscope 1.00 raised`, its head above the water; the zoom changes with the key.
   Lower it part way: the raised fraction and the head follow; the head turns negative under water.
4. **The observation periscope** (a boat that has one): `observation periscope (27)` (if the line says `other (N)`, note N: the camera the game uses there), its own mast.
5. **A boat with a snorkel** (later in the war), if you have one: the snorkel's raised fraction and head; a boat
   without one shows `snorkel -1.00`.
6. **A map or the crew page**: `scene 0` (a full-screen page); back in the 3D view `scene 1`.

Each press also logs:

* `sea under the camera: A m (nearest vertex), B m (bilinear)`: a few tenths of a metre to a few metres, more in
  heavy seas; it changes from press to press as the waves pass.
* `sea patch: P x P m, heights L to H m`: the waves' range; larger in a storm (part F's storm), small in calm.
* `sky: sun .. deg up at bearing .., moon .. deg up at bearing .. (..% lit)`: compare the sun's bearing with where
  it stands in the view (the compass on the bridge or the periscope's bearing scale): east in the morning, south
  at noon (north of the equator), west in the evening.

Report the lines per step and anything that does not fit what you see.

## Part C: the events

As part B, without pressing keys:

* **Views.** Change between the bridge, the periscope, the binoculars and a map: `view: <before> -> <after>`, the
  map with `, a full-screen page`, back with `, the scene back`.
* **Masts.** Raise the attack periscope at periscope depth: `mast: the attack periscope starts moving`, then
  `breaks the surface` as its head comes out, `stops` at the top. Lower it: `starts moving`, `goes under`, `stops`.
  The same for the observation periscope and the snorkel where the boat has them. Diving with a raised periscope:
  `goes under` without `starts moving`.

Report: seen / not seen per line, a few lines.

## Part D: the sky demo

As part B. Press **Ctrl+Shift+7**: `sky demo on`.

1. **Stars.** At night (time compression to a clear night): the stars are larger than with the demo off (press
   Ctrl+Shift+7 twice to compare). By day: no stars either way.
2. **Moonlit clouds.** At night with the moon up (part B's `sky:` line: the sun below 0, the moon above): the
   clouds are lit pale blue from the moon's side; with the demo off they are as the game draws them at night.
3. **The sun in the optics.** By day under rain clouds (weather_sample's `storm` mode, part F, or a stormy
   mission), in the periscope, binoculars or UZO, looking towards the sun: no sun disc and no glare. On the bridge
   the sun is as the game draws it.
4. **Lens drops.** Surface, or raise the periscope through the surface: with the demo on no water drops run down
   the view; the blur of diving under stays.

Report what you saw per step (screenshots welcome: with and without the demo).

## Part E: the drizzle

`weather_sample.sh3mod.dll` and its folder next to `sh3.exe`, `weather_sample\settings.ini` with `Mode=drizzle`
(and `sky_sample` if you like). A new single mission or a patrol.

1. **The start.** `SH3Mods.log`: `mode drizzle, weather claim granted`, then `init (drizzle): ...`. In the game:
   rain clouds, a light rain (thinner than the game's light rain), and only a light fog: you see far, where the
   game's rain always comes with its heaviest fog.
2. **Over time.** Run time compression for an hour or two of game time: it stays light rain under light fog (the
   game's weather steps do not bring the heavy fog back).
3. **A save and a load.** Save, quit to the menu, load: drizzle again from the start of the loaded mission.
4. **The weather report** (the radio room or the weather report key): fog as the game reports fog 1.
5. **Aircraft**, if the mission has air patrols: they may fly in this rain (fog 1 or below).

Report what you saw per step.

## Part F: the lightning

`weather_sample.sh3mod.dll` with `Mode=storm`, and `sky_sample.sh3mod.dll`. A new single mission.

* Strikes are visible now and then; each one placed gives `lightning: D m away at bearing B (in view); thunder in
  T s` (`(in view)` only when it is in the camera's view). D is 1200 to 1800 m (the game's distances); the bearing
  matches where you saw the flash; a thunder sound, if the game plays one, comes after about T seconds.
* With the camera turned away from the strikes, lines without `(in view)` still come, less often (the game keeps
  three in ten of those).

Report a few lines and whether the bearings match the flashes.

## Part G: the sky render log (for step 5C)

Step 5C's sky layer has to draw between the sky dome and the ships, and the order the engine draws them in is in
the part of the engine that was never reconstructed. This run writes down the scene tree the engine walks.

1. `communitypatches.ini`: `[Debug] SkyRenderLog=1` (and `StateDump=0`). `sky_sample.sh3mod.dll` next to
   `sh3.exe` (the log runs while a mod watches the view; nothing is drawn or changed).
2. Start a single mission at sea with ships in sight; stay a few seconds on the bridge. Then load a second mission
   or a save (each new scene adds a block).
3. Quit. Send `SkyRenderLog.txt` (next to `sh3.exe`), and set `SkyRenderLog=0` again.
