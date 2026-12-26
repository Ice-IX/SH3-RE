# Mod API step 5D: the in-game check

Step 5D (API 0.7) added the sensors, the weapons' guidance and the air strikes (MOD_API_STEP5_WORKPLAN.md):

* the sensor model `SH3OV_SENSOR`, the sensor queries `GetSensor`, the filters `SH3F_SENSOR_AVAILABLE`,
  `SH3F_SONAR_PING`, `SH3F_CONTACT_REPORT` (D1);
* `SH3F_TORPEDO_FAILURE`, `SH3EV_TORPEDO_HIT`, `SH3F_RELOAD_TIME` and the guidance role `SH3OV_WEAPON_GUIDANCE` (D2);
* the air strikes: `SH3OV_AIRSTRIKE`, `SH3F_AIRSTRIKE_ODDS`, `SH3F_AIRSTRIKE_SIZE`, `SH3EV_AIRSTRIKE`,
  `SpawnAirStrike` and the `AirStrike.*` tunables (D3).

The tests cover what they can without the game:

* the ModApi test (`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) runs the host and the mods against a fake game:
  every new filter, event, role call and API function, and the new sample `combat_sample`;
* the pass-through test (`src/tests/ModApi/run_passthrough.py --vs2022`, with `--teeth`, `--effects`, `--provider`)
  runs each hooked function in an emulator with and without a mod: with a mod that changes nothing the game must not
  change. Some sites are never reached with the emulator's random inputs (the torpedo's update and detonation, the
  depth charge's fall, the sonar ping); this check is where they run.

What has not been seen yet: the hooks in a running game, the compass convention of the guidance (compass = -yaw,
derived from the engine's source), whether a steered torpedo turns as ordered, and the air strikes that a mod adds or
drops.

This check uses one sample:

* `combat_sample` (simulation): an escort's active sonar finds a new target only as the echo of its ping comes back
  (a ping every 10 s per escort); with the pattern on (**Ctrl+Shift+F**, off at the start, kept in the save) the
  player's torpedoes run straight 1200 m, then in 800 m legs, turning back each time; air strikes are more or less
  likely by the date (x0.5 before June 1940 up to x2.5 from May 1943). **Ctrl+Shift+4** logs its counts.

The parts:

* Part A: the state dumps: the build without mods repeats itself, and the sample repeats itself.
* Part B: the sonar.
* Part C: the pattern torpedo.
* Part D: the air cover.
* Part E: a save and its load.

Do parts A and C on the x86 and the x64 build, the others on one of them. Results go into
MOD_API_STEP5_WORKPLAN.md's D4 entry.

## What you need

* **A game folder** with the VS2022 build of the branch SH3-Modding-API (`build_vs.cmd`, x86 or x64; the whole set
  of images of one build), as in the earlier checks.
* **The sample mods of the same machine type** (`python -I src\mods\samples\build_samples.py <out> [--x64]`).
  Put `combat_sample.sh3mod.dll` next to `sh3.exe` when a part says so.
* **`communitypatches.ini`** with the state dump switches for part A, as in step 2 (`[Debug] StateDump=1`,
  `StateDumpSeconds=60`, `StateDumpPause=1`).
* **A single mission with escorts near the start** (a convoy with destroyers), and a career patrol in 1943 or later
  near the British coast for part D.

## Part A: the state dumps

As step 2's part A: a **new single mission** with ships near the start, started the same way every time, nothing
touched until `statedump_1.txt` appears (except the keys in the table); then quit and rename the dump.

| Run | Mod files next to sh3.exe | Dump |
|---|---|---|
| A1 | none | `A1.txt` |
| A2 | none (a second time) | `A2.txt` |
| A3 | `combat_sample.sh3mod.dll`, no key pressed | `A3.txt` |
| A4 | the same (a second time) | `A4.txt` |

```
python re\tools\statedump_compare.py A1.txt A2.txt
python re\tools\statedump_compare.py A3.txt A4.txt
python re\tools\statedump_compare.py A1.txt A3.txt
```

The first two must give 0 differences: the build and the sample each repeat themselves (the sample decides from the
game's state only). The third may differ once an escort's sonar has a target in range; note whether it does and
where. With no escort within its sonar's range in the first minute it must be 0 as well.

## Part B: the sonar

In the single mission with escorts, `combat_sample` loaded.

1. The mods log says `claims: sonar ok, torpedoes ok, air strikes ok`.
2. Get within about 2 km of an escort at periscope depth and let it hunt you. Press **Ctrl+Shift+4** every minute
   or so: `sonar N echo(es) heard, M check(s) between echoes` grows while an escort's active sonar has you in range.
   Both numbers grow: the escort's checks between its pings find nothing new.
3. The escort still finds you and attacks (it holds you once its sonar has found you). Note whether it seems slower
   to find you than without the sample (a run without it, from the same start).
4. The ping sound aboard is the game's own (the sample does not change it).

## Part C: the pattern torpedo

1. In the same mission, press **Ctrl+Shift+F**: the log says `pattern on: the player's next torpedoes run it`.
2. Fire a torpedo at slow speed into open water and follow it on the map (or the torpedo camera). It runs straight
   for about 1200 m, then turns back on the reverse of its launch course, and turns again every 800 m: a zig-zag
   along one line. The turns use the torpedo's own turn rate.
3. Note the direction of the first turn's result: the torpedo must come back along its launch line, not across it
   (a wrong compass convention would send it off at an angle).
4. Press **Ctrl+Shift+F** again (`pattern off`) and fire another: it runs as the game steers it.
5. **Ctrl+Shift+4**: `course order(s)` counts the pattern's turns.

## Part D: the air cover

1. A career patrol in 1943 or later, `combat_sample` loaded, on the surface near the British coast (within reach of
   the air bases), at a high time compression for an hour or two of game time.
2. **Ctrl+Shift+4** now and then: `air strikes A added, D dropped (date x2.50)`. In 1943 the factor is 2.5, so
   strikes are added, never dropped. Aircraft should come more often than without the sample.
3. Optional: the same in 1939 or early 1940 (factor 0.5): strikes are dropped, none added.
4. An added strike flies like the game's own: it starts about 41 km out, towards the base, and attacks.

## Part E: a save and its load

1. In the single mission, **Ctrl+Shift+F** (`pattern on`), then save.
2. Load the save: **Ctrl+Shift+4** says `pattern on` (the sample keeps it in the save). A torpedo fired now runs
   the pattern.
3. Exit to the menu: the log has the `mission end:` line with the counts.
