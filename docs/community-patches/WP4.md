# WP4: H.sie crew and career features (done)

Work package WP4 of [PLAN.md](PLAN.md) section 2: H.sie V16B1's features on the crew / damage-control page,
the end-of-patrol page and the main menu, plus the host hooks of WP7's features in WP4's files. Credit: H.sie
(V16B1 hardcode fixes; the oxygen idea is LGN1's). Re-implemented from the documented logic in
[INVENTORY.md](INVENTORY.md) and the GWX exe's caves (disassembled again for this package); no patch code is
copied.

## Files
| file | content |
|---|---|
| `src/.../SH3/Pages/PageBarracks.cpp` | hook macros in ShowCategoryInfo (item repair time), TrainItem, Decay, UpdateWatch |
| `src/.../SH3/Pages/CareerUtils.cpp` | CountCrewGrades (U-tanker latch), UpdateCareerStatus (WP7's `NullGridName`) |
| `src/.../SH3/Pages/PageFinal.cpp` | ResetAlpha (dock detection, WP7's title / heading texts), Message ("Continue mission"), FormatStats (WP7's crew counts) |
| `src/.../SH3/Pages/PageMain.cpp` | SaveScrollOrigin (version label) |
| `CommunityPatches/CPHsieCrew.h` | the CP form of the host macros, the pure functions (`cp::crew`), WP4's hook entry points |
| `CommunityPatches/CPHsieCrew.cpp` | the hook entry points (game accessors through views at asserted offsets), WP4's own POD state |
| `CommunityPatches/CPHsieCrewCalc.cpp` | the pure computations |
| `src/tests/CommunityPatches/test_cp_crew.cpp` | unit tests of CPHsieCrewCalc.cpp (`run_tests.py` entry) |

Every host file includes `CPHsieCrew.h` only under `#ifdef CP_ENABLED`, defines the vanilla macro forms in
`#else` (exactly the vanilla tokens, or nothing) and restores its numbering with `#line` (WP3's pattern).

## Features

### hsie.realistic_repair (`RealisticRepair`, `RepairFactor`)
- What: the repair time of a damaged item on the damage-control page is the vanilla time times the factor,
  shown as "(hours + 1):00"; the repair progress of the item (Decay called from TrainItem) is divided by the
  factor. The morale / fatigue line of a category and officer training (TrainOfficer's Decay) are unchanged.
- Where: ShowCategoryInfo's item line `CP_BARRACKS_ITEM_HOURS(FormatHours, t, buf)` ->
  `cp::hooks::BarracksRepairHours` (pure `RepairHoursOf` / `FormatRepairHoursOf`); TrainItem's two calls
  `CP_BARRACKS_REPAIR_DECAY(Decay, dt, p)` record the item (H.sie told the call apart by the caller's ebx == v);
  Decay's `*v -= CP_BARRACKS_DECAY_STEP(step, v)` -> `BarracksDecayStep` (pure `RepairStepOf`).
- Checked: GWX caves 0x633156 (`t *= Val1` when ebx >= 0xffff, before vanilla's `+ 0.5`), 0x63317b
  (`push 0; inc ecx`: h + 1, minutes 0) and 0x633132 (`fdiv Val1` when ebx == ecx = v, before `fsubr [ecx]`);
  unit test (1800 s x 60 -> "31:00", exact hours also + 1, step / 60).
- Differences: none (the "+1 hour" rounding is H.sie's and kept).

### hsie.oxygen_supply (`OxygenSupply`, `O2RenewableFactor`, `O2BottledFactor`)
- What: under water (vanilla's limited-O2 tick every 600 game seconds) the renewable-air deficit grows by
  `rate[j] * crew / nominalCrew[j] * activity[level]` / factor 1 ("Oxygen: NN Percent." when the rounded
  percent changes), past the boat's limit the bottled air (career m_1fea60, vanilla's counter) is used / factor 2
  ("Oxygen too low. Using oxygen supply." once, time compression to 1). Surfaced: the deficit is cleared
  ("Oxygen back to normal: 21 Percent." if a percent had been reported); the bottled air used stays. The activity
  level: 3 when any Decay applies (repairs, also officer training, as in H.sie), 2 while an internal reload runs
  (WP5's `g_cps.hsie.intReloadNow`), 1 unless silent running; reset by each tick.
- Where: UpdateWatch `CP_BARRACKS_O2_TICK(&m_1fea60, g_CampaignMode, crew) switch (...)` (crew = mission state
  +0x6c, as the cave reads it) -> `BarracksOxygenTick`; `CP_BARRACKS_O2_SURFACED() m_1fea60 = 0` ->
  `BarracksOxygenSurfaced`; Decay -> `BarracksDecayStep`; dispatcher `HsieOxygenFeed`. Pure `OxygenTickOf`,
  `OxygenSurfacedOf`, `O2ActivityFeedOf`. The deficit stays in g_crew[1] "Renown" (`HsieSaved`), the latch /
  last percent / level in `g_cps.hsie` (per scene).
- Checked: GWX caves 0x6332dd (tables 0x63c034/44/54/64 by j = 3 - mode, `ja` = deficit > limit, `frndint`,
  `je` / `jae 21.0` skip, messages 0x12cf / 0x12d1, `[GetTimeComprManager()+8] = 1.0`), 0x633414 (integer
  tests of the deficit and the last percent, message 0x12d0 with 21.0, m_1fea60 not reset), 0x63311f (raise to
  3, no flag test) and 0x6357a3 (feed); unit test (Type VII, 44 men, factor 2: +0.00226 per tick, first report
  20 % at tick 10, bottled at tick 65, +0.00181 per bottled tick, factor 0.7 at activity 0, Type XXI x 1.5,
  surfacing messages).
- Differences: a boat class outside 0..3 (H.sie reads his tables out of bounds) keeps the vanilla switch; the
  activity feed and the Decay raise run only with `OxygenSupply` (H.sie: always, but only the tick reads them).

### hsie.move_1wo_to_bridge (`Move1WOToBridge`)
- What: once per second, when the bridge officer button turns on (surfacing) and the bridge post (crew record
  0) is empty, the officer of record 8 (else 9) is copied there (id 0, the source emptied) unless the zone H.sie
  takes for the conning tower has damage >= 0.9; an open crew page is refreshed (two HandleCommand calls).
- Where: dispatcher `cp::hooks::HsieMove1WOToBridge` (pure `Move1WOZoneOf` with H.sie's cdq/xor distance rule,
  `Move1WOSourceOf`); state `g_cps.hsie.bridgePrev`.
- Checked: GWX cave 0x635294 (`cmp bx, 0x100`, records 0x5f6270 / 0x5f6990 / 0x5f6a74, `rep movsd` 0x39 dwords,
  `jb 0x1000`, `fcompi; jae` 0.9, `[0x6307bc]+0x50 == 0x30`, commands 0x40024 / 0x40030); unit test.
- Differences: missing objects (no page, no zone list, no second node) skip the step where the cave would fault.

### hsie.u_tanker (`UTankerResupply`, `UTankerMinDays`, `UTankerFuelFraction`, `UTankerMaxTorpedoes`; fix `FixUTankerDockText`)
- What: when the end-of-patrol page offers to dock at a "U-..." base, "Continue mission" resupplies the boat:
  fuel + fraction of capacity, the second store + 5..20 % of its maximum, 1..max torpedoes into empty slots of the
  4-slot store; refused (message 4833 / 4832 / 4831) for Type II / XXI, within MinDays of the last docking (day
  number in g_crew[1] "Patrols"), in fog 3 or wind above 10 m/s. Success: 4830 with the torpedo count.
- Where: CountCrewGrades `CP_CAREER_COUNT_GRADES()` clears the latch (as the cave on every call does);
  ResetAlpha `CP_FINAL_DOCK_FOUND(base->m_name)` and, after its CountCrewGrades, `CP_FINAL_DOCK_CHECK(m_44cc)`
  set it; Message case 0x20000003 `CP_FINAL_CONTINUE()` -> `UTankerContinueMission`. Pure `UTankerRefusalOf`,
  `UTankerFuelOf`, `UTankerStoreOf`, `UTankerLoadOf`, `UTankerDockTextOf`, `UTankerBaseNameOf`.
- Checked: GWX caves 0x633743 (latch cleared, `ebp == 2`, 11 / 14-byte compares with 0x63cc0a / 0x63cc18) and
  0x6335a1 (unsigned mode tests, `jl 14`, fog 0x63e118 == 3, wind 0x63e104 > 10, fuel doubles +0x358 / +0x360,
  loader chain +0xc4/+0x2240/+0x24/+0x4c, `Random(16)+5` x 0.01, `[0x63e000]+0x45998`, `Random(4)+1`, slot
  loop); unit test.
- Bug fix `FixUTankerDockText` (default 1): H.sie recognises the dock only by the English / German page text;
  the fix tests the base's own name ("U-" prefix) while the button still shows that base. 0 = H.sie's test.
- TEMPORARY (GWX-DLL compatibility): the torpedo object comes from GWX's SH3Sim (`CP_SHARED.sh3simBase` +
  0x45998); without it (Steam SH3Sim) no torpedoes are loaded (count 0). Fog / wind are the snapshot values in
  `CP_SHARED`.
- Differences: missing objects skip their part; a NULL torpedo pointer loads nothing (H.sie would count empty
  slots filled with NULL); `UTankerMaxTorpedoes` 0 = none (H.sie's constant is 4).

### hsie.version_string (`VersionLabel`, `VersionLabelSuffix`)
- What: after vanilla's `sprintf(m_version, "v %d.%d", ...)` (only when GetExeVersion succeeded, as in H.sie)
  a non-empty VersionLabel replaces the text and a non-empty suffix is appended after a space, within the 64
  bytes of m_version. GWX settings: "v 1.4 + Community Patches"; `VersionLabel=v 1.6B1` gives H.sie's label.
- Where: PageMain.cpp `CP_MAIN_VERSION(m_version)` -> `MainVersionLabel` (pure `VersionLabelOf`, tested).
- Checked: cave 0x633000 (format 0x63cc00 "v 1.6B1" without conversions).

### Host hooks for WP7 (stiebler.null_grid_fix, stiebler.surrender)
- UpdateCareerStatus: `CP_CAREER_NULL_GRID(m_baseName) strcpy(m_baseName, "NULL")` -> `NullGridName`.
- ResetAlpha: both subtitle `SetText` calls through `SurrenderFinalText(id, text)`; the heading item m_4334
  (string 584) through `FinalHeadingText` (keeps the game's pointer and shows WP7's choice).
- FormatStats: the end-crew counts of the crew line (string 513) through `SurrenderFinalCrew` (copies; the
  mission state is not changed).

## Checks
- Without CP_ENABLED: objhash over all 518 TUs vs build/objbase.json: WP4's four host TUs identical; the only
  differing existing TU at the time was game/gameinfo.cpp (WP7, in progress, identical again later); the new
  CommunityPatches TUs are new objects. build_cp.py step 1: IDENTICAL to the recorded reference.
- CP build (private out dir): links; 0 reference symbols shifted / missing, import table identical (no new
  imports: the only CRT functions used are sprintf, strncpy, strstr, floor, which sh3.exe imports);
  check_cp_compat.py: compatible. WP4's moved functions: CPageBarracks::Decay, ShowCategoryInfo, TrainItem,
  UpdateWatch; CountCrewGrades, UpdateCareerStatus; CPageMain::SaveScrollOrigin; CPageFinal::FormatStats,
  Message, ResetAlpha (exactly the hooked ones).
- `src/tests/CommunityPatches/run_tests.py`: test_cp_crew passes (with the others).
