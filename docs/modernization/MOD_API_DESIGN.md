# Design: a C mod API for SH3-RE (plugins without binary patching)

Date: 2026-12-20. Status: **design; implementation started on the branch SH3-Modding-API.** The scope and
timing were decided by the user on 2026-12-20 (section 17). This document is meant to be shareable with mod authors before any code is written.

The design is measured against three real mods: Rik007's **Night Surface Attack project v1.43** (the "moon mod",
section 6), the **Dynamic Weather Simulation v0.4** for OneAlex Extended 1.5.2 (section 7) and **SH3 Prize Rules
v0.3.4** for OneAlex Extended 1.5.2, with the "SH Mod Loader" it is built on (section 8). All were analysed
statically; nothing from any of them is in the repository, and nothing of them was run.

Related: [MOON_MOD_FEASIBILITY.md](MOON_MOD_FEASIBILITY.md) (why the Night Surface Attack binaries can't run on our
build; written for v1.25), [STAGE3_PLAN.md](STAGE3_PLAN.md) (the roadmap this would follow).

## 1. Why an API, and why not addresses

Binary mods for SH3 (H.sie, Stiebler, the Night Surface Attack project, the GWX exe edits, the weather mod) patch
1.4b at fixed addresses and rely on the register state, the object layouts and the original bytes at each patched
place. That works because 1.4b never changes. SH3-RE does:

- **Addresses move on every rebuild.** A fix, a compiler update or a switch shifts functions and data. The `.map`
  files tell a modder where things are in *one* build; the next release breaks every hook.
- **There are three builds:** VC7.1 x86, VS2022 x86 and VS2022 x64. The same source line compiles to different
  code in each. A 32-bit DLL can't load into the x64 build at all.
- **Many mod hook points are in the middle of a function,** and in our build that code may be inlined elsewhere or
  have different registers.
- **Mods collide.** The moon mod and the weather mod both work on the weather clock in `SEnvMgr::Animate` and both
  patch the rain drawing (section 9). As binary patches they coexist only by layering one on the exact bytes of the
  other; through an API they coexist by design.

The alternative for a mod author is to change our source directly (contribute the feature behind a switch). That
remains the simplest route for features that belong in the game for everyone. The API is for what a mod author
wants to **ship and maintain separately**: their own DLL, their own release schedule, their own design and licence.

## 2. Goals and non-goals

Goals:

1. A mod is a DLL written against one C header, `sh3mod.h`. **No addresses, no registers, no struct offsets.**
2. A mod built against API version N keeps working on every later SH3-RE release that offers version >= N.
3. One header for all three builds. A mod author builds once for 32-bit and once for 64-bit.
4. **No cost without mods:** each hook point is one pointer test when no mod uses it. The vanilla reference build
   compiles the hooks out entirely, as it does for the community-patch hooks today.
5. **Saves stay safe.** Mods that change the simulation are recorded in the save. A load with a different set
   warns instead of diverging silently (section 13).
6. **Mods coexist:** defined order for filters, and exclusive roles (one weather provider) that are granted to one
   mod and refused to a second, with a log line, instead of two mods patching the same bytes.

Non-goals:

- A general-purpose binary-patching framework. A mod that needs a hook we don't offer asks for one (section 16).
- Exposing our C++ classes. Class layouts differ between builds and change whenever we fix something.
- Running existing 1.4b binary mods unchanged (shown infeasible in MOON_MOD_FEASIBILITY.md).

## 3. What it could be used for

| Use | What the mod does | API parts used |
|---|---|---|
| Gameplay mods | sensors, environment, AI, damage, convoy changes (the moon mod) | filters, events, queries |
| Weather and environment | replace the weather model, add precipitation types, change the sky (the weather mod) | weather provider override, environment state, precipitation and 3D render hooks |
| HUD and UI additions | extra gauges, clocks, a contact list, a TDC helper, a mini-map | `OnRender`, drawing actions |
| Telemetry, external apps | second-monitor map, tablet TDC, SimHub / motion rigs, streaming overlays, patrol trackers | `OnFrame`, queries |
| Input and commands | Stream Deck, hardware panels, voice control (VoiceAttack), a command console | key bindings, command actions, `OnCommand` |
| Radio and reports | new radio traffic, text added to the watch officer's and the patrol reports | radio actions, report-text filters |
| Scripting host | the scripting host (section 12) exposes the API to `.lua` files: new mission triggers, dynamic campaign events, career rules | all of the above |
| File and data redirection | a mod manager that overlays mod folders virtually (no JSGME copying into the game folder) | file-open filter (plan step 5) |
| Debugging, testing | StateDump, CommandLog, LoadTimeLog and profilers as optional DLLs | events, queries |

## 4. How it works

### 4.1 Loading

Mods live in the game folder itself, so JSGME can install and remove them like any other files (user decision,
2026-12-20; [MOD_API_DECISIONS.md](MOD_API_DECISIONS.md)):

| What | Where | Name of the mod |
|---|---|---|
| a DLL mod | `<name>.sh3mod.dll` next to `sh3.exe` | `<name>` |
| its other files (ini, textures, sounds, data) | the folder `<name>\` next to `sh3.exe` | |
| a script mod | `Scripts\<name>\mod.lua` with its scripts and files | `<name>` |

- **Only files named `*.sh3mod.dll` are mod DLLs.** The game folder holds many other DLLs (the game's own,
  `d3d9.dll` from DXVK, `binkw32.dll`, `dbghelp.dll`, proxies like Prize Rules' `version.dll`); none of them is
  touched by the loader.
- At startup, after the community-patch options are read, `sh3.exe` finds the mods: every `*.sh3mod.dll` next to it
  and every `Scripts\*\mod.lua`. Before loading a DLL the host reads its PE header and refuses, with a log line, a
  DLL built for the other architecture ("built for x86" in the x64 build and the reverse).
- **Load order:** alphabetical by mod name (DLL and script mods in one list), unless the optional `[Mods]` section
  of `communitypatches.ini` gives an `Order=` list; mods it doesn't name follow alphabetically.
- For each DLL: `LoadLibrary`, then `GetProcAddress("SH3Mod_Init")`. A `.sh3mod.dll` without that export is
  refused and logged.
- The game calls `int SH3Mod_Init(const SH3ModApi* api, SH3ModInfo* info)`. The mod fills in `info` and registers
  its callbacks through `api`. A non-zero return, or a required API version above ours, unloads the mod with a log
  line and continues without it.
- At exit: `SH3Mod_Shutdown()` if exported, then `FreeLibrary` in reverse order.
- `[Mods] Disable=` turns a mod off without deleting it. `[Mods] Enabled=0` turns the whole system off.

The game already loads every `*.act` in its folder at startup (`CActLoader`, `SH3/input.cpp`). Mods stay separate
from that: an `.act` is an engine plugin with our C++ class layout; a mod is a C-ABI DLL. (The weather mod ships as
`weather.act` and attaches itself from a thread after it is loaded; under the API it would be an ordinary mod DLL.)

### 4.2 The header and versioning

```c
typedef struct SH3ModInfo {
    uint32_t    size;             /* sizeof(SH3ModInfo) as the mod was compiled */
    const char* name;             /* "Night Surface Attack" */
    const char* author;
    uint32_t    version;          /* the mod's own version, recorded in saves for simulation mods */
    uint32_t    apiVersion;       /* the SH3MOD_API_VERSION the mod was built against */
    uint32_t    flags;            /* SH3MOD_AFFECTS_SIM, ... */
    const char* const* after;       /* optional, null-terminated: mods to load after (section 10.5) */
    const char* const* conflicts;   /* optional: mods that must not run together with this one */
    const char* const* requiresOff; /* optional: our switches that must be off, "[Section] Key" */
} SH3ModInfo;

typedef struct SH3ModApi {
    uint32_t size;                /* sizeof(SH3ModApi) in this game build */
    uint32_t version;             /* SH3MOD_API_VERSION of this game build */
    /* registration */
    int  (*OnEvent)(int eventId, SH3EventFn fn, void* user);
    int  (*AddFilter)(int filterId, SH3FilterFn fn, void* user);
    int  (*ClaimOverride)(int overrideId, const void* callbacks, uint32_t size, void* user);
    /* queries, actions ... (section 5) */
} SH3ModApi;
```

- **Append-only.** New functions go at the end of `SH3ModApi`; nothing is removed or reordered. A mod checks
  `api->size` before calling a function newer than its own header.
- Every struct passed in either direction starts with its `size`. The side that receives it reads only the fields
  that both sides know.
- Plain C, `__cdecl`, fixed-width types, no C++ exceptions across the boundary, no CRT objects (`FILE*`, heap
  pointers) passed across. Strings are UTF-8 `const char*`, valid for the duration of the call.
- Licence: the header under the project licence (MIT No Attribution), so closed-source mods are fine. A mod keeps
  its own licence (the weather mod forbids copying it; that is the author's choice and unaffected).

### 4.3 Five kinds of calls

| Kind | Direction | Meaning |
|---|---|---|
| **Events** | game → mod | "this happened". The mod can look and act, but not change the event itself. |
| **Filters** | game → mod | "here is a value about to be used; return it, changed or not". Called at one source line each, in mod load order; several mods chain. |
| **Overrides** | game → one mod | "you own this part of the game": an exclusive role such as the weather provider. One mod per override; a second claim is refused. |
| **Queries** | mod → game | "tell me". Data is copied into a struct the mod provides. |
| **Actions** | mod → game | "do this": post a command, set weather, draw, play a sound, send a radio message, store save data. |

### 4.4 A sketch of a mod

```c
#include "sh3mod.h"
static const SH3ModApi* api;

static void Frame(void* user, const SH3EvFrame* ev) {
    SH3BoatState b; b.size = sizeof b;
    if (api->GetPlayerBoat(&b) == SH3MOD_OK)
        SendUdp(b.lat, b.lon, b.heading, b.depth);
}
static float MoonLight(void* user, float light, const SH3EnvContext* env) {
    return light + env->moonIllumination * 0.15f;
}
SH3MOD_EXPORT int SH3Mod_Init(const SH3ModApi* a, SH3ModInfo* info) {
    api = a;
    info->name = "Example"; info->version = 1; info->apiVersion = SH3MOD_API_VERSION;
    info->flags = SH3MOD_AFFECTS_SIM;            /* changes light, so it goes into the save's mod record */
    a->OnEvent(SH3EV_FRAME, (SH3EventFn)Frame, 0);
    a->AddFilter(SH3F_AMBIENT_LIGHT, (SH3FilterFn)MoonLight, 0);
    return SH3MOD_OK;
}
```

### 4.5 Hook points in our source

A hook point is a macro at one line, owned by the module where it sits:

```cpp
// EnvSim/SEnvMgr.cpp
float fogEnd = ...;
if (SH3MOD_FILTERING(SH3F_CREW_FOG_DISTANCE_SEA)) {      // one test when no mod filters it
    SH3CtxFog ctx = { sizeof(ctx), ... };                // built only when a mod has the filter
    fogEnd = SH3MOD_FILTER_F32(SH3F_CREW_FOG_DISTANCE_SEA, &ctx, fogEnd);
}
```

(As implemented in step 2 WP1, `ModApi/ModFilterHooks.h`; the first draft had a one-line macro taking the context,
which would build the context even with no mod.)

- The host (in `sh3.exe`) keeps one callback list per event and filter id, and one owner per override. Hooks in
  `sh3.exe` test the host's handler counts directly (`ModApi/ModHooks.h`). Hooks in the DLLs (from the moon-mod
  filters on) find the host through an `sh3.exe` export, `SH3Mod_GetHost`, with
  `GetProcAddress(GetModuleHandle(NULL), ...)`, the way our plugins already find `CP_GetInterface`. The export
  returns a fixed block (`SH3ModHostLink`: the handler counts and the runners), so a DLL looks it up once; with no
  mods its counts stay 0. Another exe (no export) means no mods. (The first draft proposed a Kernel.dll export; the
  existing exe export pattern is simpler.)
- The builds without the API (VC7.1) define the macros as the plain value (`fogEnd`) or nothing, so their code is
  unchanged. This is the pattern the community-patch hooks (`CommunityPatches/CPHooks.h`) already use.
- Each hook point gets a row in a hook table (in this directory, once implemented) with its id, its file, its
  meaning, its context struct and the API version that introduced it. That table is the contract.

## 5. The API surface (first draft)

### 5.1 Events

| Id | When | Payload |
|---|---|---|
| `SH3EV_FRAME` | once per rendered frame, after the simulation | real dt, time compression, paused, window active |
| `SH3EV_SIM_STEP` | once per simulation sub-step (at most 1 s of game time, `CGameSim::Action`) | game dt |
| `SH3EV_LOGIC_STEP` | once per 91 s mission-logic step | date, time |
| `SH3EV_RENDER` | during drawing, per layer: `3D_WORLD` (in the scene, with the camera), `3D_OVERLAY`, `2D_HUD`, `TOP` | drawing context and camera (only valid inside) |
| `SH3EV_DEVICE_LOST`, `SH3EV_DEVICE_RESET` | the graphics device was lost (Alt+Tab) / is back | – |
| `SH3EV_MISSION_START`, `SH3EV_MISSION_END` | a mission, patrol or career start / the player leaves it (also by Escape to the menu) | mission kind |
| `SH3EV_ENV_INIT` | the environment initialised for a new mission or a load | date, time, position, the weather the game picked, whether a load |
| `SH3EV_SAVE_BEGIN`, `SH3EV_SAVE_LOADED`, `SH3EV_SAVE_WRITTEN` | a save is about to be written (put the save data now) / after a load completed / a save was written | save folder (career patrol or single missions) and name, whether the simulation mods differ; the data through `GetSaveData` |
| `SH3EV_UNIT_SPAWNED`, `SH3EV_UNIT_REMOVED`, `SH3EV_UNIT_DESTROYED` | 3D unit created / released / sunk or shot down | unit handle, type, side |
| `SH3EV_NEW_CONTACT` | a new contact for the player | contact handle, sensor |
| `SH3EV_WEAPON_FIRED`, `SH3EV_EXPLOSION` | torpedo, shell, depth charge (rack or K-gun), bomb fired / exploded; also an attempt with nothing left to fire | kind, position, owner, ammunition left |
| `SH3EV_WEATHER_CHANGED` | the environment applied new weather | old/new weather state |
| `SH3EV_GROUP_ARRANGED` | a group (convoy) arranged its units | group handle, unit positions |
| `SH3EV_COMMAND` | a game command was executed (keyboard, menu, mod) | command id, arguments |
| `SH3EV_KEY` | a key binding the mod registered was pressed (window active) | binding id |
| `SH3EV_SHELL_IMPACT` | a shell, bomb or torpedo reached the water or a target | position, owner, target (if any), damage dealt |
| `SH3EV_UI` | a control the mod registered (declared in the menu ini) was clicked, hovered or changed | page, control id, value |

### 5.2 Filters (simulation-affecting unless marked)

Filters exist only where a mod needs them; this is the starting set, driven by sections 6 and 7. Each has a combine rule for
when several mods use it (section 10.2); section 11 lists the domains the catalogue will grow into.

| Id | Value | Context |
|---|---|---|
| `SH3F_AMBIENT_LIGHT`, `SH3F_LIGHT_COLOR` | the light level / sun-moon light colour the environment computed | date, time, sun and moon elevation, moon phase, weather |
| `SH3F_MOON_PHASE` | the moon phase used for the sky and the light | date |
| `SH3F_ENV_COLOR` | a colour the environment's colour table returns (water, wake, fog, sky) | colour slot, weather type, time |
| `SH3F_CREW_FOG_DISTANCE_OBJECT`, `SH3F_CREW_FOG_DISTANCE_SEA` | the visibility distances that limit visual detection | weather, light |
| `SH3F_SENSOR_RANGE` (per sensor kind: visual, hydrophone, sonar, radar) | the detection range / sensitivity of one sensor check | observer unit, target unit, depths, sea state, thermal layer, recent explosions |
| `SH3F_CRASH_DIVE_DEPTH` | the depth an AI order or the player's crash dive goes to | unit, sea depth under it |
| `SH3F_GROUP_SPACING`, `SH3F_GROUP_SLOT` | the spacing / one unit's slot when a group arranges (convoy lanes, stragglers) | group handle, unit, formation |
| `SH3F_WEATHER_TRANSITION` | the weather step the environment applies (when no weather provider owns the weather) | current and target weather |
| `SH3F_LIGHTNING` | whether the storm/lightning effect is on | weather |
| `SH3F_CLOUD_TEXTURE` (presentation) | the cloud texture picked for a weather type | weather type, the game's pick |
| `SH3F_ENV_PROFILE` | which environment set (the sea type: its sea and sky colour tables, `Data/Env/Env.cfg`) the sky and water use; asked when the scene loads; simulation, since the tables set the lights the AI and sensors read (step 2 WP5) | position, date |
| `SH3F_PRECIP_RENDER` (presentation) | the game's rain drawing: on/off, colour of head and tail, length, direction (snow look) | precipitation type and strength, wind, camera |
| `SH3F_REPORT_TEXT` (presentation) | the text of a report before it is shown: watch officer's weather report, patrol status report, contact report | report kind, the game's text |
| `SH3F_AMBIENT_VOLUME` (presentation) | the ambient sound level (the player's ambient loops and the wind gusts; SH3Sound `SdAmbient`, step 2 WP6) | listener inside/outside, depth |
| `SH3F_TEXTURE_LOAD` (presentation) | the format a texture is loaded with (compression on/off) | file name, format; to be designed together with any texture-cache work, so both agree on the format a texture ends up in |
| `SH3F_FILE_OPEN` (presentation, plan step 5) | the path a game file is opened from | requesting module |

### 5.3 Overrides (exclusive roles)

A filter adjusts one value; an override hands a whole decision to a mod. Overrides are exclusive (one owner per
role and scope, the first in load order; section 10.3), with two refinements:

- **Scope.** A role can be claimed for part of the game instead of all of it: `ClaimOverride(SH3OV_UNIT_AI,
  scope = {side: Allied, class: "Destroyer"}, ...)`. Scopes are side, unit class or type name, weapon type, sensor
  kind, or a list of unit handles. Two mods may own the same role for disjoint scopes (one mod's escort AI for
  destroyers, another's for corvettes); a claim that overlaps an existing one is refused like any second claim.
- **Delegation.** Every provider callback may return `SH3MOD_DEFAULT`, and the game's own logic runs for that call.
  A provider can take over only the cases it models (a sonar model that handles active sonar and leaves hydrophones
  to the game; a damage model that handles flooding and leaves the rest).

| Id | Scope | What the owner replaces | Example mods |
|---|---|---|---|
| `SH3OV_WEATHER` | – | weather generation (details below) | the Dynamic Weather Simulation |
| `SH3OV_CAMPAIGN` | – | campaign traffic: which groups exist, their routes and schedules, historical events, how the war goes | a dynamic campaign where the player's sinkings shift Allied routing; alternate-history wars |
| `SH3OV_UNIT_AI` | side, class, handles | an AI unit's decisions (patrol, search, attack, evade, give up), through the same orders the game's AI gives | escort tactics: hunter-killer groups, creeping attacks, ships that give up when out of depth charges |
| `SH3OV_WEAPON_GUIDANCE` | weapon type | how a torpedo, shell or bomb steers, runs and arms | pattern-running FAT/LUT torpedoes, acoustic homing, magnetic pistol models |
| `SH3OV_SENSOR` | sensor kind, side, class | the detection decision of one sensor check (section 11.7) | a physically simulated ASDIC, a realistic hydrophone model |
| `SH3OV_DAMAGE` | side, class | what a hit, explosion or collision does: compartments, flooding, fire, buoyancy, sinking | progressive flooding, fires, damage control as a crew duty |
| `SH3OV_CREW` | – | fatigue, morale, qualifications, injuries, efficiency of the player's crew | individual crew members, medical care, morale events |
| `SH3OV_CAREER` | – | renown, promotions, medals, assignments, flotilla and boat changes | historically accurate careers, transfers, courts-martial |
| `SH3OV_RADIO` | – | the radio traffic to the player: BdU orders, news, contact reports | historical BdU traffic, Enigma key changes, false intelligence |
| `SH3OV_AIRSTRIKE` | – | when, how many and what kind of aircraft attack | aircraft patrols that follow the Allies' real air cover by date and area |
| `SH3OV_TC_POLICY` | – | when and why time compression drops or is capped | smarter automatic drop, caps near ports and fast units |
| `SH3OV_MUSIC` (presentation) | – | which music plays when | music that follows the situation |
| `SH3OV_CAMERA_DIRECTOR` (presentation) | – | event and cinematic cameras | replays, cinematic torpedo hits |

Each role gets its callbacks and state structs in the hook table, like the weather provider's below. A provider
role is always a simulation role unless marked presentation (section 13). Filters on the same values still run on
the provider's result, so a moon mod's sensor filter still applies to a mod's own sonar model unless the provider
declares that it handles that effect itself (then the host skips those filters for its scope and logs it).

| Id | What the owner does | Callbacks |
|---|---|---|
| `SH3OV_WEATHER` | **The weather provider.** The game's own weather generation and its clock (`SEnvMgr::Animate`'s periodic update, `RandomWeather`) are skipped; the owner supplies the weather. | `Init(ctx)` at `SH3EV_ENV_INIT` (start weather of a mission or a load); `Update(ctx, gameDt, out SH3WeatherState*)` at the environment's update; `Release()`. With `[Mods] Enabled=0`, or the owner turning itself off (the weather mod's `Enabled=0`), the game's weather runs again. |

`SH3WeatherState` (all fields optional through a mask): wind speed and direction, the four wave parameter sets (the
environment's `m_waves`), wave height / scale, swell, fog distance, cloud type and cover, precipitation type (rain,
sleet, snow) and strength, lightning, air and water temperature (for reports; the game has no temperature itself),
pressure. The game applies it the way its own weather is applied, so fog, visibility, waves and the AI's sensors
see it.

### 5.4 Queries

- **Time:** game date and time, real time, time compression and its current cap, paused, window active.
- **Player boat:** position (lat/lon and scene x/z), heading, speed, depth, keel depth, damage summary, sea depth
  below, in port / in the harbour zone (the environment's port flag, which limits wind).
- **Units:** enumerate 3D units (`SH3_UnitFirst/Next`) and campaign units; per unit: type, class name, side,
  position, heading, speed, depth, damage, group, remaining ammunition by kind; merchant or warship, armed, hit
  points and damage fraction, group members and leader, the mod's per-unit data.
- **Contacts:** the player's contact list with sensor, bearing, range, age; the unit the player has locked
  (periscope, UZO, binoculars).
- **Environment:** the current `SH3WeatherState`; light level, sun and moon elevation, moon phase; the
  environment set in use; sea depth at a position; latitude band.
- **Camera:** the active camera's position, orientation, field of view and projection (what the weather mod reads
  from Kernel's `sCamera::activeCamera` today).
- **Map:** the grid square of a position, as the game writes it (`FormatPosition`).
- **Configuration and paths:** read a value from any game `.cfg`/`.ini` through the game's own file handling (so a
  mod reads its own `Sh-5.cfg` or `weather.ini` the way the game reads `main.cfg`); the game folder, the save
  folder of the active profile (the weather mod searches for it today), the mod's own folder.

All queries copy into a mod-provided struct with a size field. **Units and contacts are handles** (the engine's own
object IDs), never pointers: a handle to a sunk ship simply stops resolving.

### 5.5 Actions

- Post a game command (`SH3Commands::PostCommand` underneath). Commands go through the normal command system and
  are recorded like the player's own input.
- Cap time compression for this frame (through the time-compression manager's limit, like the game's own causes).
- **Weather:** `SetWeather(SH3WeatherState*)` for the weather provider (outside `Update` as well, e.g. after the
  user reloads the mod's ini).
- **Radio:** add a received radio message to the list (sender, title, text, date), with or without opening the
  radio screen and with or without the notice sound; print to the debug console.
- **Drawing** inside `SH3EV_RENDER`: text, filled rectangles, lines, bitmaps from a file in the 2D layers (in layout
  pixels with the Resolution work's UI scaling, or screen pixels); in `3D_WORLD`: textured quads, line lists and
  point sprites in world coordinates (snowflakes, rain streaks, markers), batched, with the game's fog applied or
  not.
- **Key bindings:** `BindKey(name, default keys)`; the user can rebind it in the ini; delivered as `SH3EV_KEY` only
  while the game window is active (replaces polling with `GetAsyncKeyState`).
- Set a game option the player could set (for example the hydrophone volume at mission start).
- **AI unit overrides** (kept until released, recorded like commands): hold a unit (throttle and rudder), hold its
  weapons, order it to a course, speed and distance, make another ship the group's leader.
- Add a line to the **message log** as a crew member (watch officer, radio operator, sonar man).
- **Spawn a prop** (presentation): a model from the game's library at a position relative to a unit (lifeboats,
  debris), removed with the unit or by the mod.
- **UI controls:** register a control declared in the menu ini, set its state (pressed, disabled, tooltip).
- **Per-unit data:** `SetUnitData(handle, key, value)`, saved with the mod's save data.
- **Console commands:** `RegisterCommand(name, fn)`.
- Play a sound file (2D or at a position).
- **Mod save data:** `PutSaveData(key, bytes)` / `GetSaveData(key)`, written next to the save and restored on load
  (section 13). The weather mod's `.wxs` file is exactly this.
- Log to the mod's own log file.

### 5.6 Rules

- **One thread.** All callbacks run on the main thread in a fixed order (load order). A mod with its own threads
  (a UDP server, a background weather planner) queues its work and touches the API only inside callbacks. API calls
  from other threads fail with `SH3MOD_E_THREAD`.
- **Drawing only inside `SH3EV_RENDER`.** Elsewhere the drawing actions fail. The game handles device loss; a mod
  recreates its own resources on `SH3EV_DEVICE_RESET`.
- **Determinism for simulation mods:** what a simulation mod decides must follow from the game state, the game's
  random generator (`api->Random()`) and its own state saved with `PutSaveData`. A mod may keep its own random
  generator (the weather mod's weather plan) if its state is in the save data. No wall-clock time and no file or
  network input in simulation decisions (logging and recordings are fine).
- **No re-entrancy surprises:** an action called from inside a filter is queued until the filter returns.

## 6. Driving the design: the Night Surface Attack project v1.43

The GWX KC 2.5 and OneAlex editions of v1.43 were compared with vanilla 1.4b (the Steam copy's DLLs, which are not
encrypted, and the reconstructed vanilla exe) by the scratch tool `sites.py`: every difference, the `sh5.act`
routine each hook reaches (through sh5.act's export names: v1.43 exports 1,121 labels), and the containing function
in our source through its `FUNCTION:` annotation. v1.25 (the version of MOON_MOD_FEASIBILITY.md) was run the same
way for comparison: **13 hooks into sh5.act in v1.25, 24 in v1.43**; v1.43 has 23 features (the PDF's list).

### 6.1 How the mod is built

- **`Sh5MainFlow`, called every step** from the start of `CGameSim::Action` (0x4d7190, through H.sie's code area).
  v1.25 also called it from `CCrewAI::Update` (0x4c2115); v1.43 still patches that site, but the tool didn't follow
  its path into sh5.act. Its routines handle the moon phase and horizon, light intensity and
  attenuation, the night-light factor, northern lights, weather type changes, crash depth in shallow water, the boat
  near the surface, shallow water, depth-charge turbulence, thermal layers, the year's effect on sensors,
  `updateSensors`, the VoiceAttack shared memory, and NaN clean-up.
- These routines **write their results straight into game objects** (light intensity and attenuation, sensor
  parameters, crash depth).
- **It finds those objects by capturing pointers while the scene loads** (`findPointersToObjects` in
  `CSceneLoader::Answer`, 0x4da697). A few more hooks capture one object or value each.

In API terms: **one per-step event, handles to a few well-known objects, and write access to a handful of
parameters** (which the API turns into filters at the places those parameters are used).

### 6.2 The hooks into sh5.act and their replacements

| Site (1.4b) | Our function | sh5.act routine | Feature | API replacement |
|---|---|---|---|---|
| sh3.exe 0x4d7190 | `CGameSim::Action` entry (game/scene.cpp) | `Sh5MainFlow` | most features | `SH3EV_SIM_STEP` |
| sh3.exe 0x4da697 | `CSceneLoader::Answer` (game/scene.cpp) | `findPointersToObjects` | object capture | queries, handles, filter contexts |
| sh3.exe 0x404697 | `CGame::HandleEscape` (SH3/Game.cpp) | `FreeSkyReflectEnvColorSafes` | clean-up when leaving a mission | `SH3EV_MISSION_END` |
| sh3.exe 0x4c5afa | `CUnitsReportTimeISMsg::OnReceive` (Mission/MisNet.cpp) | `handleMessagenetLoadErrors` | 22: CTD loading a save with messages for objects that no longer exist | **already fixed natively: MIS-26** (category A, always on in our build) |
| sh3.exe 0x5021f9 | `CWaterObject::RenderReflection` (game/WaterObject.cpp) | `handleSwitchFor5mCorrectionUnderwater` | 14: underwater-patch glitch below 5 m waves | **a candidate native fix** (section 6.4) |
| sh3.exe 0x51344e, 0x51346d | `SubCmd::ExecuteCmd` (sh3commands/InOutCmd/SubCmd.cpp) | `displayHydroSonarDebugOnConsole` | 12: sensor debug console | `SH3EV_COMMAND` + console print |
| sh3.exe 0x5148bd | `SoundCmd::ExecuteCmd` (sh3commands/InOutCmd/SoundCmd.cpp) | `handleHydrophoneVolToMax` | 23: hydrophone volume at maximum by default | `SH3EV_MISSION_START` + set game option |
| sh3.exe 0x5172d2 | `COrderAction::Execute` (sh3commands/InOutCmd/AI_SM_Actions.cpp) | `BlockCrashDepthInShallowWater` | 6: crash depth in shallow water | `SH3F_CRASH_DIVE_DEPTH` |
| Kernel.dll 0x1001a301 | `sTexture::Load` (Kernel/TEXMGR_dx.CPP) | `CheckSwitchTGACompressionOff` | texture compression off for TGA (for its environment and cloud textures) | `SH3F_TEXTURE_LOAD` |
| SimData.dll 0x100190a3 | `CUnitGroup::ArrangeGroupUnits` (SimData/Units.cpp) | `HandleStragglers` | 17: stragglers in convoys | `SH3F_GROUP_SLOT` / `SH3EV_GROUP_ARRANGED` |
| Sound.act 0x10007374 | `SoundInfo::Copy` (Sound/SSource.cpp) | `getAmbiantSoundController` | ambient level (thermal layers, interior) | `SH3F_AMBIENT_VOLUME` |
| SH3Sim.act 0x1000f132 | `wpn_DCRack::Drop` (SH3Sim/DCRack.cpp) | `CheckOutOfDCRack` | 15: escorts out of depth charges | `SH3EV_WEAPON_FIRED` (+ `SH3F_SENSOR_RANGE` to numb their sensors) |
| SH3Sim.act 0x100109f6 | `wpn_KGun::Fire` (SH3Sim/KGun.cpp) | `CheckOutOfDCKGun` | 15 | (same) |
| SH3Sim.act 0x1001ff5c | `amun_DepthCharge::Update` (SH3Sim/DepthCharge.cpp) | `RegisterDCExplosion` | 7: depth-charge turbulence on sensors | `SH3EV_EXPLOSION` |
| SH3Sim.act 0x10030de5 | the unit physics update (near `CSimUnitBase::Update`, SH3Sim/SimUnit.cpp) | `CorrectDeltaForFastUnitsTC` | 16: time compression fix (see 6.3) | `SH3EV_SIM_STEP` + unit query + cap time compression |
| EnvSim.act 0x10001be3, 0x10001c37 | `Clouds::Action` (EnvSim/Clouds.cpp) | `safeCurrentWheatherType` | 5, 20: weather type, multi cloud | `SH3EV_WEATHER_CHANGED`, `SH3F_CLOUD_TEXTURE` |
| EnvSim.act 0x10002ef8 | `EnvColors::GetColorAt` (EnvSim/EnvColors.cpp) | `HandlePhosphoricVisualEffectAndSafeAmbientShipWakeColor` | 18: phosphorescent water | `SH3F_ENV_COLOR` (+ `SH3F_SENSOR_RANGE` for the detection risk) |
| EnvSim.act 0x100056e3, 0x1000571f | `Rain::BeforeRender` (EnvSim/Rain.cpp) | `setSnowFlakeColorHead`, `setSnowFlakeColorTailAndLength` | 21: snow | `SH3F_PRECIP_RENDER` |
| EnvSim.act 0x100089b3 | `SEnvMgr::UpdateTime` (EnvSim/SEnvMgr.cpp) | `FixEnvDate` | 3: moon/date after a reload | **already fixed natively: GC-16**, `[Stability] FixEnvDateAfterLoad=1` (2026-12-01) |
| EnvSim.act 0x1000c7d1 | `SEnvMgr::Update` | `HandleCrewDetectionDistanceFogObject` | 5: crew night vision | `SH3F_CREW_FOG_DISTANCE_OBJECT` |
| EnvSim.act 0x1000c7eb | `SEnvMgr::Update` | `HandleCrewDetectionDistanceFogSea` | 5 | `SH3F_CREW_FOG_DISTANCE_SEA` |

Self-contained edits (the mod's own code, no sh5.act call), from v1.25 and still present:

| Site (1.4b) | Our function | Purpose | API replacement |
|---|---|---|---|
| Kernel.dll 0x10006afe | `UpdateLightColor` (Kernel/Lights.cpp) | 1/4: moonlight and northern-lights colour | `SH3F_LIGHT_COLOR` |
| SimData.dll 0x100193e9 | `CUnitGroup::AutoArrangeGroupUnits`, the 500 m constant | 2: convoy lane spacing | `SH3F_GROUP_SPACING` |
| SH3Sim.act 0x1001e667 | `cmdr_AIUnit::Update` (SH3Sim/AIUnit.cpp) | captures a per-unit value (+0xc0) | a unit query |
| sh3.exe 0x4d919c | `CGameSim::DrawMuseum` (game/scene.cpp) | not traced; drawing-related | to be traced before the API is frozen |
| EnvSim.act `SEnvMgr::Animate` (0x1000dc9e, 0x1000dcba, 0x1000ddbe), `RandomWeather`, `UpdateTime` and code caves | weather transitions (feature 5), built on Stiebler's weather cave | `SH3F_WEATHER_TRANSITION`; overlaps our native `[Stiebler] FoggyStormsWeather` |
| sh3.exe: H.sie's `.pcode` area | changes to H.sie hook bodies | our H.sie features are native; checked per option when ported |

Multi environments (feature 19) and multi cloud (20) work through the per-step routine and the captured objects
(swapping environment data and cloud textures); in the API they are `SH3F_ENV_PROFILE` and `SH3F_CLOUD_TEXTURE`.
The mod also **removes several GWX/H.sie patches**; under the API it declares which of our switches it needs off,
and the host logs a warning if they are on.

### 6.3 The time-compression fix and the "no aircraft above 256x" reports

The PDF's feature 16: "With higher TC rates airplanes might overfly you without detection ... a community
recommendation is a maximum TC of 128 ... With this fix you can run at higher TC's (TC 2048)." The routine
`CorrectDeltaForFastUnitsTC` checks each unit's speed; for a fast unit (an aircraft) within a configured distance of
the player while the compression is above a threshold, it caps the time compression. So the aircraft do spawn at
high compression (as our reading of `UpdateAirStrikes` showed); the problem is that they are not *detected*. The
cause of the missed detection in the game itself is not traced yet; it is a candidate for a real fix (section 17),
which would make the mod's cap unnecessary. Under the API the mod's approach is a per-step check plus a
time-compression cap.

### 6.4 Not everything should go through the API

Three of the mod's features fix bugs in 1.4b rather than add behaviour:

| Feature | Status in our build |
|---|---|
| 3: moon and environment date wrong after a reload (`FixEnvDate`) | **already fixed:** GC-16, `[Stability] FixEnvDateAfterLoad`, default 1. Our fix and the mod's do the same thing: copy the game's year/month/day into the environment's date after a load. |
| 22: CTD loading a save whose messages refer to objects that no longer exist | **already fixed:** MIS-26 (`CUnitsReportTimeISMsg::OnReceive` and `CEventsStateISMsg::OnReceive` consume a message for an unknown ID), category A. |
| 14: underwater-patch visual glitch below 5 m waves | **not in our build;** a candidate stability fix, switched like the others, with credit to Rik007 |

Features 15 (escorts out of depth charges stalking forever) and 16 (missed aircraft detection at high compression)
look like 1.4b behaviour problems too; whether they get a native fix is the user's decision (section 17).

### 6.5 Result

About **20 API elements** cover v1.43: the events `SIM_STEP`, `MISSION_START/END`, `EXPLOSION`, `WEAPON_FIRED`,
`WEATHER_CHANGED`, `GROUP_ARRANGED`, `COMMAND`; the environment, time, player, unit and camera queries; the filters
for light colour, ambient light, moon phase, environment colour, the two crew fog distances, sensor range,
crash-dive depth, group spacing and slot, weather transition, cloud texture, environment profile, precipitation
rendering, ambient volume and texture loading; the actions to cap time compression, print to the console and set
the hydrophone volume. The handler logic (sh5.act's .text is 25 KB in v1.43) would be rewritten against those; the
VoiceAttack shared memory stays inside the mod unchanged.

### 6.6 Cross-check with H.sie and Stiebler

Our native H.sie and Stiebler features (`src/.../CommunityPatches/`) are a third test of generality. Their hook
macros in `CPHooks.h` already sit at the same kind of places: the start and end of `CGameSim::Action`, the
in-range test, the night fog factor, closest-contact time-compression modes, sensor state updates, radio
reports. Before freezing API 1.0, each CP hook should be checked against the filter list: a CP feature that could
not have been written as a mod shows a gap in the API. The CP features stay native; the check is only for coverage.

## 7. Driving the design: the Dynamic Weather Simulation v0.4

### 7.1 What it is

`weather.act` (3.4 MB, VS2015+ x86, most of it climate data) replaces OneAlex Extended 1.5.2's weather with a
simulation of moving lows and highs (warm and cold fronts, tropical cyclones, showers, thunderstorms, fog), driven
by ERA5 climate data per sea area and month, IBTrACS cyclone tracks and LIS/OTD lightning data. It adds snow and
sleet drawn by the mod itself, a three-line watch officer's weather report, weather in the patrol status report,
coastal and BdU weather broadcasts as radio messages (with forecast errors of the period), BdU calls when the
player doesn't report, a weather save file `<save>.wxs` next to each save, a chronicle and a log. Its licence
forbids copying any part of it; porting is entirely the author's call, and the API only has to make it possible.

### 7.2 How it attaches today

The mod changes no files. It is loaded as an `.act`, starts a thread, waits for EnvSim.act, **compares the bytes at
each site with OneAlex 1.5.2's** and refuses with a log line if they differ, then patches the code in memory
(`VirtualProtect`, `FlushInstructionCache`). For its drawing it hooks Direct3D 9 itself (`Direct3DCreate9` →
`IDirect3D9::CreateDevice` → the device's function table and `Present`). It also installs its own crash handlers
(`AddVectoredExceptionHandler`, `SetUnhandledExceptionFilter`) to report whether it was involved, polls keys with
`GetAsyncKeyState`, and searches for the profile's save folder. All of this is in its own log strings, which name
every site.

### 7.3 Its sites and what replaces them

| Site (OneAlex 1.5.2 = 1.4b layout) | Our function | What the mod does there | API replacement |
|---|---|---|---|
| EnvSim+0xDCBA | `SEnvMgr::Animate` (EnvSim/SEnvMgr.cpp) | takes over the weather clock ("instead of the OneAlex clock", a 10-game-minute step); refuses if the jump there doesn't lead to OneAlex's cave | `SH3OV_WEATHER`: `Update` |
| EnvSim+0xD3B0 | `SEnvMgr::Init` | the start weather of a mission or a load | `SH3OV_WEATHER`: `Init`, `SH3EV_ENV_INIT` |
| EnvSim+0x9C22 | `SEnvMgr::RandomWeather` | the storm/lightning switch | `SH3WeatherState.lightning` / `SH3F_LIGHTNING` |
| EnvSim+0x5510 | `Rain::BeforeRender` (EnvSim/Rain.cpp) | hides the game's rain lines (only those; map lines untouched); reads the rain vertex buffer for the direction | `SH3F_PRECIP_RENDER` |
| EnvSim fields: `m_waves[4]` (+0x1A4), the port-zone flag (+0x3FC), the pause flag, wave height (+0x260), the water object's wave scale (+0x370) | – | writes the weather into the environment; reads pause and port state; waits for the game to recalculate the waves | `SetWeather(SH3WeatherState*)`; queries for pause, port zone |
| EnvSim 0x100088C0 | `SEnvMgr::GetWeather` | the getter the watch report uses | environment query |
| sh3.exe 0x491BE0, sprintf at 0x491CCB | `CRadioReports::Report` (Menu/RadioReports.cpp) | replaces the watch officer's weather sentence with its own three lines | `SH3F_REPORT_TEXT` (watch report) |
| sh3.exe 0x491500 | `CRadioReports::SendPatrolReport` (the common end, with and without sinkings) | adds the weather to the patrol status report | `SH3F_REPORT_TEXT` (patrol report) |
| sh3.exe 0x4917D0 | `CRadioReports::ShowRadioMessage` | adds weather broadcasts and BdU messages to the list without opening the radio screen | radio action |
| sh3.exe 0x448AA0 | `FormatPosition` (SH3/Pages/MenuUtils.cpp) | grid squares for its messages | map query |
| Kernel.dll `sCamera::activeCamera` (export) | – | the camera for its snowflakes | camera query |
| d3d9: `CreateDevice`, the device table, `Present` | – | draws snow and its rain; stops drawing on device loss and Alt+Tab | `SH3EV_RENDER` `3D_WORLD` + 3D drawing actions; `SH3EV_DEVICE_*`; `SH3EV_FRAME` (window active) |
| its own thread, crash handlers, key polling, save-folder search, byte checks | – | infrastructure | main-thread events; the host's crash attribution; key bindings; save events with paths and `PutSaveData`; API version negotiation |

### 7.4 What the weather mod adds to the API

Relative to the moon mod, the weather mod needs three things the first draft didn't have: **an exclusive weather
provider** (it replaces a whole subsystem, not a value), **3D drawing in the world** (precipitation the game can't
draw), and **radio and report text** (its output is mostly text in the game's own reports and radio list). Its save
file maps directly onto mod save data. Everything it finds today by byte comparison, object offsets and its own
d3d9 hooks becomes a query, an event or an action. It also shows how much infrastructure a binary mod has to carry
(a thread, two crash handlers, Direct3D hooking, a save-folder search) that the host would provide.

## 8. Driving the design: SH3 Prize Rules v0.3.4 and the SH Mod Loader

### 8.1 What it is

Prize Rules lets the player follow the prize rules: signal a merchant to stop, signal the intent to sink her, fire
warning shots, and have her crew surrender and take to the boats. The odds depend on the year, whether she is armed,
the other ships of her group, an escort within 15 km and the distance to the U-boat; a refusing ship runs, may send
an SSSS call, and can still be made to give up by deck-gun hits. A surrendered ship stops for good, silences her guns
and lowers 4 to 8 lifeboats. The package also carries data files (two order-card buttons in `menu_1024_768.ini`,
their texts, two icons, a test mission) and OneAlex's optional JFO mod merged in. No licence is stated for the mod;
its ship categories come from BlinkingApe's SH3 HTML Recognition Manual (MIT).

### 8.2 How it attaches today: a small mod host of its own

The code is in **`version.dll`**, a proxy for the Windows DLL of that name that the game loads at start (built with
MinGW, using MinHook). It forwards the 16 real exports and then acts as a general **"SH Mod Loader"**:

- a table of named hooks, each with its module, the stock bytes expected at the site, and a description; a hook
  whose bytes differ ("patched by another mod?") is not installed, and the log says so;
- three hook styles: code patches, **vtable-slot replacements** (a page's `Message`/`Action`, a crew task's
  `Update`), and MinHook detours of Kernel exports; a watcher on `LoadLibraryExW` installs hooks in `.act` files
  when they load;
- `sh-modloader.ini` with `[General] Enabled`, a `[Features]` switch per feature and a section of parameters per
  feature; `sh-modloader.log` with every installed hook and every decision; a test-command file
  (`sh-modloader_cmd.txt`) and a test mode that quits after a set time;
- probes that count calls of Kernel, MissionEngine and property functions, including probes for a
  "re-implemented" MissionEngine.dll and property.dll (different prologues; they do not match our builds, so
  another rebuild).

This package switches on only `Prize`, but the same DLL contains **twelve more features** (8.5). The loader is,
in effect, an independent version of what section 4 proposes, built on addresses: the author already thinks in
named hooks with descriptions, per-feature switches and a log of decisions.

### 8.3 The Prize sites and what replaces them

Sites in OneAlex 1.5.2's binaries, which have the 1.4b layout (found by the stock bytes in the loader's table).

| Hook | Site | Our function | What the mod does | API replacement |
|---|---|---|---|---|
| `hud_event` | sh3.exe vtable slot 0x524cfc → 0x47dd10 | `CPageLayout::Message` (SH3/Pages/PageLayout.cpp) | the two flag buttons on the watch officer's order card | **UI control events** for mod controls declared in the menu ini (new, 8.4) |
| `prize_throttle_a` | SH3Sim 0x1001d0e4, the `SetThrottle` call | `cmdr_AIShip::Navigate` (SH3Sim/AIShip.cpp) | a held ship: throttle 0; also the lifeboat timer | **AI unit override**: hold (new) |
| `prize_throttle_b` | SH3Sim 0x1001da11 | `cmdr_AIShip::AvoidCollisions` | (same) | (same) |
| `prize_rudder_a`, `_b` | SH3Sim 0x1001d06b, 0x1001d9e9 | `Navigate`, `AvoidCollisions` | a surrendered ship: rudder 0 | AI unit override: hold |
| `prize_fire_ebx` | SH3Sim 0x100181eb, read of the weapons-free flag (+0xdd) | `cmdr_AIFight::FireControl` (SH3Sim/AIFight.cpp) | a held ship's guns stay silent | AI unit override: weapons hold |
| `prize_fire_ebp` | SH3Sim 0x10017e86 | `cmdr_AIFight::ShareContact` | (same) | (same) |
| `prize_fire_edi` | SH3Sim 0x1001a2b6 | `cmdr_AIShip::ChooseTarget` | (same) | (same) |
| `prize_splash` | SH3Sim 0x10020831 | `amun_Shell::Update` (SH3Sim/Shell.cpp) | our shell lands within 300 m of a merchant: the stop roll | `SH3EV_SHELL_IMPACT` (water, position, owner) |
| `prize_hit` | SH3Sim 0x10020a0d | `amun_Shell::Update` | our shell hits a merchant: the surrender roll from her damage | `SH3EV_SHELL_IMPACT` (hit, target) + damage query |
| (no hook) | the scene graph and Kernel's object library | – | clones lifeboat models from the library's templates and attaches them next to the ship | **spawn a prop** action (new) |
| (no hook) | the message log | – | "Signalling ... to stop", "... is transmitting SSSS" as watch officer or radio operator lines | **message-log** action (new) |
| (no hook) | the locked target, unit internals | – | the ship the player has locked; merchant or warship, guns, hit points, damage, group, side, escorts nearby | target-lock query (new); unit queries |

Beyond these hooks, the mod drives ships through their AI: a refusing ship is ordered away at full speed (20 km),
and when the lead ship of a convoy heaves to, the lead passes to another ship and back when she is released.

### 8.4 What Prize Rules adds to the API

The first mod of the three that adds **player interaction with AI units**. New elements:

- **Mod UI controls on existing pages.** The menu ini is data, so a mod can already add a button to a page (as this
  one does); what it lacks is a way to receive the click. The host routes events of controls whose ids a mod has
  registered (`RegisterUiControl(page, id)`) to `SH3EV_UI` (click, hover, value) and lets the mod set the control's
  state (pressed, disabled, tooltip). This makes a part of section 11.8's "new menu pages" reachable cheaply: new
  controls on existing pages, though still not new pages.
- **AI unit overrides** (actions on one unit, kept until released): `UnitHold(handle, throttle, rudder)`,
  `UnitWeaponsHold(handle, on)`, `UnitOrder(handle, course, speed, distance)` (run away), `GroupSetLeader(group,
  unit)`. The host applies them at the places the mod patches today (the throttle and rudder calls of
  `Navigate`/`AvoidCollisions`, the weapons-free reads) and records them like commands, so they are part of the
  replay.
- **`SH3EV_SHELL_IMPACT`:** a shell, bomb or torpedo reached water or a target: position, owner, target if any,
  damage dealt. (A wider form of section 5.1's `SH3EV_EXPLOSION`.)
- **Target lock query:** the unit the player has locked in the periscope, UZO or binoculars.
- **Unit classification queries:** merchant or warship, armed, hit points and damage fraction, group and its
  members, side; the game's own type (the mod uses its own recognition table today).
- **Spawn a prop:** create a model from the game's library at a position relative to a unit (lifeboats, debris,
  flags), presentation only, removed with the unit or by the mod.
- **Message log:** add a line to the message log as a crew member (watch officer, radio operator).
- **Per-unit mod data:** `SetUnitData(handle, key, value)` kept with the unit and saved with the mod's save data, so
  "she surrendered" survives a save and a load. (The mod keeps a fixed table today, "held table full".)
- **Console and test commands:** `RegisterCommand(name, fn)` for the debug console, replacing the command file.
- **Tunables:** its `[Prize]` parameters are exactly the named settings of section 11.3.

### 8.5 The loader's other features (inactive in this package)

The same DLL carries features the author switches on elsewhere. They are a further coverage test (sites in OneAlex
1.5.2's exe and DLLs):

| Feature | What it does | Sites (our functions) | API elements |
|---|---|---|---|
| `TypeIn` | type a course or speed into boxes on the HUD | `CPageLayout::Message`/`Action`, a helm crew task's `OnMessage` (Mission/CrewAI.cpp), `KeyCmd::Update` (no hotkeys while typing) | UI controls, text input focus, post command |
| `SpeedHold`, `CourseHold` | hold a speed by trimming the throttle; hold a bearing (right click on the course dial) | the order switch in `SubCmd::ExecuteCmd`, crew task `Update` slots (CrewAI.cpp), the dial's click and drawing | `SH3EV_COMMAND`, `SH3EV_SIM_STEP`, post command, UI events on dials |
| `RealNav` | sun sights with a sextant, real Marinequadrat grid names, an odometer saved as `<save>.odo`, the HUD speed with one decimal | `CPageNavigationMap::Message`/`Action`, `CMapGrid::GetName`, `CMapWaypoint::AddPattern` (patrol patterns), `CMapTools::InstantSave`/`OnReceive` (map save and load), `CPageLayout::UpdateDials` | map query and a `SH3F_GRID_NAME` filter, `SH3F_HUD_TEXT`, mod save data |
| `Curvature` | earth curvature: every 3D object lowered by d²K, the sea shader and particle shaders adjusted, far distance and world fog scaled | `CWaterObject::SetupShaders`, Kernel `sCamera::LowRender`/`ProjectToViewport`, Particles.act glow, the particle shader text | renderer-level (section 11.8): a vertex-transform hook belongs to the stage-4 renderer |
| `FogCap` | visual detection limited to the fog actually drawn, for the crew and the AI | `CSensorsCtl::Detect`, `CSensorsCtl::Action` (Sensors/Sensors.cpp), the AI visual sensor range check in SH3Sim | `SH3F_CREW_FOG_DISTANCE_*`, `SH3F_SENSOR_RANGE` (already there) |
| `DetTest` | logs sightings by distance | the crew's sensor roll | `SH3EV_NEW_CONTACT` + queries |
| grid drawing | nav-map grid to the 4th digit, scales, colours of the grid, equator and meridian | `CMapView::DrawTerrain`, `CMapView::DrawScale` (Menu/NavMap.cpp) | tunables for colours; a map-overlay render layer (new) |
| `Optics` | UZO and binocular bearing strips, a gyro strip in the attack periscope, the periscope lamp, periscope drive limits | `DrawDial` (SH3/Pages/MenuUtils.cpp), `CPeriscopeView::DrawCompass`, `CPageExterior::Draw`, `CPageInterior::Draw`, CameraBehavior `RestrictedRotation` | 2D render layers per page, `SH3F_CAMERA` |
| `Engine` | electric-motor throttle presets per boat, read from the boat's cfg | SimData's `[EngineProperties]` reader, `SetThrottle`, the propulsion init | `SH3F_THROTTLE_PRESET` (new), config query |
| `Lighting` | interior light colours by day, night and silent running | SH3Controllers `InteriorLight::Update` | `SH3F_LIGHT_COLOR` with a context for interior lights |
| `MapText` | font and scale of the map tool labels; no "0.0" on the ruler | `DrawValue`, `CMapRuler::Draw` (Menu/MapTools.cpp) | tunables, `SH3F_HUD_TEXT` |

Most of these fall in domains section 11.2 already lists; new are the map-overlay layer, text-input focus, dial UI
events, the grid-name filter and the throttle presets. Curvature is the one that needs the renderer.

## 9. Two mods at once

As binary patches, the two mods coexist only by **layering on exact bytes**:

- The weather mod targets OneAlex Extended 1.5.2, whose own EnvSim.act already contains an older moon-mod release
  (its hooks at 0x10001be3, 0x10001c37, 0x100089b3, 0x1000c7d1, 0x1000c7eb). It checks the bytes at each of its
  sites and refuses (or degrades) if they differ.
- At `SEnvMgr::Animate` 0x1000dcba both mods work on the weather clock: the jump there leads into the weather cave
  at 0x10014a1b, whose contents the moon mod rewrites (its weather transitions, feature 5), and the weather mod
  redirects the jump to itself, refusing unless it still leads to 0x10014a1b. With both, the moon mod's
  transitions are silently bypassed.
- Both touch `Rain::BeforeRender`: moon mod v1.43 inside it (snow colour and length, +0x1d3 and +0x20f), the weather
  mod at its entry (hiding the game's rain lines). The weather mod's log has a fallback for "different bytes" there.
- Whether a new moon-mod release keeps the weather mod's byte checks passing is luck, and neither author can test
  every combination.

Through the API:

- The weather mod claims `SH3OV_WEATHER`. The moon mod's weather transitions (`SH3F_WEATHER_TRANSITION`) are then
  simply not called (no game weather generation to filter), which is the right outcome: one model owns the weather.
  The host logs that.
- The moon mod's light, moon, fog-distance and sensor filters run on the weather the provider set, so moonlight and
  night detection follow the weather mod's clouds and fog.
- Both may filter `SH3F_PRECIP_RENDER`; they chain in load order (the weather mod hiding the game's rain, the moon
  mod's snow colours then having nothing to colour). A mod can read in the context whether a provider owns the
  weather and step back.
- Each has its own save data; both are recorded as simulation mods.

**Prize Rules with the other two:** its sites don't overlap theirs. The bytes it checks in sh3.exe and SH3Sim.act
are unchanged in the moon mod's OneAlex edition, the weather mod patches other functions, and neither ships the menu
or message files Prize Rules replaces. So the three can run together today, but only by luck of where each one
patches: a fourth mod that touches `CPageLayout::Message` or the AI throttle calls would break it with "bytes
differ". Through the API all three are ordinary registrations: Prize Rules' AI overrides and UI controls touch
nothing the other two use.

## 10. When mods hook the same thing

With binary patches, two mods that change the same code overwrite each other's bytes: the one installed last wins,
often by crashing. With the API every claim goes through the host, so the host knows about all of them and applies
rules. The rules depend on the kind of call.

### 10.1 Events: no conflict

Every mod that registered for an event gets it, in load order. Two mods listening to `SH3EV_SIM_STEP` or
`SH3EV_SAVE_LOADED` both run.

### 10.2 Filters: each hook has a combine rule

Passing a value from mod A to mod B would make the result depend on the order in subtle ways. So every filter in the
hook table carries a **combine rule**, and the host applies it:

| Rule | Meaning | Order matters? |
|---|---|---|
| **multiply** | each mod returns a factor (1.0 = no change); the host multiplies the factors and applies them to the game's value | no |
| **min** / **max** | each mod proposes a value; the most restrictive one wins | no |
| **chain** | each mod gets the previous mod's result, in load order (for values that can't be combined arithmetically) | yes |
| **replace** | one value only; a second mod's filter is refused with a log line (rare; an exclusive role should be an override instead) | – |

Every filter callback also receives the game's original value and the value so far, so a mod can see that another
mod already changed something and step back (the moon mod's snow colouring doing nothing when another mod has hidden
the game's rain).

The combine rules for the filters of section 5.2:

| Filter | Rule | Why |
|---|---|---|
| `SH3F_AMBIENT_LIGHT`, `SH3F_CREW_FOG_DISTANCE_*`, `SH3F_SENSOR_RANGE`, `SH3F_GROUP_SPACING`, `SH3F_AMBIENT_VOLUME` | multiply | independent effects (moonlight, a thermal layer, a turbulence penalty) compose as factors |
| `SH3F_CRASH_DIVE_DEPTH` | min | the shallowest safe depth wins |
| `SH3F_LIGHT_COLOR`, `SH3F_ENV_COLOR`, `SH3F_GROUP_SLOT`, `SH3F_WEATHER_TRANSITION`, `SH3F_LIGHTNING`, `SH3F_CLOUD_TEXTURE`, `SH3F_PRECIP_RENDER`, `SH3F_TEXTURE_LOAD`, `SH3F_FILE_OPEN` | chain | structured values; later mods refine earlier ones |
| `SH3F_REPORT_TEXT` | chain | each mod appends or rewrites lines; the order of the lines follows the load order |
| `SH3F_MOON_PHASE`, `SH3F_ENV_PROFILE` | replace | one answer only; a second mod wanting it is a real conflict |

### 10.3 Overrides: one owner, chosen by the user

An exclusive role (the weather provider) goes to the first mod in the `[Mods]` load order that claims it. A later
claim is refused, and both the mod and the log are told: "Weather provider: DynamicWeather; RealWeather refused." The
refused mod decides what to do: run without that part, or turn itself off with a message. The user picks the winner
by reordering the list; nothing has to be uninstalled.

### 10.4 Actions: the host merges them

- **Time-compression caps:** the lowest cap wins, as with the game's own causes (128x and 512x give 128x).
- **Setting the weather:** only the weather provider may, so there is nothing to merge.
- **Radio messages, console and log lines, drawing:** all kept. Drawing is ordered by layer, then load order.
- **Key bindings:** if two mods want the same key, the first keeps it, the host warns at startup, and the user
  rebinds in the ini.
- **Game options** (the hydrophone volume): the last mod in load order wins, with a log line when two mods set the
  same option differently.
- **Save data** is stored per mod name, so mods can't overwrite each other's data.

### 10.5 Declarations in the mod info

`SH3ModInfo` gets three optional lists, checked by the host at startup:

- `after`: mods this one must load after (when the order of chained filters matters to it);
- `conflicts`: mods that must not run together with this one (the host refuses the later one and shows the reason
  once on screen);
- `requiresOff`: our switches that must be off (`[Stiebler] FoggyStormsWeather`); the host warns if one is on.
  (2026-12-31, user decision: the host turns a listed on/off switch of the community patches' option table off
  for the session and tells the player; `[Stability]` switches, `[General]` and non-switch options only warn.
  MOD_API_GUIDE.md "Declarations".)
- `requiresOn` (not built; may be needed later, 2026-12-31): the counterpart for a mod that needs a switch on. No mod
  needs it yet, so it waits for the first one that does. Points decided in discussion so far:
  - a new `SH3ModInfo` field after `requiresOff` (sh3mod.h stays append-only; a mod built without it has none);
  - the host turns the switch on for the session through the same path as `requiresOff` (`ForceSwitchOff`'s
    counterpart in CommunityPatches) and tells the player; the switch's own parameters keep the player's values,
    or their defaults;
  - nothing is turned on while the community patches are off (no `communitypatches.ini`, or `[General]
    Enabled=0`: the player chose the plain game), only a warning; `[General]` stays off-limits;
  - one mod's `requiresOff` against another's `requiresOn` for the same switch: the later mod in `[Mods] Order`
    is refused, as with `conflicts`, and the startup message says why;
  - `[Stability]` switches: a warning only, as for `requiresOff` (each image reads them as it loads).

### 10.6 The conflict report

At startup the host writes one `[Mods]` section to the log: each mod with its version and load-order position, every
hook used by more than one mod with its combine rule, every refused override, key collision, declared conflict and
switch warning. When a player reports "my moon looks wrong", that section shows which other mods touched the same
values.

### 10.7 What the API can't settle

Two mods whose ideas are incompatible, both within the rules: two different thermal-layer models that both multiply
sonar range give a double effect. The host can't know the two factors model the same thing. It makes the overlap
visible (the conflict report lists both on `SH3F_SENSOR_RANGE`) and authors can declare `conflicts`; deciding which
model is right stays with authors and players. The hook table therefore states what each filter means ("a factor for
environmental effects on sonar"), and the API documentation asks authors to declare models that overlap.

### 10.8 Applied to the two mods

The weather mod owns the weather. The moon mod's light, fog and sensor filters multiply with any other mod's and act
on the weather mod's weather. Both refine the rain look through the chained precipitation filter, the moon mod seeing
that the game's rain is hidden. Both cap time compression and the lower cap wins. No bytes are shared and nothing
depends on load luck.

## 11. Coverage: beyond these mods

The moon and weather mods shaped the first draft of the filter list (Prize Rules added to it, section 8). The general machinery (events, queries, actions, overrides,
save data, drawing) is not specific to them, but the **filters** (the points where a mod changes behaviour) are. This
section widens the catalogue so the API's domains and naming are planned for what modders have actually changed.

### 11.1 The evidence: every hard-coded mod we know

Data files (`.cfg`, `.sim`, `.zon`, `.dat`, missions, textures, sounds) are already open to modders and need no API.
What needs one is behaviour in the code. For that, the best available evidence is the list of hard-coded changes the
community has made over the years, all of which we have analysed:

| Source | Hard-coded changes | Where documented |
|---|---|---|
| H.sie V16B1 | 29 features | [community-patches/INVENTORY.md](../community-patches/INVENTORY.md) |
| Stiebler 4C | 15 features | INVENTORY.md |
| Tycho v3 | 26 option groups (colours, sizes, digits, render limit, reticle, sea foam, mouse) | INVENTORY.md |
| GWX's own exe and DLL edits | 5 | INVENTORY.md |
| Night Surface Attack v1.43 | 23 features | section 6 |
| Dynamic Weather Simulation v0.4 | one replacement subsystem plus radio and reports | section 7 |
| Prize Rules v0.3.4 and the SH Mod Loader | prize rules (AI control, UI buttons, lifeboats), plus 12 other loader features | section 8 |

About 115 changes in all. The first three are native features in our build already (`communitypatches.ini`), which
makes them a check: **each of them should be expressible as a mod** through the API, even though they stay native.

### 11.2 Domains, demand and the hooks for them

"Covered" = in section 5 already; "to add" = proposed here, named but not yet specified in detail.

| Domain | What known mods changed | Covered | To add |
|---|---|---|---|
| Environment, weather | moon, light, northern lights, night vision, bad-weather and foggy-storm fixes, weather meter, snow, phosphorescence, multi environments and clouds, a whole weather model | light, moon, colour, fog, weather provider, precipitation, cloud, profile filters; environment queries | – |
| Sensors, detection | WO/WP range inaccuracy, hydrophone and radar fixes, periscopes, snorkelling, shallow-water asdic, thermal layers, depth-charge turbulence, year-based progress | `SH3F_SENSOR_RANGE` | `SH3F_CONTACT_REPORT` (range and bearing error of crew and TDC reports), `SH3F_SENSOR_AVAILABLE` (can this sensor be used now: speed, depth, sea state, vibration) |
| Crew | realistic repair times, oxygen supply, move 1WO to bridge, U-tanker crew counts, fatigue and morale | – | `SH3EV_CREW_TICK`; `SH3F_REPAIR_TIME`, `SH3F_CREW_FATIGUE`, `SH3F_CREW_MORALE`, `SH3F_CREW_EFFICIENCY`; crew queries; move-crew action |
| Damage, boat systems | diesel damage, collision damage factor, battery drain, crash-dive behaviour, oxygen | – | `SH3EV_DAMAGE`; `SH3F_DAMAGE` (hit → damage per compartment), `SH3F_COLLISION_DAMAGE`, `SH3F_CONSUMPTION` (battery, fuel, compressed air, oxygen) |
| Weapons | torpedo failures, pistol switch on all tubes, internal and external reload, escorts out of depth charges | `SH3EV_WEAPON_FIRED`, `SH3EV_EXPLOSION` | `SH3F_TORPEDO_FAILURE` (dud, premature, circle runner decision), `SH3F_RELOAD_TIME`, `SH3EV_TORPEDO_HIT` |
| AI behaviour | wolfpack, stragglers, ship speed in wind, AI crash depth, escorts giving up, merchants stopping, surrendering and running (Prize Rules) | crash depth, group slot; AI unit overrides (8.4) | `SH3F_AI_ORDER` (an order of the AI state machine before it runs: allow, change), `SH3F_UNIT_MAX_SPEED` (by sea state and damage), `SH3EV_AI_STATE` (search, attack, give up); AI state queries |
| Aircraft | CAM ships, air-strike odds, undetected aircraft at high compression | – | `SH3F_AIRSTRIKE_ODDS`, `SH3F_AIRSTRIKE_SIZE`, `SH3EV_AIRSTRIKE` |
| Radio, BdU, reports | BdU messages, war news, wolfpack messages, smoke on the horizon, surrender, weather broadcasts, weather in reports | radio action, `SH3F_REPORT_TEXT` | `SH3EV_RADIO_MESSAGE` with suppress / rewrite (incoming), `SH3F_PLAYER_REPORT` (what a sent contact or patrol report contains) |
| Time compression | minimum TC, reduce "ship sighted", the moon mod's TC fix | cap action | `SH3F_TC_CAUSE` (allow, suppress or change one of the game's TC-limiting causes) |
| Career, campaign | null grid fix, change patrol grid, renown, promotions and medals, patrol results, flotillas | – | `SH3EV_PATROL_START`, `SH3EV_PATROL_END` (results); `SH3F_PATROL_ORDERS`, `SH3F_RENOWN`, `SH3F_PROMOTION`, `SH3F_MEDAL` |
| World, spawning | convoy spacing, random groups, spawn radii | group spacing; unit events | `SH3F_SPAWN` (allow or change a group about to become 3D) |
| UI appearance and controls | Tycho's colours, sizes, digits, reticle, render limit, sea foam; version string; weather meter; buttons on the order card, typed course and speed, dial clicks, map tool labels and grid (SH Mod Loader) | 2D render layers; UI control events (8.4) | map-overlay render layer, text-input focus, dial events, `SH3F_GRID_NAME`; tunables (11.3) for the literal values; `SH3F_HUD_TEXT` for gauge readouts |
| Camera, view | periscope vibration, FOV and limits | – | `SH3F_CAMERA` (parameters of the active camera behaviour) |
| Sound, speech | smoke and Fido speech, hydrophone volume, ambient level | ambient volume, play sound, game option | `SH3F_SOUND` (replace or suppress a sound or speech line), speak action |
| Files, paths | screenshot folder, loading-map path, FileManager user folder | `SH3F_FILE_OPEN` (plan step 5) | path tunables (11.3) |

### 11.3 Tunables: the cheap majority

Many hard-coded mods only change a **constant**: Tycho's 26 groups are literal replacements, H.sie's factors are
numbers, GWX's paths are strings, and many requests are of the same kind (the 500 m convoy spacing, the 10 km
air-strike target radius, the 34/36 km spawn radii, the 600 s crew tick, the 1 s simulation step). A filter for each
would be overkill.

Instead the game keeps a **registry of named tunables**: each such constant gets a name, a type, its 1.4b default, an
allowed range, and a class (simulation or presentation). A mod sets one with `SetTunable("Mission.SpawnRadius",
34000.0)` at startup or mission start; simulation tunables are recorded in the save like simulation mods. Players
could set the same names in an ini without any mod. Registering a constant is a one-line change where it is used, so
the registry can grow with each request. `communitypatches.ini` already works this way for our own options; tunables
generalise it.

### 11.4 Creating, not only changing

Everything so far changes what the game already does. Diverse mods also need to **add** things:

- **Spawning units:** `SpawnGroup(definition, position, orders)` creates real ships, convoys or aircraft at runtime
  through the campaign's own unit creation (a simulation action, recorded for the replay). Random encounters,
  rescues, rendezvous, special operations, a campaign director's traffic.
- **New sensors:** a mod registers a sensor (`RegisterSensor(kind name, owner class, callbacks)`) and adds contacts
  to the player's contact list or an AI unit's (`ReportContact(observer, target, quality, bearing error, range
  error)`). Metox and Naxos warning receivers, a hydrophone array, radio direction finding by the Allies; false
  contacts and decoys (`ReportFalseContact`).
- **New resources:** a mod defines a quantity (`DefineResource("SpareParts", initial, min, max)`) that is saved,
  shown through the HUD widgets below, and consumed or refilled by the mod: spare parts, medical supplies,
  provisions, fresh-water state.
- **Missions and objectives:** triggers, objectives and mission events in code (`AddObjective`, `CompleteObjective`,
  `SH3EV_TRIGGER`): special operations (landing agents, mine laying, weather-reporting duty), resupply from a
  U-tanker, orders changed mid-patrol, scripted events.
- **Scheduled callbacks in game time:** `ScheduleAt(date, time, fn)` and `ScheduleIn(game seconds, fn)`, saved with
  the mod's save data so they survive a load.

### 11.5 Simulation depth, and player experience

| Area | What mods could do | API elements |
|---|---|---|
| Ship and boat handling | turning circles, drag, buoyancy, trim and ballast, sea-state effects, diving and surfacing times | `SH3F_HANDLING` (per-unit physics parameters each step); trim and ballast queries |
| Environment | ocean currents and drift, tides, sea ice, water temperature and salinity layers, the length of the day | `SH3F_CURRENT` (drift vector at a position), an ocean-state query and a provider for it (`SH3OV_OCEAN`: temperature and salinity profile at a position and date, used by sensor models and reports) |
| Economy and logistics | refit times, equipment availability by date and flotilla, resupply at sea, crew pay | `SH3F_REFIT_TIME`, `SH3F_EQUIPMENT_AVAILABLE`; resources (11.4) |
| Other U-boats | AI U-boats as units mods can command and coordinate (wolfpacks beyond H.sie's) | unit AI provider for the German side; spawning; radio |
| Mod settings page | every mod's settings in an in-game options screen built from their declarations, no ini editing | `DeclareSetting(name, type, default, range, label)`; the host draws the page and stores the values |
| Notifications and HUD widgets | one standard way to show toasts, gauges and panels, movable and scaled with the UI | `ShowToast`, `AddWidget(kind, binding)` |
| New screens | full pages: a patrol logbook, a crew roster, an intelligence map | a menu API (later) |
| Input | gamepad, head tracking, later VR with the new renderer | input events beyond keys; `SH3F_CAMERA` for head tracking |
| Logbook and statistics | events written to a patrol log; export for career trackers and achievements | `SH3EV_*` + `WriteLogbook(entry)` |

### 11.6 Infrastructure that multiplies the rest

- **Mod-to-mod services.** A mod publishes a named, versioned interface (`PublishService("weather.forecast", 1,
  table)`); another looks it up (`GetService`). This is what makes ecosystems: a shared Lua host other mods build
  on, a common crew framework, a weather mod offering its forecast to a radio mod, a sonar model offering its
  propagation to a HUD mod. The host only brokers the lookup and records who uses what in the conflict report.
- **Career-wide data:** `PutCareerData`/`GetCareerData`, kept per career across patrols, not only per save.
- **Mod assets and text:** load textures, models, sounds and strings from the mod's own folder through the game's
  file system; add localized text to the game's string tables (`AddString(lang, key, text)`).
- **Mod messages in multiplayer:** `SendModMessage` / `SH3EV_MOD_MESSAGE`, delivered in the same order on every
  machine so simulation mods stay in step.
- **Replay markers:** mods mark events in the recording (`MarkReplay(label)`).

### 11.7 Worked example: a physically simulated ASDIC

Could a modder replace the game's sonar with a physical model? With the sensor and unit AI roles, yes, and the
game's own structure makes it a clean cut.

**How the game detects today.** An AI unit checks each target with each of its (up to four) sensors in
`cmdr_AIFight::Detect` (SH3Sim/AIFight.cpp). For each sensor: range, elevation and bearing gates from the sensor's
data (`AI_Sensors.dat`); the target's "wet area" seen from that direction; a sensitivity curve over range; then
fixed factors from the sensor class (height, fog, light, waves, target surface, target speed, own speed, target
noise). The result is a detection **rate**; a random draw with the detection and lose times then sets or keeps the
contact, and a last check blocks it if another ship is in the way. There is no sound propagation, no thermocline,
no target aspect, no ping cycle: the formula is the same shape for every sensor, with different numbers.

**What the mod would do.** Claim `SH3OV_SENSOR` with scope "active sonar, Allied side" (hydrophones and radar
delegated to the game). For each check the host calls the provider with the observer, the target and the sensor,
and the provider returns the detection rate (or `SH3MOD_DEFAULT`) plus the contact's quality and bearing and range
errors. Inside, the mod is free to model:

- the **ping cycle**: one ping per range scale, an echo only if the target is in the beam at the moment of the ping,
  the training of the set across the search arc (a per-unit state kept with per-unit data);
- **propagation** from its own ocean model (`SH3OV_OCEAN` or its own data by area and month): surface duct, layer
  depth, shadow zones, bottom bounce in shallow water, with the sea depth from the terrain query;
- **target strength by aspect** (beam-on against end-on, from the target's heading and length), the target's depth
  and speed, **Doppler** for classification;
- **reverberation and noise**: sea state, rain, the escort's own speed (the set quenched above about 18 kn), other
  ships' wakes, recent depth-charge explosions (`SH3EV_EXPLOSION`);
- the **lost contact close in**: the beam can't depress far enough, so a deep target is lost in the last few hundred
  metres before the attack (the reason for the creeping attack);
- **operator skill and fatigue** by date and ship.

**What the rest of the game sees.** The provider's result goes into the same contact flags the game's AI already
uses, so escorts keep attacking with their stock behaviour. For real tactics on top (a second ship directing the
attacker, the creeping attack, the "lost contact, run in on dead reckoning" behaviour) the mod also claims
`SH3OV_UNIT_AI` for escorts, or a second mod does.

The player's side follows the same contact record, so it stays consistent by itself:

- **The ping sound** is `SdDetect` ("SonarSound", SH3Sound/SdDetect.cpp), a render controller on each escort with an
  active sonar. Each frame it reads the escort's contact on the player: within the sonar's maximum range, and either
  the sonar contact flag (bit 3) or a non-zero sonar detection rate (`m_afRate[3]`). Only the most relevant pinging
  escort is heard (pingers in contact first, then the nearest; our GE-08 fixed the ranking), only inside the boat or
  on the hydrophone. The interval is the echo's round trip plus 1 s (`dist × 2 / 1482 + 1`, 2 s more while not in
  contact), the volume falls by 21 % towards the maximum range.
- **"Enemy is pinging us"** comes from `CGameInfoSensor` (game/GameInfoSensor.cpp), which sets
  `CGameInfo::m_bPinged` from the same flag and rate.

Since the provider's result is written into that rate and those flags, pings and reports start and stop with the
mod's detections without anything else. Only the **cadence** is the game's own presentation model: a mod with a real
ping cycle (one ping per range scale, a fixed transmission interval) adds a filter at `SdDetect`:
`SH3F_SONAR_PING` (presentation) with the next interval, the volume and a suppress flag, in the context the escort,
its distance and whether it is in contact. A HUD mod could show the player the layer depth through the provider's
published service (11.6).

**What it needs from the host.** Unit queries (position, depth, heading, speed, length, beam, noise), terrain depth,
weather and sea state, explosion events, per-unit data, the game's random generator, and enough speed: a check runs
for every pair of escort and target every few steps, so a heavy propagation model should precompute (a table per
area and month, rebuilt when the weather changes) rather than trace rays in each call. All of this is in the design
above; only the propagation physics is the mod's own work.

**Limits.** Determinism (only game state, the game's random generator and saved mod state), and the AI's behaviour
outside its role: without the unit AI role the escorts react to contacts the way 1.4b does. The game's own sensor
data still decides which ships carry which sets, and when; a mod can override that per class through the scope.

### 11.8 What stays out of reach

- **New object types and controllers with their own C++ behaviour.** The engine's own plugin mechanism (`.act`
  files registering C++ classes) does this, but it is tied to our class layouts and must be rebuilt for each release
  and each of the three builds. Scoped roles cover most of what people would want new classes for: a new torpedo
  type needs guidance, not a class; a new sensor needs a registration, not a class.
- **New menu pages and screens.** New controls on existing pages are reachable (the menu ini declares them, the
  host routes their events to the mod, 8.4); whole new pages need an API for the menu system, possible later.
- **The renderer** (shaders, post effects): only after the roadmap's new renderer (stage 4) exists, through its interface.
- **The network protocol** of multiplayer.

### 11.9 How to use this catalogue

The first API version should not implement all of it. It should fix the domains and the naming (so later additions
fit), ship the hooks a real mod is waiting for (sections 6 to 8), and add the rest as authors ask (section 16),
domain by domain. The CP features (11.1) are the test of each domain: when a domain's hooks are added, the matching
H.sie / Stiebler / Tycho features should be expressible through them.

## 12. The scripting host (LuaJIT)

Decision (user, 2026-12-20): the scripting host uses **LuaJIT** (2.1, MIT licence), for its speed in hooks that
run often; it builds for x86 and x64 with MSVC.

### 12.1 What it is

The host is one compiled component that exposes the whole API of section 5 (and section 11's additions) to `.lua`
files. A script mod is a folder with a `mod.lua` manifest and its scripts; it is listed in `[Mods]` like a DLL mod
and goes through the same loading, declarations, conflict rules, save records and crash attribution. A script
author needs no compiler and no separate x86 and x64 builds, and can reload scripts while the game runs.

Whether the host lives in `sh3.exe` or ships as the first official mod DLL is an implementation detail; it uses only
the public C API, so it is also the API's most complete test.

```lua
-- mod.lua
mod = { name = "Prize rules (script)", version = 1, affects_sim = true }

local held = sh3.unitdata("held")                       -- per-unit data, saved with the game

sh3.ui.control("Prize_Stop", function(ev)
  local ship = sh3.player.locked_target()
  if not ship or not ship:is_merchant() then return sh3.msg.watch("Target is not a merchant ship.") end
  local odds = sh3.setting("Base") + year_bonus(sh3.time.year()) - (ship:armed() and 25 or 0)
  if sh3.random() * 100 < odds then
    held[ship] = true
    ship:hold{ throttle = 0, rudder = 0, weapons = false }
    sh3.msg.watch(ship:type_name() .. " is heaving to.")
  else
    ship:order{ away_from = sh3.player.boat(), speed = "flank", distance = 20000 }
  end
end)
```

### 12.2 What scripts are good for

| Area | Examples |
|---|---|
| Missions and campaign events | triggers and objectives, special operations, spawning a rescue or a rendezvous, orders changed mid-patrol, historical events by date |
| Rules | prize rules, surrender odds, renown, promotions, medals, career branches, crew morale events |
| Radio and text | historical BdU traffic, news, report text, logbook entries |
| Filters with formulas | the moon mod's light, fog and sensor factors, convoy spacing, air-strike odds |
| AI at a calm pace | escort tactics, convoy reactions, AI U-boats deciding every few seconds (unit AI role) |
| UI | HUD widgets, order-card buttons, notifications, settings for the automatic settings page, key bindings |
| Slow models | a weather plan updated every 10 game minutes, with climate data loaded as tables |

Of the three mods analysed, Prize Rules could be written almost entirely as a script (the lifeboats through the
spawn action), and most of the moon mod's logic too (its VoiceAttack shared memory not). The weather mod's model
would fit; its climate data is large but loads once.

### 12.3 Where a compiled mod stays the better choice

- **Calls made very often.** A sensor check runs for every pair of escort and target every few steps. A formula
  is fine in LuaJIT; a physical ASDIC model (11.7) is fine with precomputed tables per area and month, not with
  sound rays traced in each call. The host measures time spent per script and hook and reports it in the log.
- **The outside world.** Scripts are sandboxed (12.4): no shared memory, sockets, hardware or arbitrary files.
  VoiceAttack, a second-screen map, hardware panels and motion rigs need a DLL. The host may later offer safe
  channels (a local UDP output, a named-pipe output) that scripts can write to.
- **Graphics beyond the drawing API,** and heavy number crunching.

A mod can combine both: a compiled part publishes a service (11.6), for example a sonar model's propagation tables
or a UDP bridge, and the scripts use it.

### 12.4 The sandbox

Scripts come from the internet, so each script mod runs in its own Lua state with only what the host gives it:

- **Standard libraries:** `string`, `table`, `math`, `bit`, and a reduced `os` (`os.time`/`os.clock` for
  presentation scripts only). No `io`, no `os.execute`, no `package.loadlib`, no `debug`; `require` loads only
  from the mod's own folder.
- **LuaJIT's FFI is off.** The FFI can call any C function and read or write any memory; with it a script would
  be native code. A mod that needs it is a DLL mod.
- **Files:** read access to the mod's own folder and the game's data through the API's file functions; write access
  only through mod save data, career data, its log and (for presentation mods) its own output folder.
- **Limits:** an instruction-count hook stops a script that runs too long in one callback (the call fails, the
  mod is named in the log, and after repeated failures it is disabled for the session); a memory cap per state.

### 12.5 Determinism for simulation scripts

A script that declares `affects_sim` follows section 5.6's rules, and the host makes the Lua-specific traps safe:

- **Random numbers:** `math.random` and `sh3.random` both use the game's random generator; `math.randomseed` is
  removed.
- **Iteration order:** `pairs` on a table with non-integer keys has no fixed order in Lua. In simulation states
  `pairs` iterates in a deterministic order (keys sorted by type and value, with the cost of sorting), and
  `next` is hidden. `ipairs` and numeric loops are unchanged.
- **Floating point:** Lua numbers are doubles. LuaJIT uses SSE2 on x86 and x64 without FMA contraction, so the
  arithmetic matches between our builds. Its `math.sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `exp`, `log`,
  `pow` and `^` would call the C runtime, which differs between x86 and x64; the host replaces them with our
  `sh3libm` (musl) versions, the same as the game's own code uses (BUILDING.md).
- **Garbage collection:** `__gc` finalizers are not available in simulation states (their timing depends on memory,
  not game state); weak tables may not be iterated.
- **Reloading:** simulation scripts reload only at mission start; presentation scripts at any time (a key in debug
  builds, and on file change if enabled).
- **State:** a simulation script keeps its state in per-unit data, mod save data and career data (all saved); plain
  Lua globals are lost on load, by design, so a script's behaviour after a load can't depend on them.

### 12.6 API mapping

The Lua API is generated from the same hook table as the C header, so both stay in step:

- events and filters are functions registered by name (`sh3.on("sim_step", fn)`, `sh3.filter("sensor_range", fn)`),
  with the context as a read-only table;
- units, contacts and groups are userdata wrapping handles; a handle that no longer resolves makes its methods
  return `nil` instead of failing;
- queries return tables; actions are functions; overrides are claimed with a table of callbacks;
- settings declared in `mod.lua` appear on the automatic settings page (11.5) and in the ini.

Documentation, examples and a stub file for editors' auto-completion are generated from the hook table too.

### 12.7 Cost

LuaJIT's call from C into a Lua function costs tens of nanoseconds; a filter called a few thousand times a second
is negligible, one called for every unit pair every step is noticeable only if the script itself is heavy. Each
script mod's state takes a few hundred kilobytes plus its data; on the 32-bit build the address space is shared
with the game, so the host caps memory per state and logs the total.

## 13. Saves, replay and multiplayer

A save loads by **replaying** the saved history through the simulation (the reason the old v2.0 saves broke; a
mid-patrol save gave bit-identical state in the x86 and x64 builds on 2026-12-19). A mod that changes the simulation
changes the replay. So:

- Every mod declares `SH3MOD_AFFECTS_SIM` or not. **Presentation mods** (HUD, telemetry, input, sound volume) are
  not recorded; commands they post are recorded like the player's input anyway.
- The host **refuses simulation filters and overrides from a presentation mod**, so the declaration can't silently
  be wrong. (A weather provider is a simulation mod: weather changes visibility, waves and detection.)
- A save records the simulation mods and their versions in a side file next to the save (the same mechanism as the
  parked replay checksum). Loading with a different set or version logs a warning and shows it once on screen; the
  load continues (the user decides).
- **Mod save data** (`PutSaveData`) lives in the same side file, keyed by mod name, and is handed back in
  `SH3EV_SAVE_LOADED` (and to a weather provider's `Init` when it is a load). The weather mod's "after loading a
  save the weather continues exactly from that point" is this.
- **Multiplayer:** the host compares the simulation mod list of every machine when a session starts and refuses
  mismatches. *As built (steps 3 to 5I):* no comparison; instead nothing of a simulation mod acts in a multiplayer
  mission (from its load on): simulation roles are not owned, simulation filters do not run, and the changes of
  the simulation answer E_STATE, so every machine runs the game's own simulation. Presentation mods work as
  always.
- The replay checksum (if implemented) catches a mod that breaks determinism anyway, and names it if only one
  simulation mod is loaded.

## 14. Robustness

- **Crash attribution:** the host records which mod callback is running; our crash handler writes it into the log
  and the dump comment. A mod that crashes is named, so mods don't need their own crash handlers.
- **Errors, not crashes:** invalid handles, calls outside their allowed callback, wrong thread: the call returns an
  error code and logs once per call site.
- **Logging:** `[Mods]` lines in the CP log: loaded, refused (why), filters, events and overrides registered,
  refused claims, conflicts.
- **Off switch:** `[Mods] Enabled=0` and per-mod `Disable=`.

## 15. Implementation plan (if approved)

1. **Host and basic API** (no simulation hooks): loader, `SH3ModApi` v1 table, events `FRAME`, `SIM_STEP`,
   `LOGIC_STEP`, `RENDER` (2D layers), `MISSION_*`, `SAVE_*`, `COMMAND`, `KEY`; time, player, unit, environment,
   camera, map and path queries; commands, drawing, radio messages, key bindings, logging, sound, console; mod save
   data and the save side file; the conflict handling of section 10 (combine rules, override claims, declarations,
   the conflict report) and the tunables registry of section 11.3. Enough for HUD, telemetry, input and radio mods.
   Tests: a sample mod in `src/tests` that exercises every call, and two sample mods on the same hooks for the
   conflict rules; run_all keeps passing with no mods.
2. **Simulation filters** in groups, first the moon-mod set of section 6.5, each with a T7-style test that a
   pass-through filter leaves the game bit-identical (a state-dump comparison with and without the sample mod).
3. **The weather provider and 3D drawing:** `SH3OV_WEATHER`, `SH3WeatherState`, `SetWeather`, `SH3EV_ENV_INIT`,
   the `3D_WORLD` render layer, `SH3F_PRECIP_RENDER`, `SH3F_REPORT_TEXT`. Test: a sample provider that reproduces
   the game's own weather leaves the game bit-identical.
4. **The candidate native fixes** of section 6.4 (and of 6.3, if the cause is found) as ordinary stability fixes
   with switches.
5. **Further domains** from section 11.2 as authors ask, each checked against the matching CP features; file
   redirection.
6. **The scripting host** (section 12): LuaJIT with the sandbox and the determinism rules, the Lua API generated
   from the hook table, a script version of a sample mod; tests that a simulation script gives the same state on x86
   and x64.
7. **AI unit control and UI controls** (Prize Rules): AI unit overrides, `SH3EV_SHELL_IMPACT`, target-lock and
   unit-classification queries, mod UI controls, prop spawning, message-log lines, per-unit mod data.
8. **Freeze API 1.0** only after real mods (ideally their authors) have used it; until then it is 0.x and may
   change.

Each step works on VC7.1, VS2022 x86 and x64. The vanilla reference build compiles the hooks out.

## 16. Requesting new hook points

A mod author who needs a hook that doesn't exist describes what value or event they need and why. We add it as a
new id in a new API minor version, at a source line we choose so it keeps its meaning when our code changes. That
is the trade the API makes: mod authors give up "hook anything", and in exchange their mods survive our releases
and coexist with each other.

## 17. Decisions

Made by the user on 2026-12-20 (the questions and answers are in [MOD_API_DECISIONS.md](MOD_API_DECISIONS.md)):

- **When:** now, on the branch SH3-Modding-API. Everything else (SH3-Modernization, the parked replay checksum)
  stays as it is.
- **Scope of the first version:** step 1 of section 15, then the moon-mod filters (section 6.5).
- **Builds:** the API in the VS2022 x86 and x64 builds; in the VC7.1 build the hooks compile to nothing.
- **Folder and ini layout:** DLL mods as `<name>.sh3mod.dll` next to `sh3.exe`, their files in `<name>\`, script
  mods in `Scripts\<name>\`; an optional `[Mods]` section for order and switches (section 4.1).
- **A save made with a different set of simulation mods:** warn and continue.
- **Mod record and mod save data:** a side file next to each save, in a versioned format of our own.
- **Scope of the work:** the API interface only. No porting of any mod; the sample mods in the tests exercise the
  API without reproducing the analysed mods' features.
- **Native fixes** for the moon mod's features 14, 15 and 16: may be integrated later; not planned.
- **LuaJIT** (step 6): one pinned commit, its source archive in `third_party\_downloads` with a checksum.
- **Multiplayer:** at first only presentation mods; simulation mods once the mod lists are compared between
  machines.
