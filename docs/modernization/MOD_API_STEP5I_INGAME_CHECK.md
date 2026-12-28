# Mod API step 5I: the in-game check

Step 5I (API 0.12) added music and the camera to the mod API (MOD_API_STEP5_WORKPLAN.md):

* the music role `SH3OV_MUSIC` (`State`, `Track`), the event `SH3EV_MUSIC_CHANGED` and the query `GetSituation`
  (I1);
* the camera director `SH3OV_CAMERA_DIRECTOR` (`Event`, `Frame`) for the event views, the event
  `SH3EV_CAMERA_EVENT`, the query `GetEventView` (I2 part 1), and the filter `SH3F_CAMERA` on a camera's field of
  view and depth when it is activated (I2 part 2).

The tests cover what they can without the game:

* the ModApi test (`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) runs the host and the mods against a fake game:
  the roles' answers and refusals (a file outside the game folder, a matrix that is not a rotation), the map
  coordinates of the event views, the events, and the new sample `director_sample`;
* the pass-through test (`src/tests/ModApi/run_passthrough.py --vs2022`, with `--teeth`, `--effects`, `--provider`)
  runs each hooked function of SH3Sound's music, of the event camera and of the camera parameters in an emulator with
  and without a mod; with `--provider` a stub owns both roles and answers with the game's own values.

What has not been seen yet: none of the hook sites is reached by the emulator's inputs (the music needs a playing
scene, the event camera a running event, the camera parameters an active camera). This check is the first time they
run.

This check uses one sample:

* `director_sample` (presentation): **music from the mod's folder** (`SH3OV_MUSIC`'s `Track`: when the game draws a
  track of a state and `director_sample\music\<state name>.wav` exists, it plays instead), **music when deep**
  (`State`: with `DeepState` set, that state plays while the game's music rule counts the boat deep), **a crane
  shot** (`SH3OV_CAMERA_DIRECTOR`: a ship's sinking view is the game's, raised by up to 60 m over its life), **the
  exterior field of view** (`SH3F_CAMERA`: with `ExteriorFov` set, the exterior cameras open with it). It logs each
  new track (`SH3EV_MUSIC_CHANGED`) and each event view started and ended (`SH3EV_CAMERA_EVENT`). **Ctrl+Shift+M**
  logs `GetSituation` and `GetEventView`. `director_sample\settings.ini` holds `DeepState`, `Rise` and
  `ExteriorFov`.

The parts:

* Part A: the state dumps: the build without mods repeats itself, and the sample loaded changes nothing in the
  simulation.
* Part B: the music.
* Part C: the event views and the director.
* Part D: the camera parameters.
* Part E: the queries.

Do part A on the x86 and the x64 build, the others on one of them. Results go into MOD_API_STEP5_WORKPLAN.md's I3
entry.

## What you need

* **A game folder** with the VS2022 build of the branch SH3-Modding-API (`build_vs.cmd`, x86 or x64; the whole set
  of images of one build), as in the earlier checks.
* **The sample mods of the same machine type** (`python -I src\mods\samples\build_samples.py <out> [--x64]`).
  Put `director_sample.sh3mod.dll` and the folder `director_sample\` (its `settings.ini`) next to `sh3.exe` when a
  part says so.
* **`communitypatches.ini`** with the state dump switches for part A, as in step 2 (`[Debug] StateDump=1`,
  `StateDumpSeconds=60`, `StateDumpPause=1`).
* **A short WAV file of your own** for part B (any PCM .wav), and the names of the states in
  `data\Sound\Music\music.cfg`'s `[STATES]` (read it; do not change it).
* **A save at sea** near a convoy or a single ship you can sink, with the event camera on (the game's options: the
  event camera, in a corner or as the main view).

## Part A: the state dumps

As step 2's part A: a **new single mission** with ships near the start, started the same way every time, nothing
touched until `statedump_1.txt` appears; then quit and rename the dump.

| Run | Mod files next to sh3.exe | Dump |
|---|---|---|
| A1 | none | `A1.txt` |
| A2 | none (a second time) | `A2.txt` |
| A3 | `director_sample.sh3mod.dll` and `director_sample\` (the settings as shipped) | `A3.txt` |

```
python re\tools\statedump_compare.py A1.txt A2.txt
python re\tools\statedump_compare.py A1.txt A3.txt
```

Both must give 0 differences: every call of step 5I is presentation, so the sample loaded (both roles owned, the
filter asked) changes nothing in the simulation.

## Part B: the music

With `director_sample` loaded:

1. As shipped (no `music\` folder): the music is the game's. The mods log has `music: state <from> -> <to> '<name>',
   the game's track` at each new track, with the state names of music.cfg (`-1` as the first's from).
2. Copy your WAV into `director_sample\music\` named after a state the game plays at sea, e.g. `<name>.wav` for the
   state in the log of step 1. When the game next draws a track of that state, your file plays, and the log has
   `state '<name>': 'director_sample/music/<name>.wav' instead of the game's track <n>` and then `music: ... a mod's
   file`.
3. Set `DeepState=` to the index of another state (0 = `State1`) and dive below 150 m (the game's "deep"): once the
   playing track has run its minimum time, that state's music cross-fades in; back above, the game's.

## Part C: the event views and the director

With `director_sample` loaded, the event camera on:

1. Fire a torpedo: the launch's and the run's views are the game's (the log: `event view started: 'Torpedo ...'`, no
   `(directed)`), and `event view ended: ...` when each ends.
2. Sink a ship: the sinking's view starts as the game's (the same place and look direction), then rises steadily, up
   to 60 m above the game's path by the view's end; the log has `event view started: 'Ship Sink' (directed)`. The
   shake and the blur of the hits still show.
3. Set `Rise=0`: the sinking's view is the game's again, no `(directed)`.
4. Switch the event camera between the corner and the main view in the options: the director moves both.

## Part D: the camera parameters

Set `ExteriorFov=40` in `director_sample\settings.ini`:

1. Switch to an external view (the cameras of cameras.dat with `Environment=3`): it opens narrower than the game's
   (40 degrees); the zoom keys still zoom from there. The bridge, the periscopes and the interior are the game's.
2. `ExteriorFov=0`: the game's field of view.

## Part E: the queries

With `director_sample` loaded:

1. **Ctrl+Shift+M** at sea: `situation <n>; music state <s> '<name>', <file>`, with the playing track's state and
   file. Below 150 m: `situation <n> (deep)`.
2. **Ctrl+Shift+M** during an event view: `event view: '<name>', <t> s left, the corner view (or the main view), at
   height <h> m`, `(directed)` for a sinking; with no view running: `event view: none`.
3. At the mission's end the mods log has `mission end: N track(s), M of them the mod's, V event view(s), D directed`.
