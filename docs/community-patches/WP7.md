# WP7: Stiebler commands and UI, Tycho's mouse factor, GWX's stopwatch id (done; the two commands not added)

Work package WP7 of [PLAN.md](PLAN.md) section 2. Credit: Stiebler (4C: Change Patrol Grid, Minimum TC,
Surrender option, Null Grid Fix, the hot keys and the per-mission reset), Tycho (Sh3 Patch v3: the mouse
sensitivity group), the GWX team (stopwatch activation). Re-implemented from the documented logic in
[INVENTORY.md](INVENTORY.md) ("Stiebler A", "Tycho v3 and GWX"); no patch code is copied.

## Files
| file | content |
|---|---|
| `SH3/input.cpp` | `CP_INPUT_PUTCHAR` (PutChar, after the store), `CP_INPUT_MOUSE_SCALE` (Update) |
| `SH3/Game.cpp` | `CP_ENTER_GAME()` in CGame::EnterGame, in front of `SetupSlots(true)` (where ClearSlots runs) |
| `menubase/menucontrols.cpp` | `CP_MENU_BUTTON_RELEASED` (MenuButton::Action), `CP_STATBMP_RELEASED` (MenuStatBmpArray::Action), both in front of the release message 0xaaaa0004 |
| `game/gameinfo.cpp` | `CP_PATROL_READ` (ReadPatrolsFile), `CP_DATED_REPORT_25B` (CheckHullReports, both 0x25b reports), `CP_FIDO_KIND` (UpdateMonitoring, both CheckDamageReports calls), `CP_FIDO_AFTER_CONTACTS`; the CP-only `DatedCrewReportFido` |
| `Mission/MisEvTrigObj.cpp` | `CP_NULL_GRID_ORDER` (UpdatePatrolOrders' NULL test) |
| `CommunityPatches/CPStieblerCmd.h` | WP7's own entry points, the CP form of the macros above, the pure functions |
| `CommunityPatches/CPStieblerCmd.cpp` | hot keys, mouse factor, button / stopwatch, mission reset, minimum TC, surrender, ShowOK / BdURadio helpers |
| `CommunityPatches/CPPatrolGrid.cpp` | the grid request and reply timer, the null grid |
| `CommunityPatches/CPStieblerCmdCalc.cpp`, `CPPatrolGridCalc.cpp` | the pure parts (tables, decisions) |
| `src/tests/CommunityPatches/test_cp_stieblercmd.cpp`, `test_cp_patrolgrid.cpp` | their unit tests (`run_tests.py`) |

Every host follows scene.cpp's pattern: `#ifdef CP_ENABLED` includes CPStieblerCmd.h, `#else` defines the
vanilla tokens (empty, or `v` / `grid` / `DatedCrewReport`), then `#line` restores the numbering. Note for
gameinfo.cpp: the file already has `#line` directives, so the logical number after a block in the middle
is not the physical one (checked with a `cl /E` listing).

Commands: the plan's `CMD_Request_New_grid` / minimum-TC commands are **not** added. Inserting into
ECommand renumbers every later command (many TUs change) and grows SH3Commands.cpp's `s_commandList`
(.data) and `s_cmdNames[CMD_COUNT]` (.bss), which build_cp.py forbids (plain sections keep their size); that
file is WP5's. The keys and the button work as Stiebler made them (PutChar, MenuButton::Action), so GWX's
data (Cmd455 without a binding, the button 0x3F290006) works unchanged. Commands.h / CommandList.h are
untouched. A later layout-neutral way: let GetCommandID know an extra name and dispatch an id above
CMD_COUNT in a handler of a CP TU.

## Features

### stiebler.change_patrol_grid (keys ChangePatrolGrid, ...MaxDepth / MinFuel / DenyChance / ReplyHours)
- What: Shift+M or the RO button 0x3F290006 in the 3D game: deeper than MaxDepth nothing; otherwise the
  2925 acknowledgement, then (as the patch, in this order) 2921 already used, 2920 grid not done, 2924 fuel
  <= MinFuel, the request is used up, 2922 denied with DenyChance, else 2923 and a new grid from the area
  table (never the current one; the order string gets the 4 characters, reached / done are cleared). The
  answer (radio "From: BdU" + dialog) comes ReplyHours hour-keys later on the per-second dispatcher.
- Where: `StieblerHotKey` / `MenuButtonReleased` -> `RequestNewGrid`; `StieblerPatrolGridReply` (WP3's
  dispatcher). State `g_cps.stiebler.grid*` (per scene, as GWX: WP3.md).
- Checked: logic vs the caves 0x638a91 / 0x638af9 / 0x638b12 / 0x638dca / 0x638d2b / 0x638d6f (the button
  hook verified in the vanilla and GWX images: both 0x4d03c6 and 0x51cf8c sit on the mouse-release
  `Message(0xaaaa0004)`); unit tests: every area border, the picks incl. wrap and "never the current",
  the request outcomes, the denial roll (exact `rnd & 3` for 0.25), the reply timing, the 2923 text.
- Fixes: `FixPatrolGridReplyTiming` (>= instead of exact hour), `FixPatrolGridDialogTitle` (denial dialogs
  untitled; 0 = titled with the last grid, "" after a scene load as in GWX), `FixPatrolGridTableTypo`
  ("CF98"), `FixLanguageIndependentText` (the grid replaces the first "XXXX" of 2923 instead of offset 0x10).
  `FixPatrolGridOncePerPatrol` has no effect: GWX's LoadScene loop already clears the "used" byte, so in
  GWX and here one request per loaded mission (the "once per session" of INVENTORY does not happen).
- Differences: the 2923 text is a copy (the patch wrote the grid into the global string table); the
  patch's 4-byte stores at +0x31 / +0x32 also cleared two bytes of the following member, here only
  m_bReached / m_bDone; an order shorter than 4 characters gets a new string instead of an overrun;
  m_fTimeInGrid is not reset (quirk kept: entering the new grid completes it); a missing string or object
  is skipped (no message) instead of a fault.

### stiebler.minimum_tc (keys MinimumTC, MinimumTCValue, FixMinimumTCGate)
- What: Shift+N toggles the mode with the 4997 / 4998 dialog; at every exit of CGameSim::Action, while on,
  a requested TC below MinimumTCValue sets requested TC, limit and previous limit to it.
- Where: `StieblerHotKey` ('N'), `MinimumTCEnforce` (WP3 calls it). Toggle per scene (GWX).
- Checked: caves 0x638abd / 0x6389c1 (`<` only, three stores); unit test of `MinimumTCOf`.
- Fix: `FixMinimumTCGate` = enforce on MinimumTC; 0 = GWX's gate on ReduceShipSighted.

### stiebler.surrender (+ stiebler.surrender_option trigger; keys SurrenderOption, SurrenderScuttleMinutes)
- What: `SurrenderArm` (WP5 calls it in ExecuteCmd's CMD_Report_nearest_radio_contact) arms; the next patrol
  report (`SurrenderPatrolReport`, WP6) records the hull %, the crew count, replaces the torpedo line with
  "Abandoning U-boat" and shows 566; after SurrenderScuttleMinutes the hull is set to 2 hit points
  (`StieblerCmdSceneFrame`); the final page (`SurrenderFinalText` / `SurrenderFinalCrew`, WP4) shows
  "Abandoning U-boat" for 561-563, "Saved by U-boat" / "Saved by Allies" for 584 (rolled once against the
  hull %), and survivors = round(rnd8 / 256 * (total - excluded)), wounded 0, the rest dead.
- Checked: caves 0x638300 / 0x638428 / 0x638591 / 0x63868a / 0x6386da; unit tests of the timers (incl. the
  23:50 case), the heading roll (0.390625 scale, `>`), the split (halves to even), the excluded-crew test
  (`SurrenderCrewExcludedOf` / `SurrenderExcludedOf`, both settings).
- Fixes: `FixSurrenderCrewTest` (user decision: only living crew can survive. The men already lost when the
  sequence starts, i.e. used crew records with HealthStatus +0x58 == 2 (`SCrewRec::kind` / `m_58`: 0 fit,
  1 wounded, 2 lost, as CountCrewGrades counts the dead), are excluded from the survivor draw, at most the
  end-crew dead count; wounded men can still be saved; record 1, H.sie's saved state, is skipped. 0 = the
  patch's count of records with Morale +0x50 == 0, read as an integer, which in practice is about nobody),
  `FixSurrenderTimer` (elapsed game time; 0 = the minute-of-day test, which never fires after
  23:49), `FixLanguageIndependentText` (title by id; 0 = the English "U-boat destroyed " prefix).
- Differences: no MenuStaticText::Draw hook; texts are returned per string id (the patch rewrote the global
  strings and counted the static texts drawn), so nothing needs restoring and the next mission's final page
  is clean (bug 1); the results are rolled once and kept until the next EnterGame / scene load, so a page
  that asks twice gets the same texts; the end-crew total is the end triple's sum (the hook gets the end
  counts, the patch read the start triple); the null-grid pointer is not cleared (it is a heap copy now).
  For WP4: call SurrenderFinalText for the title before the heading.

### stiebler.null_grid_fix (key NullGridFix, FixNullGridPatrolData)
- What: ReadPatrolsFile records the year class (19x2 -> 1, 19x5 -> 2) and flotilla digit (902..909, else 4)
  of the last patrol read; at UpdateCareerStatus' "NULL" (`NullGridName`, WP4) the grid buffer of crew
  record 1 (+2, `HsieSaved::nullGrid`) is made once (MakeGrid's offsets) and copied; UpdatePatrolOrders
  installs it for a patrol without an order.
- Checked: caves 0x638f00 / 0x638f4d / 0x639003 / 0x639052 / 0x638f30; unit tests (INVENTORY's examples:
  1942/VII/2 -> AK13, flotilla 907 -> group 9, XXI -> IX column, II/1944 -> group 0, the 0x20 fallback).
- Fix: `FixNullGridPatrolData` = game year and the career's current flotilla (m_flotList[m_flotSel]) when the
  grid is made; 0 = GWX: the values read at career load, which GWX's LoadScene loop has zeroed by then (so
  only the default rows by boat type are used).
- Differences: UpdatePatrolOrders gets a heap copy (EngAlloc, freed by CMisUnitsConfig::Reset), only when the
  buffer is not empty (INVENTORY hazards 2 / 3).

### stiebler.helper.show_ok_dialog, stiebler.helper.bdu_radio_message, stiebler.helper.mission_reset
- `ShowOK`, `BdURadio` (ShowRadioMessage on the mission log m_log2, from 4193, no sound) and
  `StieblerEnterGame` (surrender state; WP8's StieblerSimOnEnterGame for the smoke timer / CAM counter).
  Mission reset runs with `[General] Enabled=1`.

### tycho.mouse_sensitivity (key [Tycho] MouseSlowdown)
- The mouse-look scale `(1/600) / dt` divided by MouseSlowdown (> 1); GWX 2 = its one-byte edit 1/1200
  (exact in float). Checked against the .rdata byte at 0x51daa6.

### gwx.stopwatch_activation (key [Misc] StopwatchActivationId, was [GWX])
- A MenuStatBmpArray released under the mouse with that id: `g_pGuiDials->Toggle()`,
  `CGameInfoTorpedo::s_current = 0`, then the vanilla message. Checked against GWX's 0x51cf8c.

### Hooks for WP8 in WP7's files
- Fido: gameinfo.cpp calls `FidoDamageReportKind` (both CheckDamageReports calls of the m_1fea98 <= 0 branch:
  one call site 0x4fa6ae in sh3.exe), `FidoAfterContactsInRange`, and the 0x25b report goes through
  `DatedCrewReportFido` with `FidoHullReportText` (both 0x25b calls are the one site 0x4fa316).
- CAM counter: through `StieblerEnterGame`.

## Checks
- Without CP_ENABLED: objhash over all 518 TUs vs build/objbase.json: 0 differing existing TUs (the 20
  differences are the CommunityPatches TUs, which compile to empty objects); build_cp.py step 1 = 9914dace...
- build_cp.py (private out dir): links, 0 unresolved, 0 shifted / 0 missing reference symbols, import table
  identical; check_cp_compat.py: compatible. Moved in WP7's TUs: input (PutChar, Update; CActLoader is
  WP1's), Game (EnterGame), menucontrols (MenuButton::Action, MenuStatBmpArray::Action), gameinfo
  (ReadPatrolsFile, CheckHullReports, UpdateMonitoring + the new DatedCrewReportFido), MisEvTrigObj
  (UpdatePatrolOrders).
- `src/tests/CommunityPatches/run_tests.py`: all pass, including test_cp_patrolgrid and test_cp_stieblercmd.
