# WP3: H.sie infrastructure in the scene (done)

Work package WP3 of [PLAN.md](PLAN.md) section 2: the parts of H.sie V16B1's and Stiebler 4C's
infrastructure that live in `game/scene.cpp` (CGameSim), the shared helpers, the feature state, the
cross-package hook entry points and the stub TUs the other packages fill in. Credit: H.sie (V16B1, with the
people he credits) and Stiebler (4C). Re-implemented from the documented logic in [INVENTORY.md](INVENTORY.md);
no patch code is copied.

## Files
| file | content |
|---|---|
| `src/.../game/scene.cpp` | the hook macros (CGameSim::LoadScene, Action, IsInRange, DrawMuseum) |
| `CommunityPatches/CPHooks.h` | the CP form of the scene macros; every cross-package entry point (who defines it, who calls it) |
| `CommunityPatches/CommunityPatchState.h` | `CommunityPatchState g_cps` (H.sie / Stiebler per-scene state, Stiebler's persistent words); `HsieSaved` (crew record 1) |
| `CommunityPatches/CPHsieCore.h` | the shared helpers (`cp::core`) |
| `CommunityPatches/CPHsieCore.cpp` | the scene hooks, the dispatcher, the game accessors, `g_cps` |
| `CommunityPatches/CPHsieCoreCalc.cpp` | the pure computations (unit-tested alone) |
| `CommunityPatches/CPHsieCrew.cpp`, `CPHsieSensors.cpp`, `CPHsieReload.cpp`, `CPHsieRadio.cpp`, `CPWolfpack.cpp`, `CPStieblerCmd.cpp`, `CPPatrolGrid.cpp`, `CPStieblerSim.cpp`, `CPTycho.cpp` | stub TUs (vanilla bodies), owned from now on by WP4 / WP5 / WP5 / WP6 / WP6 / WP7 / WP7 / WP8 / WP2 |
| `src/tests/CommunityPatches/test_cp_core.cpp` | unit tests of CPHsieCoreCalc.cpp (`run_tests.py` entry) |

## For the other packages
- **Hooks.** Every entry point a package must fill in or call is declared in `CPHooks.h`, grouped by the file
  that hosts the call, with the defining TU named. Call them unconditionally (each tests its own option);
  arguments are plain types or `void*`. A stub returns the vanilla value.
- **State.** Use the fields of `g_cps` named for your feature (each comment gives the patch address). Fields
  the GWX plugins read or write are in `CP_SHARED` instead (CommunityPatchState.h says which). Extra state goes
  into your own TU (POD, static initialisation) and is reset in your `...OnSceneLoad` hook.
- **Reset semantics (finding).** GWX's LoadScene cave (Stiebler 4C's form) zeroes 0x63e100-0x63feff, which
  includes all of Stiebler's 0x63f0xx state, not only H.sie's. `SceneLoad` does the same, so in GWX (and here)
  these are per scene, not per process as the "Stiebler A" entries say: the patrol-grid "request used" byte
  (0x63f048), the Shift+N minimum-TC toggle (0x63f057), the Fido state (0x63f083-0x63f088), the radar-on-turms
  pointer (0x63f08b: its "NULL" image bytes are cleared before any GetUnitTexture of a scene, so the bug behind
  `FixRadarOnTurmsPointer` hardly shows in GWX) and the grid name 0x63f052 ("XXXX" only before the first scene
  load; the denial dialogs are titled "" after it). WP7 / WP8 should take this into account for their Fix keys.
- **Helpers** (`CPHsieCore.h`): `Report`, `DayNumber`, `Random` / `Chance` / `RandomChance` / `RandomFloat`,
  `GameHourKey` / `MinuteOfDay`, `PlayerSub` / `Telegraph` / `CapTelegraph` / `Depth` / `BoatClass`,
  `TimeCompr()` (the TC manager's prevCompr / compr / prevMax / max, which the patches write directly), `Saved()`
  (crew record 1), and the pure forms of each (`...Of`).
- **Includes.** The CommunityPatches project has the include paths `../SH3/`, `../Menubase/`, `../MessageNet/`
  only; `game/scene.h` (and every header that needs `../../../lib/include`, e.g. TVector.h) does not compile
  there. CPHsieCore.cpp therefore uses views at asserted offsets for the two CGameSim members it reads. A
  package that needs such headers should ask WP1 for the include path.
- **The `#include` trap.** Processing any `#include` in an existing TU, even of a file that expands to nothing,
  takes one of cl's `$L` label numbers and changes the object. scene.cpp therefore includes CPHooks.h only
  under `#ifdef CP_ENABLED` and defines the vanilla macro forms in its `#else` branch (followed by `#line` to
  keep the numbering). Do the same in your hosts.

## Features

### hsie.helper.weather_snapshot (CGameSim::IsInRange)
- What: IsInRange keeps its result; on the visual (non-career) call it records the mission fog (through
  `g_pSim`, as the patch does), m_820 and round(2 * m_820), the sea wind (float and rounded int); on every call
  the two "bad weather" flags (range test true / true by the wind test).
- Where: scene.cpp line of `return ...` -> `CP_SCENE_ISINRANGE` -> `cp::hooks::SceneIsInRange` -> pure
  `cp::core::InRangeOf`. Fog, int wind and the flags go to `CP_SHARED` (GWX's SH3Sim reads them), the floats
  to `g_cps.hsie`. Off (`[General] Enabled=0` / no file): only the vanilla expression.
- Checked: against the GWX cave 0x63303e (disassembled again: `test ah,0x41` = strictly greater, `fst/fist`
  of +0x3d0, `fmul 2.0; fistp` of +0x820, fog via `[0x554a88]`); unit test (wind 12 / limit 10 -> true,
  12 / 1 / 1; rain case 1 / 0; equality false; 12.5 -> 12; career call writes only the flags).
- Differences: rounding `fist` = round half to even, done in C++ (`RoundNearestEven`).

### hsie.helper.state_init (CGameSim::LoadScene)
- What: at the start of every LoadScene, `g_cps.hsie`, `g_cps.stiebler` and `CP_SHARED` 0x63e100-0x63feff are
  zeroed (GWX's form: Stiebler 4C's one loop); 0x63e000-0x63e0ff (the SH3Sim base) and Stiebler's persistent
  words (`g_cps.stieblerKeep`, 0x63ff00..) are kept. Then the packages' `...OnSceneLoad` hooks run.
- Where: scene.cpp `CP_SCENE_LOAD()` on LoadScene's `{` line -> `cp::hooks::SceneLoad` -> `ResetSceneState`.
- Checked: GWX cave 0x633f91 (one loop to 0x63ff00); unit test of `ResetSceneState` (every byte of the zeroed
  and the kept ranges).
- Runs whatever the options say (it changes no game state).

### hsie.helper.per_second_gate and hsie.helper.dispatcher (CGameSim::Action)
- What: at Action's entry, before vanilla's early return (so also while paused), the real frame dt is added
  to an accumulator; at >= 1 s it is reset to 0 (the remainder is dropped) and, if g_pGuiDials and
  g_pOwnContact exist, the dispatcher runs: Stiebler's routine (silent running, patrol-grid reply), the
  telegraph sampler (prevTel = curTel; curTel = the player boat's telegraph), then diesel damage, hydrophone,
  move 1WO, internal reload messages, external reload, crash-dive blues, fog warning, periscopes,
  snorkelling, the O2 activity feed: H.sie's order.
- Where: `CP_SCENE_ACTION_BEGIN(dt)` on Action's `{` line -> `SceneActionBegin` -> pure `PerSecondStep`,
  `PerSecond()`. The feature blocks are entry points (stubs) of WP4 / WP5 / WP7 / WP8.
- Checked: GWX caves 0x635000 (`fld1; fcompi; ja`: runs unless 1 > acc, NaN runs; reset to 0; the two null
  tests) and 0x635049 / 0x638df4 (order, the Stiebler call first, `if g_pGuiDials` there); unit test (0.3 x 4
  -> one call at the 4th frame, acc 0; exactly 1.0 runs; 60 fps -> 9-10 calls in 10 s).
- Differences: the patch adds the dt it finds at [esp+8] (the caller's frame dt, equal to Action's argument in
  the normal call path, INVENTORY); we use Action's argument. Only with `[General] Enabled=1`.

### stiebler.minimum_tc call site and the per-frame hooks
- What: every exit of Action (the early return and the normal end; the patch hooks the shared `ret 4`) calls
  WP7's `MinimumTCEnforce` last; the normal end first calls `StieblerCmdSceneFrame(done)` (WP7, e.g. the
  surrender timer) and `StieblerSimSceneFrame(done)` (WP8) with the game seconds of the frame.
- Where: `CP_SCENE_ACTION_RETURN` (the early `return`) and `CP_SCENE_ACTION_END(done)` on the closing line.
- Checked: GWX: 0x4d71d2 jumps to the shared epilogue 0x4d760d, whose `ret 4` 0x4d7611 is the hook.

### hsie.collision_damage call site (TEMPORARY, GWX-DLL compatibility)
- What: `m_818->Action(step)` goes through `cp::gwx::SceneActionCall`: `__asm` with ecx = m_818, eax = its
  vtable, dt pushed, `call _cp_gwx_SceneActionCall` (the `call [eax+0x24]; ret` build_cp.py keeps at 0x4d741c),
  so SH3Collisions.act still sees the return address 0x4d741f. Without `CP_GWX_COMPAT` the plain call.
- Checked: the CP exe has `ff 50 24 c3` at 0x4d741c under `_cp_gwx_SceneActionCall`, SceneActionCall's code
  (`mov ecx,[ebp+8]; mov eax,[ecx]; push [ebp+0xc]; call 0x4d741c`); check_cp_compat.py: compatible.

### hsie.night_vision (scene part) and hsie.periscope_vibration (exe form)
- What: DrawMuseum's fog far value above the water (m_fogAbove.end, +0x7ac, which H.sie's EnvSim part scaled)
  is multiplied by WP5's `NightFogFactor()` (stub 1.0); the pure EnvSim factor is `cp::core::NightFactorOf`.
  Before the render loop, when WP5's `PeriscopeVibrationActive()` says so (stub false) and the camera is not
  under water, the drops post effect is requested at full strength (m_900 = 1, m_postEffect = 1.0), which is
  what CameraBehavior.act's patch makes the camera controller write every frame.
- Where: `CP_SCENE_NIGHT_FOG` on the `fog.end = ...` line, `CP_SCENE_POST_EFFECT` after ComputeHorizon.
- Checked: unit test of `NightFactorOf` (0.1, 0, -0.1294, -0.2588, -0.5 -> 1, 1, 0.75, 0.5, 0.5).
- Note for WP5 / WP1: with GWX's EnvSim loaded and `NightVisionFix=1`, GwxCompat::Fill sets switch 20 and
  EnvSim already scales +0x7ac; an exe factor on top would apply it twice. Either the exe factor returns 1
  while the GWX block switch is on, or Fill writes switch 20 = 0 once WP5's exe form exists.

### hsie.helper.marker_units
- What: the first full unit pass after a scene load collects up to 12 units parked at X = -1e7, Z = 7e6.
- Where: `cp::hooks::MarkerUnitCandidate(index, unit, x, z)` (pure `MarkerStep`), state `g_cps.hsie.marker*`;
  WP5 inserts the call in Mission/MisUnits.cpp (UpdateUnits' loop or DistanceToPlayer when called from it);
  WP6 reads the list. Runs with `WolfpackMod` (its only consumer).
- Bug fix `FixWolfpackDuplicateMarkers` (default 1): when unit 0 never reaches the hook the phase stays 0 and
  H.sie adds the same units again on every pass; the fix skips units already listed. 0 = H.sie's behaviour.
- Checked: unit test (two markers in pass 1, nothing in pass 2; without unit 0: 6 entries after 3 passes with
  the fix off, 2 with it on; the limit 12).

### Helpers (report, day number, random, range rounding, telegraph cap, pow, hour key)
- `Report` = OrdersQueue::Report(st, id, -1, v); `DayNumberOf` (tested: 1939-01-01 = 1, 1940-06-15 = 525,
  1942-06-15 = 1245, 1943-05-01 = 1561, 1940-08-20 = 590); `RandomOf` (rotate by ms & 31, mod n, n <= 0 -> 1;
  tested); `Chance` (signed `Random(100) < pct`); `RandomChance` (p == 0 -> false, else RandomFloat(0,1) <= p);
  `RangeRoundOf` (tested with INVENTORY's numbers 1234 -> 1200 ... 4.5 -> 0); `TelegraphCapOf` /
  `CapTelegraph` (equal is kept, `jae`; SetThrottle(+-limit, -1) on g_pGuiDials->m_4, the object the patch
  reaches through SubCmd); `AtLeastOnceOf` (1 - (1-p)^n; pow is the imported _CIpow, where the patch computed
  msvcr71's pow address from atol's); `HourKeyOf` / `MinuteOfDayOf` (Stiebler; tested incl. the month jump).
- The game accessors return 0 / do nothing when an object is missing where the caves would have faulted
  (no Fix key: no behaviour changes otherwise).

### hsie.helper.savegame_store (crew record 1)
- `HsieSaved` overlays g_crew[1] with H.sie's names (Renown = O2 deficit, Patrols = last tanker day, Type =
  pending BdU reply, Grad = BdU tonnage, HealthStatus = wolfpack episode, Rank = wolfpack day, and Stiebler's
  null-grid buffer at +2); `cp::core::Saved()`. Layout checked by the unit test (offsets, size 0xe4).

## Checks
- Without CP_ENABLED: objhash of every TU vs build/objbase.json: 0 differing existing TUs (the new
  CommunityPatches TUs compile to empty objects); build_cp.py step 1 = 9914dace...
- CP build (private out dir): links, 0 shifted / 0 missing reference symbols, import table identical; moved:
  CGameSim::Action, DrawMuseum, IsInRange, LoadScene (plus WP1's CActLoader / WinMain); check_cp_compat.py:
  compatible.
- `src/tests/CommunityPatches/run_tests.py`: test_cp_loader and test_cp_core pass.
