# WP6: H.sie radio, BdU messages and wolfpack (done)

Work package WP6 of [PLAN.md](PLAN.md) section 2: H.sie V16B1's "BDU Messages" (with Stiebler 4C's "BdU
message improvement" as an option), "Wolfpack Mod" and "Wolfpk less contact reports". Credit: H.sie (V16B1,
with the people he credits; the wolfpack idea came from LGN1) and Stiebler (4C). Re-implemented from the
documented logic in [INVENTORY.md](INVENTORY.md) "H.sie B" and checked against the caves of GWX's sh3.exe
(and, for the BdU block, the H.sie V16B1 image); no patch code is copied.

## Files
| file | content |
|---|---|
| `src/.../Menu/RadioReports.cpp` | the hook macros `CP_RADIO_*` (WP6's features plus the host calls for WP7's `SurrenderPatrolReport` and WP8's `SmokeOnHorizonFormat`) |
| `CommunityPatches/CPHsieRadio.h` | WP6's pure functions (`cp::radio`, `cp::wolfpack`) and hook entry points |
| `CommunityPatches/CPHsieRadio.cpp` | the BdU hook, hull / fuel reads, `RadioOnSceneLoad` |
| `CommunityPatches/CPHsieRadioCalc.cpp` | `BdUCategoryOf`, `BdUReplyOf` (pure) |
| `CommunityPatches/CPWolfpack.cpp` | the wolfpack hooks, PlacePack / PlaceOne on the marker units |
| `CommunityPatches/CPWolfpackCalc.cpp` | `AvailablePercentOf`, `PackFailPercentOf`, `AbortPercentOf`, `PackBearingsOf`, `PlaceOneOf`, `StepOf` (pure) |
| `src/tests/CommunityPatches/test_cp_radio.cpp` | unit tests of the two Calc TUs (`run_tests.py` entry) |

RadioReports.cpp includes the two CP headers only under `#ifdef CP_ENABLED`. In the `#else` branch the
macros expand to exactly the vanilla tokens (or nothing), and `#line 255` keeps the numbering after the block.

## Features

### hsie.bdu_messages (+ stiebler.bdu_message_improvement)
- What: BdU's answer to a patrol report (vanilla 4197 / 4198) becomes one of 28 answers (4835-4862). The
  choice depends on the net tonnage (allied - neutral - axis), the tonnage since the previous answer (H.sie's
  memory is saved crew record 1 "Grad"), the tonnage category, hull < 50 % and fuel < 1/3, plus random
  variants. "Return to base" (4199) stays vanilla. With `[Stiebler] BdUMessageImprovement` the memory is
  reset to 0 after each answer, so the whole patrol is graded. The plain-acknowledgement shortcut is 1/4
  (H.sie 1/8), the 2000-4999 t band gives a message half of the time (H.sie 3/4), and a damaged hull gives
  `BdUHullMessageId` (4834) instead of "start return" (4837).
- Where: both patrol-answer calls in CRadioReports::Update (`CP_RADIO_BDU_REPLY`, one call site in the
  binary) -> `cp::hooks::BdUReply` -> `cp::radio::BdUReplyOf`. Options: `[HSie] BdUMessages`,
  `BdUHullMessageId`, `FixBdUHullMessage`, `[Stiebler] BdUMessageImprovement`.
- Data: hull = the player unit's controller 0x3420f55b (SHullInfo `m_hull / m_maxHull`, as
  CGameInfo::UpdateHull reads it). H.sie reached the same layout through the engine scene's first controller.
  Fuel = `g_pGuiDials->m_4` `m_360 / m_358` (Dials slot 34). NaN counts as low, as with the patch's
  `fnstsw` C0 test. A missing object counts as "not low".
- Checked: the GWX cave 0x634192-0x63440e and the H.sie image's 0x634192-0x6343e0, disassembled again. Both
  use Kernel Random32 directly, in this order: error 1/16 before the memory update; damage roll; new
  category; shortcut; bands; "only hostile ships"; aggressive roll with mask `(2 << curCat) - 1`. Unit test:
  category boundaries (999 / 1000 / 19999 / 20000 / 39999 / 40000 / 99999 / 100000), every band edge
  (15000 / 14999 / 10000 / 5000 / 4999 / 2000 / 1999), both variants, the damage split, the scripted random
  values all used and no more.
- Fix `FixBdUHullMessage` (default 1): Stiebler's hull answer 4834 is missing from GWX's menu file (empty
  message). With the fix, an empty string for `BdUHullMessageId` falls back to 4837. 0 = the empty message.

### hsie.wolfpack (+ hsie.wolfpack_less_reports)
- What, in SendContactReport:
  * the interval drops from 720 to 55 minutes (the gap is kept for the abort chance);
  * every known enemy ship is reported, without the "seen in the last 5 minutes" test;
  * before the report text, the episode state machine runs (below);
  * convoy lines report the TDC speed / course dials (slots 28 / 24, rounded to nearest) instead of the
    contact's true values.
  In CRadioReports::Update, the contact-report answer of the "RandomInt(100) <= 2" branch shows the
  episode's pending BdU answer (4863-4892, saved crew record 1 "Type") and clears it.
- State machine (`cp::wolfpack::StepOf`, H.sie 0x633a3d). The episode word (crew record 1
  "HealthStatus") holds the count, the required count (Random(11) + 2 with `WolfpackLessReports`, else
  Random(23) + 2) and the "pack loses contact" bit (PackFails: 5 / 40 / 80 % by date). The last episode's
  day is crew record 1 "Rank" (3-day cooldown). Availability is 80 % in the North Atlantic and 40 % in the
  mid Atlantic, halved before mid-1942 and after April 1943, none before 20 Aug 1940 or after Sep 1943. The
  abort chance is 2 % + wind terms + 20 % per gap threshold (181 / 300 / 480 / 720 min). The attack comes
  at night (sun object below the horizon, the game's IsPeriscopeRaised) with fog < 3. Then PlacePack moves
  up to 4 registered marker units (WP3's list, Campaign_SCR.mis Wolf1..Wolf12 parked at -1e7 / 7e6)
  25 km ahead along course +-12 deg and +-37 deg.
- Where: RadioReports.cpp `CP_RADIO_TOO_SOON`, `CP_RADIO_FRESH`, `CP_RADIO_WOLFPACK_STEP`,
  `CP_RADIO_CONVOY_SPEED/COURSE`, `CP_RADIO_CONTACT_REPLY` -> CPWolfpack.cpp. Wind and fog come from WP3's
  weather snapshot (`CP_SHARED.windSpeed` / `missionFog`, marked TEMPORARY). The player position comes from
  CMisUnitsConfig::m_pPlayerUnit (CGameSim +0x7ec -> +0x88), which INVENTORY names as the meaning of H.sie's
  StateMachine.dll pointer chain. Options: `[HSie] WolfpackMod`, `WolfpackLessReports`,
  `FixWolfpackForcedLaunch`, `FixWolfpackFirstReportAbort` (and WP3's `FixWolfpackDuplicateMarkers` for
  the marker list).
- Checked: GWX caves 0x633a20-0x633f8a and helpers 0x637033-0x63714c, disassembled again: the order of the
  random calls (Available's Chance, then Random(n), then PackFails' Chance; then the abort Chance, then the
  answer's Random), the signed byte compare `cmp al, ah`, the InRect argument order, Available's `shr`
  halvings, PlaceOne's checks (registration phase 2, the last entry still parked, decrement only on a move).
  The ecx value that Available / PackFails keep across their calls is safe: Kernel's Random32 touches only
  eax, checked in Kernel.dll 0x1000bbe0. Unit test: availability over the rectangle edges and the date steps
  589 / 590 / 1274 / 1275 / 1559 / 1560 / 1709 / 1710, PackFails steps, abort sums, the bearings, PlaceOne
  geometry (course 0 -> dz = +25000; 90 -> dx = +25000), and every exit of the state machine: too fast
  (13.0 is not too fast), cooldown, unavailable (no units: no roll), new episode with both report ranges and
  the fail bit, stale episode (gap >= 1440), continue / abort, launch with and without placed units,
  daylight / fog, contact lost, the 50-report launch, the launch-now override.
- Differences from the patch:
  * Everything is tied to `WolfpackMod`, including the two contact-filter nops and the pending-answer hook,
    which H.sie applies unconditionally. Off = the vanilla code.
  * Missing objects (player unit, dials) give 0 / "no pack" where the caves would have faulted.
  * The >360-minute branch of Update still shows the vanilla answer and leaves the pending answer for later,
    as in the patch.
- Fix `FixWolfpackForcedLaunch` (default 1): H.sie means to launch the pack after 50 homing reports, but
  the cave tests `cmp al, 0x32` after `and eax, 0x10000`. At that point al is always 0 (0x633ae1-0x633aee),
  so the forced launch never happens and a long day / fog shadowing can only end by an abort. With the fix,
  50 counted reports launch the pack. 0 = H.sie's behaviour.
- Fix `FixWolfpackFirstReportAbort` (default **1**; decided after reading H.sie's V16B1 readme: it describes the
  report-gap penalty only for irregular contact reports while shadowing, and calls wolfpack availability "very
  high" in 1942, which an ~82 % abort at the first report contradicts; 0 = H.sie's code behaviour).
  Evidence: the abort chance at 0x633b0d always adds 20 % for each of the gap thresholds >181, >300, >480
  and >720 minutes. The gap is the time since the previous contact report (0x63e180), and it is used also on
  the report that has just started a new episode (0x633a7e-0x633acc falls through into the same code). A
  new episode starts either when the previous one ended (and the 3-day cooldown has passed) or when the gap
  is >= 1440 minutes. In both cases the gap is usually more than 720 minutes, so the first report of a new
  episode aborts with 82 % (+ wind) and starts another 3-day cooldown. The only exceptions are the first
  report of a mission or after loading a save (gap 0), or when the player sent other reports during the
  cooldown. The thresholds look meant for a shadowing boat that stopped reporting. With the key = 1, the
  gap does not count on the report that starts an episode (only 2 % + wind).

## Checks
- Without CP_ENABLED: RadioReports.obj is identical to build/objbase.json (objhash); the new CP TUs compile
  to new objects; build_cp.py step 1 = 9914dace...
- CP build (private out dir; Sensors.cpp, another package's work in progress, fell back to its vanilla
  object): links with 0 unresolved. Moved functions of WP6: CRadioReports::Update, SendContactReport,
  SendPatrolReport (host call), AddContact (host call). check_cp_compat.py is still to be rerun after the
  build-tool fixes; at the time of writing, WP4's `_CIfmod` import shifted the layout.
- `src/tests/CommunityPatches/run_tests.py`: test_cp_radio passes.
