# Writing a mod for the SH3 mod API (API 0.5)

This guide is for mod authors. It covers what a mod is, how the game loads it, what it may and may not do, and how
to test it. The reference is the header `src/silenthunter_root/silenthunter3/src/ModApi/sh3mod.h`, the one file a
mod needs; the generated [hook table](MOD_API_HOOKS.md) lists every event, filter, override role, tunable and API
function with its notes; the [design](MOD_API_DESIGN.md) explains the reasons. Seven sample mods, built and run by the
project's tests, are in `src/mods/samples/` ([README](../../src/mods/samples/README.md)).

API 0.1 is step 1 of the design: events, queries, actions, 2D drawing, keys, sounds, game options, save data, and
the conflict rules for filters, overrides and tunables. Step 2 adds the game's hooks of 15 filters (section 8), the
simulation's events (weapons, explosions, group formations, weather), the environment query and the hydrophone
gain; the hook table's "Hooked" column says which filters this build has. Registering a filter or an override
without a hook answers `SH3MOD_E_UNSUPPORTED`. Until API 1.0 the table may still change between minor versions.

API 0.2 is step 3 (section 9): the weather provider, 3D drawing, the rain's look, the reports' text and
`SH3EV_DEVICE_LOST`. The 0.1 table is a prefix of the 0.2 one: a mod built for 0.1 loads unchanged, and a mod that
uses a 0.2 call checks for it with `SH3MOD_HAS(api, SetWeather)` (or the call it needs) when it should also run on
an older game.

API 0.3 is step 7 (section 10): control of AI ships, shell impacts, what a unit is, UI controls, props and per-unit
data. The 0.2 table is a prefix of it, as before (`SH3MOD_HAS(api, UnitHold)`).

API 0.4 is the start of step 5 (section 11): the mod's own random numbers, rounds, the career and its data, what
the AI knows and does, and the rules for the roles still to come (`SH3MOD_HAS(api, GetRandom)`,
`SH3MOD_HAS(api, GetRound)`, `SH3MOD_HAS(api, GetCareer)`, `SH3MOD_HAS(api, GetAIState)`).

A mod declares the version it was built for (`SH3MOD_API_VERSION`). A game with the same major version loads it,
also when the game's minor version is older (the log says so): the mod then checks each newer call with
`SH3MOD_HAS` and runs without it, or returns an error from `SH3Mod_Init`. A newer event, filter or role is refused
by its registration call on an older game.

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
| Actions | `PostCommand` / `GetCommandId`, `CapTimeCompression`, `RadioMessage`, `CrewMessage`, `SetGameOption` / `GetGameOption` | a command goes through the game's own queue and context rules, as if the player gave it; the options are the four volumes and the hydrophone gain (section 8) |
| Drawing | `DrawString`, `DrawRect`, `DrawLine`, `LoadImageFile`, `DrawImage` | only inside `SH3EV_RENDER`. In `SH3RL_2D_HUD` the coordinates are the interface layout's (pixels, y down), so the drawing scales with the HUD; `SH3RL_TOP` is the screen. Load images on first use inside the event |
| Keys | `BindKey` | `"Ctrl+Shift+F9"`, `"K"`, `"Numpad5"`, `"0x6B"`; the player rebinds in `[ModKeys] <id>.<name>=`; the press comes as `SH3EV_KEY` with the binding |
| Sound | `PlaySoundFile` | a PCM `.wav` of the game folder, at the game's master and effects volumes |
| Logs | `Log`, `LogFile` | |
| Saves | `PutSaveData` / `GetSaveData` | named byte blocks kept in `<save>.sh3mods` next to the game's save (section 6) |
| Conflicts | `OnFilter`, `ClaimOverride` / `ReleaseOverride`, `SetTunable` / `GetTunable` | the rules: section 7; the hooked filters: section 8; override roles and tunables have no game hooks yet |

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
4. When the mission ends, the blocks are dropped, after `SH3EV_MISSION_END` (in it, `GetSaveData`, `GetUnitData` and
   the queries still answer). A new mission starts empty.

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
* **`requiresOff` overrides the player's setting.** Once every mod is loaded, the host turns each listed on/off
  switch of `communitypatches.ini`'s option table ([HSie], [Stiebler], [Misc], ...) off for the session, before
  the plugins read their options, and tells the player in the startup message which mod turned which switch off.
  The file is not changed, so the setting is back when the mod is removed. Not changed, with a warning: an option
  that is not an on/off switch, a `[General]` option, `[HSie] NightVisionInExe` (it only chooses where
  NightVisionFix runs; list `[HSie] NightVisionFix` to turn the fix off), a key that is not in the table (a typo
  is shown to the player too), and the `[Stability]` switches (each game file reads those itself as it loads; the
  warning asks the player to set it to 0). A mod
  reads the file with `ReadConfig`, so in `SH3Mod_Init` it still sees the player's value: a mod that lists a
  switch in `requiresOff` can count on it being off and needs no check of its own.

The hook table lists which filters and roles exist, their rules and scopes, and (as hooks are added) which ones
the game build has.

## 8. The game's filters (step 2)

Each filter below is asked where the game computes the value, only while some mod has it; the value and context
types are in the hook table, the structs and their fields in `sh3mod.h`. "Sim." filters need `SH3MOD_AFFECTS_SIM`
and the rules of section 5 (register in `SH3Mod_Init` or `SH3EV_MISSION_START`). Return `SH3MOD_DEFAULT` for every
case you leave alone: the game's own value is then used bit for bit.

| Filter | Asked | Notes |
|---|---|---|
| `SH3F_AMBIENT_LIGHT` (sim., multiply) | each simulation update, the light level (mean luminance of the ambient and sun lights) | what the AI's night rules and the air watch's darkness read; the visual sensors read the scene lights: change those with `SH3F_LIGHT_COLOR` |
| `SH3F_LIGHT_COLOR` (sim., chain) | each environment update, per light (ambient, sun, sun reflection) after the colour table set it | the lights of the 3D objects (units, the boat, the crew): the sky, the clouds and the sea take their colours from the tables (`SH3F_ENV_COLOR`) instead; the screen and the simulation see the result; a result that is not finite is dropped |
| `SH3F_MOON_PHASE` (sim., replace) | the sky's clock update and the scene start | the lunation 0..1 (wrapped); in 1.4b it picks the moon's texture only |
| `SH3F_ENV_COLOR` (sim., chain) | every read of the environment's colour table (sky, water, fog, wake, sun, lights) | the slot is in the context (`SH3EnvColorSlot`) |
| `SH3F_CREW_FOG_DISTANCE_OBJECT` / `_SEA` (sim., multiply) | each environment update, after the fog table (and H.sie's night vision) | OBJECT: the fog over objects, which the simulation's visual range follows; SEA: the fog over the water (drawing) |
| `SH3F_SENSOR_RANGE` (sim., multiply) | once per sensor and target in the player's and the AI's detection checks, and in the "Enemy is pinging us!" test | replaces the sensor's maximum range in the range test and the detection chance's range terms |
| `SH3F_CRASH_DIVE_DEPTH` (sim., min) | the crash dive order (and the dive alarm's check of it) | keel depth in metres; the context has the sea floor's depth |
| `SH3F_GROUP_SPACING` (sim., multiply) | when a group arranges its formation (mission and save loading, campaign traffic) | whole metres, 1 to 100000 |
| `SH3F_GROUP_SLOT` (sim., chain) | once per unit the formation places | the offset from the leader before the formation turns to the leader's heading; `SH3EV_GROUP_ARRANGED` follows with every final position |
| `SH3F_WEATHER_TRANSITION` (sim., chain) | once per weather period on the machine that runs the weather, after the game's step and the native weather options | a changed result keeps the game's rules (rain only under rain clouds, the fog in the cloud type's range); `SH3EV_WEATHER_CHANGED` follows |
| `SH3F_LIGHTNING` (sim., chain) | each environment update, after the game's storm rule | 1 on, 0 off |
| `SH3F_ENV_PROFILE` (sim., replace) | when a scene loads (a new mission, a save, the museum) | the sea type whose sea and sky colour tables load (`Data/Env/Env.cfg` `[EnvColors]` / `[SkyColors]` `SeaTypeNN`, sparse: GWX and OneAlex have 00, 80 and 150); a type without both files is refused (logged) and the game's kept; takes effect at the next load |
| `SH3F_CLOUD_TEXTURE` (presentation, chain) | when the clouds load their textures (once per mission), and (0.13) at the end of each weather transition for the two types not shown (`reason` 1) | the file (at most 127 characters); a changed file is cached under its own name |
| `SH3F_AMBIENT_VOLUME` (presentation, multiply) | when the game sets an ambient loop's level, and each update while it stands | the loop, where the player listens, the camera height and the boat's depth are in the context |

Events of step 2: `SH3EV_WEAPON_FIRED` (racks, K-guns, hedgehogs, guns, torpedo tubes, bombs; also an order with
nothing left), `SH3EV_EXPLOSION` (depth charges, bombs, shells, torpedoes), `SH3EV_GROUP_ARRANGED`,
`SH3EV_WEATHER_CHANGED` (also when the weather comes from the multiplayer host or a loading save: `received`).

`SH3OPT_VOLUME_HYDROPHONE` (`SetGameOption`, 80..100): the hydrophone's gain. The game starts each patrol at 90; a
value a mod set is used instead for the rest of the run, and may be set before a mission.

The project's own test runs every hooked function of the game in an emulator twice, without the API's host and
with a host whose handlers pass every value through, and requires the same result
(`src/tests/ModApi/run_passthrough.py`).

The sample `filter_demo` (`src/mods/samples/filter_demo`) registers any of these filters with a change you can see
(the boat lit red, magenta fog, a 30 m crash dive, a storm at the next weather change, ...), chosen in its `settings.ini`;
its source is a short example of each filter's value and context.

## 9. Step 3 (API 0.2): the weather provider, 3D drawing, the rain and the reports

### The weather provider

A simulation mod may own the weather: `ClaimOverride(SH3OV_WEATHER, 0, &provider, sizeof(provider))` in
`SH3Mod_Init`, with an `SH3WeatherProvider` that stays valid until the claim ends (one owner; a second claim is
refused and logged). The provider's callbacks fill an `SH3WeatherState`, which the host first fills with the
environment's values; `mask` says which fields apply (`SH3WS_*`). They return `SH3MOD_OK` to apply the masked
fields, `SH3MOD_DEFAULT` to change nothing.

* `Init`: once per mission, at the environment's first update (before `SH3EV_ENV_INIT`). `ctx->game` is the start
  weather, the mission's or, with `ctx->load`, the save's. What it returns is there at once, not faded in.
* `Update`: at every environment update (once per frame). The game's own weather step still runs on its period, so
  the game's random numbers are drawn as without the mod; `ctx->gameStep` says it ran in this frame and `ctx->game`
  holds its result. The provider's last state is applied again after every step, so the game's targets never show.
* `Release`: the claim ended.
* `SetWeather(&state)` applies a state at the next update from anywhere in the mod (after a key, say).

The game's rules still hold: rain only under rain clouds, the fog in the cloud type's range and 3 while it rains,
the target wind capped at 6 m/s near a harbour, the wind now within the season's limits (a provider may set its own
limits: `SH3WS_WIND_LIMITS`). A target equal to the environment's changes nothing, so a provider that returns
`ctx->game` leaves the game exactly as it is. `SH3WS_WAVES` sets the four wave sets (the sea's look by wind), read
from `Data/Env` at each scene load: set them again in `Init`. The sets must be usable by the sea (every value
finite, the wind speeds strictly rising, the first set's `scale[0]` above 0, the harmonics 0..32); else they are
ignored (`SetWeather`: `SH3MOD_E_INVALID`). `SH3WS_REPORT` gives the temperatures and pressure
the reports show. While a provider owns the weather `SH3F_WEATHER_TRANSITION` is not asked; `SH3EV_WEATHER_CHANGED`
comes when its state changes the targets. No provider in a multiplayer mission.

`weather_sample` (`src/mods/samples/weather_sample`) is a provider in four modes: the game's weather passed through
(a state dump with it is bit-identical to one without it), a calm, a storm and (API 0.5, section 12) a drizzle: a
light rain under a light fog.

### 3D drawing

Two render layers come wherever the game draws its 3D scene: `SH3RL_3D_WORLD` right after the scene's objects, the
sea and the transparent ones, with the scene's camera, depth buffer and fog; `SH3RL_3D_OVERLAY` once after the
scene and its screen effects, over everything, before the interface. With the camera at the water line
`SH3RL_3D_WORLD` comes twice, under and above the water (`SH3EvRender.underwater`).

`Draw3DLines`, `Draw3DQuads` and `Draw3DSprites` take an origin in map coordinates (double: x east, y up, z north,
as `GetCamera` and `GetUnit` give them) and points in metres from it (float), so a batch around the camera or a unit
keeps its precision anywhere on the map. Lines: two vertices a line; quads: four vertices round each, plain or with
an image of `LoadImageFile`; sprites: squares facing the camera. Colours are 0xRRGGBBAA. Flags: `SH3D3_FOG` (faded by
the scene's fog), `SH3D3_NO_DEPTH_TEST` (drawn over nearer things), `SH3D3_DEPTH_WRITE`, `SH3D3_ADDITIVE`. At most
`SH3_DRAW3D_MAX` vertices or sprites a call. The calls answer `SH3MOD_E_STATE` outside the 3D layers.

`SH3EV_DEVICE_LOST` comes when the graphics device is lost (Alt+Tab in full screen), `SH3EV_DEVICE_RESET` (step 1)
when it is back: a mod that animates or caches what it draws may pause in between.

### The rain and the reports (presentation filters)

* `SH3F_PRECIP_RENDER` (chain): once per frame the rain is drawn. The value `SH3PrecipRender` switches the game's
  streaks off for the frame (a mod drawing its own rain or snow in `SH3RL_3D_WORLD`), sets their colours at the
  lower and upper end, and scales their length. The context has the intensity, the number of streaks and the wind.
  The drops keep moving as without the mod, the drawing off included.
* `SH3F_REPORT_TEXT` (chain): the text of the watch officer's weather report, the patrol report the player sends,
  and the crew's contact report, before it is shown (`char[4096]`, lines separated by `\n`). The context has the
  report's kind and the game's values behind the text (the weather's fog, cloud and rain indices and the wind; torpedoes and
  tonnage; the contact's type, aspect and bearing). The result is cut to the game's buffer (`maxLength`).

`world_sample` (`src/mods/samples/world_sample`) draws a mast over every ship in `SH3RL_3D_WORLD`, turns the rain
into snow and adds a line to each report.

## 10. Step 7 (API 0.3): AI units, impacts, UI controls, props, unit data

### Controlling an AI ship

A simulation mod (`SH3MOD_AFFECTS_SIM`) can take over parts of an AI surface ship (a warship or a merchant; not the
player, not a human player's unit, not a submarine, an aircraft or a land unit: `SH3MOD_E_UNSUPPORTED`):

* `UnitHold(unit, throttle, rudder)`: the ship keeps that throttle and rudder (-1..1), over the game's steering, its
  torpedo evasion and its collision avoidance. Throttle 0, rudder 0 stops it.
* `UnitWeaponsHold(unit, 1)`: the ship shares no contacts, opens no fire and drops its target (guns already firing
  finish their rounds).
* `UnitOrder(unit, x, z, knots, radius)`: the ship steers to a map point at that speed, as the game steers to a
  waypoint; its torpedo evasion and collision avoidance still act. Within the radius (at least 50 m) the order ends.
* `GroupSetLeader(unit)`: the ship leads its group; the group re-forms on it (as when a leader leaves its formation).
  The lead of a group belongs to the first mod that changed it: another mod's `GroupSetLeader` on any ship of that
  group answers `SH3MOD_E_REFUSED`. Releasing the leader control gives the lead back to the previous leader.
* `UnitRelease(unit, flags)` ends controls (0: all); `GetUnitControl` tells any mod who controls a unit and how.

The first mod that controls a unit owns it: another mod's control answers `SH3MOD_E_REFUSED` (logged) until the
owner releases it. A control on a unit that is not in the 3D scene waits until it is. The game ends controls itself
when an order arrives, the unit sinks or it leaves the mission, and tells the owner (`SH3EV_UNIT_CONTROL_ENDED`,
with the reason). The host keeps the controls in the save (`<save>.sh3mods`) and gives them back at load, before
the simulation runs, so a stopped ship stays stopped. Actions answer `SH3MOD_E_STATE` outside a mission, while a
save's history replays, and in multiplayer.

### Impacts and unit details

* `SH3EV_SHELL_IMPACT`: a shell or a bomb entered the water or hit something, with where, who fired it, the unit hit
  and that hull's damage (0..1) before and after the hit (the damage is dealt at once). A hit also raises
  `SH3EV_EXPLOSION`, before it.
* `GetUnitDetails(unit)`: the category (merchant, warship, submarine, aircraft, land), the group's size, and from
  the class data the tonnage, top speed, length and beam; in the 3D scene also the hull's hit points and damage, an
  AI ship's guns and flooding. `GroupMember(unit, i)` walks a group, the leader first.

### UI controls

A mod adds buttons and check boxes to the game's pages in the menu ini (`data/Menu/menu_1024_768.ini` and the other
resolutions) with item ids of its own and registers them with `RegisterUiControl(id)`; their clicks come to that
mod only as `SH3EV_UI` (a click, or a check box's new state). The first mod that registers an id keeps it. A game
control's id can be registered too: the game still does what the control does, and the mod is told after.
`SetUiControl(id, flags, text)` sets the control's whole look: shown and enabled (0), `SH3UIF_HIDDEN` (not drawn,
no clicks), `SH3UIF_DISABLED` (drawn, no clicks, no hot key), `SH3UIF_CHECKED` (a check box), and its text unless
`text` is 0. With `SH3UIF_TEXT_ONLY` only the text changes.

### Props and unit data

* `SpawnProp(model, unit, offset, heading)` puts a model of the game's object library (an object name of
  `data/Library`) on a unit in the 3D scene: drawn with it, moving and rolling with it. Only the model's geometry
  is copied, never its controllers, so a prop changes nothing in the simulation and any mod may use props. A prop
  goes with its unit, at the mission's end or by `RemoveProp`, and is not saved: put it back after a load.
* `SetUnitData(unit, key, bytes, size)` keeps a mod's named bytes with a unit (at most 4096 bytes a value, 256 KiB a
  mod), saved with the game like the save data and dropped when the unit leaves the mission; `GetUnitData` reads
  them back, after a load too.

`prize_sample` (`src/mods/samples/prize_sample`) stops the nearest ship and holds its fire (Ctrl+Shift+1), sails it
to a point ahead of the boat (Ctrl+Shift+2), makes it its group's leader (Ctrl+Shift+3) and releases it
(Ctrl+Shift+4); it logs the hits, marks its ship in its unit data, finds it again after a load, and can put a
library model on its deck and take clicks from a UI control (`prize_sample\settings.ini`).

## 11. Step 5A (API 0.4): random numbers, rounds, the career, the AI, the game draws first

* `GetRandom(stream)` gives 32 random bits from one of the mod's own streams (any number; the streams do not
  affect each other or another mod's). Each mission seeds them from the game's random state at its start, without
  drawing from it, and the mod's id. A save keeps the streams and a load gives them back, so a simulation mod that
  takes its random numbers only from here plays the same after a load, on x86 and on x64 alike. Call it from your
  callbacks (it gives 0 elsewhere).
* The game draws first: where a role takes over a decision that draws the game's random numbers, the game's own
  code still runs and draws, and the callback gets its result in the context. Your answer replaces the result,
  not the draws, so the rest of the game sees the random sequence it would see without your mod. Never draw the
  game's random numbers for your own decisions; use `GetRandom`.
* `SH3MOD_SUPPRESS` is a third answer a callback may give where its hook says so: drop this one (a message, a
  strike). Elsewhere it counts as `SH3MOD_DEFAULT`.
* Rounds: a torpedo, depth charge, bomb or hedgehog bomb on its way has a handle (`SH3Round`).
  `SH3EV_ROUND_LAUNCHED` reports each one as it leaves its weapon, with its kind, owner and position.
  `SH3EvWeaponFired.round` names the torpedo or bomb that an order set off.
  `GetRound` answers while the round exists. `SetRoundData` / `GetRoundData` keep a mod's bytes on a round until
  it explodes, sinks or the mission ends. Round data is not saved: a loaded save starts with no rounds known.
* The career: in a career patrol `GetCareer` names the captain, the boat (its name, number, class and type), the
  flotilla and the home base (their ids and names in the game's language), the rank, the renown, the patrol's
  number and the career's folder. `PutCareerData` / `GetCareerData` keep a mod's bytes with the career (keys as
  the save data's; at most 64 KiB a value and 1 MiB a mod) in `Careers.sh3mods` in the career's folder. The host
  reads that file when a patrol starts and writes it when the patrol ends or the game closes. Loading a save does not
  take career data back, so keep what must follow the saves in the save data. Deleting the career in the game
  deletes the file too, but deleting a patrol from the career's list does not roll the data back: key your values by
  patrol number if that matters. The data of mods that are not loaded stays in the file. Outside a career patrol
  these calls return `SH3MOD_E_STATE`.
* The AI: a unit in the 3D scene has an AI commander. `GetAIContact(unit, i, &c)` reads its contacts one by one:
  - which unit each contact is and which sensors detected it in the last scan (`SH3AIC_*`);
  - the contact level and the seconds since the last detection;
  - the detection rate per sensor type (lookout, radar, hydrophone, sonar);
  - where the unit believes the contact is, and its range and speed.

  `GetAIState(unit, &s)` gives the unit's kind and crew skill and the number of contacts it holds. For a ship it
  also gives the target it chose, its current order and how many are queued, the hunt group it leads or follows
  with the time that group has left, its damage, flooding and torpedo evasion, and its guns, depth charges and
  hedgehog salvos. A unit without a commander (not in the 3D scene, or a wreck the AI has left) answers
  `SH3MOD_E_UNSUPPORTED`. The contacts change with every scan, so read them within one callback.
* Roles can be claimed per side, class or unit, and the host keeps the owner of each unit until a claim changes.
  The roles with such scopes arrive with the following steps (the hook table lists the roles and their scopes).

`probe_sample` (`src/mods/samples/probe_sample`) logs these calls without changing anything: the career and a count
in its career data at each career mission start, its random numbers at each start and after a load, every round
launched, and by Ctrl+Shift+5 what the nearest AI ship's AI holds.

## 12. Step 5B (API 0.5): what a weather mod needs beyond the weather

### Fog in rain and the rain's intensity

* The game keeps the fog at 3 while it rains, and at 1 or more under rain clouds. A weather provider that sets
  `SH3WS_FOG_IN_RAIN` together with `SH3WS_FOG` gets its fog as given, 0 to 3, under rain clouds and in rain. The
  flag goes with the fog: a later state with `SH3WS_FOG` and without the flag returns to the game's rule, and so
  does the end of the claim or a new mission. After a load, return it again from `Init`.
* The rest of the game reads that lower fog too. Aircraft fly in rain at fog 0 or 1 (the mission's air patrols stay
  down above fog 1), and the community patches' fog readers (the wolfpack sensor, the fog warnings, the weather
  meter) see it.
* `SH3WS_PRECIP_INTENSITY` with `precipIntensity` (0..1) sets the rain's target intensity; the rain fades towards
  it as it does towards the game's 0, 0.5 and 1. The precipitation level follows (0 at 0, 1 below 0.75, else 2),
  because the reports, the fog rule and the saves use the level. It needs rain clouds. It wins over
  `SH3WS_PRECIPITATION` in the same state, and a later state with `SH3WS_PRECIPITATION` alone ends it.
  `SH3WeatherCtx.gamePrecipIntensity` gives the game's target intensity. `SetWeather` still takes the smaller
  struct of a mod built for 0.2 to 0.4.
* `SH3PrecipRender.kind`: `SH3PK_SNOW` draws each drop as a flake (a tenth of a streak, in the head colour),
  `SH3PK_OFF` draws none. The drops still fall as the rain's: their motion draws the game's random numbers, which a
  presentation filter must not change. For a different fall, draw your own with the 3D drawing calls.

### The sea

* `SeaHeight(x, z, flags, &h)` gives the sea's height in metres above its mean level at a map position, from the
  game's wave mesh of this frame. With `SH3SEA_BILINEAR` it interpolates between the four vertices around, as the
  game's floating objects do; without it, it takes the nearest vertex, as the sensors and the torpedoes do.
* `GetSeaPatch(&p)` copies the whole mesh: 65 x 65 heights in metres, one period of the waves (`periodX`,
  `periodZ`), centred at `originX`, `originZ`. The patch repeats everywhere and moves with the game's floating
  origin, so read the origin with the heights.
* Both use the sea's own scale. While the game draws the scene it stretches the drawn sea by the periscope's zoom;
  the queries take that out, so a 3D layer gets the same heights as a frame event.
* `SH3F_WAVE_PARAMS` (a simulation filter) gets the sea's parameters each time the environment sets them from its
  four wave sets: while the wind changes, when a provider sets the wind or the wave sets, and at a scene's load. Its
  context names the two sets and the blend. The sensors and the torpedoes read the waves, so it changes the game.

### The optics

* `GetOptics(&o)` (in a mission) says what the player looks through: the camera type (`SH3CAM_*`, the game's 28),
  whether the game drew the 3D scene in the last frame (not on the maps and the other full-screen pages), the
  camera's zoom, the eye's height above the wave under it, and for the attack and observation periscopes and the
  snorkel how far each is raised (-1 when the boat has none) and how high its head stands above the water. It also
  gives the lens effect drawn in the last frame and its amount.
* `SH3EV_VIEW_CHANGED` comes when the camera type or the scene's showing changes; `SH3EV_MAST_MOVED` when a mast
  starts or stops moving and when its head comes out of the water or goes under. The host polls both once per
  frame, so they come at most a frame late; the first poll of a mission sets the starting point and raises nothing.
* `SH3F_GAME_LENS_EFFECT` (presentation) gets the game's lens effect of each drawn frame (the drops after the lens
  breaks the surface, the blur of diving under, the glare) with the camera type, and may change or remove it. The
  result is drawn in that frame only: the game's own effect timers go on as they would.

### The sky

* `SH3Environment` (0.5) adds the sun's and the moon's compass bearings and their directions (x east, y up, z north).
  The sun's direction is the drawn sun's, which the sun light comes from; at night the game holds it at its lowest
  underwater angle, while `sunAltitude` goes on down.
* `SH3F_STARS` (presentation) gets the stars' brightness: 1 minus the sun's light, which scales their size. 0 draws
  none, up to 4 draws them larger. By day the game draws no stars; a value above 0 then draws them, twinkling from the
  host's own random numbers, so the game's are not touched.
* `SH3F_CLOUD_LIGHT` (presentation) gets the light the clouds are drawn with each time they are drawn, in the scene
  and in the water's reflection: the direction (the sun light's), its colour, the colour added and its factor. Turn
  it towards the moon and give it the moon's colour to light the clouds at night. Only that drawing changes.
* `SH3F_SUN_VISIBILITY` (presentation) decides once per drawn frame whether the sun's disc is drawn and how strong its
  glare is, with the camera type and zoom in its context: a mod can hide the sun in the periscope under overcast.
  Without the disc the glare fades out as when something hides the sun.

### Lightning

* `SH3F_LIGHTNING` (step 2) turns the lightning on or off. While it is on, `SH3F_LIGHTNING_STRIKE` (presentation) gets
  each strike after the game has drawn its random numbers for it: the distance in metres from the player, the compass
  bearing, the height, the effect (an index into the Flash controller's list) and whether the game places it (it
  drops 70% of those outside the view). A mod can move it, change its effect, drop it, or place one the game dropped.
* `SH3EV_LIGHTNING` comes once a strike is placed, with where it is and whether it is in view: a thunder sound can
  follow its distance (about 343 m a second).
* The times and distances are tunables: `Lightning.MinTime`, `Lightning.MaxTime` (seconds), `Lightning.MinDistance`,
  `Lightning.MaxDistance`, `Lightning.Height` (metres). Nobody set: the scene file's own values. They are simulation
  tunables, because they change how often the game draws its random numbers; a storm that comes closer is a mod
  setting the distances as it goes.
* A tunable nobody set now gives the game the value its own code or file has; `GetTunable` still answers the
  table's default for it.

### The samples

`sky_sample` (`src/mods/samples/sky_sample`) shows this section's calls: Ctrl+Shift+6 logs what the player looks
through, the sea under the camera and the sun's and moon's bearings; Ctrl+Shift+7 turns on a sky demo (larger stars,
moonlit clouds, no sun in the optics under rain clouds, no drops on the lens); it logs the view changes, the masts
and the lightning strikes. `weather_sample`'s `drizzle` mode sets the rain's intensity and fog in rain. A provider
that gives back the environment's own values (any field) changes nothing, the wind included.

## 13. Step 5D (API 0.6): sensors

### The sensor model

`ClaimOverride(SH3OV_SENSOR, scope, provider, sizeof(SH3SensorProvider))` hands a sensor kind's detection checks to
a mod. The scope takes a sensor kind (`SH3SCOPE_SENSOR`, an `SH3SK_...` value), a side and a unit class, and the
units: "the hydrophones of side 2" is one claim, "every sonar" another. Overlapping claims are refused. It is a
simulation role: claim it in `SH3Mod_Init` or between missions.

* `Check(user, check, result)` runs once per check, after the game's: an AI unit's scan of a target (about once a
  second per pair, `player` 0) and each of the player's sensor checks (`player` 1). `check` holds the observer and
  the target (unit handles), the distance (metres), the bearing from the observer's bow (0..360) and the elevation
  (degrees), the sensor's range, the time step (`dt`, seconds), whether this sensor had the target the last time
  (`held`), and the game's own answer: `gameRate` (AI: the detection rate per second; the player: the chance per
  second) and `gameDetected`. `result` starts as the game's answer.
* Return `SH3MOD_OK` with `result->detected` (0 or 1) and, for the AI, `result->rate` (finite, 0 or more; a rate
  that is not a number keeps the game's) to put your answer in the game's place; `SH3MOD_DEFAULT` keeps the game's.
  Your answer goes where the game's goes: the AI's contact flags and rates (so its alarm level, its escorts and
  the "they are pinging us" state follow), and the player's contacts.
* The game drops a check before the roll when the target is out of the sensor's range, arcs or depth band, or
  (AI) shows too little. With `SH3SP_ASK_REJECTED` in `flags` those checks come to `Check` as well, with
  `gate` `SH3SG_REJECTED`, `gameDetected` 0 and the sensor's own range (not filtered by `SH3F_SENSOR_RANGE`); a
  detected answer counts. A sonar model whose ranges differ from the game's needs this.
* Only what you change is written back: a provider that gives the game's answer back changes nothing.
* `Release(user)` runs when the claim ends.

### A unit's sensors (API 0.7)

* `GetSensor(unit, index, &info)` lists a unit's sensors, from index 0 until `SH3MOD_E_NOTFOUND`. The player's
  boat gives the crew's sensors: kind, slot, whether the station is on and the sensor usable where it is now, its
  ranges, the target height window, its own height and the heights it works between (a periscope's, a mast's), the
  crew's efficiency, its damage, and a revolving sensor's sweep. An AI unit gives its lookout, radar, hydrophone and
  sonar: on, ranges, height window, its arcs (degrees off the bow, and from straight up as its file has them) and its
  sensitivity. A unit with no AI commander (a wreck) answers `SH3MOD_E_UNSUPPORTED`.
* `SH3F_SENSOR_AVAILABLE` (simulation, `sh3i32` 1 or 0) decides whether a sensor can be used now. For the player's
  boat it is asked once a frame per sensor with the game's answer (an air sensor out of the water, the hydrophone and
  sonar in it, inside its height window; the crew, the damage and the switch still apply after it): return 0 to make
  the hydrophone deaf above some speed, say (`GetUnit` gives the speed). A deaf hydrophone also goes quiet for the
  player. For an AI unit it is asked in each detection check with whether the sensor is switched on; you may also
  turn on a sensor the game has off. The context names the kind, the side (`player`), the unit and the slot (as
  `GetSensor`'s), and for the player the sensor's height and whether it is above the waves.

### Sonar pings and contact reports (API 0.7)

* `SH3F_SONAR_PING` (presentation, `SH3SonarPing`) is asked each time the escort the player hears pings: its volume
  (0..100), the seconds to its next ping, and whether it is heard. The context gives the escort, its distance and its
  sonar's range, and where the player listens (3 inside the boat, 4 on the hydrophone). The game plays pings only
  inside the boat and on the hydrophone; you can silence one, not add one.
* `SH3F_CONTACT_REPORT` (simulation, `SH3ContactReport`) is asked where the crew gives a contact's bearing (from the
  bow) and range: the report of a new contact in the message log (`SH3CR_NEW_CONTACT`), the watch officer's report on
  your order (`SH3CR_WATCH_REPORT`), and the TDC's observation of the target (`SH3CR_TDC`, which also has the angle
  on the bow and the speed when the game sets them; these aim the torpedoes). The game's values are the true ones;
  give them an error to make the crew's estimates human. Only the fields named in the context's `fields` count.

### Torpedo failures, hits and reload times (API 0.7)

* `SH3F_TORPEDO_FAILURE` (simulation, `SH3TorpedoPistol`) is asked once as a torpedo starts its run: its arming
  distance, the dud table (by the cosine of the impact angle), the magnetic pistol's premature rate, and whether
  the magnetic pistol is on. The game's values come from the type and the date, a quarter of the chances with the
  realism option "dud torpedoes" off. A per-month failure table is a few lines: `GetTime` gives the date.
* `SH3EV_TORPEDO_HIT` comes when a torpedo detonates (`SH3TC_CONTACT` on a hull, `SH3TC_MAGNETIC` under a keel or a
  premature) with the struck unit's damage before and after, and when it strikes a hull and fails (`SH3TH_DUD`, or
  `SH3TH_UNARMED` before its arming distance) with the impact's cosine.
* `SH3F_RELOAD_TIME` (simulation, float seconds at a crew factor of 1) is asked each frame a tube is loaded or a
  torpedo is moved in from the outside store on your boat, and once as a gun, K-gun or hedgehog of any unit starts a
  reload. The crew factor (in the context) still divides it.

### Weapon guidance (API 0.7)

`ClaimOverride(SH3OV_WEAPON_GUIDANCE, scope, provider, sizeof(SH3GuidanceProvider))` hands a weapon's running and
fusing to a mod. The scope takes the weapon (`SH3WK_TORPEDO`; `SH3WK_DEPTH_CHARGE_RACK` for every depth charge, a
rack's, a K-gun's or a hedgehog's; `SH3WK_BOMB`; `SH3WK_GUN` for shells), the firing unit's side and its units. It is
a simulation role: claim it in `SH3Mod_Init` or between missions.

* `Launch(user, state, order)` runs once as a round starts. For a torpedo the order holds the course (compass
  degrees), the running depth, the speed and the turn rate; for a depth charge or bomb its detonation depth (with
  the game's random error already in it); for a shell its time fuse distance.
* `Steer(user, state, order)` runs for a torpedo every 0.05 s, after the game's own steering (the FaT and LuT
  patterns, the acoustic homing). The state gives its position, heading, pitch, speed, the distance run and its
  range. A changed course stands until the game's steering changes it again, so a mod that steers a pattern torpedo
  keeps answering. A speed of 0 stops the engine (the torpedo sinks).
* `Fuse(user, fuse, detonate)` decides whether a round goes off: a torpedo when it touches a hull (`SH3FC_CONTACT`
  after the game's dud roll, `SH3FC_UNARMED` before its arming distance) and on each step its magnetic pistol is
  armed (`SH3FC_MAGNETIC`, with the signal under it); a depth charge or bomb on each step it falls
  (`SH3FC_FALLING`, with the metres left to its depth). `*detonate` starts as the game's answer.
* Each callback returns `SH3MOD_OK` to apply what it changed or `SH3MOD_DEFAULT` to keep the game's; the game's random
  numbers are drawn either way. Any callback may be 0.

### Air strikes (API 0.7)

The server runs the game's air strikes in the mission logic step. `sh3mod.h` explains the model above
`SH3AirOddsSite`: two odds levels, the air sessions, one roll per air base and enemy target.

* `SH3F_AIRSTRIKE_ODDS` (float) changes the odds where the game sets them: a level after a session's decay
  (`SH3AO_DECAY`), when the player's boat is detected (`SH3AO_DETECTED`), sends a radio message (`SH3AO_RADIO`) or a
  contact report (`SH3AO_REPORT`), and each base and target's chance in a session (`SH3AO_PAIR`).
* `SH3F_AIRSTRIKE_SIZE` (sh3i32) changes the number of aircraft of a strike the game rolled (1..64).
* `SH3EV_AIRSTRIKE` reports every strike as its aircraft are created, whether the game rolled it, the role's owner
  made or changed it, or a mod spawned it.
* `ClaimOverride(SH3OV_AIRSTRIKE, 0, provider, sizeof(SH3AirStrikeProvider))` hands the decisions to a mod: `Session`
  each logic step (whether a session runs) and `Pair` for each base and target in a session (whether a strike, which
  squadron, how many aircraft), each with the game's answer first.
* `SpawnAirStrike(base, squadron, planes, target)` sends a strike of the base's squadron (an index into its air group
  now) at any unit. It is queued and made at the next logic step, built exactly like the game's; its seed comes
  from the mod's own random stream `SH3_STREAM_AIRSTRIKE`. A simulation mod only, and not in a multiplayer mission
  or while a save's history is replayed (as the other changes of the simulation).
* Tunables: `AirStrike.FogLimit` (1), `AirStrike.TargetRadius` (10 km), `AirStrike.SubGroupRadius` (50 km),
  `AirStrike.StartDistance` (41 km).

### The combat sample

`src/mods/samples/combat_sample` (a simulation mod) has one small model for each role of this part. Its sonar
(`SH3OV_SENSOR` for `SH3SK_SONAR`) lets an escort find a new target only as an echo of its own ping comes back (a
ping every 10 s, the round trip at 1500 m/s); a target it holds stays as the game decides. Its torpedo guidance
stores the launch course in the round's data (`SetRoundData`) and steers a pattern in `Steer`, when the player has
turned the pattern on (**Ctrl+Shift+F**, kept in the save). Its air cover decides each base and target with the
game's own roll (`SH3AirPair.roll`) against the chance scaled by the date. All three are claimed in `SH3Mod_Init`
and decide only from the game's state, the round data and the saved state.

### The AI ships' decisions (API 0.8)

`ClaimOverride(SH3OV_UNIT_AI, scope, provider, sizeof(SH3UnitAIProvider))` hands an AI ship's decisions to a mod;
the scope takes the ship's side, class and units. It is a simulation role: claim it in `SH3Mod_Init` or between
missions.

* `Think(user, think)` runs once per contact scan of each ship in the scope (about once a second), before the ship
  chooses its target. It gives the ship, its kind, its contact count and its target; `GetAIState` and
  `GetAIContact` give the rest.
* `Decide(user, decide, choice)` runs at the decision points the provider names in `flags` (`SH3AD_BIT(kind)`),
  with the game's choice in the context and in `*choice`: the target after a scan (`SH3AD_TARGET`: one of the
  ship's contacts, or none), leaving the formation at the first damage (`SH3AD_LEAVE_FORMATION`), and stopping to
  leave the fight once damaged (`SH3AD_RETIRE`, each damage check). `SH3MOD_OK` applies the owner's choice.

The other decision points:

| Decision | When | `choice` |
|---|---|---|
| `SH3AD_ESCORT_TASK` | a formation's leader has a new submarine contact and free escorts | the task, `SH3AT_*`: none, hunt (up to 3 ships), hunt with one ship listening, search an unconfirmed contact, the night sweep ahead of the convoy. A task the game found no escorts for keeps the game's |
| `SH3AD_GIVE_UP` | each frame, for each hunting group the ship leads that still runs (the game's choice is 1 when it drops it now: one member left, its contact confirmed, a night search's contact above level 2 or daylight); a group whose time ran out ends without asking | 1 drop the group, 0 keep it hunting |
| `SH3AD_ASW_RELEASE` | every frame of an attack run's release window, over the contact | 1 the depth charges, side throwers and the ahead-thrower may go (each still on the game's roll), 0 hold them |
| `SH3AD_GUN_FIRE` | a round from an unseen attacker hit near the ship | 1 a star shell over its estimated position at once (the game: at night), 0 not |
| `SH3AD_STAR_SHELL` | at night, when a hunting ship would fire a star shell towards its group's contact | 0 holds it |
| `SH3AD_AIR_ATTACK` | every frame of an aircraft with a target and bombs | 1 attack, 0 fly the waypoints this frame |
| `SH3AD_BOMB_RELEASE` | an aircraft at its release point, when it would release | 0 holds the bombs |

`gameTarget` names the unit a decision concerns (the contact, the attacker, the aircraft's target), or
`SH3_NO_UNIT` for a contact the game has no unit for. The game's rolls that lead to a decision are drawn either
way, so a provider that answers the game's choice changes nothing. The decisions asked every frame (`ASW_RELEASE`,
`AIR_ATTACK`) only run while a ship or an aircraft is in the middle of an attack; keep `Decide` short.

### The AI actions (API 0.8)

One-shot commands an AI unit carries out at its next simulation step, with its own weapons as its AI would use them
(their stocks, reloads and damage still count). They follow the rules of the unit controls (a simulation mod, in a
mission, not multiplayer, not a unit another mod controls). `SH3MOD_OK` means the command is queued; a weapon that
cannot fire then (a rack still dropping, an empty thrower) does nothing. A unit that is not in the 3D scene does
not take its commands; they are dropped after a few frames (the log says so).

| Function | What the unit does |
|---|---|
| `UnitSetTarget(unit, target)` | its target is now its contact of `target` (unchanged when it has none); its next contact scan, about a second later, chooses again: hold a target with `SH3AD_TARGET` |
| `UnitDropCharges(unit, depth)` | every depth-charge rack drops one charge set to `depth` metres (at most the ship's deepest setting) |
| `UnitThrowCharges(unit, depth, range)` | every side thrower throws one, at its range table entry nearest `range` metres |
| `UnitFireHedgehog(unit)` | the ahead-thrower fires a salvo |
| `UnitStarShell(unit, x, z)` | a gun that bears and has star shells fires one over the map point |
| `UnitLeaveFormation(unit)` | it leaves its formation and drops its orders and groups, as at its first damage |
| `UnitReleaseBombs(unit, count)` | an aircraft releases `count` bombs (0: all), a quarter second apart |

The ship functions refuse an aircraft and `UnitReleaseBombs` refuses a ship (`SH3MOD_E_UNSUPPORTED`).

### The AI's orders (API 0.8)

An AI ship steers by its own order list, one order after another, and falls back to its waypoints or its formation
station when the list is empty. The game writes these orders itself when it sends escorts after a contact.
`UnitOrders(unit, orders, count, flags)` writes up to 16 `SH3AIOrderEntry`s into that list, queued like the actions
above. They replace the list, or follow it with `SH3AO_APPEND`. Replacing with no orders clears the list.

| `SH3AIOrderEntry.kind` | The ship |
|---|---|
| `SH3AO_GO` | steers to `x, z` at `speed` knots until within `value` metres (at least 50); `side` 0 turns by the bearing, otherwise the rudder is held hard over to `side`'s sign |
| `SH3AO_STAR_SHELL` | fires a star shell over `x, z`, then takes the next order |
| `SH3AO_ATTACK_RUN` | runs at its target with racks, K-guns and the Hedgehog; `value` -1..1 (0 straight in, otherwise it weaves). Only in a group (`GroupTask`) |
| `SH3AO_STATION` | holds station on its target and listens for `value` seconds |
| `SH3AO_ZIGZAG` | a leg at `speed` knots, the rudder starting at `side` and easing to amidships over `value` seconds |
| `SH3AO_FOLLOW` | keeps its formation station on the guide of the group it follows |

An order that needs what the ship does not have when it comes up (a target, a group) is dropped then, as the game
drops its own. A mod's `UnitOrder` or `UnitHold` steers over the list.

`GroupTask(unit, contact, task)` forms a group of escorts for a task (`SH3AT_HUNT` to `SH3AT_NIGHT_SEARCH`) on a
submarine the ship has as a contact. The game does this itself at a contact report. It picks the escorts the task
can take and gives them their orders. Nothing happens when no escort can take the task, the contact is not one of
the ship's, or a group already has that contact.

Two more controls, ended with `UnitRelease` like the others:

* `UnitFireGuns(unit, target)` (`SH3UC_GUNS`): the ship's guns engage only `target`, when a lookout sees it and a
  gun bears. The control ends when the target sinks or leaves (`SH3CE_TARGET_GONE`). A weapons hold wins over it.
* `UnitFlyTo(unit, x, z, altitude, speed, radius)` (`SH3UC_FLY`, aircraft only): the aircraft flies to the point
  instead of following its waypoints or attacking. The control ends within `radius` metres (`SH3CE_ARRIVED`).

`GetUnitControl` gives the guns' target in `gunTarget` (a 0.3 mod's struct has room for it) and the altitude in
`orderAltitude`.

### The AI's state, its orders and its speed (API 0.8)

`SH3EV_AI_STATE` (`SH3EvAIState`) tells a mod when an AI ship's state changes. The state is one of:

| `state` | The ship |
|---|---|
| `SH3AIST_PATROL` | has no contact, no target and no group |
| `SH3AIST_ALERT` | has contacts but no target and no group |
| `SH3AIST_SEARCH` | is in a search group (`groupKind` 3 or 4) |
| `SH3AIST_ATTACK` | has a target or is in a hunting group (`groupKind` 1 or 2) |
| `SH3AIST_EVADE` | has seen a torpedo |

The event also gives the state before (`previous`, 0 the first time), the target, the group's kind and the head
order's kind (`SH3AO_*`, 0 for none). The ship works its state out each frame only while a mod listens, and the
host raises the event only on a change.

`SH3F_AI_ORDER` (chain, `SH3AIOrderEntry`, `SH3CtxAIOrder`) is asked each frame an AI ship steers by an order, with
the order at the head of its list as `UnitOrders` would write it, and `orders` the list's length. A handler may
change the order's values. Only a value that changed and that `UnitOrders` would take goes back into the order,
so a handler that changes nothing leaves the game's order exactly as it was. Setting `kind` to 0 drops the order,
and the filter is then asked about the next one. The filter is stateless: it sees the same order again next frame.

`SH3F_UNIT_MAX_SPEED` (min, float knots, `SH3CtxUnitMaxSpeed`) is asked each frame an AI ship steers, with the
engines' top speed. The context gives the unit's kind and the game's damage and flooding sums. An answer below the
top speed caps the propeller order at that fraction of full ahead (and astern). An answer at or above it changes
nothing, so a mod can slow a ship but not make it faster.

### The AI's tunables (API 0.8)

`SetTunable` (simulation tunables: before a mission starts) sets these constants of the AI ships (the hook table,
MOD_API_HOOKS.md, lists every row with its default and range):

| Tunable | Default | The AI |
|---|---|---|
| `AI.NightLight` | 0.21 | below this light it is night: searchlights, star shells, night searches |
| `AI.GroupTime` | 3600 s | a hunting or night search group's time together |
| `AI.SearchTime` | 1200 s | a search group's time (its zigzag leg is twice it) |
| `AI.ChargeMinSpeed` | 3.09 m/s | the racks drop only above this speed (6 kt) |
| `AI.ChargeMinWater` | 15 m | the racks drop only in more water than this |
| `AI.ChargeSpacing` | 200 m | a rack drops every max(this / (n * speed) - 0.5, 2) s on average (n 4, 2 for a contact older than 60 s) |
| `AI.ChargeSpread` | 25 m | a charge's depth is the contact's +- this (racks and K-guns) |
| `AI.ChargeDepthEarly`, `AI.ChargeDepthLate`, `AI.ChargeDepthYear` | 100 m, 500 m, 1942 | the deepest setting before and from that year |
| `AI.ShipPriority.o.t` | the game's table | a ship's target priority, own kind o, target kind t (0..6); higher first |
| `AI.GunPriority.o.g.t` | the game's table | a gun's target priority: own kind o, gun class g (0 AA guns, 1 cannon with AA rounds, 2 cannon without), target kind t; negative never |
| `AI.LightPriority.t` | the game's table | a searchlight's priority for target kind t |

The kinds come from the unit types: 1 types 200-203, 2 types 0-4, 3 types 100-104, 4 types 5-13, 5 the aircraft
(types 300-306), 6 types 400-408, 0 any other.

### Damage (API 0.8)

`SH3F_DAMAGE` (simulation, multiply, `float`, `SH3CtxDamage`) scales the damage a ship takes (any object with hit
points and damage zones: ships, boats, the player's U-boat, buildings). The value starts at 1; the factor a mod
gives scales the hull's hit points and every zone's damage of that one hit. It is asked

* once per hit of a shell, torpedo, depth charge, bomb or hedgehog bomb (`SH3DK_HIT`), after the game worked out
  the hull's damage from the armour (the community patch's collision factor included);
* once per collision (`SH3DK_COLLISION`), after `SH3F_COLLISION_DAMAGE`;
* once per frame while the ship is below one of its crash depths (`SH3DK_PRESSURE`), at the frame's first pressure
  damage; the factor scales the frame's zone and hull damage.

The context gives the unit (`SH3_NO_UNIT` for an object of no unit), the hull's damage before (0..1) and the hull
hit points the hit takes before the factor. The flooding, fires and sinking follow from the damaged zones and the
hull as in the game. A factor of 0 leaves the ship untouched by that hit.

`SH3F_COLLISION_DAMAGE` (simulation, multiply, `float`, `SH3CtxCollision`) is asked for each collision the game
counts, per ship that takes damage, with the force the collision gives that ship: the impact energy (both ships'
for a ship-to-ship collision, times the Zones.cfg collision factor; ten times its own for a grounding on the
terrain, the sea bed or a static object) times its rigid body's mass value. The game counts a force above 0.1. The
factor scales the force; the damage follows it, though not in proportion, since the armour takes its share.

`SH3EV_DAMAGE` (`SH3EvDamage`) is raised after a hit's or a collision's damage was dealt (not for the pressure),
with the hull's damage before and after (0..1) and the hull hit points taken. It is raised on every machine
that deals the damage.

`SH3OV_DAMAGE` (scope: side, class; `SH3DamageProvider`) hands three of the game's damage decisions to one mod,
for the ships in its scope (objects of no unit stay the game's). It is a simulation role: claim it in
`SH3Mod_Init` or between missions; it is not owned in a multiplayer mission. Each callback may be 0, and each may
return `SH3MOD_DEFAULT` to keep the game's answer.

* `Hit` (`SH3DamageHit`, `SH3DamageOutcome`): each hit and collision, after `SH3F_DAMAGE`. The owner gives the
  hull hit points the hit takes and a factor for its zones' damage (the game's: the hull's hit points after the
  filter, and 1). With `direct` 1 the hit struck one zone, which takes the game's hull damage times the factor;
  a blast damages the zones around it, each scaled by the factor. Negative or non-finite answers keep the game's.
* `Sink` (`SH3DamageSink`): the hull has no hit points left. `*sinks` 1 (the game's) breaks the ship up and sinks
  it; 0 keeps it afloat, and `Sink` is asked again each frame while the hull has no hit points. A ship whose
  compartments flood still sinks through its buoyancy.
* `Flood` (`SH3ZoneFlood`): only with `SH3DMG_FLOOD` in the provider's flags, once per frame for every damage zone
  of every ship in scope: the zone's flooding 0..1 (the game's in `*flood`; answers are clamped to 0..1). The game
  still adds its own step each frame (the zone type's flood rate times how open the zone is to the sea), so an
  owner that floods by its own rule keeps each zone's last value and takes the game's step back out. The ship's
  buoyancy follows the zones' flooding. The context gives the zone's index (stable for a model), its Zones.cfg
  type and compartment, its damage and how open it is to the sea. That is one call per zone and frame: a mod that
  floods only damaged ships should return quickly for the others.

The damage zones can be read and set directly. `GetZone(unit, index, &info)` (any mod, in a mission) gives a
zone's state (damage, how open it is to the sea, flooding) and its Zones.cfg type (name, compartment, hit points,
flood rate, flotability, critic flotation, the critical and destructible flags); index 0 also gives the count, and
an index past the last gives `SH3MOD_E_NOTFOUND`. A unit without zones (not in the 3D scene, or a model without
them) gives `SH3MOD_E_UNSUPPORTED`. `SetZoneState(unit, index, level, water, flood)` sets a zone's state (each
0..1, a negative value keeps the zone's): only the state, as a save holds it, with no explosion, fire or crew
report; the flooding and the buoyancy follow from the next frame. `SinkUnit(unit)` takes the hull's hit points: the
ship breaks up and sinks from the next frame, as after a hit (the `SH3OV_DAMAGE` owner's `Sink` is still asked). It
gives `SH3MOD_E_UNSUPPORTED` for a ship the game keeps from sinking (invulnerable or unbreakable) and
`SH3MOD_DEFAULT` for one that is sinking already. Both are for simulation mods, in a mission, not while a save
loads and not in multiplayer.

### The fleet sample

`src/mods/samples/fleet_sample` (a simulation mod) has a small model for each role of step 5E. Its escort doctrine
(`SH3OV_UNIT_AI`, `Decide` for `SH3AD_ESCORT_TASK`, `SH3AD_GIVE_UP` and `SH3AD_RETIRE`) sends a pair of escorts
that take turns (`SH3AT_HUNT_WAIT`) where the game would send them in together (`SH3AT_HUNT`), lets a due hunt go on
once more per group and contact, and keeps a damaged escort fighting until its flooding weight is 0.9. Its
progressive flooding (`SH3OV_DAMAGE` with `SH3DMG_FLOOD`, `Flood` only) adds to a destroyed zone's flooding and
pumps a damaged zone out, each at 1% a minute, on top of the game's own step. **Ctrl+Shift+Z** logs its counts and
walks the locked target's zones with `GetZone`. Both roles are claimed in `SH3Mod_Init`, and both decide only from
the game's state.

## 14. Step 5C (API 0.7): the sky layer

`SH3EV_RENDER` comes with the layer `SH3RL_3D_SKY` (5) to mods built for API 0.7 or later. It comes right after
the game draws the sky dome and before the sun, the moon and the clouds, once for the scene's camera and once for
the water's reflection (`reflection` 1: a mirrored camera drawing into the reflection's own picture). Stars, a
second moon, aurora: draw them with `Draw3DSprites`, `Draw3DQuads` or `Draw3DLines` around the camera
(`GetCamera`'s position as the origin).

* Keep the points within `skyRadius` metres of the camera: those are in front of the dome. Farther ones are hidden
  by it.
* The layer is depth-tested against what the game drew before it, writes no depth and has no fog; only
  `SH3D3_ADDITIVE` changes anything. What is nearer and drawn later (the ships, the clouds) covers it, and the
  transparent sky objects (the clouds, the sun's and moon's glow) blend over it.
* Fade with the weather and the daylight yourself (`GetEnvironment`: the weather, the sun and the moon): the game's fog does not reach it.
* Not when the game does not draw the dome (inside the boat, under the water).

### The scene's picture

`RequestSceneTexture(1)` asks the game to copy the 3D scene every frame, after the scene and its screen effects and
before `SH3RL_3D_OVERLAY`, so the copy has no interface on it. `RequestSceneTexture(0)` stops asking; the copy costs
a little each frame, so ask only while you use it.

* `GetSceneTexture` answers inside the `SH3RL_3D_OVERLAY` and `SH3RL_TOP` layers of a frame the copy was made in
  (`SH3MOD_E_NOTFOUND` in a frame without one: no 3D scene, or the device could not make it).
* `image` is a normal image handle: `DrawImage` shows the copy, `Draw3DQuads` and `Draw3DSprites` map their 0..1
  texture coordinates over it. The host applies `u0, v0, u1, v1` (where the picture lies in a card's power-of-two
  texture) for these calls.
* The copy is the 3D view's rectangle: without the letterbox bars, the whole of a wide view. A multisampled scene is
  resolved. There is no depth picture.

### Shaders

A mod's shaders are Direct3D 9 shader assembly, the same form as the game's own (its terrain, its sun halo). Write
them by hand or compile HLSL with `fxc /Fc` and use the listing. The game's engine assembles them, so an error in the
text goes to the mods log with the assembler's message.

* `CreateShader(vertexText, pixelText, &shader)`: either text may be 0, not both. Without a vertex shader the game's
  own transform is used; without a pixel shader, image 0 is blended with the colour. `vs_3_0` needs `ps_3_0` and the
  other way round. A mod can have up to 64 shaders, each text up to 64 KiB.
* If you create shaders in your init, before the game's 3D engine has started, they are assembled at their first
  `DrawShaded`, which then returns any error.
* `SetShaderConstants(shader, SH3SH_VERTEX or SH3SH_PIXEL, first, count, values)` keeps the values with the shader
  and sends them before each of its draws. The vertex shader's own constants start at c16; the pixel shader's at c0.
* `DrawShaded(&draw)` draws triangles (three vertices each, both sides) in the 3D layers, with up to four images on
  stages 0 to 3. Each vertex reaches the vertex shader as its position in the camera's space (scene units of 10 m),
  its colour, and its u, v in every stage (mapped into each image's part of its texture, as for the scene's picture).
* The host fills vertex constants c0 to c15: the projection (c0 to c3, for `dp4 oPos.x, v0, c0` and so on), the
  camera's axes in map directions (c4 to c6), the view size (c7), the time (c8), the fog (c9, c10), under water and the
  near and far planes (c11). The full list is in `sh3mod.h` above `SH3ShadedDraw`.
* The fixed-function fog is off while a shaded draw runs; fog in the shader with c9 and c10.

A lens effect, for example: in `SH3RL_3D_OVERLAY`, get the scene's picture, then draw two triangles covering the view
with a vertex shader that writes their screen position directly and a pixel shader that samples the picture through
the drops.

### The sky's visibility

`QuerySkyVisibility(slot, bearing, elevation, radius, &visible)` tells how much of a small disc of the sky the scene
hides: for a moon's or a star's glare, or a lens flare that should fade behind a mast.

* The disc's centre is a compass bearing and an elevation in degrees, seen from the camera; `radius` is its angular
  radius in degrees (up to 10).
* Each call asks its slot (0 to 15, your own) to measure this frame and returns the slot's last answer: the fraction
  of the disc's on-screen part that nothing hides (0 to 1), or -1 when none of it was on the screen. Before the
  first answer it returns `SH3MOD_E_NOTFOUND`.
* The graphics card answers a frame or more later, so call it every frame you need it and use what comes back.
* Call it inside `SH3EV_RENDER` (any layer). It measures in the pass above the water; with the camera under water
  nothing is measured.
* The disc is hidden by whatever was drawn with depth: units, the boat, the sea, the land, and your own
  `SH3D3_DEPTH_WRITE` drawing. The clouds may not hide it; use the cloud cover from `GetEnvironment`.

### The graphics sample

`src/mods/samples/graphics_sample` uses all of this section: stars in the sky layer, water drops on the lens (a
vertex and a pixel shader in assembly over the scene's picture, with a drop map from `build_samples.py`), and a glow
around the moon faded by `QuerySkyVisibility`. Its drops shader shows a full-view draw: the vertex shader ignores
the position and puts each corner on the screen from a texture coordinate set that has no image (it arrives as
given), while stage 0 holds the picture and stage 1 the drop map. Shaders, images and queries belong to the engine
and come back by themselves after a lost device; the sample only logs `SH3EV_DEVICE_LOST` and `SH3EV_DEVICE_RESET`.

## 15. Step 5F (API 0.9): the campaign

`ClaimOverride(SH3OV_CAMPAIGN, 0, provider, sizeof(SH3CampaignProvider))` hands the campaign's traffic to one mod: which
units the mission holds, how the mission engine makes the random groups' instances, and when units come into the 3D
scene. It is a simulation role with no scope: claim it in `SH3Mod_Init` or between missions. It is not owned in a
multiplayer mission, nor while one loads (the host learns at `CGameInfo::LoadMission` whether the mission is a
multiplayer one). Each callback may be 0, and each may return `SH3MOD_DEFAULT` to keep the game's answer.

* `Load` (`SH3CampaignLoad`, `SH3CampaignLayers`): once as a mission with the campaign's layers loads (a career patrol,
  or a single mission, which the game also gives the RND, SCR and LND layers), after the layers and the mission's own
  file are read and before the game cuts them to a date window. The owner gives the window in days before and after
  the start date (the game's 180 and 120) and may name one more layer file of its own: a `.mis` file under `data\`,
  read like the game's layers and cut to the window with them. A window outside 0..3650 days, or a layer that is not
  a `.mis` file under `data\` or is missing, keeps the game's whole answer (logged). A save's load asks again; the
  owner must answer the same way, or the save's units and the layers no longer match.
* `Init` (`SH3CampaignInit`): once the engine has moved the mission's units to the start time (the initial evolve).
* `Evolve` (`SH3CampaignStep`): after each step of the mission engine (the units moved, the random groups' instances
  made), with the date and time after the step.
* `RandomSpawn` (`SH3CampaignSpawn`): each spawn attempt of a random group (every SpawnInterval minutes after its
  entry time, also during the initial evolve). The game's roll (0..99) and the group's chance are in the context and
  the game's answer (roll < chance) in `*spawns`; 1 makes an instance, 0 none. The game draws the roll either way.
* `Materialize` (`SH3CampaignMaterialize`): a unit or a group (by its leader) the game puts into the 3D scene (within
  34 km of the player), takes out of it (beyond 36 km), or a random group's instance it makes a group of (within
  45 km). `*now` 1 (the game's) goes ahead; 0 waits, and the game asks again at its next step. The player's boats are
  not asked.

The engine runs on a random sequence of its own, which the game keeps apart from everything else; the calls come at
fixed points of it. An owner that decides only from what the calls give (and from `GetRandom`) decides the same way
on every load of the same save.

### The campaign's units

A simulation mod changes the mission's units with three calls. Each checks what it can at once, queues the change and
gives a ticket; the game carries the change out at the next logic step of the mission (every 91 game seconds, before
it brings the units near the player into the 3D world), and `SH3EV_CAMPAIGN_ACTION` reports it with the ticket and
the result. None works in multiplayer or while a save loads. At most 64 changes wait at a time.

* `SpawnGroup(&group, &ticket)` (`SH3SpawnGroup`): a new group of ships (warships and merchants, not submarines) of one country and side, as a
  mission file's group: its units (`SH3SpawnUnit`: a roster class, or any class of a unit type in service; the crew
  rating), the leader's position, heading and speed, the formation (`SH3FM_CONVOY`, `SH3FM_COLUMNS` with columns and
  spacing, or `SH3FM_NONE` with each unit's own offset) and up to 64 waypoints (`SH3RoutePoint`: position, speed in
  knots, radius). The names come from the roster as the game's random groups get theirs. The group enters the
  mission at the logic step; the mission engine moves it while it is far, the game brings it into the 3D world within
  the spawn range, and a career save keeps it. It leaves the mission at its last waypoint unless `SH3SG_KEEP_AT_END`
  is set, and when its leader's class goes out of service.
* `RemoveGroup(unit, &ticket)`: the unit's group, or the unit on its own, leaves the mission: out of the 3D world as
  when it goes out of range, then out of the mission as at its exit time. A player's boat cannot be removed.
* `SetRoute(unit, points, count, flags, &ticket)`: the route of the unit's group (its leader's waypoints), or of the
  unit on its own, is replaced, from the first point; count 0 sends it straight on along its heading.
  `SH3RT_KEEP_AT_END` and `SH3RT_DELETE_AT_END` change whether it leaves the mission at the last point.

`GetRandomGroup(index, &info)` (`SH3RandomGroupInfo`, any mod) reads the mission's random groups (the campaign layers'
RndGroups): name, category, chance, interval, entry and exit, the instances on the move, position, heading and speed.

`SH3F_SPAWN` (`SH3CtxSpawn`, sh3i32) is asked before a unit or a group comes into the 3D world (after the role's
`Materialize`): a 0 holds it back until the next logic step. A mod cannot bring one in from farther than the range.

The ranges and the layer window are tunables: `Campaign.SpawnRange` (34000 m), `Campaign.ReleaseRange` (36000 m, kept
at least 1000 m above the spawn range), `Campaign.RandomGroupRange` (45000 m), `Campaign.DaysBefore` (180) and
`Campaign.DaysAfter` (120). Set them in `SH3Mod_Init`: like every simulation tunable, they cannot change in a mission.

### The campaign sample

`src/mods/samples/campaign_sample` (a simulation mod) sends a convoy on a schedule that it keeps in the career data
(`GetCareerData` / `PutCareerData`, key `schedule`: the game minute the next one is due and how many the career has
had). In a career patrol, 6 game hours after the first logic step it sees and then every 72 game hours, at a live
logic step, it queues a convoy (`SpawnGroup`, `SH3FM_CONVOY`, any classes of the unit types of its `settings.ini`)
38 km from the boat on a route that passes 3 km from it; `SH3EV_CAMPAIGN_ACTION` with its ticket moves the schedule
on, or a refusal tries again an hour later. **Ctrl+Shift+V** logs the schedule and the random groups
(`GetRandomGroup`), **Ctrl+Shift+B** turns the last convoy towards the boat (`SetRoute`), **Ctrl+Shift+N** removes it
(`RemoveGroup`). It decides from the game's date only and skips the replayed logic steps of a save's load (the calls
are refused then); the career data is not taken back by a load, so a convoy once sent stays counted.

## 16. Step 5G (API 0.10): the crew

`ClaimOverride(SH3OV_CREW, 0, provider, sizeof(SH3CrewProvider))` hands the player's crew, as the barracks page runs
it, to one mod. It is a simulation role with no scope (claim it in `SH3Mod_Init` or between missions), not owned in
multiplayer. Each callback may be 0, and each may return `SH3MOD_DEFAULT` to keep the game's answer; an answer out
of range keeps the game's and is logged once.

A crew member is an `SH3CrewMember`, the index of his record (0..12 the officers' posts, 13 and up the crew's
slots). A category (`SH3CrewCategory`) is a compartment of the page: its crew's summed skill gives the category a
level (0, 0.33, 0.66 or 1, which the game's systems test) and a strength (0..1, the work rate of its repairs).

* `Tick` (`SH3CrewTick`): every 600 game seconds, after the game's watch tick (fatigue, oxygen, the skills,
  healing), with the counts, the oxygen and each category's level and strength.
* `Efficiency` (`SH3CrewEfficiency`, `SH3CrewSkill`): each time the game computes a category's skill: the summed
  skill and the three quotas in the context, the game's level and strength in the answer; the owner may set both
  (0..1). A destroyed or flooded compartment and the quarters are not asked.
* `Casualties` (`SH3CrewCasualties`): a compartment's damage rose and its crew (and the damage control team working
  there) takes hits: one hit takes one hit point; a fit member at 0 or below is wounded, at -1 lost. The provider is
  asked before the game shares the hits out, with each member's hit points: `hits[i]` comes as -1, the game's share
  (left so, or with `SH3MOD_DEFAULT`, the game shares them out as ever); the owner may give every member's count
  instead (0..8 each; a -1 left among them is out of range). The game's random draws are made either way. A
  compartment destroyed or flooded outright loses everybody in it, and is not asked.
* `Repair` (`SH3CrewRepair`): each minute of work on a damaged compartment, an item, or a flooded compartment's
  water: the crew's strength (0..4) in the answer; the damage falls by strength * 0.2 an hour (0.4 on the easier
  repair setting). Silent running stops the work whatever the strength.
* `Heal` (`SH3CrewHeal`): each watch tick, for each wounded member in quarters with a medic: the hit points he gains
  (the game's 1; 0..10). He is fit again at full hit points.

Any mod can listen to `SH3EV_CREW_TICK` (`SH3CrewTick`), `SH3EV_CREW_CASUALTY` (`SH3EvCrewCasualty`: a member
wounded or lost, his category and hit points) and `SH3EV_REPAIRED` (`SH3EvRepaired`: a compartment or an item whole
again).

### The crew's records and the changes

Any mod can read the crew in a mission: `GetCrewMember(member, &info)` gives an occupied record
(`SH3CrewMemberInfo`: his compartment, grade, health, hit points, fatigue and morale with his ranges, experience,
qualifications and medals as bits, name; a lost man keeps his record with health 2; an empty record is
`SH3MOD_E_NOTFOUND`). `GetCrewCompartment(category, &info)` gives a compartment's level and strength, its damage
and flooding, its members, places and officer's post. `GetCrewItem(item, &info)` gives one of the boat's 44 items
(the damage view's: its compartment, damage, whether the boat has it, and the career files' key as its name);
`SH3CrewRepair.item` uses the same numbers.

A simulation mod can change the crew in a mission (not while a save loads, not in multiplayer); each change is
made at once:

* `SetCrewState(member, fatigue, morale)`: a negative value keeps the game's; the values are held to the man's
  ranges.
* `SetCrewHealth(member, hitPoints)`: above -1 and at most his full hit points. A fit man at 0 or below is wounded
  as the game wounds him (the counters, his fatigue, `SH3EV_CREW_CASUALTY`); a wounded man at his full hit points
  is fit again. Nobody is lost this way.
* `SetOxygen(used)`: the air used while submerged, 0..1 (`SH3CrewTick.oxygen`). The game's watch tick adds to it
  under water when its realism setting is on; when it reaches 1 the game logs the air's end and the whole crew is
  lost. It is cleared when the air intake is open (surfaced, or the snorkel).
* `MoveCrew(member, category)`: a crew record (not an officer's post) goes to another compartment as the page's
  own automatic transfer moves men: into the first free place, leaving the quarters costs fatigue, and both
  compartments' levels and the page's bars follow. `SH3MOD_E_REFUSED` when the compartment is destroyed, flooded
  or full, or is damage control and the man is wounded.

A lost man refuses every change (`SH3MOD_E_REFUSED`).

### The crew's filters and the watch tick

Four simulation filters, all multiplied (asked in a career or a single mission, not in multiplayer):

* `SH3F_CREW_FATIGUE` (`SH3CtxCrewFatigue`): one fit man's fatigue change at the watch tick, a gain at work and a
  negative step at rest in the quarters (`resting` 1). A 0 is not asked. The game then holds his fatigue to his
  range.
* `SH3F_CREW_MORALE` (`SH3CtxCrewMorale`): one fit man's morale change from the boat's events since the last update
  (the crew wounded and lost, the ships sunk, the torpedo hits taken); held to his range afterwards. A factor of 1
  leaves the game's value exactly.
* `SH3F_CREW_EFFICIENCY` (`SH3CtxCrewEfficiency`): a compartment's strength, its work rate for repairs and the
  crew's share of the boat's sensors, 0..1 (after the `SH3OV_CREW` owner's `Efficiency`). The level the game's
  systems test (0, 0.33, 0.66, 1) stays.
* `SH3F_REPAIR_TIME` (`SH3CtxRepairTime`): a factor of the time a repair takes (1 the game's, held to 0.01..100):
  the crew's strength for the work is divided by it, at each minute of work on a compartment, an item or the water
  (after the owner's `Repair`). It is asked for the time the damage view shows too (`shown` 1), so the page shows
  the filtered time; answer the same for both.

The tunable `Crew.TickSeconds` (600, 60..3600 game seconds) is the watch tick's period; the game also ticks at
each new hour. The amounts the tick gives (fatigue, the air used, the healing) are per tick, so a shorter tick makes
them faster. Set it in `SH3Mod_Init`, like every simulation tunable.

### The career role

`SH3OV_CAREER` (`SH3CareerProvider`, no scope, a simulation role) takes the career's decisions as the game ends a
patrol and readies the next. Its calls come in the game's menus, after the patrol's mission. Each gets the game's
answer in its `out` and may change it; `SH3MOD_DEFAULT` (or an answer out of range, logged once) keeps the game's.

* `PatrolResult(patrol, awards)`, when the player ends a patrol: the game counted the sinkings and the renown and
  gave the crew its medals and promotions. The owner may set the patrol's renown (the career's renown moves with
  it), each crew medal (up to `crewMedalsMax`, the men who may have it) and the promotions (up to
  `promotionsMax`). This comes before the game writes the patrol's record.
* `CareerEnd(e, end)`: whether the career ends with this patrol, with the game's reasons (`SH3CareerEndReason`). The
  owner may end it, or keep it going unless the boat or the war's end is a reason. With no friendly base in reach
  at 100% realism the game marks the career finished whatever the answer (`SH3CE_NO_BASE`).
* `CareerAwards(c, awards)`: the captain's rank (10..13) and his medals as bits of the career's ten medal slots.
  The game gives the medals again by its rules at every patrol's end, so the owner answers each time.
* `PatrolOrders(o, area)`: the next patrol's area. The game drew one of its flotilla's five for the month
  (`choices`); the owner may give another grid name (1..9 letters and digits). Not asked when the boat lies in a
  port that is not its flotilla's.
* `CanTransfer(t, allow)`: whether the captain may change his flotilla now. `allow` comes as -1 (the game decides,
  with its messages); 1 allows, 0 refuses without a message, so the mod tells the player itself.

The events: `SH3EV_PATROL_START` (`SH3EvPatrolStart`, after `SH3EV_MISSION_START` in a career patrol from its base,
not from a save), `SH3EV_PATROL_END` (`SH3CareerPatrol`, the patrol's record after `PatrolResult`, and whether the
career ended), `SH3EV_CAREER_SAVED` (`SH3EvCareerSaved`, the game wrote the career's files for the coming patrol).
The patrol is over when `SH3EV_PATROL_END` comes: `GetCareer`, `GetCareerData` and `PutCareerData` answer `E_STATE`
there. Keep a patrol's data with `PutCareerData` before the mission ends (in `SH3EV_MISSION_END` at the latest).

### The career's records and the changes

Any mod can read the career while one is loaded: `GetCareerPatrol(patrol, &out)` gives a finished patrol's record
(an `SH3CareerPatrol`; patrol 1 is the career's first), `GetSunkShip(patrol, index, &out)` one of its sunk ships
(at most 100 are kept), and `GetDestroyedUnit(index, &out)` one unit of the running mission's tally of the
destroyed (in a mission).

A simulation mod can change the career (not in a multiplayer mission or a save's replay):

* `SetRenown(renown)`: the career's renown.
* `AwardMedal(slot, awarded)`: gives or takes the captain's medal of one of the ten slots. The game sets the
  slots again by its rules at every patrol's end; an `SH3OV_CAREER` owner keeps a medal through `CareerAwards`.
* Between patrols only (`SH3MOD_E_STATE` in a mission): `SetPatrolGrid(area)` sets the coming patrol's area, and
  `SetFlotilla(flotilla)` moves the career to a flotilla active at the career's date as the transfer page does:
  the transfer's days pass, the boat goes to the new flotilla's base and a new area is drawn. The game's own
  transfer rules (`CanTransfer`) are not asked.

### The career's filters

Five simulation filters, asked as a career patrol ends:

* `SH3F_RENOWN` (multiply, `SH3CtxRenown`): the renown of each unit in the patrol's tally of the destroyed (its
  name, class, type, side and tonnage) and of each bonus (grid reached, grid patrolled, patrol completed), after
  the realism's factor. The patrol's renown is their sum; `PatrolResult` comes after. A renown-by-tonnage-class mod
  answers here.
* `SH3F_PROMOTION` (chain, `sh3i32`, `SH3CtxPromotion`): the promotions the patrol's renown gives by the campaign's
  steps (0..4); the game then gives at most as many as it finds men for.
* `SH3F_MEDAL` (chain, `sh3i32`, `SH3CtxCrewMedal`): how many of each crew medal the patrol earns by the
  campaign's renown and tonnage steps; capped by the men who may have it afterwards.
* `SH3F_PATROL_ORDERS` (chain, `sh3i32`, `SH3PatrolOrders`): which of the flotilla's five areas the next patrol
  gets (the index the game drew; another value than 0..4 is ignored). `PatrolOrders` comes after it.
* `SH3F_REFIT_TIME` (multiply, `SH3CtxRefit`): the days the boat stays in base after a patrol, rounded and held to
  0..3650.

### The career sample

`src/mods/samples/career_sample` (simulation) uses step 5G's filters and events: a watch system on
`SH3F_CREW_FATIGUE` (with `Watches` of `career_sample\settings.ini` at 4, a man at work tires 3/4 as fast as in the
game; at 2, 3/2; the rest in the quarters is the game's), renown by tonnage class on `SH3F_RENOWN` (less than
`SmallTonnage` GRT: `SmallFactor` of the game's renown; from `LargeTonnage`: `LargeFactor`; the bonuses are the
game's), the career's three events logged, and Ctrl+Shift+J for the last patrol's record (`GetCareerPatrol`,
`GetSunkShip`). The mod of step 5G's in-game check (MOD_API_STEP5G_INGAME_CHECK.md).

## 17. Step 5H (API 0.11): the radio and time compression

### The radio role

`SH3OV_RADIO` (a simulation role, not owned in multiplayer; `SH3RadioProvider`, each callback may be 0) decides the
radio traffic to the player:

* `Message(m, &out)`: every message the player receives, whatever sends it, before it goes into the radio log.
  `m->source` says where it comes from (`SH3RadioSource`: the campaign's messages, a mission's event, the BdU's
  answers to the player's contact and patrol reports, the flotilla's notices, a community patch, a mod's
  `RadioMessage`). The answer (the game's filled in): `deliver` 0 drops it (no log entry, no notice, no
  `SH3EV_RADIO_MESSAGE`), `sound` the game's notice, `dropTimeCompression` 0 keeps the time compression where the
  game drops it to 1 after a message (the campaign's messages only: `m->dropsTimeCompression`).
* `CanReceive(r, &receive)`: whether the radio hears anything now (the game: the radio room manned, the radio and the
  antenna under 60% damage, the boat no deeper than 20 m). The campaign's messages, the BdU's answers and the
  contact reports ask it; a mission's events and the flotilla's notices arrive whatever it says.
* `Step(s, &play)`: whether the campaign's due messages are played at this logic step (0 skips them; the game plays
  a skipped message at a later step while it is at most 5 minutes late, its own rule for late messages). An owner
  that sends its own traffic (`RadioMessage`) answers 0 to keep the campaign's quiet.
* `ContactReport(c, &report)`: whether a unit's radio contact report reaches the player when its report timer runs
  out (a unit, a group's leader or a random group's ship; the game's roll on the mission's chance and the radio
  filled in).

Answers other than 0 or 1 keep the game's (logged once per mod and call).

`SH3F_RADIO_MESSAGE` (chain, `char[4096]`, `SH3CtxRadioMessage`) rewrites a message's text before `Message` sees it,
and `SH3EV_RADIO_MESSAGE` (`SH3RadioIncoming`) reports each message that went into the radio log.

`SH3F_PLAYER_REPORT` (chain, `sh3i32`, `SH3CtxPlayerReport`) is the BdU's answer to the player's patrol report: 0 go
on with the patrol, 1 well done, 2 come home (the game's: 2 without torpedoes, 0 without tonnage, else 1). The
report's text is `SH3F_REPORT_TEXT`'s.

### The radio's queries and actions

* `GetRadioState(&s)`: whether the radio hears now, the player's contact and patrol reports (sent, answered), the
  last patrol answer, the radio log's entry count and the deferred messages of all mods.
* `GetRadioLog(index, &e)`: one entry of the radio log (0 the oldest; `SH3MOD_E_NOTFOUND` past the last).
* `RadioMessage(from, title, text, SH3RADIO_DEFERRED)`: while the radio hears nothing (a damaged radio, no radioman,
  too deep, or the owner's `CanReceive`), the message is kept and delivered at the first logic step it does. The
  queue (64 messages, all mods) goes with the mission; it is not saved.
* `ReportContact(unit)`: the unit's radio contact report reaches the player now, as the game's own timed reports
  (a simulation mod; `SH3MOD_E_REFUSED` beyond Contacts.cfg's report range, the game's limit).

### Time compression

The game limits time compression through causes (the `[TIME COMPRESSION]` limits of its configuration: a new contact, land in
sight, a crew report, a radio message, a hit, ...). While a cause stands, the compression stays at or below its limit;
the lowest cause of a frame wins, and the limit goes back to Maximum's every frame.

* `SH3F_TC_CAUSE` (min, `float`, `SH3CtxTcCause`): the limit one cause sets. Return Maximum's limit
  (`c->maximum`) or more to lift the cause, a lower value to make it stricter. With several mods the lowest value
  wins, the safer answer. `cause` is the game's (`SH3TcCauseId`), `site` where it came from (`SH3TcSite`), `unit` the
  contact's for the contact causes.
* `SH3OV_TC_POLICY` (a simulation role, `SH3TcPolicyProvider`): `Cause(c, &limit)` sees every cause after the filter
  with the same answer; `Frame(f, &cap)` caps the compression once a frame (after the game's causes and the mods'
  `CapTimeCompression`), only a lower cap applies. Neither is asked during a save's replay (it replays as the game had
  it) or in multiplayer.
* `GetTimeCompression(&t)`: the compression asked for, the last frame's, its limit and each cause's limit.
* `SH3EV_TC_CHANGED` (`SH3EvTcChanged`): the compression of the last frame differs from the frame before; for a drop,
  the cause and site that set it when a cause the API sees did (else `SH3TCC_NONE`: the player's command, the
  game's own per-frame causes or a mod's cap).

The game's own per-frame cause (the 3D view, the map) and Maximum are not asked.

### The radio sample

`src/mods/samples/radio_sample` (simulation) uses step 5H's calls: the BdU's traffic rewritten
(`SH3F_RADIO_MESSAGE`: the campaign's messages and the BdU's replies to the player's reports get
`radio_sample\settings.ini`'s prefix and a space, once), far contacts that keep time compression
(`SH3OV_TC_POLICY`'s `Cause`: a new contact beyond `FarContactKm`, 20 by default, lifts its cause), the messages
counted (`SH3EV_RADIO_MESSAGE`) and each drop logged with its cause (`SH3EV_TC_CHANGED`). Ctrl+Shift+K logs
`GetRadioState`, the radio log's last entry (`GetRadioLog`) and `GetTimeCompression`. Step 5H's in-game check
([MOD_API_STEP5H_INGAME_CHECK.md](MOD_API_STEP5H_INGAME_CHECK.md)) uses it.

## 18. Step 5I (API 0.12): music and the camera director

### Music

The game's music (SH3Sound's "Music" controller) follows the situation. Each frame its rule maps the crew report
state to a state of `data/sound/music/music.cfg` (its `[STATES]` list; `State1` is state 0). When the state changes and
the playing track has run `MinDuration`, a track of the new state cross-fades in; near a track's end the next track of
the same state is drawn at random. The gramophone is a playlist of its own and is not part of this.

* `SH3OV_MUSIC` (a presentation role, `SH3MusicProvider`; owned in multiplayer too): `State(s, &state)` each frame,
  prefilled with the state the game's rule picks (`SH3MusicSituation`: the report state, the rule's "deep", the
  playing track's state and the number of states); an answer outside the states keeps the game's.
  `Track(p, &t)` when a track is drawn, after the game's own draw, prefilled with the game's pick: change `t.track` for
  another track of the state, or `t.file` for a file of your own. A file is relative to the game folder as
  music.cfg's tracks are (`"MyMod/music/calm.wav"` for one in your mod's folder); an absolute path or one with `..` is
  refused (the game's pick plays, logged once). A file that cannot be read is handled as a missing track of
  music.cfg.
* `SH3EV_MUSIC_CHANGED` (`SH3EvMusicChanged`): a new track started, with the state before, the new state, its track
  (-1 for a mod's file), the state's name and the file.
* `GetSituation(&s)` (in a mission): the crew report state as the music rule reads it (the header lists the rule),
  "deep", and the last track that started.

The music's own random draw is always made, so the rest of the game sees the same random sequence with or without
an owner.

### The camera director

The game shows an event view when something happens: a torpedo leaves its tube, runs and hits, a ship sinks, an
aircraft drops a torpedo, a patrol ends (`SH3CameraEventId`). The view is shown in a corner or as the main view (the
player's choice). Each event moves a camera along the paths of the data's `EventCamera_Waypoints` from the event's
source object to its target object for the event's lifetime. A running view gives way only to an event of higher
priority. A hit on the target shakes and blurs the view.

* `SH3OV_CAMERA_DIRECTOR` (a presentation role, `SH3CameraDirector`; owned in multiplayer too): `Event(e, &direct)`
  once a view has started (the game's view starts as always), with the event, its priority and lifetime and the
  source and target positions; answer 1 to direct it. `Frame(f, &pose)` each frame of a directed view, prefilled with
  the game's pose (its shake included): your pose is shown instead. Positions and the rotation are as
  `GetCamera`'s (map metres; the engine's row-major matrix). A matrix that is not a rotation (a reflection too), or
  a pose more than 1000 km from the game's, is refused for that frame.
* `SH3EV_CAMERA_EVENT` (`SH3EvCameraEvent`): a view started or ended, and whether it is directed.
* `GetEventView(&v)` (in a mission): whether a view runs, its event, time left, blur, whether it is the main view or
  the corner view is on, and its pose.

The director moves only what the views show. The game's camera path, and the tests of its shake and of the hits,
stay the game's, so the shake's random draws are the same with or without a director.

### Camera parameters

`SH3F_CAMERA` (chain, presentation, `SH3CameraParams` with `SH3CtxCamera`): when one of the game's cameras is
activated (a view change), its field of view (degrees) and its near and far distances (metres) from the data. The
context gives the camera's environment (interior, periscope, exterior), whether it runs while paused, and the camera
object's name. The zoom keys change the field of view from there. A value that is not finite, a field of view outside
1..179 degrees, or a far distance not beyond the near one keeps the game's.

### The director sample

`director_sample` (src/mods/samples) uses all of step 5I: the music of its folder (`director_sample\music\<state
name>.wav` instead of the game's tracks of that state), a state of `DeepState` while deep, a ship's sinking view
raised by up to `Rise` metres, the exterior cameras' field of view (`ExteriorFov`), and Ctrl+Shift+M for
`GetSituation` and `GetEventView`. MOD_API_STEP5I_INGAME_CHECK.md checks it in the game.

## 19. Step 8 (API 0.13): the places binary-patch mods change

Step 8 ([MOD_API_STEP8_WORKPLAN.md](MOD_API_STEP8_WORKPLAN.md)) adds the elements that the larger binary-patch mods
need: values they rewrite in the game's memory every step, now given to a mod at the place the game uses them.

### The sea's tile size

`SH3F_SEA_TILE_SCALE` (chain, presentation, `SH3SeaTileScale` with `SH3CtxSeaTileScale`): once per frame the sea is
drawn, when its reflection is drawn, the size factors of one tile of the wave grid (the environment's ScaleX and
ScaleZ times the optical zoom; a tile is 30 times this in metres). The result holds for the rest of the frame: the
reflection, the sea and its foam; the game's own come back at the frame's end. The context says whether the camera
is under water and gives the y of the reflection camera's up axis. A value that is not finite or not above 0 keeps
the game's. Example: small tiles show seams under water; a mod can raise them to 5 there.

### Scene lights and particle opacity

`SH3F_SCENE_LIGHT` (chain, presentation, `SH3SceneLight` with `SH3CtxSceneLight`): once per drawing pass for each
light the engine switches on, the light's colour (`lit`, the colour times the intensity), its specular colour and
its intensity. The context names the light: its object ID from the scene file, its kind (ambient, parallel, point,
spot), its scene colour and its name. A changed result is written into the light and sent to the device at once;
it stays in the light until the game sets the light again (the environment's colour table sets the ambient and the
sun lights every update; a light only a scene file defines keeps it). It comes after `SH3F_LIGHT_COLOR`. A light
a mod's scene file adds can be driven this way every frame.

`SH3F_PARTICLE_OPACITY` (chain, presentation, `float` with `SH3CtxParticleOpacity`): once per frame for each bitmap
particle kind of a particle generator, the opacity its new particles start from (before their random variation
and their fade over their life). The context gives the ID and the name of the generator's object and the kind's
index. The result is written into the generator: the particles created from then on take it. At most the first
256 kinds of a generator are asked (`count` gives the generator's own number).

### Detection parameters

`SH3F_DETECTION_PARAMS` (chain, simulation, `SH3DetectionParams` with `SH3CtxSensor`): in each AI detection check,
once per sensor and target after `SH3F_SENSOR_RANGE`, the sim.cfg row of the sensor's kind as the game keeps it
(most factors inverted: the struct's comments say which). The check uses the result; the table stays. A mod that
makes the enemy's sonar slower to find the boat in shallow water, say, returns the detection time divided by its
factor. `SH3F_CREW_SENSOR_PARAMS` (chain, simulation, `SH3CrewSensorParams` with `SH3CtxSensor`) is the same for the
crew's sensors and the sensors.cfg [SensorParameters] entry: the visual fog factor, for one, sets how far the
lookouts see into the fog. A value that is not finite keeps the game's.

### A unit's move and the crush depth

`SH3F_UNIT_STEP` (chain, simulation, `SH3UnitStep` with `SH3CtxUnitStep`): once per sub-step of the rigid-body
integrator (at most 1/30 s of game time) for every unit with a mission record, how far the unit moves (metres).
The position moves by the result; the velocity stays. A mod can slow fast units down near the player while the time
compression is high, for one: their courses stay, they only cover less ground per step.

`SH3F_CRUSH_DEPTH` (chain, simulation, `float` with `SH3CtxCrushDepth`): in each pressure check of a ship with damage
zones, the depth in metres at which its hull fails (the unit's CrashDepth), before the damage taken shortens it.
Unlike `SH3F_DAMAGE`'s pressure factor it moves where the damage starts. A value not above 0 keeps the game's.

### The boat, the menu strings, the crew's orders

`GetBoatState` (in a mission) gives the player's submarine: the keel depth, the sea floor under it, the depth
gauge's value and the depths of the boat's settings (periscope, snorkel, surface, maximum, crash dive, torpedo
launch). `GetMenuString(id, buffer, size)` copies one of the game's menu strings (the language's `menu.txt`), so a
mod speaks the player's language with the game's own messages. `QueueCrewOrder(command, p1, p2, p3, flags)` puts
an order into the crew's order queue, as an order the player gave to the crew member it belongs to, without the
command system's context checks that `PostCommand` has; `SH3CO_HEAD` writes the queue's first entry instead (what
a voice-command bridge of an older mod did). It is a simulation action.

### Textures, colour tables, clouds, rain

`SH3F_TEXTURE_LOAD` (chain, presentation, `sh3u32` Direct3D format with `SH3CtxTextureLoad`) is asked for every
texture loaded from an image, after the game chose its format: a mod can keep a texture uncompressed
(A8R8G8B8, 21) so that `UpdateTexture(name, argb, width, height)` can write its pixels later, or compress one. A
format the device cannot make keeps the game's. `UpdateTexture` writes level 0 at once (rows top down, the
texture's own size) and makes the smaller levels again; it fails with `SH3MOD_E_STATE` on a compressed texture.

`GetEnvColorTable` and `SetEnvColorTable` read and replace a weather type's environment colour table, every
field of every set (`SH3EnvColorSet`, the sun altitude keys and the intensities too), where `SH3F_ENV_COLOR`
only changes the colour read. Setting it is a simulation action; the table stays until the mission ends.

`SH3F_CLOUD_TEXTURE` is asked again at the end of each weather transition for the two weather types not shown
then (`reason` 1): the result may name a texture already loaded (one of a library `.dat`) as well as a file.
Mods built before 0.13 are asked too, and see the context they know.

`SH3F_RAIN_FALL_SPEED` (chain, presentation, `float`): the rain's fall speed for the drops that start again this
frame (snow falls slower, for one).

The weather step's inner places (chain, simulation; on the machine that runs the weather, and not while a weather
provider owns it), for a mod that changes the game's rules rather than replacing the weather:

- `SH3F_WEATHER_DUE` (`sh3i32` with `SH3CtxWeatherDue`): every frame, whether a weather change starts. The game's
  answer is its timer test; a mod may time the changes by the game clock instead. The game's timer runs on either
  way.
- `SH3F_WEATHER_START` (`SH3Weather` with `SH3CtxWeather`): at the start of a change, the targets the game's random
  draws start from (the wind and fog changes are added to them). OneAlex's rework of Stiebler's weather clears a
  lasting rain fog here with a calm wind.
- `SH3F_WIND_TARGET` (`float` with `SH3CtxWindTarget`): the change's wind target after the maximum clamp; the
  context has the target before it, so a mod can roll a new one when the draw went above the maximum.
- The tunable `Weather.PolarMinWind` (7.5 m/s) is the minimum wind beyond 60 degrees latitude. While
  `[Stiebler] FoggyStormsWeather` is on with `FoggyStormsMinWind` above 0, that minimum replaces it everywhere.

With `[Stiebler] FoggyStormsWeather` on, Stiebler's own rule decides the wind target and the filter sees its
result. The Night Surface Attack Project's port uses all three with FoggyStormsWeather off.

### Fields added in 0.13

A mod built for 0.13 gets these at the end of the structs (one built for an older version gets the shorter struct):

- `SH3Environment`: `sunPosition` and `moonPosition` (the sky positions in scene units; the directions are these
  normalised) and `sunLightHeight` (the y of the sun light's direction, the game's own "sun height"); `cloudsFrom`
  and `cloudTransition`, the cloud change as the clouds keep it (the type it started from, its unclamped progress
  from -0.5 to 1.5, kept between changes), for a mod that blends its own values the way the clouds do.
- `SH3CtxFog`: `fogType`, the fog type the fog table blends from at this update.
- `SH3CtxCrashDive`: `periscopeDepth`, the boat's PeriscopeDepth setting.
- `SH3CtxGroup`: `gameDefault`, 1 for the game's own default formation (a convoy's 500 m, a column group's 300 m).
- `SH3CtxGroupSlot`: `listIndex` and `listSize` (the unit's place in the list the game places from), `unitType`,
  `gameDefault`, `unitName` (the unit's whole name: `GetUnit` does not answer while the mission loads, when most
  formations are built).
- `SH3CtxUnitStep`: `x` and `z`, the unit's position (as `SH3UnitInfo`). This filter is asked for every unit
  about 30 times per game second (thousands of times per real second at high time compression), so a handler
  should not call `GetUnit` for the unit itself. The calls that take a unit find it through a table of the
  mission's units (the player's at once), so they are quick; after a unit is spawned or removed the next miss walks
  the mission's list once, and a handle no unit has costs a walk each time.
- `SH3CtxAmbientVolume`: `dataVolume`, the loop's Volume in the sound data; the game's level is a factor on it.

## 20. Testing a mod

* Read `SH3Mods.log` after each run. A line `API error` means a wrong call. Look up the code in the header.
* `LogFile` writes to the mod's own log, which is handy for per-step traces.
* For a simulation mod, compare state dumps (section 5) with and without the mod, and check a save and load
  round trip.
* The ModApi test in the repository (`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) shows how to drive a mod
  against the host without the game: `test_host.cpp` raises the hooks the game raises, with a fake game behind the
  queries and actions.
