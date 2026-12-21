# Documentation index

This repository is a source reconstruction of Silent Hunter III 1.4b: `sh3.exe` and all 27 of the game's DLLs
and `.act` plugins, rebuilt from source with the original Visual C++ .NET 2003 toolchain (cl 13.10.3077 /
link 7.10.3077). This branch, `SH3-Premodernization`, adds the fixes of the original game's bugs
([docs/stability/](#docsstability-the-stage-2-fixes)), the community patches and the native-resolution
display. No game files are included. The branches: [../README.md](../README.md#the-branches).

## docs/ (public documentation)

| file | contents |
|---|---|
| [PROJECT_STATUS.md](PROJECT_STATUS.md) | What the project is, what is done and what is not: function counts per image, how a match is proven, the state of the from-source `sh3.exe`, what is out of scope, and the repository layout. |
| [FITTED_AND_UNMATCHED.md](FITTED_AND_UNMATCHED.md) | The functions that match only through FITTED (code-neutral steering) devices; the 25 `sh3.exe` functions that are equal-length but not byte-identical, with their functionality checks; the link-level FITTED devices of the from-source build; and the unmatched functions of the other images. |
| [BUILDING.md](BUILDING.md) | Setting up the 2003 toolchain from the original installers (and the third-party source archives), building `sh3.exe` and the 27 DLLs / plugins with `build.cmd`, installing, the switches, running the scripts by hand, tests, troubleshooting. |
| [README.md](README.md) | This index. |
| [mechanics/README.md](mechanics/README.md) | **How Silent Hunter III works**: an overview of the game's mechanics and how they connect, with the conventions (units, unit types, realism switches, game modes) and links to every page below. |
| [mechanics/PLAYER_GUIDE.md](mechanics/PLAYER_GUIDE.md) | **Silent Hunter III mechanics for players**: what happens under the hood when you play (detection, sensors, torpedoes, TDC, guns, escorts, aircraft, diving, damage, crew, time compression, career and renown, quick missions, multiplayer), in player terms with the real numbers and tips. |

## docs/stability/ (the stage-2 fixes)

The fixes of the original game's crash, hang, corruption and gameplay bugs, each switchable in
`communitypatches.ini` `[Stability]`. Start with [stability/README.md](stability/README.md).

| File | Content |
|---|---|
| [stability/GAMEPLAY_FIXES.md](stability/GAMEPLAY_FIXES.md) | For players: the gameplay fixes, one switch each, what changes and the defaults. |
| [stability/STABILITY_FIXES.md](stability/STABILITY_FIXES.md) | The crash and corruption fixes by cause, and the corrections of the reconstruction. |
| [stability/PLAYTEST.md](stability/PLAYTEST.md) | What to try in the game and what to report. |
| [DATA_PATCHES.md](DATA_PATCHES.md) | For players: hex-editor patches for the malformed records in GWX's and OneAlex's data files (optional; this build reads them safely). |
| [stability/FIX_STATUS.md](stability/FIX_STATUS.md) | Every fix id: status and code location. |
| [stability/WRITING_FIXES.md](stability/WRITING_FIXES.md) | For developers: the rules of a fix. |
| [stability/audit2/](stability/audit2/README.md), [stability/audit3/](stability/audit3/verification.md) | The second and third audits, their verification and fix logs. |

## docs/dll-rebuild/ (stage 1: the DLLs from source)

Every game DLL and `.act` plugin built from source alone, functionally identical to the original (not
byte-identical): **stage 1 is done.** All 27 images build and pass their interface check (`check_dll.py`);
of their 7,300 functions 6,594 are byte-identical and 705 proven functionally equal (FUNC-EQ), none open (the
7,300th, SH3Sim's `SimWriteInt`, is inlined everywhere). These are the numbers of tag `v1.3`; this branch's
stage-2 fixes are made inside those functions.
`build.cmd` builds them all after `sh3.exe` ([BUILDING.md](BUILDING.md#usage)). To test:
copy the output into a copy of the game folder and play ([../README.md](../README.md#build-and-install),
[dll-rebuild/KERNEL_TEST.md](dll-rebuild/KERNEL_TEST.md)). Only `Kernel.dll` has been tried in the game so far.

| File | Content |
|---|---|
| [dll-rebuild/DLL_OVERVIEW.md](dll-rebuild/DLL_OVERVIEW.md) | Status per image, the build / check / emulation tools (`build_dll.py`, `build_all_dlls.py`, `check_dll.py`, `emucheck.py`), the review packages and their results, the x86_64 audit list. |
| [dll-rebuild/KERNEL_ASSESSMENT.md](dll-rebuild/KERNEL_ASSESSMENT.md) | Kernel.dll: the method (functional identity, emulation checks), the fixes, the multisample antialiasing, the TEMPORARY GWX collision layout. |
| [dll-rebuild/KERNEL_TEST.md](dll-rebuild/KERNEL_TEST.md) | How to try the rebuilt DLLs in the game on a copy of the game folder, and what to report. |
| [dll-rebuild/QUESTIONS.md](dll-rebuild/QUESTIONS.md) | The user's decisions for the DLL work (free layout, original bugs kept, third-party code, the ubi.com stub). |
| [dll-rebuild/CALLCHECK.md](dll-rebuild/CALLCHECK.md) | The call- and data-target check over every image. |
| `dll-rebuild/K1.md`-`K5.md`, `K7.md`, `P1.md`-`P13.md` | The review packages: per function the verdict, the evidence and the real differences found and fixed (P11: Sound.act and its third-party sources, P12: Multiplayer.act's ubi.com stub, P13: Intro.dll). |
| `dll-rebuild/EOS1_*.md` | The end-of-stage-1 checks over every image. |

## docs/modernization/ (display, and the stage-3 plan)

Native resolution and automatic UI scaling in `sh3.exe` (build define `MOD_ENABLED`, built with
`re/tools/build_exe.py --mode mod` or `--mode cp+mod`, [BUILDING.md](BUILDING.md#usage)).
Not tested in the game yet.

| File | Content |
|---|---|
| [modernization/RESOLUTION.md](modernization/RESOLUTION.md) | User guide: the `[Display]` keys of communitypatches.ini, examples (stock 1080p, GWX 1080p, 1440p, 4K), removing GWX's d3d9.dll, the log, known limitations, the first-play checklist. |
| [modernization/RESOLUTION_DESIGN.md](modernization/RESOLUTION_DESIGN.md) | The options, the user's choices and the implementation: keys, hooks, the UI mapping, FOV and reticle calibration (stock vs GWX camera data), the 2D drawing audit, the antialiasing deferral. |
| [modernization/RESOLUTION_INVESTIGATION.md](modernization/RESOLUTION_INVESTIGATION.md) | How resolution, the UI layout and GWX's d3d9.dll wrapper work in the original game. |
| [modernization/MOON_MOD_FEASIBILITY.md](modernization/MOON_MOD_FEASIBILITY.md) | Feasibility study for the Night Surface Attack project v1.25 (the "moon mod"): running its binaries on our build is not feasible; a native reimplementation reading Sh-5.cfg is. |
| [modernization/MOD_API_DESIGN.md](modernization/MOD_API_DESIGN.md) | Design (not implemented) of a C mod API: plugin loading, events, filters, overrides, queries, actions, saves and multiplayer, measured against the Night Surface Attack project v1.43, the Dynamic Weather Simulation v0.4 and SH3 Prize Rules v0.3.4 with its SH Mod Loader (their hook sites mapped to API elements). |
| [modernization/MOD_API_DECISIONS.md](modernization/MOD_API_DECISIONS.md) | The user's answers (2026-12-20) to the mod API's open questions: scope, builds, the `*.sh3mod.dll` / `Scripts\` layout, saves, LuaJIT pinning, multiplayer. |
| [modernization/MOD_API_STEP1_WORKPLAN.md](modernization/MOD_API_STEP1_WORKPLAN.md) | Work plan for the mod API's step 1 (host, events, queries, actions, save side file, conflicts, tunables, tests): ground rules and seven work packages. |
| [modernization/STAGE3_PLAN.md](modernization/STAGE3_PLAN.md) | The agreed plan for stage 3 (written before it began; the work is on the branch `SH3-Modernization`): branch off SH3-Premodernization, 3a x86 on VS2022 with unchanged behaviour, 3b cleanup of the byte-matching devices, 3c x86_64; x64 and x86 saves identical. |

## docs/community-patches/ (the community patches)

H.sie V16B1, Stiebler 4C, Tycho v3 and GWX's own exe edits, re-implemented in the source and switchable at
runtime from `communitypatches.ini`. Start with [STATUS.md](community-patches/STATUS.md). Some pages describe
the work as it was done on the branch `SH3-Community-Patches` and up to tag `v1.3` (the GWX-compatible
mode, `build_cp.py`); this branch builds with `build.cmd` ([BUILDING.md](BUILDING.md#usage)).

| file | contents |
|---|---|
| [community-patches/STATUS.md](community-patches/STATUS.md) | What is implemented, what lives in the plugins (in our rebuilt plugins; GWX's patched ones are not used since 2026-11-27) and what is not done; the `Fix...` keys; build and installation; supported plugin combinations; the in-game test checklist; known limitations. |
| [community-patches/PLAN.md](community-patches/PLAN.md) | The plan: user decisions, ground rules, the build mode (`build_cp.py`, layout kept for GWX's plugins), the work packages WP0-WP10 and their file ownership, the temporary GWX-plugin compatibility and the native-plugin plan, checks and risks. |
| [community-patches/INVENTORY.md](community-patches/INVENTORY.md) | Every feature of the patches: hook site, logic, data, option and implementation status; the exe<->plugin interface. |
| [community-patches/communitypatches.ini.md](community-patches/communitypatches.ini.md) | The ini schema: file location, value syntax, behaviour when the file or a key is missing, the exe<->plugin interface, every section and key. |
| [../dist/communitypatches.ini](../dist/communitypatches.ini) | The shipped options file: GWX's settings, every key with a comment giving its GWX and vanilla value, and the credits. |
| [community-patches/WP2.md](community-patches/WP2.md) | WP2: Tycho v3 constants and the GWX literal edits. |
| [community-patches/WP3.md](community-patches/WP3.md) | WP3: H.sie's infrastructure in the scene (weather snapshot, per-second dispatcher, state, helpers, saved state in crew record 1) and the cross-package hooks. |
| [community-patches/WP4.md](community-patches/WP4.md) | WP4: H.sie crew and career features (repair, oxygen, 1WO to the bridge, U-tanker, version text). |
| [community-patches/WP5.md](community-patches/WP5.md) | WP5: H.sie sensors, weapons and dive features (ranges, radar, hydrophone, duds, reloads, fog, periscopes, snorkel, diesels, night vision). |
| [community-patches/WP6.md](community-patches/WP6.md) | WP6: H.sie radio: BdU messages (with Stiebler's improvement) and the wolfpack. |
| [community-patches/WP7.md](community-patches/WP7.md) | WP7: Stiebler commands and UI (patrol grid, minimum TC, surrender, null grid), Tycho's mouse factor, GWX's stopwatch. |
| [community-patches/WP8.md](community-patches/WP8.md) | WP8: Stiebler sim / sensor features (smoke on horizon, ship sighted, CAM ship, weather meter, radar on turms, silent running, asdic, ship speed, Fido). |

## docs/mechanics/ (how the game works)

One page per subsystem, read from the reconstructed source. Start with
[mechanics/README.md](mechanics/README.md).

**Game loop, menus and input (sh3.exe)**

| file | subject |
|---|---|
| [mechanics/game-loop.md](mechanics/game-loop.md) | Start-up, the frame loop, `CGame`, the page registry, the menu ini, the HUD layout page |
| [mechanics/menubase.md](mechanics/menubase.md) | The menu framework (menubase): item tree, controls, input, fonts, string table |
| [mechanics/menu.md](mechanics/menu.md) | Game screen parts (Menu library): maps and map tools, naval grid, periscope tools, dials, radio reports, loading screens |
| [mechanics/menu-pages.md](mechanics/menu-pages.md) | Front-end and utility pages: main menu, settings, credits, help, console, replays, event camera pages |
| [mechanics/stations.md](mechanics/stations.md) | In-game station pages: torpedo room, ammunition, TDC, guns, periscopes, maps, recognition manual |
| [mechanics/commands.md](mechanics/commands.md) | The command system (sh3commands): contexts, key bindings, voice commands, handler families |

**Career and crew (sh3.exe)**

| file | subject |
|---|---|
| [mechanics/career-campaign.md](mechanics/career-campaign.md) | Career and campaign (main career page): creation, port, patrol start and end, transfers, history, loading and saving, academy, museum |
| [mechanics/career.md](mechanics/career.md) | The career state object `CGameInfo`: configuration and player files, renown, rank, player medals, crew reports |
| [mechanics/crew-barracks.md](mechanics/crew-barracks.md) | Crew management and the barracks: stations, efficiency, fatigue, morale, casualties, repairs, hiring, courses, medals, promotions |
| [mechanics/crew-ai.md](mechanics/crew-ai.md) | The player's crew AI: order tasks (attack turns, gun crews, targets, manning guns) and CrewAI.cfg |
| [mechanics/uboat-upgrades-equipment.md](mechanics/uboat-upgrades-equipment.md) | U-boat page: boat class, conning tower, guns, torpedoes, equipment and their tables |

**Missions, sensors and targeting (sh3.exe)**

| file | subject |
|---|---|
| [mechanics/mission-logic.md](mechanics/mission-logic.md) | The mission manager: spawning, the 91 s logic step, scripting, kills, air strikes, radio, replication |
| [mechanics/random-missions.md](mechanics/random-missions.md) | Random (quick) mission generation |
| [mechanics/sensors.md](mechanics/sensors.md) | The player's side detection model and Sensors.cfg |
| [mechanics/contacts-targeting.md](mechanics/contacts-targeting.md) | Contacts, target selection and the TDC |

**World, terrain and water (sh3.exe)**

| file | subject |
|---|---|
| [mechanics/scene.md](mechanics/scene.md) | The game world `CGameSim`: object library, scene loading, simulation step, sea types, crew figures, fonts |
| [mechanics/terrain.md](mechanics/terrain.md) | Terrain: height tiles, sectors, terrain types, locations, mine fields and nets |
| [mechanics/water.md](mechanics/water.md) | Water: FFT waves, sea rendering, foam, under-water view, sun halo, post effects |

**Engine DLLs**

| file | subject |
|---|---|
| [mechanics/kernel.md](mechanics/kernel.md) | The engine kernel (Kernel.dll): object model, scene graph, renderer, math |
| [mechanics/property.md](mechanics/property.md) | Runtime property descriptions (property.dll) |
| [mechanics/filemanager.md](mechanics/filemanager.md) | File handling (FileManager.dll): folders, archives, big files, ini files, user paths |
| [mechanics/messagenet.md](mechanics/messagenet.md) | The message system (MessageNet.dll): objects, IDs, messages, packets |
| [mechanics/simdata.md](mechanics/simdata.md) | Mission and unit data (SimData.dll): unit classes, rosters, missions, formations |
| [mechanics/missionengine.md](mechanics/missionengine.md) | Mission engine (MissionEngine.dll): moving units over time |
| [mechanics/statemachine.md](mechanics/statemachine.md) | State machines (StateMachine.dll, StateMachineCtl.act) |
| [mechanics/utils.md](mechanics/utils.md) | Utilities (Utils.dll): time compression, realism settings, languages, variable sets |
| [mechanics/drawlib.md](mechanics/drawlib.md) | 2D overlay drawing (DrawLib.dll) |

**Plugins (.act)**

| file | subject |
|---|---|
| [mechanics/simulation.md](mechanics/simulation.md) | Unit simulation (SH3Sim.act): rigid bodies, floating, ships, submarines, aircraft, replication, AI detection |
| [mechanics/weapons.md](mechanics/weapons.md) | Weapons and ammunition (SH3Sim.act): torpedoes, tube system, guns, depth charges, decoys |
| [mechanics/ai.md](mechanics/ai.md) | AI commanders (SH3Sim.act): ships, aircraft, shore batteries |
| [mechanics/sh3collisions.md](mechanics/sh3collisions.md) | Collisions and damage (SH3Collisions.act): zones, hits, flooding, sinking, grounding |
| [mechanics/sh3controllers.md](mechanics/sh3controllers.md) | Object controllers (SH3Controllers.act): water, lights, effects, dials, guns, sensor parameters |
| [mechanics/envsim.md](mechanics/envsim.md) | Environment (EnvSim.act): time, sky, weather, sea parameters, wakes, damage decals |
| [mechanics/camera.md](mechanics/camera.md) | Cameras (CameraManager.act, CameraBehavior.act, EventCamera.act) |
| [mechanics/particles.md](mechanics/particles.md) | Particles (Particles.act) |
| [mechanics/effectmanagers.md](mechanics/effectmanagers.md) | Interior and object effects (EffectManagers.act) |
| [mechanics/lipssync.md](mechanics/lipssync.md) | Faces: lip sync, expressions and eyes (LipsSync.act) |
| [mechanics/anim.md](mechanics/anim.md) | Keyframe animation clips (anim.act) |
| [mechanics/bezierwaypoint.md](mechanics/bezierwaypoint.md) | Bezier waypoint paths (BezierWaypoint.act) |
| [mechanics/movietex.md](mechanics/movietex.md) | Movie and animated textures (movietex.act) |
| [mechanics/sound.md](mechanics/sound.md) | Sound (Sound.act, SH3Sound.act) |
| [mechanics/multiplayer.md](mechanics/multiplayer.md) | Multiplayer (Multiplayer.act): sessions, lobbies, networking, replays |
| [mechanics/multiplayer-pages.md](mechanics/multiplayer-pages.md) | Multiplayer front end: the menu pages and messages of sh3.exe |

## re/archive/docs/

These are the working notes of the reconstruction: technical and dense, written while the work was
done. Cleanup C10 moved them, with the matching tools they describe, to `re/archive/` (tag `v1.3` runs the tools). The newest entries are at the top of each log.

### Status and method

| file | contents |
|---|---|
| [STATUS.md](../re/archive/docs/STATUS.md) | The project log: one dated "Done" entry per working pass, newest first. |
| [decomp-guide.md](../re/archive/docs/decomp-guide.md) | The decompilation guide (for humans and agents): goal and target of record, toolchain, source tree, the workflow per function, matching tips, established findings, working rules and tool gotchas. |
| [codegen-recipes.md](../re/archive/docs/codegen-recipes.md) | Numbered codegen recipes for cl 13.10.3077: minimal experiments, each checked byte for byte against `sh3.exe`, that show which source form gives which code. |
| [alias-decisions.md](../re/archive/docs/alias-decisions.md) | ALIAS unification log for `sh3.exe`: which name and type were chosen when one address was known under several names, and why. |
| [pch-survey.md](../re/archive/docs/pch-survey.md) | Precompiled-header survey: which projects were built with a `/Yc` / `/Yu` PCH, and why it matters for emission order. |

### Compiler and linker internals

| file | contents |
|---|---|
| [c2-internals.md](../re/archive/docs/c2-internals.md) | c2.dll (the code generator) internals: the scratch-register decision, the local allocator and colourer, read directly under a debugger. |
| [il-oracle.md](../re/archive/docs/il-oracle.md) | The IL oracle: editing c2's IL, or one decision, under the debugger to find out which compiler decision a DIFF needs. |
| [cl-emission-order.md](../re/archive/docs/cl-emission-order.md) | How cl 13.10.3077 orders the functions of an object file (model `re/archive/tools/clemit.py`). |
| [cl-data-order.md](../re/archive/docs/cl-data-order.md) | How cl 13.10.3077 orders a TU's global data in `.bss` / `.data` (model `re/archive/tools/clorder.py`). |
| [ltcg.md](../re/archive/docs/ltcg.md) | What `/GL` + `/LTCG` changes in VC 7.1, and the LTCG matcher `re/archive/tools/ltcgmatch.py`. |
| [link710-icf.md](../re/archive/docs/link710-icf.md) | link 7.10.3077 identical-COMDAT folding (`/OPT:ICF`): the model `re/archive/tools/linkicf.py` and its checks. |
| [icf-rule.md](../re/archive/docs/icf-rule.md) | The ICF survivor rule and what it means for linking `sh3.exe` from whole objects; how the survivors are steered. |
| [link710-search-order.md](../re/archive/docs/link710-search-order.md) | link 7.10.3077 library search order and IAT order (model `re/archive/tools/linkorder.py`). |

### Per image

| file | contents |
|---|---|
| [sh3exe-link.md](../re/archive/docs/sh3exe-link.md) | `sh3.exe`: the recovered link structure and the link-level handovers, among them the from-source build (opus-build1) and the `.rdata` from source (rdataA). |
| [act-plugins.md](../re/archive/docs/act-plugins.md) | Survey of the `.act` plugins (sizes, function counts, objects, exports, imports, GWX patches) and the reconstruction order. |
| [kernel.md](../re/archive/docs/kernel.md) | Kernel.dll: plan and state of the whole-file rebuild (engine core, LTCG objects). |
| [simdata.md](../re/archive/docs/simdata.md) | SimData.dll: whole-file rebuild from source (not yet byte-identical). |
| [filemanager.md](../re/archive/docs/filemanager.md) | FileManager.dll: whole-file rebuild from source (not yet byte-identical). |
| [messagenet.md](../re/archive/docs/messagenet.md) | MessageNet.dll: whole-file rebuild from source. |
| [missionengine.md](../re/archive/docs/missionengine.md) | MissionEngine.dll: whole-file rebuild from source, the pilot of the engine-DLL phase. |
| [drawlib.md](../re/archive/docs/drawlib.md) | DrawLib.dll: whole-file rebuild from source, byte for byte. |
| [property.md](../re/archive/docs/property.md) | property.dll: whole-file rebuild from source. |
| [statemachine.md](../re/archive/docs/statemachine.md) | StateMachine.dll: whole-file rebuild from source. |
| [utils.md](../re/archive/docs/utils.md) | Utils.dll: whole-file rebuild from source. |
| [anim.md](../re/archive/docs/anim.md) | anim.act: whole-file rebuild from source. |
| [bezierwaypoint.md](../re/archive/docs/bezierwaypoint.md) | BezierWaypoint.act: whole-file rebuild from source (the first plugin done). |
| [cameramanager.md](../re/archive/docs/cameramanager.md) | CameraManager.act: whole-file rebuild from source (the first plugin built on `TRuntime.h`). |
| [camerabehavior.md](../re/archive/docs/camerabehavior.md) | CameraBehavior.act: the hybrid and the from-source links. |
| [effectmanagers.md](../re/archive/docs/effectmanagers.md) | EffectManagers.act: rebuild from source. |
| [envsim.md](../re/archive/docs/envsim.md) | EnvSim.act: the hybrid and the from-source links. |
| [eventcamera.md](../re/archive/docs/eventcamera.md) | EventCamera.act: rebuild from source. |
| [lipssync.md](../re/archive/docs/lipssync.md) | LipsSync.act: rebuild from source. |
| [movietex.md](../re/archive/docs/movietex.md) | movietex.act: whole-file rebuild from source. |
| [multiplayer.md](../re/archive/docs/multiplayer.md) | Multiplayer.act: hybrid relink and from-source link (the largest plugin; the ubi.com SDK). |
| [particles.md](../re/archive/docs/particles.md) | Particles.act: whole-file rebuild from source. |
| [sh3collisions.md](../re/archive/docs/sh3collisions.md) | SH3Collisions.act: hybrid relink and from-source link. |
| [sh3controllers.md](../re/archive/docs/sh3controllers.md) | SH3Controllers.act: the hybrid and the from-source links. |
| [sh3sim.md](../re/archive/docs/sh3sim.md) | SH3Sim.act: the hybrid relinks and the LTCG passes. |
| [sh3sound.md](../re/archive/docs/sh3sound.md) | SH3Sound.act: whole-file rebuild from source. |
| [sound.md](../re/archive/docs/sound.md) | Sound.act: hybrid relink (contains third-party VC6 libraries). |
| [statemachinectl.md](../re/archive/docs/statemachinectl.md) | StateMachineCtl.act: rebuild from source. |
