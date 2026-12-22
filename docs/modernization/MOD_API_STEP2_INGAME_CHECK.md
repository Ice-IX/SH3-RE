# Mod API step 2: the in-game check

Step 2 hooked 15 filters, four simulation events and the hydrophone gain (MOD_API_STEP2_WORKPLAN.md). The tests
cover what they can without the game:

* the ModApi test (`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) runs the host and the sample mods against a
  fake game;
* the pass-through test (`src/tests/ModApi/run_passthrough.py --vs2022`) runs every hooked function of the x86
  build in an emulator, without the API's host and with handlers that pass every value through, and requires the
  same result.

This check covers what only the game can show. Part A: a state dump with the pass-through mods is bit-identical to
one without mods. Part B: the hooks run in the game (the samples count them). Part C: each filter changes the game
when a mod changes its value.

Do parts A and B on the x86 and the x64 build; part C on one of them. Results go into
MOD_API_STEP2_WORKPLAN.md's WP7 entry.

## What you need

* **A game folder** with the VS2022 build of the branch SH3-Modding-API (`build_vs.cmd`, x86 or x64; the whole set
  of images of one build), as in step 1's check (MOD_API_INGAME_CHECK.md).
* **The sample mods of the same machine type:**

  ```
  python -I src\mods\samples\build_samples.py <out>            for the x86 game
  python -I src\mods\samples\build_samples.py <out> --x64      for the x64 game
  ```

  `<out>` now also holds `filter_demo.sh3mod.dll` and the folder `filter_demo\` with its `settings.ini`.
* **`communitypatches.ini`** with the state dump switches:

  ```
  [Debug]
  StateDump=1
  StateDumpSeconds=60
  StateDumpPause=1
  ```

## Part A: the state dump with and without the pass-through mods

As step 1's part A: a **new single mission**, started the same way every time, nothing touched until
`statedump_1.txt` appears and the game pauses; then quit and rename the dump. Pick a mission with a convoy or an
escorted group in it (the group filters are asked while the mission loads) and, if you can, rain or a storm in
its weather.

| Run | Mod files next to sh3.exe | Dump |
|---|---|---|
| A1 | none | `A1.txt` |
| A2 | none (a second time: the build repeats itself) | `A2.txt` |
| A3 | `sim_sample.sh3mod.dll` and `hud_sample.sh3mod.dll` + `hud_sample\` | `A3.txt` |
| A4 | the files of A3, and `filter_demo.sh3mod.dll` + `filter_demo\` (its settings unchanged: `Filters=none`) | `A4.txt` |

```
python re\tools\statedump_compare.py A1.txt A2.txt
python re\tools\statedump_compare.py A1.txt A3.txt
python re\tools\statedump_compare.py A1.txt A4.txt
```

Each comparison must give 0 differences. In A3, `sim_sample` has a pass-through handler on all 13 simulation
filters and `hud_sample` on the two presentation filters, so every hook of the game runs its mod side and must
still change nothing. If A1 and A2 already differ, send all four dumps.

## Part B: the hooks run in the game

Use A3's folder (`sim_sample` and `hud_sample`) with `StateDump=0`. Play the same mission for a few minutes, or a
career patrol until you meet ships: let time compression run, dive and crash dive once, look through the periscope
at a ship, and let a ship or an aircraft attack you if you can. Then end the mission (or quit to the menu).

In `SH3Mods.log`, `sim_sample`'s mission-end lines list how often each filter was asked and how often each event
came:

* `pass-through filters: 0 0 ...` at startup: all 13 registrations accepted (0 = SH3MOD_OK);
* `filters asked: light N, light colour N, moon phase N, colour table N, fog objects N, fog sea N, sensor range N,
  crash dive N, group spacing N, group slot N, weather N, lightning N, sea type N`: every filter you gave a
  chance should be above 0: ambient light, light colour, environment colour, the two fogs and the sensor range in
  any mission; the moon phase at the start; the crash dive after a crash dive; the group spacing and slot with a
  group in the mission; the sea type once per mission load; the weather after one weather period of game time
  (several hours: use time compression); the lightning in any mission (it is asked every environment update);
* `events: weapons fired N, explosions N, groups arranged N, weather changes N`: above 0 for what happened.

`hud_sample`'s startup line says `cloud texture filter 0, ambient volume filter 0` (both registrations accepted).

Report the lines, and any filter that stayed at 0 though you did what asks it.

## Part C: each filter changes the game

Copy `filter_demo.sh3mod.dll` and `filter_demo\` next to `sh3.exe` (without the other samples) and set
`StateDump=0`. In `filter_demo\settings.ini` set `Filters=` to one name (or a few that don't hide each other),
start the game, and check the effect. `filter_demo\filter_demo.log` gets one line per filter at its first change
(the game's value and the new one) and a count at each mission end.

| Filters= | What to see |
|---|---|
| `LIGHT_COLOR` | the boat, the crew and other ships are lit red (the sun and the ambient light lose most of their green and blue). The sky, the clouds and the sea keep their colours: the game takes those from the colour tables (`ENV_COLOR`), not from the scene's lights |
| `ENV_COLOR` | the fog and the haze at the horizon turn magenta |
| `FOG_OBJECT` | ships disappear into the fog at a quarter of the usual distance |
| `FOG_SEA` | the sea surface fades into the fog much closer to the boat |
| `MOON_PHASE` | at night the moon is full |
| `AMBIENT_LIGHT` | nothing on the screen; the log line shows the light level x0.1 (the AI's night rules now see night) |
| `SENSOR_RANGE` | your watch reports ships much later (visual range x0.25); enemy escorts find you from much farther |
| `CRASH_DIVE` | a crash dive (C) stops at 30 m keel depth instead of the usual depth |
| `GROUP_SPACING` | a convoy on the map is three times as spread out |
| `GROUP_SLOT` | the ships of a formation sit 300 m to starboard of their usual places (the map) |
| `WEATHER` | at the next weather change (hours of game time: use time compression) a storm comes: rain clouds, heavy rain, strong wind |
| `LIGHTNING` | lightning flashes in any weather |
| `CLOUD_TEXTURE` | under rain clouds the sky shows the clear weather's clouds |
| `AMBIENT_VOLUME` | the ambient sounds (sea, wind, the boat's interior, the hydrophone noise) are very quiet |
| `HYDROPHONE` | the hydrophone gain at the patrol start is 80 (the hydrophone station's dial), not 90 |
| `ENV_PROFILE` | the sea and sky colours of the sea type `SeaType=` (80 by default: the Mediterranean tables in GWX's and OneAlex's `Env.cfg`, which also have 00 Atlantic and 150 Arctic). A type without tables in `Env.cfg` is refused: `SH3Mods.log` says so and the mission's colours stay |

Report: per filter, seen / not seen, with a screenshot where it shows on the screen, and the log file.
