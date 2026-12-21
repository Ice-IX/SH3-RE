# Mod API step 1: work plan

Branch SH3-Modding-API. Design: [MOD_API_DESIGN.md](MOD_API_DESIGN.md) (section 15 step 1); decisions:
[MOD_API_DECISIONS.md](MOD_API_DECISIONS.md). Started 2026-12-20.

Step 1 is the host and the basic API: loading, events, queries, actions, the save side file, the conflict rules and
the tunables registry, with no simulation filters yet (those are the moon-mod set that follows, design 6.5). Scope
of the work: the interface only; the sample mods exercise the API and reproduce no analysed mod.

## 1. Ground rules

- **Builds.** Everything is compiled only where `SH3MOD_ENABLED` is defined: the VS2022 sh3.exe, x86 and x64. In
  the VC7.1 build every hook macro expands to the plain value or to nothing, as the community-patch macros do
  (`CommunityPatches/CPHooks.h`), so its matching against the original binaries is unchanged. `MOD_ENABLED` is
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

(none yet)
