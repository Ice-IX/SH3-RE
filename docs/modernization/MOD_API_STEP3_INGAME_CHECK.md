# Mod API step 3: the in-game check

Step 3 added the weather provider (`SH3OV_WEATHER`, `SetWeather`), 3D drawing in two new render layers
(`SH3RL_3D_WORLD`, `SH3RL_3D_OVERLAY`), `SH3EV_DEVICE_LOST`, and two presentation filters: the rain's look
(`SH3F_PRECIP_RENDER`) and the reports' text (`SH3F_REPORT_TEXT`) (MOD_API_STEP3_WORKPLAN.md). The tests cover what
they can without the game:

* the ModApi test (`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) runs the host and the sample mods against a
  fake game, and the DLL route of every hook;
* the pass-through test (`src/tests/ModApi/run_passthrough.py --vs2022`, also `--teeth` and `--effects`) runs every
  hooked function of the x86 build in an emulator, without the host and with pass-through handlers, and requires
  the same result.

This check covers what only the game can show. Part A: a state dump with a weather provider that passes the game's
weather through, and with a presentation mod that draws, is bit-identical to one without mods. Part B: the new
hooks run in the game. Part C: each new feature changes what you see.

Do parts A and B on the x86 and the x64 build; part C on one of them. Results go into MOD_API_STEP3_WORKPLAN.md's
WP5 entry.

## What you need

* **A game folder** with the VS2022 build of the branch SH3-Modding-API (`build_vs.cmd`, x86 or x64; the whole set
  of images of one build), as in the earlier checks.
* **The sample mods of the same machine type:**

  ```
  python -I src\mods\samples\build_samples.py <out>            for the x86 game
  python -I src\mods\samples\build_samples.py <out> --x64      for the x64 game
  ```

  `<out>` now also holds `weather_sample.sh3mod.dll` with the folder `weather_sample\` and `world_sample.sh3mod.dll`
  with the folder `world_sample\` (each with its `settings.ini`).
* **`communitypatches.ini`** with the state dump switches, as in step 2:

  ```
  [Debug]
  StateDump=1
  StateDumpSeconds=60
  StateDumpPause=1
  ```

## Part A: the state dump with and without the new samples

As step 2's part A: a **new single mission**, started the same way every time, nothing touched until
`statedump_1.txt` appears and the game pauses; then quit and rename the dump. Pick a mission with ships near the
start and, if you can, rain in its weather.

| Run | Mod files next to sh3.exe | Dump |
|---|---|---|
| A1 | none | `A1.txt` |
| A2 | none (a second time: the build repeats itself) | `A2.txt` |
| A3 | `weather_sample.sh3mod.dll` + `weather_sample\` (its settings unchanged: `Mode=game`) | `A3.txt` |
| A4 | the files of A3, and `world_sample.sh3mod.dll` + `world_sample\` (settings unchanged) | `A4.txt` |

```
python re\tools\statedump_compare.py A1.txt A2.txt
python re\tools\statedump_compare.py A1.txt A3.txt
python re\tools\statedump_compare.py A1.txt A4.txt
```

Each comparison must give 0 differences. In A3 the weather provider owns the weather: every environment update asks
it and applies the state it returns, which is the game's own, so nothing may change. In A4 a presentation mod draws
markers in the 3D scene, changes the rain's look and adds a line to the reports, which must not touch the
simulation. If A1 and A2 already differ, send all four dumps.

The game's weather step runs once per weather period (hours of game time), so a 60-second dump only covers the
frames between steps. Part B counts the steps.

## Part B: the hooks run in the game

Use A4's folder (both samples) with `StateDump=0`. Play a career patrol or a single mission for a while: let time
compression run for a few hours of game time (so the weather step runs), look at ships in the 3D view, ask the
watch officer for a weather report, send a patrol report from the radio room, and ask for a report on a targeted
ship. Then end the mission (or quit to the menu).

In `SH3Mods.log`:

* `weather_sample`: at startup `mode game, weather claim granted`; at the mission start `init (game): the mission's
  weather is clouds N, precipitation N, fog N, wind N m/s from N`; at the mission end `N update(s), the game's step
  in M`: N about one per frame, M above 0 after a few hours of game time;
* `world_sample`: at startup `markers on 0, rain snow 0, reports on 0` (all three registrations accepted); at the
  mission end `markers drawn in N frame(s), the rain filtered in N, N report(s) tagged`: the rain count above 0 if
  it rained, the reports count the reports you asked for.

Report the lines.

## Part C: each feature changes what you see

`StateDump=0`. Use one sample at a time.

| Sample, settings | What to see |
|---|---|
| `world_sample`, `Markers=1` | a coloured mast over every ship in the 3D view (outside, the periscope, the bridge): a line from 20 to 60 m above the ship that fades in fog and is hidden behind nearer ships, and a light at its top seen through everything. Blue: Allies, red: Axis, white: neutral |
| `world_sample`, `Rain=snow` | in rain, the streaks are white and short, like snow |
| `world_sample`, `Rain=off` | in rain, no streaks (the rain's sound and the clouds stay) |
| `world_sample`, `Reports=1` | the watch officer's weather report ends with `[fog N, wind N m/s from NNN]`; the patrol report in the radio log has a last line `[world_sample: N torpedoes aboard, N GRT this patrol]`; the contact report ends with `[bearing NNN]` |
| `weather_sample`, `Mode=calm` | from the mission start: a clear sky, no rain, no fog, a light wind from the west; it stays that way through the weather changes |
| `weather_sample`, `Mode=storm` | from the mission start: rain clouds, heavy rain, a strong wind from the north-west, lightning; it stays that way |

Also try `world_sample` with the camera at the water line (the scene is drawn under and above the water: the
markers are drawn only above it), and switch the window or resolution once in a mission (`SH3EV_DEVICE_LOST`: no
mod listens to it here; the game must carry on as before).

Report: per row, seen / not seen, with a screenshot where it shows on the screen, and `SH3Mods.log`.
