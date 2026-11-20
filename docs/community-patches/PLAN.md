# Community patches in sh3.exe from source: implementation plan

Branch `SH3-Community-Patches`. Goal: everything H.sie V16B1, Stiebler 4C and Tycho v3 offer, plus the GWX-only
edits, implemented in our reconstructed C++ source and switchable at runtime from `communitypatches.ini`
(schema: [communitypatches.ini.md](communitypatches.ini.md); feature details: [INVENTORY.md](INVENTORY.md)).
Byte identity is not required on this branch. Credit: H.sie (and those he credits: LGN1, Stiebler, Makman94,
Rubini, SquareSteelBar, reaper7, FaderBerg, Sergbuto), Stiebler (icons by SquareSteelBar), Tycho, the GWX team.

## 0. Ground rules for the implementation agents
- Work from INVENTORY.md. Each feature entry gives the hook site, the cave pseudocode, the data it uses (named
  through our headers), the source home and the option. Keep the patch's semantics, including its quirks,
  unless INVENTORY marks a quirk as a bug **and** the ini has a key for the fix (default = GWX behaviour).
- No fixed addresses, no `.pcode`-style tables at absolute VAs, no reuse of crew record 1 for state (H.sie
  hid persistent state there, see Q5). New state goes into `CommunityPatchState`.
- Every change sits behind its option: with `communitypatches.ini` absent, the exe must behave as vanilla.
  For a function that was MATCH, the off-path must stay the vanilla code path (test: compile the TU with all
  options compiled to "off" constants and sh3match it, see section 4).
- One feature (or one helper) per commit-sized change; update INVENTORY.md's "status" column as you go.

## 1. Build mode for this branch ("modern" build)
The byte-identical build (`re/tools/build_sh3exe.py`: recorded link, `/ORDER:@sh3.order` placing every function
and data unit at its sh3.exe address, pull references, the generated mid-`.text` import thunks,
`/FORCE:MULTIPLE`, the Rich post-step, the timestamp) cannot absorb changed code: a function that grows no
longer fits its slot, new functions/data have no order entry, and the recorded `.rdata` order breaks.
Proposed `--modern` mode (new option of build_sh3exe.py or a separate `build_sh3exe_modern.py`):
1. Compile every TU as now (buildtus flags per member: same cl 13.10.3077, same /O2 /Ob1 etc., so unchanged
   functions keep their codegen), plus the new TUs (`SH3/CommunityPatches.cpp`, the feature TUs).
2. Link the objects and libraries plainly with link 7.10: no `/ORDER`, no linked-copy rewriting (no static
   COMDATs externalised, no `.rdata` as COMDATs, no pull references), no `thunks.obj` / `/FORCE:MULTIPLE`
   (the import thunks come from the import libraries as usual), `/OPT:REF /OPT:ICF` as the project flags
   say, `/LARGEADDRESSAWARE` (H.sie's "4GB patch"; GWX has it), `/BASE:0x400000 /FIXED` (sh3.exe has no
   relocations and some engine data is referenced by absolute address from the DLLs, see risk R1),
   `/SUBSYSTEM:WINDOWS`, the same import libraries (implibdata.py), the resources from `SH3/sh3.rc`.
3. No post-link steps (no Rich rewrite, the link timestamp is fine). Output: `OUT\sh3.exe` + map.
4. Needs: the member list and library sequence from `recipe.json` (reuse), a flag to drop the FITTED link
   devices, the new TUs added to the SH3 member, and `/EXPORT:CP_GetOptions /EXPORT:CP_GetShared` (or
   `__declspec(dllexport)`) for the plugin interface. sh3.exe exporting functions is harmless.
5. Keep the byte-identical build working on the branch for the "all off" check (section 4): the feature code
   must compile away when `CP_COMPILE_VANILLA` is defined, so `build_sh3exe.py` still reproduces sh3.exe from
   the branch's sources.
Risk: functions whose MATCH depends on the FITTED link layout (none at function level; the link devices only
place code) behave the same either way; the absolute-address assumptions are listed in R1.

## 2. Work packages (in order)

Sizes are rough C++ line estimates for the feature code (excluding tests).

| WP | content | files (our source) | size | depends on |
|---|---|---|---|---|
| WP0 | modern build mode (section 1) | re/tools/build_sh3exe*.py, recipe | tooling | - |
| WP1 | config loader + option/state structs + plugin interface: `CommunityPatches.h/.cpp`, `CommunityPatchState.h`, call in WinMain before `new CActLoader`, `SkipActs` in CActLoader (input.cpp, **DIFF**), parser unit tests, the default ini file | SH3/Main.cpp, SH3/input.cpp (CActLoader), new SH3/CommunityPatches.* | 500 | WP0 |
| WP2 | Tycho constants and the GWX-only exe edits (all literal replacements) | Menu/NavMap.cpp, Menu/MapTools.cpp, Menu/MapGrid.cpp (g_MapGrid colours: initialise from options at map creation), Menu/PeriscopeView.cpp, game/SeaFoam.cpp, game/Terrain.cpp, SH3/Pages/PageNavigationMap.cpp, SH3/Pages/PageUboat.cpp, SH3/input.cpp (mouse scale), SH3/Main.cpp (screenshot folder: create it), Menu/PageLoading.cpp, menubase/menucontrols.cpp (MenuStatBmpArray::Action activation id) | 250 | WP1 |
| WP3 | H.sie infrastructure: weather snapshot (CGameSim::IsInRange: record wind / fog / block flags into the shared state), state reset in CGameSim::LoadScene, the once-per-second dispatcher in CGameSim::Action (hsie.helper.per_second_gate: accumulate dt, run at >= 1 s, before the paused early return, as H.sie does), helpers (report to console by station, day number, random, range rounding, telegraph cap), persistent state save/load keys (Q5) | game/scene.cpp, new SH3/CommunityPatchesHsie.cpp | 400 | WP1 |
| WP4 | H.sie crew / barracks / career: realistic_repair (CPageBarracks::FormatHours, Decay), oxygen_supply (CPageBarracks::UpdateWatch, Decay activity, the per-second activity feed), move_1wo_to_bridge, u_tanker (CountCrewGrades detection, CPageFinal::Message resupply), version_string (CPageMain::SaveScrollOrigin) | SH3/Pages/PageBarracks.cpp, CareerUtils.cpp, PageFinal.cpp, PageMain.cpp | 600 | WP3 |
| WP5 | H.sie sensors / weapons / dive: wo/wp_range_inaccuracy (MisCmd::ReportContact, CTDC::Observe), radar_fix (CWeaponStations::Aim), hydrophone_fix (CGunTargeting::IsGunManned, CSpeedTask::Update, CSensorsCtl::UpdateSensorStates + deaf condition), torpedo_failure (SubCmd::AimGun), pistol_switch_all_tubes (SubCmd::ExecuteCmd / CTDC::SetTorpedoFlag), war_news (CRadioMessageList::Update), crashdive_blues, fog_warning, periscopes (exe part + force the vibration post-effect, replacing CameraBehavior's patch), snorkelling, diesel_damage, external/internal torpedo reload exe parts (SH3Commands::Action lockout + state machine) | Mission/MisTDC.cpp, MisUnits.cpp, CrewAI.cpp, CampaignRadioMessages.cpp, sh3commands/SH3Commands.cpp, InOutCmd/SubCmd.cpp, MisCmd.cpp, Sensors/Sensors.cpp, game/scene.cpp | 900 | WP3 |
| WP6 | H.sie radio: bdu_messages with the Stiebler improvement as an option (CRadioReports::Update), wolfpack + less reports (CRadioReports::Update / SendContactReport, the two nopped conditions, the 55-min interval, marker-unit registration in CMisUnitsConfig::DistanceToPlayer, the pack placement) | Menu/RadioReports.cpp, Mission/MisUnits.cpp | 700 | WP3 |
| WP7 | Stiebler commands / UI: proper commands for Request_New_grid (Shift+M, MnID 0x3F290006) and the minimum-TC toggle (Shift+N) instead of the PutChar hook, OK-dialog and BdU-radio helpers, mission reset (CGame::ClearSlots), change_patrol_grid (+ reply timer in the per-second dispatcher), minimum_tc (enforcement at the end of CGameSim::Action; gate on its own key), null_grid_fix (UpdateCareerStatus, ReadPatrolsFile, UpdatePatrolOrders), surrender (SendPatrolReport, MenuStaticText::Draw texts, the trigger in MisCmd::ReportContact) | SH3/input.cpp, SH3/Game.cpp, menubase/menucontrols.cpp, game/gameinfo.cpp, SH3/Pages/CareerUtils.cpp, Mission/MisEvTrigObj.cpp, Menu/RadioReports.cpp, sh3commands/InOutCmd/MisCmd.cpp, sh3commands command list | 900 | WP3 |
| WP8 | Stiebler sim / sensors: smoke_on_horizon (CRadioReports::AddContact; do not compare the English "Ship spotted" text, use the message id), reduce_ship_sighted (MisCmd::CheckClosestContacts), cam_ship (CreateAirStrike, UpdateAirStrikes **DIFF**), weather_meter (CPageLayout::Update47ce20), radar_on_turms (CMisUnitsConfig::GetUnitTexture), silent_running (per-second dispatcher), shallow_water_asdic exe part (CTerrainTiles::GetHeight -> shared value), ship_speed guard (SubCmd::ExecuteCmd), air_torpedo_fido (CGameInfo::CheckHullReports / UpdateMonitoring) | Menu/RadioReports.cpp, sh3commands/InOutCmd/MisCmd.cpp, SubCmd.cpp, Mission/MisFight.cpp, MisUnitsConfig.cpp, SH3/Pages/PageLayout.cpp, game/TerUtils.cpp, game/gameinfo.cpp | 800 | WP3, WP7 (helpers) |
| WP9 | DLL-side features (section 3) | src/.../SH3Sim, EnvSim, SH3Collisions, CameraBehavior (only if not moved to the exe), SH3Sound, FileManager | 600 | WP1 (plugin interface) |
| WP10 | data-file requirements: list the menu strings / commands / menu-ini items each feature needs (ids in INVENTORY); a vanilla install needs them, GWX has them. Optionally ship a JSGME-style data folder; out of exe scope | docs | - | - |

### 3. DLL-side features
| feature | lives in | proposal |
|---|---|---|
| hsie.act_ini_loader | hsie.act | replaced by WP1 (our loader); hsie.act is skipped (`SkipActs`) |
| hsie.periscope_vibration | CameraBehavior.act | move to the exe: scene.cpp renders the camera post effect; force it from `CommunityPatchShared` (no DLL change) |
| hsie.night_vision | EnvSim.act | move to the exe: the consumers of CGameSim+0x7ac (fog distance: CSensorsCtl::Action, scene fog) scale it by sun height (INVENTORY) |
| hsie.collision_damage | SH3Collisions.act | DLL change in ColisionableObject::HitDamage (DIFF) or sAmmoDamageInfo::GetDamage (MATCH); H.sie identified the path by stack fingerprints, our version passes the information explicitly |
| hsie.bad_weather, hsie.weather_timer_random, stiebler.envsim_weather | EnvSim.act SEnvMgr::Animate (DIFF) | DLL change; needs the EnvSim from-source link (residue documented in envsim.md) or a hybrid splice of the rewritten function |
| hsie.internal/external_torpedo_reload (DLL parts), hsie.wolfpack_sensor, hsie.battery_min_drain, stiebler.ship_speed_wind, stiebler.shallow_water_asdic | SH3Sim.act (wpn_SubTorpedoSys::Reload DIFF, cmdr_AIFight::Detect DIFF, unit_Submarine::vf42 DIFF, unit_Ship::vf41 MATCH, obj_Sensor copy ctor MATCH) | DLL changes; SH3Sim is /LTCG (ltcgmatch, sim2_splice): the hybrid can take re-compiled functions only through the LTCG pipeline |
| stiebler.smoke_on_horizon_speech, stiebler.fido_incoming_torpedo_speech | SH3Sound.act SdSpeechCtl::Speak (MATCH; SH3Sound links fully from source) | DLL change, reads the speech requests from `CommunityPatchShared` |
| gwx.filemanager_userfolder, gwx.filemanager_newsection_fix | FileManager.dll SetUserPath, CIniFile::NewSection (MATCH; links fully from source) | DLL change; the folder name is read at startup |
| hsie.u_tanker torpedo part | exe reads SH3Sim's g_apSimTorpedoes via the DLL base + 0x45998 | replace with a proper accessor (SH3Sim export or the sim message interface); until then document it as unsupported |

## 4. Checking without running the game
1. **All-off reproduction:** build the branch's sources with `CP_COMPILE_VANILLA` (options become compile-time
   false constants) through the byte-identical build: sh3.exe must still come out identical (proves the
   off-path is the vanilla code). Also run sh3match on every touched TU in that mode: no MATCH lost.
2. **Unit tests** (src/tests style, `run_tests.py` per project, original toolchain): every pure computation
   gets a test with the numbers the analysis gives: the ini parser; range rounding (WO/WP); repair FormatHours
   / Decay; oxygen consumption per tick; torpedo dud probability by depth/wind/date/pistol; diesel damage
   probability `p = pow(tel, exp[n]) * factor[n] * pdso`, the `1-(1-p)^TC` scaling and the engine choice;
   fog-warning / periscope / snorkel thresholds by boat class; the U-tanker eligibility rules; the BdU answer
   selection (both the H.sie and the Stiebler variant, tonnage bands, fuel/hull flags, with a fixed RNG); the
   wolfpack availability by date / position / wind, report counts, abort chance; the patrol-grid and
   null-grid table lookups (decoded tables in INVENTORY); the smoke-on-horizon convoy rule; the shallow-water
   MinSurface bands; the weather-meter mark; the silent-running sink rate; Fido's hit roll; the CAM counter.
   Make each a free function `cp::<feature>::<Compute>(inputs...)` so the test links only that TU.
3. **Semantic comparison with the patched binary:** for each feature, a small harness (Python, capstone,
   `re/tools` style) that emulates the cave routine on chosen inputs (unicorn is not required: the caves are
   short and mostly straight-line; or compare against the pseudocode tables in INVENTORY) and the unit test
   of our C++ on the same inputs: equal outputs. The caves read fixed addresses, which makes such emulation
   easy (map the GWX image read-only, poke the inputs).
4. **Option matrix smoke test:** a test that loads the default ini, an empty ini, a missing ini and an ini
   with every switch flipped, and checks `g_cp` field by field.
5. **Disassembly review** of our compiled feature functions against the patch's cave for the formulas with
   x87 constants (no byte match expected; the operations and constants must correspond).

## 5. Risks
- **R1. Patched GWX DLLs crash with our exe.** GWX's SH3Sim.act writes its base to sh3.exe 0x63e000 when it
  loads, EnvSim/CameraBehavior/SH3Collisions read 0x63c000-0x63ffff and fixed exe globals (g_pSim 0x554a88,
  g_sunDirection 0x541cf0, g_pGuiDials 0x5543dc, the return address 0x4d741f). Our modern exe has no such
  block and moves code. Users must use our rebuilt (or Steam) DLLs, never GWX's patched ones, with our exe.
  WP9 delivers the replacements; until then the DLL-side features are unavailable and the Steam DLLs must be
  installed. (Q1.)
- **R2. Features in DIFF functions:** stiebler.cam_ship (CMisUnitsConfig::UpdateAirStrikes, DIFF), the
  CActLoader skip list (input.cpp CActLoader, DIFF). On this branch DIFF is acceptable, but the all-off check
  (section 4.1) cannot prove those two functions; review them by hand. DLL-side DIFF functions: SEnvMgr::Animate,
  wpn_SubTorpedoSys::Reload, cmdr_AIFight::Detect, unit_Submarine::vf42, ColisionableObject::HitDamage.
- **R3. Cave code depending on DLL internals:** hsie.u_tanker reads SH3Sim's torpedo array through the DLL
  base + 0x45998; hsie.internal/external reload exchange state with SH3Sim through fixed addresses; the
  collision fix walks the stack. All need a real interface (section 3).
- **R4. Save files:** H.sie stores BdU / wolfpack / oxygen / U-tanker state in crew record 1's fields (saved
  in every save's crew file); Stiebler's grid change is lost on reload; the null grid is re-rolled on reload.
  Changing where state is saved breaks loading GWX saves' patch state (not the saves themselves). (Q5.)
- **R5. Data-file dependencies:** many features print menu strings that a vanilla install lacks (H.sie 4814-4894,
  Stiebler 2919-2925, 4995-4998, changed 566/2905/4809/4810), need menu-ini items (Stiebler's grid button
  0x3F290006, abandon button 0x3F290002, weather meter group 0x3F380000; GWX's 0x3F310005), commands
  (Request_New_grid, the radar raise/lower commands), Campaign_SCR.mis units (wolfpack), AI_Sensors(_WP).dat
  entries (wolfpack sensor, asdic MinSurface 100), the CAMHurricane aircraft, Anvart turms, speech .ogg files.
  The exe must degrade gracefully when they are missing (empty string -> no message), never crash.
- **R6. Language dependence:** smoke_on_horizon compares the English text "Ship spotted"; surrender matches
  "U-boat destroyed". Use message ids instead.
- **R7. Faithful quirks vs. fixes:** e.g. the patrol-grid reply needs an exact hour match, the minimum-TC
  enforcement is gated by the Reduce-Ship-Sighted switch in GWX, the BdU string 4834 is missing in GWX, the
  radar-on-turms pointer starts as the bytes "NULL", the surrender crew test reads +0x50. INVENTORY marks
  them; each gets a decision (Q7).
- **R8. RNG and timing:** H.sie's once-per-second gate runs on real time and also while paused; diesel /
  torpedo / wolfpack rolls use the engine's Random32/RandomFloat. Keep the same generator calls so behaviour
  statistics match; tests use a seeded generator.
- **R9. Options selector semantics:** some switches were never read (Stiebler 6, 7, 8, slider 2) and
  Stiebler's BdU improvement was a patch-time code change; our ini makes all of them real switches. The
  "vanilla" value of a feature that GWX had unconditionally on (e.g. ChangePatrolGrid) is a new behaviour.

## 6. Questions for the user
- **Q1.** DLL-side features (night vision, bad weather, weather timer, Stiebler's foggy-storm weather,
  collision damage, battery drain, ship speed by wind, torpedo-reload DLL halves, wolfpack sensor, asdic,
  speech substitution, FileManager's user folder): (a) implement them in our rebuilt DLLs (needs the
  from-source links of EnvSim / SH3Sim, which are not byte-identical yet), (b) move what can be moved into the
  exe (periscope vibration, night vision) and drop the rest for now, or (c) keep a compatibility mode that
  provides H.sie's fixed-address block so GWX's patched DLLs keep working (requires fixed-address sections in
  the modern link: feasible with a dedicated section placed by /ORDER-like means, but fragile)?
- **Q2.** Missing ini file: vanilla (proposed) or GWX defaults?
- **Q3.** Startup-only options, or also re-read at every mission load (`ReloadOnMissionLoad`)?
- **Q4.** Tycho's mutually exclusive alternatives: the mouse factor (2x..9x) and the sea-foam wind (0..8 m/s)
  become free numeric values (proposed). His disabled-by-default groups (2048 render limit, reticle lines,
  mouse) are in GWX partly enabled: keep GWX's selection as the default (proposed)?
- **Q5.** Persistent patch state: keep H.sie's storage in crew record 1 (compatible with existing GWX saves,
  but fragile if that record is ever used) or write our own save keys (clean; GWX saves start with fresh
  wolfpack/BdU/U-tanker state)? Also: should Stiebler's patrol-grid change and null grid survive a reload
  (a fix) or stay as in GWX?
- **Q6.** Commands: replace Stiebler's PutChar hook (hard-wired Shift+M / Shift+N) with real commands bound in
  commands_*.cfg (proposed; GWX's cfg already binds Request_New_grid), or keep the hard-wired keys too?
- **Q7.** Bugs found in the patches (INVENTORY lists them, e.g. the missing string 4834, the exact-hour
  patrol-grid reply, minimum TC gated by the wrong switch, the "NULL" pointer, the once-per-session grid
  request, fog/storm hook removed by Stiebler): fix by default, or reproduce by default with a key to fix?
- **Q8.** Version label in the main menu: H.sie's "v 1.6B1", a project label, or vanilla "v 1.4"?
- **Q9.** H.sie options that GWX has off but that are DLL-only or untested in GWX (Night Vision, Bad Weather,
  Torpedo Failure, Diesel Damage, Hydrophone, Periscopes, Snorkel): same priority as the GWX-on features, or
  later?
- **Q10.** GWX also ships a `d3d9.dll` proxy (2010, shaders / water / screenshots, its own `d3d9.ini`), not part
  of the three patches. Out of scope (proposed)?
