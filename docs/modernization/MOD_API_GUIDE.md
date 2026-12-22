# Writing a mod for the SH3 mod API (API 0.1)

This guide is for mod authors. It covers what a mod is, how the game loads it, what it may and may not do, and how
to test it. The reference is the header `src/silenthunter_root/silenthunter3/src/ModApi/sh3mod.h`, the one file a
mod needs; the generated [hook table](MOD_API_HOOKS.md) lists every event, filter, override role, tunable and API
function with its notes; the [design](MOD_API_DESIGN.md) explains the reasons. Two sample mods, built and run by the
project's tests, are in `src/mods/samples/` ([README](../../src/mods/samples/README.md)).

API 0.1 is step 1 of the design: events, queries, actions, 2D drawing, keys, sounds, game options, save data, and
the conflict rules for filters, overrides and tunables. Step 2 (in progress) adds the game hooks of the filters,
group by group, and the environment query; the hook table's "Hooked" column says which filters this build has.
Registering a filter or an override without a hook answers `SH3MOD_E_UNSUPPORTED`. Until API 1.0 the table may
still change between minor versions.

## 1. A mod

A mod is a DLL named `<id>.sh3mod.dll` next to `sh3.exe`. The file name is the mod's id. Its other files go into
the folder `<id>\` next to it. It exports one required and one optional function:

```c
#include "sh3mod.h"

static const SH3ModApi *g_api;

static void SH3MOD_CALL OnMission(void *user, const void *payload)
{
    const SH3EvMission *e = (const SH3EvMission *)payload;
    (void)user;
    g_api->Log(e->gameMode == SH3GM_CAREER ? "a patrol starts" : "a mission starts");
}

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    g_api = api;
    info->name = "My first mod";
    info->author = "me";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    api->OnEvent(SH3EV_MISSION_START, OnMission, 0);
    return SH3MOD_OK;               /* anything else: the mod is unloaded again */
}

SH3MOD_EXPORT void SH3MOD_CALL SH3Mod_Shutdown(void) { }    /* optional */
```

Build it with VS2022 (any C compiler that makes a Windows DLL with `__cdecl` exports works):

```
cl /nologo /LD /O2 /W4 /I<path to ModApi> mymod.c /Femymod.sh3mod.dll /link /NOIMPLIB /NOEXP
```

Build for the game you play: the x86 game loads only 32-bit mods, the x64 game only 64-bit ones (a developer
prompt for x86 or for x64). The API is the same on both. Every structure that crosses the boundary has a fixed
size on each machine type, and the game checks those sizes when it is built.

## 2. Loading, order and the player's switches

At startup the game loads every `*.sh3mod.dll` next to `sh3.exe` and calls `SH3Mod_Init`. The order is
alphabetical by id, except for ids the player lists in `communitypatches.ini`:

```
[Mods]
Enabled=1            ; 0: no mod is loaded
Order=b,a            ; these first, in this order; the rest alphabetically
Disable=c            ; these are not loaded
```

Callbacks run in load order. Where mods compete (a key, an override role, a REPLACE filter) the earlier mod
wins. For a tunable or a game option, the later mod wins. Every such case is logged.

`SH3Mods.log` in the game folder records what happened, started anew on each run: each mod loaded or refused, the
events it listens to, its wrong calls (`API error <code> in <function>`), and the startup conflict report. A line
a mod writes with `Log` appears there as `[<id>] text`. `LogFile` writes to the mod's own log,
`<id>\<id>.log`. If a mod crashes the game inside a callback, the log's last line names it:
`CRASH (exception ...) while mod '<id>' was running`.

## 3. The rules

The header lists them. The ones that matter most:

* **Plain C, `__cdecl`, fixed-width types.** No C++ exceptions across the boundary, no CRT objects (FILE, heap
  memory) passed across. Strings are UTF-8 and valid only during the call: copy what you keep.
* **One thread.** Every callback runs on the game's main thread. An API call from another thread fails with
  `SH3MOD_E_THREAD`. API calls are valid in `SH3Mod_Init` and in the mod's own callbacks.
* **Sizes.** Every struct starts with its size. Set it to `sizeof` before you pass a struct in (`t.size =
  sizeof(t); api->GetTime(&t);`).
* **The table only grows.** A function newer than the version you build for may be missing in an older game:
  check it with `SH3MOD_HAS(api, Function)` before you call it.
* **Results.** `SH3MOD_OK` (0) or a negative `SH3MOD_E_*` code. A wrong call (a bad argument, a simulation change
  by a presentation mod, a call from another thread) is also logged as `API error`, up to 50 lines per mod, so
  `SH3Mods.log` shows it even when the mod ignores the result. Answers about the game's state (`E_STATE` outside
  a mission, `E_NOTFOUND`, `E_UNSUPPORTED`) are not logged.
* **Cost.** A callback runs every frame or step: keep it short and allocate nothing there. Without mods the game
  does no work for the API at all.

## 4. What a mod can do in API 0.1

The hook table has the full list, with each function's notes. Briefly:

| Area | Calls | Notes |
|---|---|---|
| Events | `OnEvent` | frames, simulation sub-steps, the 91-second mission-logic step, the 2D drawing layers, mission start / end, saves, game commands, the mod's keys, shutdown; from step 2 the simulation's weapons fired, explosions, group formations and weather changes |
| Queries | `GetTime`, `GetPlayerUnit`, `UnitFirst` / `UnitNext`, `GetUnit`, `GetContact`, `GetLockedTarget`, `GetCamera`, `GetGridName`, `GetEnvironment` (light level, sun and moon altitude, moon phase, the weather now and its targets) | read-only; the mission queries answer `SH3MOD_E_STATE` outside a mission |
| Files and settings | `GetModFolder`, `GetGameFolder`, `GetUserFolder`, `GetProfileFolder`, `ReadConfig` | `ReadConfig` reads ini-style files of the game folder, e.g. the mod's own `<id>/settings.ini` |
| Actions | `PostCommand` / `GetCommandId`, `CapTimeCompression`, `RadioMessage`, `CrewMessage`, `SetGameOption` / `GetGameOption` | a command goes through the game's own queue and context rules, as if the player gave it |
| Drawing | `DrawString`, `DrawRect`, `DrawLine`, `LoadImageFile`, `DrawImage` | only inside `SH3EV_RENDER`. In `SH3RL_2D_HUD` the coordinates are the interface layout's (pixels, y down), so the drawing scales with the HUD; `SH3RL_TOP` is the screen. Load images on first use inside the event |
| Keys | `BindKey` | `"Ctrl+Shift+F9"`, `"K"`, `"Numpad5"`, `"0x6B"`; the player rebinds in `[ModKeys] <id>.<name>=`; the press comes as `SH3EV_KEY` with the binding |
| Sound | `PlaySoundFile` | a PCM `.wav` of the game folder, at the game's master and effects volumes |
| Logs | `Log`, `LogFile` | |
| Saves | `PutSaveData` / `GetSaveData` | named byte blocks kept in `<save>.sh3mods` next to the game's save (section 6) |
| Conflicts | `OnFilter`, `ClaimOverride` / `ReleaseOverride`, `SetTunable` / `GetTunable` | no game hooks yet; the rules are in force already (section 7) |

The sample `src/mods/samples/hud_sample/hud_sample.c` uses every one of these calls.

## 5. Presentation and simulation mods

A mod is a **presentation** mod unless it sets `SH3MOD_AFFECTS_SIM` in `info->flags`. A presentation mod may read
everything, draw, play sounds, bind keys, post commands the player could give, and set game options. It may not
change what the simulation computes: a simulation filter, an override role or a simulation tunable answers
`SH3MOD_E_PRESENTATION`.

A **simulation** mod (`SH3MOD_AFFECTS_SIM`) may change the simulation, under three rules:

* **When.** Changes are made in `SH3Mod_Init`, outside a mission or in `SH3EV_MISSION_START`, and never in a
  multiplayer mission (otherwise `SH3MOD_E_STATE`). A change in the middle of a mission would not be in the save's
  replay of the mission.
* **Determinism.** The game re-runs a mission's logic when a save is loaded, and all machines of a multiplayer game
  run it in step. What a simulation mod decides must follow only from the game state (queries, the events'
  payloads) and from its own saved state. It must never depend on the wall-clock time, a random generator of its
  own, a file the player may change during play, or the network. It must decide the same thing at the same step of
  the same mission, every time.
* **Replayed logic steps.** While a save loads, the game replays its recorded history, and every mission-logic step
  since the mission started runs again: `SH3EV_LOGIC_STEP` arrives once per 91 game seconds of the patrol so far,
  in a burst during the loading screen, before `SH3EV_MISSION_START`, with `replaying = 1`. A simulation mod
  handles them exactly as it did live. A presentation mod usually skips them: `hud_sample.c` counts them and logs
  one summary line instead. (`replaying` was added to the event after the others: check `size` first, as the
  sample does.)
* **Saves.** The game records the simulation mods (id, version) in each save's `.sh3mods` file. A save loaded with
  another set of mods, other versions, or other simulation tunables shows the player one message, and the
  `SH3EV_SAVE_LOADED` payload has `SH3SAVE_MODS_DIFFER` set. The load goes on: the mod decides what to do with an
  older state (keep a version number in your save data, as `sim_sample.c` does).

The project's state dump (`[Debug] StateDump=1`) shows the result. A presentation mod, or a simulation mod that
changes nothing, must leave a dump of a test mission bit-identical to a dump without it. The in-game check
([MOD_API_INGAME_CHECK.md](MOD_API_INGAME_CHECK.md)) runs that comparison with the two samples.

## 6. Save data

`PutSaveData(key, data, size)` stores a block under a key (1..63 characters of letters, digits, `_`, `-`, `.`; at
most 1 MiB per block and 4 MiB per mod). `GetSaveData(key, buffer, bufferSize, &size)` reads one back. The blocks
belong to the running mission:

1. `SH3EV_SAVE_BEGIN` comes right before the game writes a save: put your current state now.
2. `SH3EV_SAVE_WRITTEN` comes after a successful save.
3. When a save is loaded, `GetSaveData` returns its blocks from the `SH3EV_MISSION_START` of that mission on, and
   `SH3EV_SAVE_LOADED` follows the start.
4. When the mission ends, the blocks are dropped. A new mission starts empty.

A save made without mods has no `.sh3mods` file (`SH3SAVE_NO_RECORD`); a mod then starts from its defaults. Store
plain bytes with a version field, never pointers.

## 7. Filters, overrides, tunables (the rules of step 1)

* **Filters** (`OnFilter`) let several mods adjust one value of the game. Each filter has a combine rule:
  multiply, min, max, chain, or replace (one mod only). A callback returns `SH3MOD_DEFAULT` to leave the value as
  it is. The value and context types of each hooked filter are in the hook table (structs in `sh3mod.h`); a filter
  is asked where the game computes the value, and only while some mod has it, so a mod without filters costs the
  game nothing there. A pass-through (`SH3MOD_DEFAULT`, or a factor of exactly 1) leaves the game's value bit for
  bit.
* **Override roles** (`ClaimOverride`) hand one decision of the game (the weather, an AI unit's decisions, a
  sensor check, ...) to one mod, for a scope (a side, a unit class, units, a weapon, a sensor). The first claim in
  load order wins; an overlapping claim is refused. The owner's callbacks may return `SH3MOD_DEFAULT` to leave a
  case to the game.
* **Tunables** (`SetTunable` / `GetTunable`) are named constants of the game. The player's
  `[ModTunables] <name>=<value>` in `communitypatches.ini` wins over every mod.
* **Declarations** in `SH3ModInfo`: `conflicts` (ids that must not run with this mod; the later of the two is
  refused), `after` (ids this mod must load after; a wrong order is reported with the `Order=` line that fixes it)
  and `requiresOff` (game switches, `"[Section] Key"`, that must be off). Refusals and warnings appear in the
  startup report in `SH3Mods.log` and in one message box at startup.

The hook table lists which filters and roles exist, their rules and scopes, and (as hooks are added) which ones
the game build has.

## 8. Testing a mod

* Read `SH3Mods.log` after each run. A line `API error` means a wrong call. Look up the code in the header.
* `LogFile` writes to the mod's own log, which is handy for per-step traces.
* For a simulation mod, compare state dumps (section 5) with and without the mod, and check a save and load
  round trip.
* The ModApi test in the repository (`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) shows how to drive a mod
  against the host without the game: `test_host.cpp` raises the hooks the game raises, with a fake game behind the
  queries and actions.
