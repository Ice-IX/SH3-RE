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
| T3 | Invariants project-wide, against a checklist: every covered function, every simulation field, every file format | whole classes, not drift | automatic (run_all, statedump compare) | large, ongoing |
| T4 | Coverage report: differential and invariant status of every float function, field and format | where nothing looks | automatic | small |
| T5 | Save round trip; x64 layout checks | the snapshot save system, 3c | automatic + one user run | medium |
| T6 | test_cp_tycho fixed | "1 failed" means something again | done (786df220) | done |
| T7 | Our additions (stability fixes, switches, community patches, modernization): off = 1.4b, on = the spec | a fix that changes normal play or does not do what it says | automatic (run_all), checklist as T3 | large, ongoing |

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

**Built (2026-12-16).** The pieces:

* The recorder: `Kernel/ArgLog.h` (the `SH3_ARGLOG(...)` macro and the record builder) and `Kernel/ArgLog.cpp`
  (in the instrumented Kernel.dll only; it exports `SH3ArgLogOn` and `SH3ArgLogRecord`, and EnvSim / SH3Sim import
  them). The macro sits on the function's `{` line and the include takes the place of a blank line, so no line
  number moves. The define is `SH3_ARGLOG`: `build_vs.cmd -ArgLog` (MSBuild `/p:SH3ArgLog=true`: the define, and
  ArgLog.cpp added to Kernel), `build_all_dlls.py --arglog` / `build_dll.py --arglog` / `build_kernel.py --arglog`
  (VC7.1). Without it the images are byte-identical with the images built before T2, apart from the timestamps, the
  checksum and the debug GUID (`re/tools/image_same.py --dirs A B` compares two builds without those fields).
* The function set: the float-heavy functions that the differential harnesses already have, recorded where the game
  calls them:
  - Kernel (K7, `Kernel/run_tests.py`): MatrixTranspose, MatrixProduct, MatrixProductWithTranspose,
    VectorInverseRotate, VectorInverseTransform, VectorialProduct, Normalize, FastNormalize, GetNormalVector,
    PointProjectionOnLine, Reflect, ComputeFaceNormal, QuatToMatrix, QuatToVersorAngle, QuatProduct, MatrixToQuat,
    GetBezierCoefs, Transform3D::Rotate / ToRadAngles / SetRotation / Inverse, sBiCubicEvaluator::SetTriangle / EvalY;
  - Kernel (CAM, `Kernel/run_cam_tests.py`): sCamera::SetParameters / ProjectToViewport / ViewportTo3D / Projection
    (SetZRange has no caller in the game);
  - EnvSim (`invariants/run_fn_dll.py`): LerpColor, VectorLerp, MoonLongitudeTerms, MoonLatitudeTerms, SunEquatorial,
    FogTable::GetAB / GetEF / GetG;
  - SH3Sim (`invariants/run_fn_sim.py`): SimWrap, SimApproach, SimRound, SimMadV, SimMulM3, SimTdcIntercept,
    SimClampAngle.
  The list, with the harness of each, is `FUNCTIONS` in `re/tools/arglog.py`.
* The format (`re/tools/arglog.py`): "SH3ARGL1", then records of the function id ("Kernel!MatrixProduct"), the call
  number and items. Each item is a kind, an argument slot (the dword position in the original's stack convention,
  `this` not counted), an offset and the bytes. The kinds: V is an argument's value, P is the bytes a pointer
  argument's function reads, Z is a null pointer, and T is the object's bytes (this + offset).
* Objects and the pointers in them: a member records only the fields the function reads, and only fields without
  pointers. These are sCamera's 0x54 bytes at 0xb4 (the matrices and planes of the projection), a whole Transform3D
  and a whole FogTable (pointer-free classes). A pointer is never recorded as an address. A pointer argument
  becomes the bytes it points to (as many as the function reads), or Z. At replay those bytes go to the harness's
  own generated pointer, so pointer fields of an object keep the harness's generated values, as in its generated
  cases.
* The caps. In play: the first 256 distinct inputs of each function (a 64-bit FNV-1a hash of the input drops
  repeats), after that only the calls numbered 2^k and 3*2^(k-1), at most 384 per function, and at most N records
  in all. In the repository: at most 64 records per function and 512 KiB per file (`arglog_import.py` spreads the
  kept records over the session and keeps what was imported before).
* Replay: K7, CAM, run_fn_dll and run_fn_sim add the recorded inputs of their functions as cases, compared like the
  generated ones, and print a `replay:` line. No recording means `replay: SKIP`. `--arglog FILE_OR_DIR` (or
  SH3_ARGLOG_REPLAY) replays another file; `none` replays nothing. The recordings are in
  `src/tests/replay/recordings/`. run_fn_dll / run_fn_sim compare the VC7.1 build only, as they do for their
  generated cases.
* The pipeline test without the game: run_all's `Replay T2` (`src/tests/replay/run_replay.py`). It builds the
  instrumented images. `test_arglog_record.cpp` loads Kernel.dll, EnvSim.act and SH3Sim.act and calls 15 of the
  functions with realistic values. The test then checks the following:
  - with ArgLog=0 nothing is written;
  - with ArgLog=N every call is in ArgLog.bin with the values passed;
  - a repeated input gives one record;
  - the file imports, and its replay passes in K7, CAM, run_fn_dll and run_fn_sim.
  The teeth check is a deliberately broken Transform3D::Inverse (`/DARGLOG_TEETH`: translations clamped to
  +-1000). It passes every generated case and fails the recorded one, a world position.

**What the user does (once; again after big changes, if wanted):**

1. Build the instrumented images (VS2022, x86):
   `build_vs.cmd -Tools E:\tools -ArgLog`
   They go to `build\vs2022\ArgLog` (in the game folder's layout; never mix them with a normal build's).
2. Copy every image of `build\vs2022\ArgLog` (the .exe, .dll and .act files, the same set as a normal build) over a
   **copy** of the game folder that already runs our normal build. Do not use the folder you play in normally; the
   instrumented build runs a little slower.
3. In that copy's `communitypatches.ini` (next to sh3.exe), add:
   ```
   [Debug]
   ArgLog=200000
   ```
   (`ArgLog=0`, or no key, turns it off.)
4. Play about 45 to 60 minutes from a career save at sea, and cover these:
   * every view: bridge, periscopes (attack and observation, at both zoom levels), the binoculars and the UZO, the
     free camera, the external camera around the boat, the map, the deck and flak guns;
   * the periscope raised and lowered, and zoomed in and out several times;
   * the sea states: calm and a storm (time compression until the weather changes, or a career save in bad
     weather), with fog, rain, night and day, dawn and dusk (time compression across a sunrise), and the moon;
   * combat: a TDC torpedo attack with the manual targeting (range, speed and AOB), a deck-gun attack, being
     depth-charged, and aircraft overhead;
   * diving and surfacing.
   The game can be quit normally at the end. The file is complete either way: it is flushed every 256 records, and
   a cut-off tail is ignored on import.
5. ArgLog.bin is then next to sh3.exe in that copy, at most a few MB.
6. Import it into the repository (from the repository root):
   `python re\tools\arglog_import.py "<game copy>\ArgLog.bin"`
   It merges the file into `src\tests\replay\recordings\ArgLog.bin` (64 records per function, at most 512 KiB) and
   prints which functions were recorded and which were not. Commit that file. From then on, K7, CAM, run_fn_dll and
   run_fn_sim replay it in every run.

## 5. T3: invariants, project-wide (scope decided 2026-12-15)

An invariant is a property that must hold whatever the float drift; each one has a **teeth check**: a known-bad
variant (the pre-fix formula, a sign flipped, a field forced out of range) must fail it, or the invariant does not
count. run_cam_tests.py (the camera) is the model.

**Scope: the whole project, measured against three lists.** "Done" means every entry of every list has either an
invariant with a teeth check or a one-line recorded reason why none applies (e.g. "pure interpolation of loaded
values: the differential is enough", "output only, no property"). The lists and their status live in one file,
`src/tests/invariants/CHECKLIST.md`, which T4 regenerates and run_all checks (an entry without either fails).

1. **Functions.** Every function on T4's float-function list (sh3.exe and every DLL). Where a differential compares
   it, the invariants sit in the same runner; otherwise in a native test against our build. Examples:
   - vectors and quaternions: Normalize gives length 1 within 4 ulps; QuatToMatrix an orthonormal matrix;
     MatrixToQuat(QuatToMatrix(q)) = +-q;
   - transforms: Inverse(T) * T = identity within a bound; Transform then InverseTransform returns the point;
   - the camera (done): the 2D-quad depth in front of the near plane, depth at zFar at most 1, the projection
     within 4 ulps of the double reference, the viewport round trip;
   - interpolators and curves (Bezier, bicubic): the end points are hit, the result lies within the control
     points' range where the curve guarantees it;
   - physics steps (SH3Sim): one step with zero time changes nothing; energy-like quantities do not grow without
     input.
2. **Simulation fields.** Every field StateDump writes (every unit, the weather and time, the player's boat, the
   crew) gets a sanity rule in re/tools/statedump_compare.py, checked on every dump of every run (so each manual
   StateDump run tests the whole simulation): no NaN or infinity anywhere; tank levels in [0, 1]; depth, speed and
   heading within the unit's limits and heading normalised; damage and hull integrity in range; the time of day in
   [0, 24); crew fatigue and morale in range; positions on the map. A rule's teeth check is a dump with the field
   forced out of range (a fixture file in the tests).
3. **File formats.** Every format the game reads or writes: the saves (with T5), communitypatches.ini, the .cfg /
   .ini readers (CIniFile, FileManager's parsers), the .dat / .sim / .zon loaders where our code parses them, the
   network messages (MessageNet). The invariant is the round trip: parse, write, parse again, equal results (and,
   where the game only reads, parse twice and compare). The teeth check is a corrupted input that must be rejected
   or reported, not silently accepted.

**Out of reach, stated so the numbers are not read as "everything is tested":** rendering output, sound, and the
UI flow (which page and view a command leads to). With no scripted runner (T1), these stay with play and the
`[Debug]` switches.

**Calibration: every invariant must hold for 1.4b (decided 2026-12-15).** An invariant is a property, not a value
compared with 1.4b (the differentials do that), but it must be one the original satisfies; otherwise it would
encode what we think the game should do, and "fixing" a failure would change original behaviour unasked.
- functions: each invariant runs against the emulated original as well as our builds before it counts;
- simulation fields: StateDump cannot run on the original, so a rule's limits come from evidence in the original
  (the game data a unit reads, the clamps in the original's code; never our source or a guess), and the VC7.1
  build (closest to 1.4b) must pass every rule before it is applied to VS2022;
- formats: the round trips are checked on files the original wrote or shipped (vanilla saves, the shipped data).

When 1.4b violates an expected property, either the invariant was wrong (it is narrowed to what the original does,
with the evidence recorded) or it is a genuine 1.4b bug, which goes to the user like the stage-2 bug decisions
(fixed behind a switch, or accepted and recorded in the invariant). No test silently enforces behaviour the
original did not have. Our additions (T7) are the exception by design: their "on" behaviour is checked against our
own specification, their "off" behaviour against 1.4b.

**Order:** the simulation fields first (one change to statedump_compare.py covers the most code), then the
functions by T4's ranking, then the formats with T5's save work.

## 6. T4: coverage report

A tool (re/tools/test_coverage.py) builds the three T3 lists and their status:

- **functions:** every function of sh3.exe and the DLLs that does float arithmetic (from the VC7.1 objects' x87
  opcodes), marked "differential" (K7 SPECS, run_cam, run_diff's cases) and "invariant" (or the recorded reason);
- **fields:** every StateDump key, marked with its sanity rule (or the reason);
- **formats:** every file reader and writer (from the sources' fopen / CIniFile / FileManager uses), marked with its
  round-trip test (or the reason).

It writes CHECKLIST.md and prints one line per list in run_all (e.g. `functions 412: 96 differential, 61
invariant, 140 reasoned, 115 open`), so the open count is watched; with a T2 recording it ranks the open functions
by how often they run, and new work goes there first.

## 7. T5: saves and x64

- **Round trip:** load a save, save it, compare the bytes (masking the save time); in both builds; and across
  builds (save in VC7.1, load in VS2022, statedump compare) while VC7.1 builds. Before the snapshot save system
  (STAGE3_PLAN 3b), so its format change is tested against the current one.
- **x64 layout:** every structure that is saved or shared with a DLL or a mod gets ENG_ASSERT_SIZE / OFFSET checks
  (some have them); a generated table of sizes and offsets of x86 and x64 builds is compared, and a difference in a
  saved structure fails. The two known x64 blockers (SubTorpedoSys pointer-in-int fields, GetPlayerPlatformValue)
  get tests first.

## 8. T7: our additions (decided 2026-12-15)

Today the plumbing is tested (test_stab_switches, test_statedump: the switch names and defaults agree across code,
ini and docs; src/tests/Stability: the switch mechanism on, off and from file), the community patches' module logic
has 10 native test files, the modernization has test_mod_calc, the MSAA and float-state tests. But of the ~690
stability-fix entries (FIX_STATUS.md; 1,687 code sites, 163 switches) only two have a test of their own (last
attacker, MessageNet save); the rest rest on review (each row's code location and disassembly evidence) and the
manual PLAYTEST.md list.

Every addition has two properties, with two references:

1. **Off = 1.4b.** With a fix's switch off, or `[Stability] Enabled=0`, the code behaves exactly like the original;
   and with a category A (crash) fix on, normal inputs still give 1.4b's results (a crash fix must not change
   ordinary play). Checked against 1.4b with the emulator differential: the function on normal inputs, switch on
   and off, against the emulated original.
2. **On = the spec.** The new behaviour is checked against our documentation: GAMEPLAY_FIXES.md for the category
   B switches, the community-patch INVENTORY.md for the patches, the modernization design docs. For a category A
   fix that is its trigger input from the FIX_STATUS row (a NULL, an out-of-range count, a malformed record): with
   the fix on, no crash and the documented fallback.

**Scope, a checklist as T3** (`src/tests/invariants/CHECKLIST.md`, T4's tool adds the lists; an entry without a
test or a recorded reason fails run_all):

- **every stability fix** (FIX_STATUS.md rows): "off = 1.4b" through the differential where its function is in one;
  a trigger test where the fixture is cheap (parsers, counts, clamps, NULL tests in free functions); otherwise the
  reason ("needs a live engine object: playtest only");
- **every category B switch** (GAMEPLAY_FIXES.md): both settings, off = 1.4b and on = the documented behaviour;
- **the community patches:** beyond the module tests, every GWX and OneAlex data file they read is parsed without
  errors or fallbacks (read-only, from the installed copies; never modified); every ini option falls back to its
  default when missing or invalid (the loader);
- **the modernization:** layout invariants from the menu data: every menu element on screen and in its aspect at
  each supported resolution (the scaling of Modernization/ModCalc); MSAA and float state as now.

**Order:** the category B switches first (fewest, and they change play on purpose), then the stability fixes by
module with the differential's coverage (T4), the community-patch data files, the layout invariants.

## 9. T6: test_cp_tycho (done, 786df220)

The "known failure" was the test, not the code: TestFolderCreation passed ScreenshotFormat an absolute folder in
the test's build folder; the exe's name buffer leaves 75 characters for the folder and ScreenshotFormat refuses
longer ones. In the worktree the VS2022 build folder made it 81 characters (VC7.1's 74), so it failed on VS2022
only. The test now uses a short relative folder; run_all has no expected failure left.
