# Test plan: from function equivalence to game equivalence

Status: 2026-12-15. Revised after the user's review: no scripted in-game runner (T1 is manual debugging with the
existing switches). Built: T6. To build: T2-T5.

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
| T1 | Manual debugging with the existing [Debug] switches and DLL bisection (no new runner) | diagnoses path and output bugs once seen in play | the user, when a bug shows | none new; one small tool |
| T2 | Record-and-replay inputs for the differentials | drift at real values | the user plays once; then automatic | medium |
| T3 | Invariants with teeth checks in every differential | whole classes, not drift | automatic (run_all) | small, ongoing |
| T4 | Differential coverage report | where nothing looks | automatic | small |
| T5 | Save round trip; x64 layout checks | the snapshot save system, 3c | automatic + one user run | medium |
| T6 | test_cp_tycho fixed | "1 failed" means something again | done (786df220) | done |

## 3. T1: manual debugging (decided 2026-12-15)

**Decision (the user):** no debug option that runs scripts from saves or single missions, and no reference saves
or stored reference images to keep. Path and output bugs (views, pages, what reaches the screen) are found in play
and diagnosed with the switches the game already has. The trade-off, accepted: those switches explain a bug once it
is seen; they do not find one. The automatic items (T2-T5) cover what can be tested without the game.

The toolkit (all `[Debug]` in communitypatches.ini, off by default):

| Switch | Shows | Compare with |
|---|---|---|
| `CommandLog=N` | commands posted and executed, the menu and camera handlers, pages opened, game messages; for 90 frames after a view or radio command: the pages shown, the camera, the scene camera's parameters, faces and objects drawn | a text diff of two builds' logs |
| `StateDump=1` | the world after StateDumpSeconds on the fixed clock | re/tools/statedump_compare.py |
| `RandomLog=N` | every draw of the random generator and its caller | re/tools/randlog_compare.py |
| `MessageLog=1` | every network message, SimData's IDs | re/tools/msglog_compare.py |
| `FtolLog=1` | out-of-range float-to-integer conversions | vs/ftollog_report.py |

The procedure that found the periscope M freeze (66a611bd), for the next bug of its kind:

1. Reproduce in both builds (VS2022 and VC7.1 while it builds); note the smallest key sequence.
2. CommandLog in both, the same sequence; diff. Equal commands and pages but a different result on screen means
   the difference is below the menus (camera, Kernel, a DLL).
3. Bisect the images: the VS2022 sh3.exe with the other build's DLLs, then one DLL at a time back. Before each
   swap, check that every import resolves (the mixed set must load); this check becomes a small tool,
   `re/tools/dll_mix_check.py A_DIR B_DIR NAMES...` (the one-off script used on 2026-12-15).
4. In the guilty image, a temporary trace behind CommandLog's window (as the Kernel render-state trace was), never
   committed; then the fix, and a test in T2-T3 that would have caught it.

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
