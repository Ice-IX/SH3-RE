# Mod API step 1: work plan

Branch SH3-Modding-API. Design: [MOD_API_DESIGN.md](MOD_API_DESIGN.md) (section 15 step 1); decisions:
[MOD_API_DECISIONS.md](MOD_API_DECISIONS.md). Started 2026-12-20.

Step 1 is the host and the basic API: loading, events, queries, actions, the save side file, the conflict rules and
the tunables registry, with no simulation filters yet (those are the moon-mod set that follows, design 6.5). Scope
of the work: the interface only; the sample mods exercise the API and reproduce no analysed mod.

## 1. Ground rules

- **Builds.** Everything is compiled only where `SH3MOD_ENABLED` is defined: the VS2022 sh3.exe, x86 and x64. In
  the VC7.1 build every hook macro expands to the plain value or to nothing, as the community-patch macros do
  (`CommunityPatches/CPHooks.h`). (The VC7.1 build has been functional, not byte-matching, since 2026-11-27; it
  stays without the API because it is the comparison toolchain of the test differentials and the API's x64 half
  can't be tested there.) The host code is still written so that VC7.1 could compile it, in case that changes. `MOD_ENABLED` is
  taken (the Modernization code); the mod API's names all start with `SH3MOD` / `sh3mod`.
- **Where the code lives.** A new folder `src/silenthunter_root/silenthunter3/src/ModApi/`:
  - `sh3mod.h`: the public C header (the only file a mod author needs), MIT No Attribution like the project;
  - `ModHost.cpp/.h`: registry, dispatch, the per-callback "current mod" record, error handling, logging;
  - `ModLoader.cpp`: finding `*.sh3mod.dll` and `Scripts\*\mod.lua`, the architecture check, init and shutdown,
    `[Mods]` in `communitypatches.ini`;
  - `ModHooks.h`: the hook macros the game's source uses (`SH3MOD_EVENT(...)` and so on);
  - `ModQueries.cpp`, `ModActions.cpp`, `ModSave.cpp`, `ModConflicts.cpp`, `ModTunables.cpp`: one file per area;
  - `build.json` like the other folders; `vs/gen_projects.py` adds the folder to sh3.exe's TUs with
    `SH3MOD_ENABLED`, alongside CommunityPatches, Modernization and Stability.
- **How DLL hooks reach the host.** Not through a Kernel export, as the design first said: sh3.exe already exports
  `CP_GetInterface` for our plugins, and the host does the same (`SH3Mod_GetHost`), found with
  `GetProcAddress(GetModuleHandle(NULL), ...)`. Step 1's hooks are all in sh3.exe; DLL hooks come with the filters.
  (Design section 4.5 is updated with WP1.)
- **No cost without mods.** A hook is one test of a global pointer or count. With no `*.sh3mod.dll` and no script
  mod the host sets nothing up and the game runs as before.
- **Determinism.** With no mods, and with only presentation mods, a state dump of a test patrol is bit-identical to
  the build without the API (WP7). Every API structure that crosses the boundary has its size checked on x86 and
  x64 (`ENG_ASSERT_ARCH`).
- **Repository rules** as always: LF or the file's own line endings, no absolute include paths, run_all must keep
  passing, `--jobs 1`.

## 2. Work packages

| WP | Content | Depends on |
|---|---|---|
| WP1 | `sh3mod.h` v0.1 (types, `SH3ModInfo` with `after` / `conflicts` / `requiresOff`, `SH3ModApi` table, result codes, event / filter / override registration); `ModHost` (registry, dispatch in load order, current-mod record for crash attribution, error codes, main-thread check, the `[Mods]` log lines); `ModLoader` (find, architecture check, `SH3Mod_Init`, `SH3Mod_Shutdown`, order from `[Mods] Order=`, `Disable=`, `Enabled=0`); build integration; the `SH3Mod_GetHost` export; a native test that loads two sample DLLs into a test host | – |
| WP2 | Hook points and events in sh3.exe: `FRAME` (`DoFrame`), `SIM_STEP` (`CGameSim::Action`), `LOGIC_STEP`, `RENDER` 2D layers (`2D_HUD`, `TOP`), `DEVICE_LOST` / `DEVICE_RESET`, `MISSION_START` / `MISSION_END`, `COMMAND`, `KEY` | WP1 |
| WP3 | Queries: time and compression, player boat, units and contacts as handles (`SH3_UnitFirst/Next`, the target lock), environment, camera, grid square, paths, reading a game cfg | WP1 |
| WP4 | Actions: post a command, cap time compression, radio message, message-log line, console print, 2D drawing in `SH3EV_RENDER`, key bindings, play a sound, set a game option, the mod's own log | WP2 |
| WP5 | The save side file: format (versioned, one block per mod), written with every save, read with every load; the simulation-mod record and the warn-and-continue message; `PutSaveData` / `GetSaveData`; `SH3EV_SAVE_LOADED` / `SAVE_WRITTEN` | WP1, WP2 |
| WP6 | Conflict handling and tunables: the combine-rule machinery for filters (used from the moon-mod filters on), override claims with scopes and delegation, the declarations check, the startup conflict report; the tunables registry (`SetTunable`, ini values, the save record for simulation tunables) | WP1 |
| WP7 | Tests and documentation: the sample mods (one presentation mod using every step-1 call, one minimal simulation mod), the bit-identical state-dump check with and without mods, x86 and x64; the hook table (`docs/modernization/MOD_API_HOOKS.md`) generated from the host's own table; a mod author's guide | WP2-WP6 |

Order: WP1, then WP2 and WP3, then WP4 to WP6, then WP7. Each WP is committed on its own and listed in this file
when done.

## 3. Open points found while planning (to settle in the WP that meets them)

- The save path: saves load by replaying the saved history (`IMessenger`, `CMapTools::InstantSave` and the pages in
  `SH3/Pages/PageSaveInGame.cpp`, `PageLoadInMission.cpp`, `PageLoadCareer.cpp`); WP5 traces where a save is written
  and read and puts the side file there.
- The script host (design section 12) is step 6; WP1's loader only finds `Scripts\*\mod.lua` and logs that script
  mods are not supported yet.

## 4. Done

- **WP1** (2026-12-20): `ModApi/sh3mod.h` (API 0.1: `SH3ModInfo` with the declarations, `SH3ModApi` with `OnEvent`,
  `Log`, `GetModFolder`, `GetGameFolder`, `IsMainThread`; result codes; the event ids and the first payloads),
  `ModHost.cpp` (handlers in load order, the current-mod record, API errors, the main-thread check, `SH3Mods.log`,
  the crash note: an unhandled-exception filter that names the running mod and passes the crash on to Windows
  Error Reporting, since the game installs no crash handler of its own), `ModLoader.cpp` (`*.sh3mod.dll` only,
  the PE machine check, `[Mods] Enabled` / `Order` / `Disable`, script mods listed, refusal and unloading,
  shutdown in reverse order), `ModHooks.h`; `SH3MOD_STARTUP` / `SH3MOD_SHUTDOWN` in WinMain; `vs/gen_projects.py`
  (`SH3MOD_ENABLED`, the ModApi folder). Test: `src/tests/ModApi/run_tests.py` (in run_all, VS2022 x86 and x64;
  the VC7.1 run passes with a note), seven sample DLLs and a non-mod DLL. Moved to the filters WP: the
  `SH3Mod_GetHost` export (no DLL hook needs it in step 1). Not tested yet: the crash note (needs a crashing
  sample; WP7).
- **WP2** (2026-12-20): the events raised by the game, each behind a one-line `SH3MOD_EV_*` macro (`ModHooks.h`)
  that tests the handler count first and evaluates its arguments only when a mod listens; the payloads are built in
  `ModApi/ModEvents.cpp`. Hook points:
  - `SH3EV_FRAME`: `CGame::Update`, after the simulation, the network and the materials, before drawing (also on
    the background timer's frames, with `windowActive` 0);
  - `SH3EV_SIM_STEP`: `CGameSim::Action`, after each sub-step (at most 1 game second; 0 for the first step after
    loading);
  - `SH3EV_LOGIC_STEP`: the end of `CMisUnitsConfig::ApplyLogicUpdate` (every 91 game seconds, server and clients),
    with the mission date and time;
  - `SH3EV_RENDER`: `CGame::RenderMenus`, `SH3RL_2D_HUD` after the interface and before the cursor, `SH3RL_TOP`
    after the cursor; not while the loading overlay runs;
  - `SH3EV_DEVICE_RESET`: WinMain, when `Idle()` reports a reset device (2);
  - `SH3EV_MISSION_START`: the end of `CPageGame::ResetAlpha` (after a save's state is loaded, before the first
    frame); `SH3EV_MISSION_END`: the start of `CGame::LeaveGame` (the simulation still exists); with the game
    mode (`SH3GameMode`: the game's `g_gameMode` values) and a multiplayer flag;
  - `SH3EV_COMMAND`: `SH3Commands::Action`, after the handlers executed a command, with its id, name and parameters.

  Moved: `SH3EV_DEVICE_LOST` to the filters WP. Kernel loses and resets the device inside `PresentFrame`, so the
  exe only learns of a loss after the reset; a hook in Kernel needs the DLL route to the host (`SH3Mod_GetHost`).
  No step-1 mod holds device resources (drawing goes through the host), so nothing needs it before then.
  `SH3EV_KEY` comes with the key bindings (WP4). Test: the ModApi suite raises every event through its macro and
  checks the payloads, the load order and that no argument is evaluated without a listener.
- **WP3** (2026-12-20): the queries, appended to the API 0.1 table: `GetTime`, `GetPlayerUnit`, `UnitFirst` /
  `UnitNext` / `GetUnit` (every mission unit, spawned or not; the handle is the unit's mission id, which a save
  keeps), `GetContact` (the player's contact list by index), `GetCamera`, `GetGridName`, `GetUserFolder`,
  `GetProfileFolder`, `ReadConfig` (an ini-style file inside the game folder; absolute paths and `..` refused).
  - Positions are the game's map metres (x east, z north; 120000 units to the degree, `MapUnitsToDeg`) and lon/lat.
    The unit records are what the physics step keeps current (`obj_Hydro::Update`: position, heading); the speed
    is the record's ordered speed.
  - The host (`ModHost.cpp`) checks the caller, the main thread, the struct size (smaller than the 0.1 struct:
    `E_INVALID`; a later, larger struct keeps its extra fields) and the mission state (`g_inMission`, set by the
    mission hooks whether or not a mod listens); the game's data is read by `ModApi/ModGame.cpp` through
    `sh3mod::GameAdapter`, so the host test answers from a fake game.
  - Test: the ModApi suite runs every query against the fake game (values, refusals, the struct-size rule, paths
    outside the game folder). `ModGame.cpp` itself is compiled (x86, x64) but has not read a real mission yet: that
    is WP7's in-game check.
  - Moved: the environment query to the moon-mod filters WP (it returns `SH3WeatherState`, defined there with the
    weather override); the locked target (periscope, UZO, binoculars) to WP4 with the station work; the time
    compression cap with WP4's cap action.
- **WP4** (2026-12-20): the actions, appended to the API 0.1 table (`sh3mod.h`); the host's half in
  `ModApi/ModActions.cpp` (checks, merging, the 2D coordinate flip, key bindings; no game header, so the host test
  compiles it), the game's half in `ModGame.cpp` through `sh3mod::GameAdapter`, each on the game's own path:
  - `PostCommand` / `GetCommandId`: `SH3Commands::PostCommand` (the command queue and its context rules, as keys and
    the interface post; `SH3MOD_E_REFUSED` when the game does not take it);
  - `CapTimeCompression`: a standing cap per mod, applied every frame as one more time compression cause
    (`ITimeComprManager::SetTimeCompr(18, cap)`, new hook `SH3MOD_TIME_CAPS()` in `CGame::Action` right after the
    game's own cause); the lowest cap wins; refused in multiplayer games;
  - `RadioMessage`: `CRadioReports::ShowRadioMessage` (the radio log, the "new radio message" line, optionally the
    notice); `CrewMessage`: `CGameInfo::PostLogMessage` with the game's six message categories (helm, navigation,
    weapons, radio, sonar, watch) or none; `SH3MOD_E_NOTFOUND` when nobody mans the station (the game drops the
    line then);
  - drawing inside `SH3EV_RENDER`: `DrawString` (the menu fonts' `Render`, as `DrawLabel`), `DrawRect` (an
    untextured `sCamera::DrawBitmap`), `DrawLine` (`BeginLines` / `MoveTo2D` / `LineTo2D`, as `MenuUtils.cpp`),
    `LoadImageFile` / `DrawImage` (a .tga through the file manager's `LoadTgaTexture`, as the mouse cursors).
    Mods draw from the top left, y down; the game's 2D space is y up, so the host flips with the layer's height.
    `SH3RL_2D_HUD` now reports the interface layout (`CGame::m_width` / `m_height`), the space the menus are laid
    out in, so a mod's HUD scales with the Resolution options' interface scaling; `SH3RL_TOP` the screen;
  - `BindKey` and `SH3EV_KEY`: names like the game's own bindings (Ctrl and Shift; letters, digits, F1-F24,
    Numpad0-9, named keys, or a virtual-key code), the user's `[ModKeys] <mod>.<name>=` in `communitypatches.ini`
    replaces a default; a key an earlier mod bound stays with it (logged); polled at the frame hook from the game's
    key state (`sInput`, as `KeyCmd::Update`), only while the window is active and no text field has the keyboard
    (`g_MenuInputCaptured_g3`); delivered only to the binding's mod (`RaiseTo`);
  - `SetGameOption` / `GetGameOption`: the audio settings' four volumes (master, music, effects, speech), sent to
    the sound system as the audio page does (messages 10 / 11; not written to the ini); the last mod in load order
    wins, logged;
  - `PlaySoundFile`: a PCM .wav through XAudio2 2.9 (`ModApi/ModSound.cpp`, `xaudio2_9.dll` loaded on first use),
    scaled by the game's master and effects volumes. The game's sound system plays only the named sounds of its
    sound library and has no "play a file" entry sh3.exe could call;
  - `LogFile`: the mod's own log, `<game folder>\<mod id>\<mod id>.log`;
  - `GetLockedTarget` (moved here from WP3): the contact the player has locked (`g_pAimedContact`), as an
    `SH3Contact`.

  Not done, with the reasons:
  - console print: the 1.4b game has no console. `sh3.exe` and `StateMachineCtl.act` ask for a "GameConsole"
    runtime class, and no module of the original game defines one (its name occurs only in those two callers).
    It moves to the later step that brings `RegisterCommand`, with a console of the host's own;
  - the time compression cap query (moved here from WP3): the limit of the frame (`CTimeComprManager::m_fPrevMax`)
    has no getter in Utils.dll's interface, and adding one changes Utils' export table. It is deferred until a mod
    needs it;
  - positional sounds and the 3D drawing layers: with the 3D drawing calls.

  Result codes: E_STATE for drawing outside `SH3EV_RENDER` and for mission actions outside a
  mission, E_INVALID for bad arguments (logged), E_REFUSED and E_NOTFOUND as answers (not logged).
  Test: the ModApi suite runs every action against the fake game (which records what reached the game, in its own
  coordinates), presses keys through a fake keyboard (one event per press, none while held, while a text field has
  the keyboard or with other modifiers; the losing binding never fires), and checks the `[ModKeys]` override, the
  key conflict, the option merge, the cap reaching the game's causes and the mod's own log file. None of the game
  side (`ModGame.cpp`, `ModSound.cpp`) has run in the game yet: WP7's in-game check covers it (the drawing
  coordinates and colours, the untextured rectangle's blending, the volumes).
- **WP5** (2026-12-20): the save side file (`ModApi/ModSave.cpp`, host side; the hooks in `ModHooks.h`).
  Where the game writes and reads a save (the open point of section 3): every in-mission save goes through the
  save command 0x12f of Multiplayer.act, from `CPageSaveInGame::SaveGame` (single missions) and `SaveCareerGame`
  (career patrols); every load goes through the load command 0xc9, from `CPageLoadInMission` and `CPageLoadCareer`;
  the game's delete of a save (`CGameInfo::DeleteFiles`) removes `<name>.*`.
  - The file: `<save folder>\<name>.sh3mods`, binary, version 1 (magic, version, per mod its id, version, flags
    and named data blocks, an FNV-1a checksum; the layout is at the top of `ModSave.cpp`). It records every
    simulation mod and every mod with save data; a save with neither gets no file. No ".sav" in the name, so the
    save lists (which match ".sav") never show it; `DeleteFiles` removes it with its save.
  - Writing: `SH3MOD_SAVE_BEGIN` right before the save command raises the new event `SH3EV_SAVE_BEGIN` (id 14:
    the mods put their current state then; a state that changes all the time, like a weather plan, cannot be
    put "in advance") and writes `<name>.sh3mods.tmp`; `SH3MOD_SAVE_END` right after puts it in place
    (`MoveFileEx`) when the save succeeded and raises `SH3EV_SAVE_WRITTEN`, or deletes it when the save failed, so
    a failed save keeps its old mods file with its old files. A successful save with nothing to record deletes an
    older mods file of the same name. The file is outside the 13-file save set of A3-FIX-01 (StabFile.h): that set
    is committed by Multiplayer.act, which would need changing to know a fourteenth file; the mods file is
    replaced in one step after the game's save succeeded instead.
  - Loading: `SH3MOD_SAVE_LOADING` after the load command succeeded reads the file and compares the simulation
    mods (not loaded now, new, other version). A difference is logged line by line in `SH3Mods.log` and shown
    once in the menus' message box (`CPageMessage::ShowOK`, modal, as the load pages show their load error), with
    the names; the load continues (decision 4). A missing, damaged or later-format file counts as "no simulation
    mods" (and is logged when it exists). At the mission start of a mission loaded from a save (game mode 6 or 7)
    the data becomes the mission's, `SH3EV_MISSION_START` runs (`GetSaveData` already works there), then
    `SH3EV_SAVE_LOADED` with the flags `SH3SAVE_MODS_DIFFER` / `SH3SAVE_NO_RECORD`. `SH3MOD_EV_MISSION` now always
    calls the host (the save data needs every start and end; both are rare).
  - `PutSaveData(key, data, size)` / `GetSaveData(key, buffer, bufferSize, &size)`: named blocks (keys of
    letters, digits, `_ - .`, up to 63), 1 MiB per block, 4 MiB per mod, in a mission only. The data belongs to
    the running mission: it is carried into every save of the mission until the mod changes it, and dropped at the
    mission's end. The data of a mod that is not loaded when the save is loaded is dropped (logged).

  Not done: multiplayer saves (the in-mission saves above are single player; design section 13's multiplayer
  rule is a later step); per-unit data (`SetUnitData`, step 7) will be stored in the same file.
  Test: the ModApi suite saves and loads through the hooks against mods files written by the test's own writer of
  the format and checks the written file with its own reader: the data comes back at the mission start and in
  `SH3EV_SAVE_LOADED`, a failed save keeps the old file and leaves no temporary, a stale file is replaced, another
  simulation mod set (a missing mod, another version, a new mod), a missing, a damaged and a later-format file
  each give one message and the right flags, a load that does not start a saved mission brings no data, and save
  data outside a mission is refused. The real save and load pages have not run with it yet (WP7).
- **WP6** (2026-12-20): conflict handling and tunables (`ModApi/ModConflicts.cpp`, `ModTunables.cpp`, host side).
  - Filters (design 5.2, 10.2): the 19 filter ids of the design with their combine rules in the host's hook table;
    `OnFilter`; the runners for the game hooks (`FilterF32` / `FilterF64` for numbers, `FilterValue` for structs,
    `FilterUsed` to skip building a context). MULTIPLY multiplies the factors (an invalid or negative factor is
    ignored and logged), MIN / MAX take the lowest / highest proposal, CHAIN passes the value on in load order,
    REPLACE refuses a second mod (logged); `SH3MOD_DEFAULT` changes nothing. Every callback gets the game's
    value and the value so far.
  - Overrides (design 5.3, 10.3): the 13 roles with the scope fields each allows; `ClaimOverride(role, scope,
    callbacks, size)` / `ReleaseOverride`; a claim that overlaps another mod's (same role, no field both restrict
    with different values) is refused and logged, so the first in `[Mods] Order` owns a role; `FindOverride` gives
    the game hook the owner of a case (or none: the game's own logic). Delegation is the owner's callbacks
    returning `SH3MOD_DEFAULT`, which the role's hook honours.
  - No filter or role has a game hook in step 1 (they come with the moon-mod filters, step 2, and the weather
    provider, step 3): a hook marks itself present (`SetHookPresent`), until then registering answers
    `SH3MOD_E_UNSUPPORTED`. The test marks a few present and runs the machinery through the runners.
  - Simulation changes (a simulation filter, role or tunable) are refused to presentation mods
    (`SH3MOD_E_PRESENTATION`, design 13) and are allowed in `SH3Mod_Init`, outside a mission or in
    `SH3EV_MISSION_START`, never in a multiplayer mission (`SH3MOD_E_STATE`): a change in the middle of a mission
    would not be in the save's replay.
  - Declarations (design 10.5): `conflicts` (either side's list) refuses the later mod after its `SH3Mod_Init` and
    `SH3Mod_Shutdown`, and everything it registered goes; `after` is checked once every mod is loaded and warns
    with the `[Mods] Order` fix (the host does not reorder: the load order is the user's, and a mod's records are
    fixed by then); `requiresOff` ("[Section] Key") warns when the key is on in `communitypatches.ini` and notes
    it in the report when it is not set (the host does not know the built-in defaults).
  - The startup conflict report (design 10.6) in `SH3Mods.log` after the mods are loaded: each mod with version,
    position and class, every filter used by more than one mod with its rule, the override owners, the tunables
    that are not at their default and who set them, and every refusal, key collision, declared conflict and
    switch warning. Refusals by declaration, key collisions, `after` and `requiresOff` warnings are also shown
    once in a Windows message box at startup (`SH3MOD_STARTUP` runs before the game window exists).
  - Tunables (design 11.3): the registry of named constants (name, int or float, the 1.4b default, range, class)
    comes from the game's table (`GameAdapter::Tunables`, empty in step 1: constants are registered as mods ask for
    them, one table line and `SH3MOD_TUNABLE(index, def)` where the constant is used); `SetTunable` / `GetTunable`;
    the player's `[ModTunables] <name>=<value>` in `communitypatches.ini` is read at startup, also without mods and
    with `[Mods] Enabled=0` (it is the player's own setting), and wins over mods (`SH3MOD_E_REFUSED`, logged); of
    two mods the last wins (logged). Simulation tunables that differ from their default are recorded in the save's
    mods file (a tunables section; the format is still version 1, unreleased) and compared when it is loaded,
    in the same warning as the simulation mods.

  Test: a third simulation sample mod declares a conflict with zeta; in its `SH3Mod_Init` it is refused where
  zeta was first (a REPLACE filter, an overlapping claim) and accepted elsewhere, then refused itself, and none of
  its registrations or tunable values stay. The runners give the combined values (MULTIPLY with an invalid factor,
  MIN of two proposals, REPLACE, CHAIN in load order); the override owners per scope; the presentation mod is
  refused simulation filters, roles and tunables; the ini's tunables (a valid, an unknown and a malformed one);
  simulation changes in a mission are refused outside its start; the report lines and the startup message; the
  tunables in the written save file and in the load warning.
- **WP7** (2026-12-20): tests and documentation.
  - Sample mods (`src/mods/samples/`, README, `build_samples.py` for x86 / x64): `hud_sample` (presentation) uses
    every one of the 40 functions of the step-1 table. It draws a status panel in the HUD layer (text, a box, a
    line, an image made by the build script) with time, the boat, units and contacts, the locked target, the
    camera and the last command. It binds four keys (show / hide, a ping sound with a crew line, a radio report,
    the periscope command), reads its own `settings.ini` (a time compression cap, the music volume), writes its
    own log on every mission-logic step, keeps the panel state in the save, and logs the answers of the filter,
    override and tunable calls. `sim_sample` (`SH3MOD_AFFECTS_SIM`) counts steps, keeps them in the save and
    registers a pass-through filter: it changes nothing, so state dumps with it must be bit-identical.
  - Size checks: `ModHost.cpp` asserts the size of every structure that crosses the boundary, for x86 and for x64
    (`SH3MOD_LAYOUT`; the table has 40 functions: 168 / 328 bytes).
  - The crash note (WP1) is tested: a mod that writes to address 0 in its frame handler ends the test process,
    without an error box, and `SH3Mods.log` names it (`CRASH (exception C0000005) while mod 'crash' was
    running`).
  - The hook table `docs/modernization/MOD_API_HOOKS.md` is generated (`src/tests/ModApi/hook_table.py`) from the
    host's own tables: the event names (`ModHost.cpp`), the filters with their rules and the roles with their
    scopes (`ModConflicts.cpp`, `DumpHookTable`), and the game's tunables (the new `ModTunableTable.h`, which
    `ModGame.cpp` now builds the registry from). The descriptions come from the comments of `sh3mod.h` and
    `ModHooks.h`. An id that the host and the header do not share is an error. The ModApi suite fails when the
    file is not current (`--write-hooks` writes it).
  - The mod author's guide `docs/modernization/MOD_API_GUIDE.md`, and the in-game check
    `docs/modernization/MOD_API_INGAME_CHECK.md`: part A runs the state dump of a new single mission without mods
    (twice), with the presentation sample, and with both samples, and they must compare bit-identical; part B
    covers the game side of WP4-WP6 (drawing, keys, sound volume, options, the save side file and its warning,
    the startup message box, shutdown).

  Test: the ModApi suite builds both samples at `/W4 /WX` on x86 and x64 and runs them through a scripted session
  (`test_host --samples`: start, frames, the HUD layer, sim and logic steps, a command, the four keys, a save, the
  mission end, the load and its restored panel state, shutdown). It checks their log lines and the fake game's
  drawing, sound, radio and command calls, and that no API error or crash was logged. It also runs the crash test
  and the hook-table check. Open: the in-game check, which runs only in the game.

  In-game check (2026-12-21), so far:
  - Part B found three bugs, fixed: the camera height was 10x too small (a3c47aec: the camera is a scene object,
    FromSceneScaled), GetContact listed removed contacts (a3c47aec), and a spawned unit's speed was the mission's
    ordered speed, 0 for the player's boat (89766d8b: now the speed through the water).
  - Part A, x86 and x64: the dumps with `hud_sample` (A3) and with both samples (A4) are byte-identical to the
    dump without mods (A1) except for `meta.written`; statedump_compare finds 0 differences of 107079 keys. The
    runs started from a save (`meta.start load`), not a new mission; A2 was not run (A3 and A4 equal to A1 show
    the run repeats). x86 A1 and x64 A1 are equal too.
  - Not a mod finding: in all six dumps `boat.sub.battery` and the battery dials 36-38 are NaN (capacity finite),
    with or without mods, so it came with the save or from the game; open.
  - Logic steps replayed while a save loads are flagged (ac4a24f8, SH3EvLogicStep.replaying), found in part B.
  - The rest of part B passed (2026-12-21, reported by the user): keys, panel, volume, options, save and load, the
    warning box, the startup box, shutdown. Step 1 is done; step 2: MOD_API_STEP2_WORKPLAN.md.
