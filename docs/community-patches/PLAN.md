# Community patches in sh3.exe from source: implementation plan

Branch `SH3-Community-Patches`. Goal: everything H.sie V16B1, Stiebler 4C and Tycho v3 offer, plus the GWX-only
edits, implemented in our reconstructed C++ source and switchable at runtime from `communitypatches.ini`
(schema: [communitypatches.ini.md](communitypatches.ini.md); feature details: [INVENTORY.md](INVENTORY.md)).
Byte identity is not required on this branch. Credit: H.sie (and those he credits: LGN1, Stiebler, Makman94,
Rubini, SquareSteelBar, reaper7, FaderBerg, Sergbuto), Stiebler (icons by SquareSteelBar), Tycho, the GWX team.

Status: phase A (WP0 build mode, WP1 loader, this ownership map) and phase B (WP2-WP8) are done; WP9 (native
plugins) and WP10 (data files) are open. What works, what is DLL-side or not done, how to install and how to
test in the game: [STATUS.md](STATUS.md). Not tested in the game yet. Sections 0 and 2 are the working rules
the implementation followed and are kept as a record.

## User decisions (binding)
- Missing `communitypatches.ini` = plain vanilla 1.4b behaviour. The shipped default file
  [dist/communitypatches.ini](../../dist/communitypatches.ini) turns on exactly GWX's settings.
- Bugs found in the patches are **fixed by default**; each fix has its own ini key (`Fix...`, 0 = the patch's
  original behaviour). The fix keys so far: [communitypatches.ini.md](communitypatches.ini.md) "Fix keys".
- H.sie's persistent state stays in saved crew record 1 (`g_crew[1]`): GWX careers and saves stay compatible.
- **GWX-DLL compatibility (temporary):** the exe works with GWX's own patched plugins (SH3Sim.act, EnvSim.act,
  SH3Sound.act, CameraBehavior.act, SH3Collisions.act, FileManager.dll): it keeps every exe address they use
  valid and provides H.sie's block at 0x63c000. This is a bodge until our rebuilt plugins take the DLL-side
  features over (section 3). hsie.act is not needed (our loader replaces it) and is skipped.
- Coordinator defaults for the other questions: options are read once at startup; Tycho's alternatives are
  free values with GWX's choice as the default; the patches' hot keys (Shift+M / Shift+N) stay; the main-menu
  version label keeps the game's text and appends "+ Community Patches" (keys `VersionLabel` /
  `VersionLabelSuffix`; H.sie's own label "v 1.6B1" is one ini line away); every feature is implemented,
  including those GWX ships off; GWX's d3d9.dll proxy is out of scope.

## 0. Ground rules for the implementation agents (phase B)
- Work from INVENTORY.md. Each feature entry gives the hook site, the cave pseudocode, the data it uses (named
  through our headers), the source home and the option. Keep the patch's semantics, including its quirks,
  unless INVENTORY marks a quirk as a bug: then the fix is the default and a `Fix...` key restores the quirk.
- Options: `#include "../CommunityPatches/CommunityPatches.h"` (inside `#ifdef CP_ENABLED`) and test
  `g_cp.<section>.<field>`. With the file missing or `[General] Enabled=0` every switch is false and every
  constant is vanilla, so the test alone gives the vanilla path. `CommunityPatches.h/.cpp` are frozen: a WP
  that needs a key asks the coordinator; the WP1 owner adds it to the table, the shipped ini, the schema and
  the unit test.
- Feature logic goes into **new** files under `src/silenthunter_root/silenthunter3/src/CommunityPatches/`
  (image `sh3exe_cp`: the byte-identical build never sees them), as free functions `cp::<feature>::...` so the
  unit tests link only that TU. Edits to existing source files are **hook calls only**, inside
  `#ifdef CP_ENABLED` or through macros that expand to the vanilla tokens otherwise.
- The byte-identical build must not change. `CP_ENABLED` undefined must give the identical objects
  (objhash of every TU) and `sh3.exe` 9914dace... (build_cp.py step 1 checks the exe). Traps found in
  phase A:
  * Many TUs pass `__LINE__` to the allocator (`new (__FILE__, __LINE__)`): no line may move in the
    non-CP preprocessor output. Put a hook on an existing line (a macro call appended to it), or restore the
    numbering after an `#ifdef` block with `#line N`; check with objhash.
  * A macro that expands to `((void)0)` already changes the object: cl numbers its internal labels (`$L`)
    differently. The non-CP expansion must be empty or exactly the vanilla code (see SH3/input.h).
  * Never change an inline function in a shared header under `CP_ENABLED` (every TU's copy would change).
- The CP build keeps the original layout (section 1). In an existing TU, therefore:
  * no new namespace-scope or function-static variables, no new dynamic initializers: they grow the TU's
    `.data` / `.bss` and build_cp.py stops with an error. State goes into `CommunityPatchState` (WP3) or the
    WP's own TU (POD with static initialisation only);
  * new string literals, constants and functions are fine (they are COMDATs and move to the CP sections);
  * no new imports (build_cp.py checks that the import table is the reference's): use only Windows / CRT
    functions sh3.exe already imports;
  * live state exchanged with the plugins goes through `CP_SHARED` (CPShared.h; GwxCompat.h up to v1.3),
    never a literal address;
  * (up to v1.3) a function that a GWX plugin identifies by a return address must keep the call at that
    address (build_cp.py `KEPT_SITES`: CGameSim::Action's `m_818->Action(dt)`, see WP3; removed 2026-11-27).
- Exe features must work without the GWX plugins: a value a plugin would write into `CP_SHARED` is 0 with
  the Steam plugins, and the feature must treat 0 as "no information" (e.g. no reload message), never crash.
- One feature (or one helper) per commit-sized change; update INVENTORY.md's "status" as you go.
- Checks per WP: `python re\archive\tools\build_cp.py OUT --icon ICO` (exit 0: byte-identical reference, 0 shifted
  symbols, imports identical), `python re\tools\check_cp_compat.py OUT`, objhash of all TUs without
  `CP_ENABLED` (0 differing), the unit tests of the WP's TUs (src/tests/CommunityPatches style) and
  `src/tests/CommunityPatches/run_tests.py`.

## 1. Build mode (WP0, done): `re/archive/tools/build_cp.py`
The byte-identical build (`re/archive/tools/build_sh3exe.py`: recorded link, `/ORDER:@sh3.order`, pull references,
mid-`.text` import thunks, `/FORCE:MULTIPLE`, Rich post-step, timestamp) is kept unchanged; the community-patch
build reuses it and keeps its layout, so every address GWX's plugins use stays valid:
1. Byte-identical build into `OUT\ref` (objects `OUT\tus`); its SHA-256 must equal the recorded reference.
   Its map is the layout reference.
2. Every member TU compiled again with `CP_ENABLED` (+ `CP_GWX_COMPAT`) into `OUT\tus_cp`, plus the
   CommunityPatches TUs.
3. Per member (`cp_object`): an object whose sections, relocations and symbols equal the vanilla one's is used
   as it is. Otherwise a changed or new COMDAT moves to a CP section (`.text*` -> `.cptext`, `.rdata` ->
   `.cprdata`, `.data`/`.bss` -> `.cpdata`), and in its old place a filler COMDAT of the vanilla size keeps the
   layout (code: `jmp` to the moved function, then int3; data: zeros); the order file names the filler. A
   COMDAT the order file does not list (link places it by object order, e.g. all of Sensors.obj) gets its
   filler in the moved section's own slot of the object (`in_place_filler`); a vanilla COMDAT the image
   never contained (discarded by /OPT:REF) needs no filler, nor does one that disappeared from the object
   but that another vanilla object defines too (e.g. a `__real@` constant): its order entry stays and
   places the other copy at the same address. The
   object keeps the vanilla object's order of undefined externals (that order is the import order). Plain
   sections must keep their size (error otherwise). New COMDATs that a vanilla object also defines stay where
   they are. The CommunityPatches TUs go into one library searched last.
4. Link with the recipe's flags, the edited order file and `/LARGEADDRESSAWARE` (H.sie's "4GB patch", GWX has
   it; `--no-laa` drops it: a header flag, not an ini key). Section order: link 7.10 puts code sections first,
   then uninitialised ones, then `.rdata`/`.data`, then other initialised sections by first appearance,
   `.rsrc` last (probed with toy objects). So all CP sections are initialised data (`.cptext` is executable
   data, without the CNT_CODE flag), and a first input object holding zeros in `.gwx$a` makes `.gwx` the first
   new section and moves `g_gwxBlock` (`.gwx$b`) to exactly 0x63c000 (two link passes).
   Image: `.text .rdata .data` (unchanged addresses) `.gwx` 0x632000-0x63ffff (block at 0x63c000)
   `.cptext .cprdata .cpdata .rsrc` from 0x640000.
5. Checks: every reference-map symbol not moved is at its address (phase A: 0 shifted, 0 missing); import
   table identical; `check_cp_compat.py` (below). Differences in the original sections in phase A: the two
   fillers (CActLoader ctor, WinMain) and the rel32 of `WinMainCRTStartup`'s call.
No exports yet (`CP_GetOptions` etc.): an export directory would grow `.rdata`; the native-DLL interface
(section 3) will need a layout-neutral way (e.g. the exports in a CP section via a custom export table, or the
DLLs locating `g_cp` through a registered pointer).

### Address compatibility (`re/tools/check_cp_compat.py OUT`)
The script also checks that every code filler sits at its function's reference address and jumps to the
start of the moved copy in `.cptext`, and it skips references to the globals that now lie in moved
functions (the moved copy refers to the same symbol). Result of phase A: compatible. g_sunDirection 0x541cec, g_pGuiDials 0x5543dc, g_pSim 0x554a88 are the same
symbols, and all their absolute references in `.text` (2 / 31 / 155) are unchanged and equal GWX's; 0x4d741f is
still the return address of CGameSim::Action's `call [eax+0x24]` (bytes equal GWX's); `g_gwxBlock` is at
0x63c000 in a readable, writable section covering 0x63c000-0x63ffff; GWX's hsie.ini values (24), GWX's switch
bytes (22 + 13, Bad Weather excepted: on in GWX but without effect there), the three sliders and H.sie's ten
constants the plugins read equal our defaults / `GwxCompat::Fill`; 0x63cc02 is not "1.6B1" (hsie.act refuses).

### All-off proof
- `CP_ENABLED` undefined: build_cp.py step 1 = 9914dace...; objhash over all 500 TUs of every image: 0
  differing (the two CommunityPatches TUs are new and compile to empty objects).
- CP exe without the ini (code-path review): `CP_STARTUP` -> `CommunityPatches::Startup` -> `Load` returns
  `kFileMissing` with `SetVanilla` (all switches false, vanilla constants); `GwxCompat::Fill` writes the
  "off" block (switches 0x00, collision factor 1.0, `.pdata` zero); `CP_LOAD_ACT` loads every `.act` as
  vanilla (empty SkipActs; a NULL handle for a skipped file is what vanilla keeps for a failed load). The only
  other differences are the moved WinMain / CActLoader (same code path) and the LAA header flag.
  `[General] Enabled=0` gives the same state.
- With the Steam plugins nothing in the CP exe needs a patched plugin: the import table is the vanilla one,
  there are no exports, and the block at 0x63c000 is only written by the exe (no Steam plugin reads it).
  Without hsie.act, SkipActs matches nothing; with it, it is skipped (and would refuse to run anyway).

## 2. Work packages and file ownership (phase B)

Every existing source file has exactly one owner; only the owner edits it. Each WP also owns the new files it
creates under `CommunityPatches/` (prefix in the table) and its tests under `src/tests/CommunityPatches/`
(`test_<prefix>*.cpp`, one `run_tests.py` entry each: the `TESTS` table of run_tests.py is shared, append
one line in your own commit; the WP1 owner resolves conflicts). A feature whose hook sits in another WP's
file is split: **WP3 declares the cross-WP hook entry points** in `CommunityPatches/CPHooks.h` (owned by
WP3) with **stub definitions in the feature owner's TU** (a stub returns "vanilla"); the file owner inserts
the call, the feature owner fills the stub. So after WP3 the other WPs run in parallel.

| WP | content (features: INVENTORY ids) | existing files owned | new files | order |
|---|---|---|---|---|
| WP1 (done) | loader, options, GWX block, CActLoader skip, startup hook | SH3/input.h; CommunityPatches/CommunityPatches.*, GwxCompat.*, build.json; dist/; re/archive/tools/build_cp.py, check_cp_compat.py; src/tests/CommunityPatches/run_tests.py, test_cp_loader.cpp | - | - |
| WP3 | H.sie infrastructure: weather snapshot (IsInRange -> `CP_SHARED.windSpeed/...`), state reset in LoadScene, the per-second gate and dispatcher in CGameSim::Action (calling every dispatcher feature of WP4/5/7/8 through CPHooks.h), the minimum-TC enforcement call at the end of Action (WP7's function), periscope vibration post-effect and night-vision render fog in the scene (calls into WP5), helpers (report, day number, random, range rounding, telegraph cap, marker units), persistent state in crew record 1, `CommunityPatchState`. **CGameSim::Action must make the `m_818->Action(dt)` call through `cp_gwx_SceneActionCall`** (build_cp.py KEPT_SITES; `__asm` call with ecx = m_818, eax = its vtable, dt pushed) so SH3Collisions still sees 0x4d741f (since 2026-11-21 through the naked wrapper of CPGwxSceneAction.cpp, at the original's stack depth) | game/scene.cpp | CPHooks.h, CommunityPatchState.h, CPHsieCore.cpp (+ the stub TUs below, created with stub bodies and then owned by their WP) | first, alone |
| WP2 | Tycho constants and GWX literal edits (all `tycho.*`, gwx.screenshot_folder, gwx.loading_map_path_y, gwx.sea_foam) | Menu/NavMap.cpp, Menu/MapTools.cpp, Menu/MapGrid.cpp, Menu/PeriscopeView.cpp, Menu/PageLoading.cpp, game/SeaFoam.cpp, game/Terrain.cpp, SH3/Pages/PageNavigationMap.cpp, SH3/Pages/PageUboat.cpp, SH3/Main.cpp | CPTycho.cpp | after WP3 (parallel) |
| WP4 | H.sie crew / career: realistic_repair, oxygen_supply (barracks part; the activity feed is a dispatcher entry), move_1wo_to_bridge (dispatcher entry), u_tanker, version_string | SH3/Pages/PageBarracks.cpp, SH3/Pages/CareerUtils.cpp (hosts WP7's null-grid hook in UpdateCareerStatus), SH3/Pages/PageFinal.cpp, SH3/Pages/PageMain.cpp | CPHsieCrew.cpp | after WP3 |
| WP5 | H.sie sensors / weapons / dive: wo/wp_range_inaccuracy, radar_fix, hydrophone_fix, torpedo_failure, pistol_switch_all_tubes, war_news, crashdive_blues, fog_warning, periscopes, snorkelling, diesel_damage, external / internal torpedo reload (exe parts), night_vision (exe fog consumers) | Mission/MisTDC.cpp, Mission/MisUnits.cpp (hosts WP6's marker registration hook in DistanceToPlayer), Mission/CrewAI.cpp, Mission/CampaignRadioMessages.cpp, sh3commands/SH3Commands.cpp, sh3commands/InOutCmd/SubCmd.cpp (hosts WP8's ship-speed guard), sh3commands/InOutCmd/MisCmd.cpp (hosts WP7's surrender trigger and WP8's reduce_ship_sighted), Sensors/Sensors.cpp | CPHsieSensors.cpp, CPHsieReload.cpp | after WP3 |
| WP6 | H.sie radio: bdu_messages (+ stiebler.bdu_message_improvement as an option), wolfpack, wolfpack_less_reports | Menu/RadioReports.cpp (hosts WP7's SendPatrolReport surrender part and WP8's smoke_on_horizon AddContact hook) | CPHsieRadio.cpp, CPWolfpack.cpp | after WP3 |
| WP7 | Stiebler commands / UI: Request_New_grid and minimum-TC commands (not added: STATUS.md section 5) (plus the hard-wired Shift+M / Shift+N keys), OK-dialog and BdU-radio helpers, mission reset, change_patrol_grid, minimum_tc, null_grid_fix, surrender; tycho.mouse_sensitivity (CGameInput::Update) and gwx.stopwatch_activation (menucontrols) because their files are WP7's | SH3/input.cpp, SH3/Game.cpp (hosts WP8's CAM counter reset in ClearSlots), menubase/menucontrols.cpp, game/gameinfo.cpp (hosts WP8's Fido hooks in CheckHullReports / UpdateMonitoring), Mission/MisEvTrigObj.cpp, sh3commands/Commands.h, sh3commands/CommandList.h | CPStieblerCmd.cpp, CPPatrolGrid.cpp | after WP3 |
| WP8 | Stiebler sim / sensors: smoke_on_horizon, reduce_ship_sighted, cam_ship (UpdateAirStrikes is DIFF: review by hand), weather_meter, radar_on_turms, silent_running (dispatcher entry), shallow_water_asdic (exe part -> `CP_SHARED.asdicMinSurface`), ship_speed guard (`CP_SHARED.playerSpeedOrder`), air_torpedo_fido | Mission/MisFight.cpp, Mission/MisUnitsConfig.cpp, SH3/Pages/PageLayout.cpp, game/TerUtils.cpp | CPStieblerSim.cpp | after WP3 |
| WP9 | DLL-side features in our rebuilt plugins (section 3); not needed while the GWX plugins are used | SH3Sim/, EnvSim/, SH3Collisions/, camera/CameraBehavior/, SH3Sound/, FileManager/ (their own trees; the exe is not touched) | - | after the DLL reconstructions (section 3) |
| WP10 | data-file requirements: menu strings / commands / menu-ini items each feature needs (ids in INVENTORY); a vanilla install needs them, GWX has them; optionally a JSGME-style data folder | docs/community-patches/DATAFILES.md (new) | - | any time |

Hook calls into another WP's file: the host WP inserts the call to the entry point WP3 declared, in the same
commit-sized change as its own features, or on request. Sizes (rough C++ lines): WP2 250, WP3 400, WP4 600,
WP5 900, WP6 700, WP7 900, WP8 800.

Order constraints: WP3 before all of WP2/4/5/6/7/8 (CPHooks.h, CommunityPatchState, the dispatcher and the
stub TUs); then WP2, WP4, WP5, WP6, WP7, WP8 in parallel (disjoint files); WP10 any time; WP9 after the DLL
reconstructions. Features with parts in several WPs (feature owner first, host inserts the call):
oxygen feed (WP4 via WP3's dispatcher), surrender (WP7 logic; hooks in WP5's MisCmd.cpp and WP6's
RadioReports.cpp), smoke on horizon (WP8; hook in RadioReports.cpp), reduce ship sighted (WP8; MisCmd.cpp),
ship-speed guard (WP8; SubCmd.cpp), Fido (WP8; gameinfo.cpp), CAM counter (WP8; Game.cpp), null grid
(WP7; CareerUtils.cpp), wolfpack markers (WP6; MisUnits.cpp), minimum TC / grid reply timer / silent running
/ H.sie dispatcher features (their WPs; scene.cpp via WP3).

### 3. DLL-side features (now: GWX's patched plugins through the compatibility block)
| feature | lives in | with GWX's plugins (now) | native plan |
|---|---|---|---|
| hsie.act_ini_loader | hsie.act | replaced by our loader; hsie.act skipped (`SkipActs`) | done |
| hsie.periscope_vibration | CameraBehavior.act | the exe sets `CP_SHARED.periscopeVibration` (WP5) | move to the exe: scene.cpp forces the camera post effect (no DLL change) |
| hsie.night_vision | EnvSim.act | the block's switch 20 + factor | move to the exe: the consumers of CGameSim+0x7ac scale it by sun height (WP5) |
| hsie.collision_damage | SH3Collisions.act | factor at 0x63c0c4 (1.0 when off); needs the 0x4d741f call site (WP3) | ColisionableObject::HitDamage (DIFF) or sAmmoDamageInfo::GetDamage (MATCH), the player test passed explicitly |
| hsie.bad_weather, hsie.weather_timer_random, stiebler.envsim_weather | EnvSim.act SEnvMgr::Animate (DIFF) | GWX's EnvSim: Stiebler's weather and the random first period are always on; bad weather unavailable | EnvSim from-source link (residue in envsim.md) or a hybrid splice |
| hsie.internal/external_torpedo_reload (DLL halves), hsie.wolfpack_sensor, hsie.battery_min_drain, stiebler.ship_speed_wind, stiebler.shallow_water_asdic | SH3Sim.act (Reload DIFF, Detect DIFF, vf42 DIFF, vf41 MATCH, obj_Sensor copy ctor MATCH) | block switches 8/9, reload depth, `CP_SHARED` states written by the exe features; battery and ship speed always on in GWX's SH3Sim | SH3Sim through the LTCG pipeline (ltcgmatch, sim2_splice) |
| stiebler.smoke_on_horizon_speech, stiebler.fido_incoming_torpedo_speech | SH3Sound.act SdSpeechCtl::Speak (MATCH, links fully from source) | `CP_SHARED.smokeSpeechPending` / `fidoSpeechPending` | SH3Sound from source, reads the requests from the exe interface |
| gwx.filemanager_userfolder, gwx.filemanager_newsection_fix | FileManager.dll (MATCH, links fully from source) | GWX's FileManager has "KC" built in; `UserFolderName` / `IniNewSectionFix` have no effect yet (since 2026-11-29: `[Misc] UserFolderName`, `[Stability] IniParserFix`) | FileManager from source, folder name read at startup |
| hsie.u_tanker torpedo part | exe reads SH3Sim's g_apSimTorpedoes via the DLL base + 0x45998 | `CP_SHARED.sh3simBase` (written by GWX's SH3Sim); 0 with the Steam SH3Sim: feature part off | a proper accessor (SH3Sim export or the sim message interface) |

## Temporary GWX-DLL compatibility and the native-DLL plan
> **Removed on SH3-Premodernization (2026-11-27).** Since the branch builds only the native configuration,
> everything listed under "What is temporary" below is gone from the code: GwxCompat.h/.cpp (the 0x63c000
> block, `GwxCompat::Fill`, the `.gwx` section), CPGwxSceneAction.cpp and `CP_SCENE_COLMGR_ACTION` (CGameSim::Action
> calls `m_818->Action(step)` itself), the `sh3simBase + 0x45998` U-tanker fallback, build_cp.py's compat mode
> (`CP_GWX_COMPAT`, `--no-gwx-compat`, the pad, `KEPT_SITES`), check_cp_compat.py, and Kernel's
> `gwx_collision` layout device with check_gwx_collision.py (our SH3Collisions applies the factor;
> `--no-gwx-collision` is still accepted and does nothing). What stays is the live state: `CPLiveState`
> (CPInterface.h, H.sie's `.pdata` offsets kept, the unused dword 0x000 now `_reserved000`), defined in
> CPInterface.cpp as `g_cpLive`, used by the exe as `CP_SHARED` (CPShared.h) and by our plugins through
> `CP_GetInterface()`. `[General] SkipActs=hsie.act` stays (hsie.act must still never run). The GWX-compatible
> build is on tag v1.3 / branch SH3-Premodernization-Precrashfix. The text below is the plan as it stood.

**What is temporary** (all marked `TEMPORARY (GWX-DLL compatibility)` in the code; built only with
`CP_GWX_COMPAT`, i.e. without `build_cp.py --no-gwx-compat`):
- `CommunityPatches/GwxCompat.h/.cpp`: the block 0x63c000-0x63ffff with H.sie's layout (`.pconst` constants,
  hsie.ini values, switches, sliders; `.pdata` live state) and `GwxCompat::Fill`, which writes it from the
  options at startup (what hsie.act did with hsie.ini).
- `CP_SHARED` (GwxCompat.h): the live state the exe features exchange with the plugins. Its type is the fixed
  `.pdata` layout; the native interface replaces it with a plain struct the exe exports.
- `re/archive/tools/build_cp.py`: the `.gwx$a` pad and the two-pass link that put the block at 0x63c000, and
  `KEPT_SITES` (the call at 0x4d741c kept in CGameSim::Action's filler, followed by `jmp
  _cp_gwx_SceneActionBack` since 2026-11-21).
- `CommunityPatches/CPGwxSceneAction.cpp` (2026-11-21; was in CPHsieCore.cpp): `cp::gwx::SceneActionCall`
  and `cp_gwx_SceneActionBack`, the only `__asm` of the community patches. CGameSim::Action calls the
  wrapper (`CP_SCENE_COLMGR_ACTION`), which pops its return address and `mgr` and jumps to the kept
  `call [eax+24h]`, so SH3ColManager::Action is entered at the same esp as the scene loop's `o->Action(step)`
  before it, as in the original. GWX's SH3Collisions needs that: besides 0x4d741f it tests a *stale* slot
  0x14 below the manager's entry, the return address that the loop's last sObject::Action left there (the
  previous version entered the manager 0x14 deeper, so that slot was another one). Stack contract in the
  file; test src/tests/CommunityPatches/test_cp_gwx_sceneaction.cpp; check_cp_compat.py checks the built
  code. The Kernel half of the same fix is `build_kernel.py`'s `gwx_collision` filler
  (docs/dll-rebuild/KERNEL_ASSESSMENT.md section 12).
- `re/tools/check_cp_compat.py`: the whole script.
- The layout constraint itself (unchanged functions and data at their sh3.exe addresses). It costs nothing
  while the byte-identical build exists, but it is what the GWX plugins need: g_sunDirection 0x541cec,
  g_pGuiDials 0x5543dc, g_pSim 0x554a88 (+ the CGameSim field offsets they read), the return address 0x4d741f.
- `[General] SkipActs=hsie.act`.

**Removal**: drop `CP_GWX_COMPAT` from build_cp.py (then `.gwx`, the pad and KEPT_SITES go), delete
GwxCompat.*, CPGwxSceneAction.cpp, check_cp_compat.py and the KEPT_SITES call in CGameSim::Action, replace
`CP_SHARED` by the native shared struct; and build_kernel.py's `gwx_collision` filler with
check_gwx_collision.py, once our own SH3Collisions applies the factor. The rest of the build mode (moved functions behind the original sections) can stay or give way
to a plain link.

**What the native replacement needs, per plugin** (prerequisite: that plugin's source reconstruction must
link from source, or as a hybrid that can take the changed functions):
| plugin | features | functions to change | reconstruction status / prerequisite |
|---|---|---|---|
| SH3Sim.act | internal / external reload halves, wolfpack sensor, battery min drain, ship speed by wind, shallow-water asdic, the u_tanker torpedo accessor | wpn_SubTorpedoSys::Reload (DIFF), cmdr_AIFight::Detect (DIFF), unit_Submarine::vf42 (DIFF), unit_Ship::vf41 (MATCH), obj_Sensor copy ctor (MATCH) | /LTCG: needs the LTCG pipeline (ltcgmatch / sim2_splice) to take re-compiled functions, and the three DIFF functions matched or a from-source link |
| EnvSim.act | bad weather, random first weather period, Stiebler's foggy-storm weather (night vision moves to the exe) | SEnvMgr::Animate (DIFF) | the EnvSim from-source link (residue in envsim.md) |
| SH3Collisions.act | collision damage factor | ColisionableObject::HitDamage (DIFF) or sAmmoDamageInfo::GetDamage (MATCH) | hybrid splice of GetDamage, or HitDamage matched |
| CameraBehavior.act | periscope vibration (moves to the exe instead) | - | none (exe-only) |
| SH3Sound.act | smoke / Fido speech substitution | SdSpeechCtl::Speak (MATCH) | links fully from source: ready |
| FileManager.dll | user folder name, NewSection fix | SetUserPath, CIniFile::NewSection (MATCH) | links fully from source: ready |
**NOTE (2026-11-20, docs/dll-rebuild/QUESTIONS.md Q4): the from-source Kernel.dll uses a free layout.**
GWX's patched SH3Collisions recognises the collision call path also by a return address inside Kernel's
`sObject::Action` (low 16 bits 0xe8a0, original placement); with our Kernel.dll that fingerprint no longer
matches, so **the hsie.collision_damage fix silently stops working with GWX's plugins**. It must be
**re-verified once our own SH3Collisions is native** (the row above; the native version does not depend on
Kernel's addresses).
**Resolved 2026-11-21 by a TEMPORARY (GWX-DLL compatibility) layout device:** build_kernel.py puts a small int3
filler first in Kernel's .text (`/ORDER`, 0xd0 bytes now), so sObject::Action is at ....e7e0 and the return
address ends in 0xe8a0 again (`--no-gwx-collision`: off). The exe also had to change (CPGwxSceneAction.cpp
above). The tested slot turned out to be stale, and the old wrapper entered the manager 0x14 too deep. With
`kernel_msaa2` + `cp_mod_msaa2` both slots hold what they hold in GWX (KERNEL_ASSESSMENT.md section 12).
The clean native fix is still to do: our own SH3Collisions scaling the collision damage in
ColisionableObject::HitDamage. Then both devices go.

Interface: each rebuilt plugin finds the exe's options and shared state at its initialisation (an export of
the exe, placed so that it does not move `.rdata`, or a pointer the exe passes through an existing plugin
call); NULL = an old exe = feature off. No fixed addresses.

## 4. Checking without running the game
1. **All-off reproduction:** the branch's sources without `CP_ENABLED` give the byte-identical sh3.exe
   (build_cp.py step 1) and identical objects (objhash over every TU). Touched MATCH functions keep their
   vanilla code in that build by construction.
2. **Unit tests** (src/tests style, `run_tests.py` per project, original toolchain): the loader
   (src/tests/CommunityPatches: parsers, missing / empty / shipped / partial / malformed file, Enabled=0,
   every switch flipped, SkipActs, the block layout and fill). Phase B: every pure computation gets a test
   with the numbers the analysis gives: range rounding (WO/WP); repair FormatHours / Decay; oxygen
   consumption per tick; torpedo dud probability by depth/wind/date/pistol; diesel damage probability
   `p = pow(tel, exp[n]) * factor[n] * pdso`, the `1-(1-p)^TC` scaling and the engine choice; fog-warning /
   periscope / snorkel thresholds by boat class; the U-tanker eligibility rules; the BdU answer selection
   (both the H.sie and the Stiebler variant, tonnage bands, fuel/hull flags, with a fixed RNG); the wolfpack
   availability by date / position / wind, report counts, abort chance; the patrol-grid and null-grid table
   lookups (decoded tables in INVENTORY); the smoke-on-horizon convoy rule; the shallow-water MinSurface
   bands; the weather-meter mark; the silent-running sink rate; Fido's hit roll; the CAM counter. Make each a
   free function `cp::<feature>::<Compute>(inputs...)` so the test links only that TU.
3. **Semantic comparison with the patched binary:** for each feature, a small harness (Python, capstone,
   `re/tools` style) that emulates the cave routine on chosen inputs and the unit test of our C++ on the same
   inputs: equal outputs. The caves read fixed addresses, which makes such emulation easy.
4. **Address compatibility:** `check_cp_compat.py` after every CP build.
5. **Disassembly review** of our compiled feature functions against the patch's cave for the formulas with
   x87 constants (no byte match expected; the operations and constants must correspond).

## 5. Risks
- **R1. GWX plugins and our exe.** Handled for now by the compatibility layer (section "Temporary GWX-DLL
  compatibility"); check_cp_compat.py proves the addresses after each build. Remaining risk: a phase-B change
  to CGameSim::Action without the KEPT_SITES call, or one that pushes something between the scene loop and
  the SceneActionCall call, silently disables the collision-damage factor (the checker fails then); the plugins also read CGameSim fields (+0x82c game time, +0xc4 loader, +0x3d0 wind) and
  CGuiDials +0x10, which stay as long as those classes do not change layout.
- **R2. Features in DIFF functions:** stiebler.cam_ship (CMisUnitsConfig::UpdateAirStrikes, DIFF). On this
  branch DIFF is acceptable; the all-off check proves the non-CP build only. (The CActLoader skip list is
  done: CActLoader matched, and its CP version only replaces LoadLibraryA by CommunityPatches::LoadAct.)
  DLL-side DIFF functions: SEnvMgr::Animate, wpn_SubTorpedoSys::Reload, cmdr_AIFight::Detect,
  unit_Submarine::vf42, ColisionableObject::HitDamage.
- **R3. Cave code depending on DLL internals:** hsie.u_tanker reads SH3Sim's torpedo array through the DLL
  base + 0x45998 (`CP_SHARED.sh3simBase`, only with GWX's SH3Sim); the collision fix walks the stack.
- **R4. Save files:** H.sie's state stays in crew record 1 (user decision). Stiebler's grid change is lost on
  reload and the null grid is re-rolled on reload, as in GWX.
- **R5. Data-file dependencies:** many features print menu strings that a vanilla install lacks (H.sie
  4814-4894, Stiebler 2919-2925, 4995-4998, changed 566/2905/4809/4810), need menu-ini items (Stiebler's grid
  button 0x3F290006, abandon button 0x3F290002, weather meter group 0x3F380000; GWX's 0x3F310005), commands
  (Request_New_grid, the radar raise/lower commands), Campaign_SCR.mis units (wolfpack), AI_Sensors(_WP).dat
  entries, the CAMHurricane aircraft, Anvart turms, speech .ogg files. The exe must degrade gracefully when
  they are missing (empty string -> no message), never crash (WP10 lists them).
- **R6. Language dependence:** smoke_on_horizon compares the English text "Ship spotted"; surrender matches
  "U-boat destroyed". Fixed by default (`FixLanguageIndependentText`: message ids).
- **R7. Faithful quirks vs. fixes:** decided: fixed by default, `Fix...` keys restore them.
- **R8. RNG and timing:** H.sie's once-per-second gate runs on real time and also while paused; diesel /
  torpedo / wolfpack rolls use the engine's Random32/RandomFloat. Keep the same generator calls; tests use a
  seeded generator.
- **R9. Options selector semantics:** some switches were never read (Stiebler 6, 7, 8, slider 2); our ini
  makes all of them real switches. The "vanilla" value of a feature that GWX had unconditionally on (e.g.
  ChangePatrolGrid) is a new behaviour.
- **R10. Unswitched plugin changes:** with GWX's plugins, Stiebler's weather and ship-speed changes, H.sie's
  battery drain and random first weather period and FileManager's `KC` folder are always active, whatever
  the ini says (the keys only take effect with our native plugins). With the Steam plugins they are absent.

## 6. Questions (answered)
Q1 (DLL-side features): GWX-plugin compatibility now (temporary), native plugins later. Q2 (missing ini):
vanilla. Q3: startup only (`ReloadOnMissionLoad` reserved). Q4: free values, GWX's choice as default. Q5:
crew record 1; the grid change / null grid stay as in GWX. Q6: keep the hot keys (plus the commands). Q7:
fix by default with keys. Q8: the game's text + " + Community Patches". Q9: same priority. Q10: d3d9.dll out
of scope.
