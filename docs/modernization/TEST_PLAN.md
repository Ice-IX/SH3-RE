# Test plan: from function equivalence to game equivalence

Status: proposal, 2026-12-15, for the user's review. Nothing here is built yet except T6.

## 1. Why

The suite (src/tests/run_all.py, the K7 / V2 differentials, check_dll, the consistency tests, V3) was built to
prove that the reconstruction behaves like 1.4b function by function, and for the VC7.1 build it does. Since the
VS2022 port the main risk is different: the same source, compiled differently (SSE2 now, x64 in 3c), must behave
like the same game. The periscope M freeze (66a611bd) showed three blind spots:

1. **Functions, not paths.** No test runs a sequence of views, pages and commands; the freeze needed periscope
   zoom -> camera restored at zfar 2200 -> a 2D page drawn.
2. **No output oracle.** V3 compares world state, which was correct during the freeze; nothing looks at the screen
   (or the sound).
3. **Guessed inputs.** The differential's inputs were +-[0.125, 8); the game used 2200. Tolerances only catch what
   the inputs reach.

Also: every in-game check depends on hand play (not repeatable, covers only what was played), and a permanent
"known failure" (test_cp_tycho, fixed in T6) made "1 failed" look normal.

## 2. The items, in order

| | Item | Catches | Who runs it | Size |
|---|---|---|---|---|
| T1 | Scripted in-game scenarios with screenshots | path and output bugs (the M freeze class) | the user, one launch per build and script | large |
| T2 | Record-and-replay inputs for the differentials | drift at real values | the user plays once; then automatic | medium |
| T3 | Invariants with teeth checks in every differential | whole classes, not drift | automatic (run_all) | small, ongoing |
| T4 | Differential coverage report | where nothing looks | automatic | small |
| T5 | Save round trip; x64 layout checks | the snapshot save system, 3c | automatic + one user run | medium |
| T6 | test_cp_tycho fixed | "1 failed" means something again | done (786df220) | done |

## 3. T1: scripted scenarios

### 3.1 What the user does

Put a scenario save (a few fixed saves, see 3.6) and the scripts in the game folder, set
`[Debug] Scenario=scenarios\view_tour.txt` in communitypatches.ini, load the named save, and wait: the game runs the
script on the fixed clock and pauses at the end (or quits, `ScenarioQuit=1`). Then once more with the other build.
The output folder goes to Downloads as one zip per build.

### 3.2 How it runs

Built on StateDump's run machinery (Stability/StateDump.cpp): when the world is loaded (CPageGame::ResetAlpha,
StateDumpLoadEnd) the run starts; the frame clock is fixed at 0.01 s, keyboard and mouse are ignored, the random
generators are re-seeded (Kernel's Random32 and the CRT's rand), so both builds see the same frames. The script is
read once at start; a step runs at the start of a frame (DoFrame, where StateDumpFrame is called). Commands go
through `SH3Commands::PostCommand`, the same path a key takes, so the menu and camera handlers run as in play.

### 3.3 Script format (plain text, one step per line, `;` comments)

```
save    patrol_bay_biscay          ; informational: the save the run expects (checked against the loaded name)
wait    2.0                        ; game seconds on the fixed clock (200 frames)
cmd     Interior_fore_camera       ; a command by its Commands_en.cfg name ([CmdN] Name); optional p1 p2 p3
wait    1.0
shot    f2                         ; screenshot after the next Present: <NNN>_f2.bmp
cmd     Toggle_radio_messages
wait    1.0
shot    f2_radio
expect  changed f2                 ; this shot must differ from shot f2 (a view change happened)
cmd     Periscope_camera
wait    1.5
shot    periscope
cmd     Toggle_radio_messages
wait    1.0
shot    periscope_radio
expect  changed periscope          ; the M freeze fails here in the build that had it
dump    after_radio                ; statedump_<label>.txt (StateDump's world dump)
mark    some text                  ; a line in CommandLog.log and scenario.log
end
```

`expect changed A` / `expect same A` are checked in the game (a cheap image hash) and again by the compare tool;
the in-game result is written to scenario.log so one build alone already reports a freeze.

### 3.4 Output (folder `scenario_<script>_<build>` in the game folder)

- `scenario.log`: every step with its frame number, the expect results, the build (VC7.1 / VS2022, commit);
- `NNN_<label>.bmp`: the screenshots (SaveScreenshot, Main.cpp; GetScreenPixels after the frame's Present);
- `CommandLog.log` (CommandLog on for the run), `statedump_<label>.txt`, `RandomLog.log` (optional).

### 3.5 Comparing (re/tools/scenario_compare.py A B, run by Claude)

- **Logs:** scenario.log and CommandLog.log step by step (frame numbers equal, the same commands, pages and
  cameras), statedumps with statedump_compare.py.
- **Images:** per shot, the share of pixels differing by more than a threshold and the mean difference; a shot
  over the budget (first guess 0.5 % of pixels beyond 8 levels; set from the first runs) is a finding, shown side by
  side with a difference image in a report page. A shot equal to the previous one where the script changed the
  view is flagged whatever the other build shows.
- **Reference:** the VC7.1 build (x87, closest to 1.4b) for VS2022 x86 now; VS2022 x86 for the x64 build in 3c.
  Both runs on the same machine and driver; real-time effects (music, the timer-driven parts) are masked as in V3.

### 3.6 First scripts

1. `view_tour`: every station and page reachable by a command (Commands_en.cfg): the interior cameras, periscopes,
   UZO, bridge, deck and flak guns, maps (navigation, attack), radio, crew, captain's log, recognition manual,
   torpedo and engine rooms, the external and free cameras; M, the map and the crew page from each view; zoom in
   and out where it applies. About 10 game minutes.
2. `dive_surface`: periscope depth, crash dive, surface, with shots and dumps at each stage.
3. `attack`: a save with a target in view; TDC solution, fire, follow the torpedo, the hit (needs a save made for it).
4. `time_compression`: the compression steps up and down, a dump at each.
5. `save_load` (with T5): save from the script, load it, compare the dumps.

The saves: one surfaced at sea in daylight with a ship in view, one at night, one submerged. The user makes them
once (any mod set; GWX first) and they stay fixed.

### 3.7 To decide (the user)

- VC7.1 as the image reference while it still builds; afterwards the last accepted VS2022 run.
- Where scripts live: `dist\scenarios\` (shipped, so a player can run them for a bug report) or `src\tests\game\`.
- The run length the user is willing to wait per build (the tour: a few real minutes).

## 4. T2: record and replay

`[Debug] ArgLog=N`: the float-heavy Kernel, EnvSim and SH3Sim functions in the differential set record their inputs
(arguments and, for members, the object's bytes the function reads) to ArgLog.bin, at most N records, the first
few hundred distinct inputs per function (a hash of the input bytes drops repeats). The recording macro sits at
the function's entry and costs one test of a flag when off; it is only compiled into a separate
"instrumented" build (a define of build_vs.cmd / build_kernel.py), so the shipped images stay as they are.
A replay step of the K7 / run_cam / run_diff harnesses reads ArgLog.bin and adds the recorded inputs as cases,
compared like the generated ones (emulated 1.4b against ours). The recordings are kept in the repository (small,
binary) so the cases stay in every later run. The user plays a normal session once with it on.

## 5. T3: invariants

Every differential area gets properties that must hold whatever the drift, each with a teeth check (a known-bad
variant must fail it), as run_cam_tests.py does for the camera:

- vectors and quaternions: Normalize gives length 1 within 4 ulps; QuatToMatrix gives an orthonormal matrix;
  MatrixToQuat(QuatToMatrix(q)) = +-q;
- transforms: Inverse(T) * T = identity within a bound;
- the simulation (in the statedump compare): no NaN or infinity in any unit field; tank levels in [0, 1]; depth,
  speed and heading within the unit's limits; the time of day in [0, 24);
- the menus (from T1's logs): every page opened by a command is the page the command names; one camera active.

## 6. T4: coverage report

A tool lists every function of sh3.exe and the DLLs that does float arithmetic (from the VC7.1 objects' x87
opcodes) and marks the ones a differential compares (K7 SPECS, run_cam, run_diff's cases). The report, by module
and by call count from a T2 recording, shows the uncovered functions that run most; new cases go there first.
Printed by run_all as one line (covered / float functions) so the number is watched.

## 7. T5: saves and x64

- **Round trip:** load a save, save it, compare the bytes (masking the save time); in both builds; and across
  builds (save in VC7.1, load in VS2022, statedump compare) while VC7.1 builds. Before the snapshot save system
  (STAGE3_PLAN 3b), so its format change is tested against the current one.
- **x64 layout:** every structure that is saved or shared with a DLL or a mod gets ENG_ASSERT_SIZE / OFFSET checks
  (some have them); a generated table of sizes and offsets of x86 and x64 builds is compared, and a difference in a
  saved structure fails. The two known x64 blockers (SubTorpedoSys pointer-in-int fields, GetPlayerPlatformValue)
  get tests first.

## 8. T6: test_cp_tycho (done, 786df220)

The "known failure" was the test, not the code: TestFolderCreation passed ScreenshotFormat an absolute folder in
the test's build folder; the exe's name buffer leaves 75 characters for the folder and ScreenshotFormat refuses
longer ones. In the worktree the VS2022 build folder made it 81 characters (VC7.1's 74), so it failed on VS2022
only. The test now uses a short relative folder; run_all has no expected failure left.
