# Design: a C mod API for SH3-RE (plugins without binary patching)

Date: 2026-12-20. Status: **design only, nothing implemented.** The scope, the timing and every "decision" item below
are the user's to decide. This document is meant to be shareable with mod authors before any code is written.

Related: [MOON_MOD_FEASIBILITY.md](MOON_MOD_FEASIBILITY.md) (why the Night Surface Attack binaries can't run on our
build), [STAGE3_PLAN.md](STAGE3_PLAN.md) (the roadmap this would follow).

## 1. Why an API, and why not addresses

Binary mods for SH3 (H.sie, Stiebler, Rik007's Night Surface Attack project, the GWX exe edits) patch 1.4b at fixed
addresses and rely on the register state at each patched instruction. That works because 1.4b never changes. SH3-RE
does:

- **Addresses move on every rebuild.** A fix, a compiler update or a switch shifts functions and data. The `.map`
  files tell a modder where things are in *one* build; the next release breaks every hook.
- **There are three builds:** VC7.1 x86, VS2022 x86 and VS2022 x64. The same source line compiles to different
  code in each. A 32-bit DLL can't load into the x64 build at all.
- **Many mod hook points are in the middle of a function,** and in our build that code may be inlined elsewhere or
  have different registers.

The alternative for a mod author is to change our source directly (contribute the feature behind a switch). That
remains the simplest route for features that belong in the game for everyone. The API is for what a mod author
wants to **ship and maintain separately**: their own DLL, their own release schedule, their own design.

## 2. Goals and non-goals

Goals:

1. A mod is a DLL written against one C header, `sh3mod.h`. **No addresses, no registers, no struct offsets.**
2. A mod built against API version N keeps working on every later SH3-RE release that offers version >= N.
3. One header for all three builds. A mod author builds once for 32-bit and once for 64-bit.
4. **No cost without mods:** each hook point is one pointer test when no mod uses it. The vanilla reference build
   compiles the hooks out entirely, as it does for the community-patch hooks today.
5. **Saves stay safe.** Mods that change the simulation are recorded in the save. A load with a different set
   warns instead of diverging silently (section 7).

Non-goals:

- A general-purpose binary-patching framework. A mod that needs a hook we don't offer asks for one (section 10).
- Exposing our C++ classes. Class layouts differ between builds and change whenever we fix something.
- Running existing 1.4b binary mods unchanged (shown infeasible in MOON_MOD_FEASIBILITY.md).

## 3. What it could be used for

| Use | What the mod does | API parts used |
|---|---|---|
| Gameplay mods | sensors, environment, AI, damage, convoy changes (the moon-mod case) | filters, events, queries |
| HUD and UI additions | extra gauges, clocks, a contact list, a TDC helper, a mini-map | `OnRender`, drawing actions |
| Telemetry, external apps | second-monitor map, tablet TDC, SimHub / motion rigs, streaming overlays, patrol trackers | `OnFrame`, queries |
| Input and commands | Stream Deck, hardware panels, voice control (VoiceAttack), a command console | command actions, `OnCommand` |
| Scripting host | one mod embeds Lua (or similar) and exposes the API to `.lua` files: new mission triggers, dynamic campaign events, career rules | all of the above |
| File and data redirection | a mod manager that overlays mod folders virtually (no JSGME copying into the game folder) | file-open filter (stage 3) |
| Debugging, testing | StateDump, CommandLog, LoadTimeLog and profilers as optional DLLs | events, queries |

## 4. How it works

### 4.1 Loading

- At startup, after the community-patch options are read, `sh3.exe` loads the mods. The list comes from a `[Mods]`
  section of `communitypatches.ini` (order and on/off) or, if the section is absent, from `mods\*.dll`.
- For each DLL: `LoadLibrary`, then `GetProcAddress("SH3Mod_Init")`. A DLL without that export is refused and logged.
- The game calls `int SH3Mod_Init(const SH3ModApi* api, SH3ModInfo* info)`. The mod fills in `info` and registers
  its callbacks through `api`. A non-zero return, or a required API version above ours, unloads the mod with a log
  line and continues without it.
- At exit: `SH3Mod_Shutdown()` if exported, then `FreeLibrary` in reverse order.
- `[Mods] Disable=` turns a mod off without deleting it. `[Mods] Enabled=0` turns the whole system off.

The game already loads every `*.act` in its folder at startup (`CActLoader`, `SH3/input.cpp`). Mods stay separate
from that: an `.act` is an engine plugin with our C++ class layout; a mod is a C-ABI DLL.

### 4.2 The header and versioning

```c
typedef struct SH3ModInfo {
    uint32_t    size;             /* sizeof(SH3ModInfo) as the mod was compiled */
    const char* name;             /* "Night Surface Attack" */
    const char* author;
    uint32_t    version;          /* the mod's own version, recorded in saves for simulation mods */
    uint32_t    apiVersion;       /* the SH3MOD_API_VERSION the mod was built against */
    uint32_t    flags;            /* SH3MOD_AFFECTS_SIM, ... */
} SH3ModInfo;

typedef struct SH3ModApi {
    uint32_t size;                /* sizeof(SH3ModApi) in this game build */
    uint32_t version;             /* SH3MOD_API_VERSION of this game build */
    /* registration */
    int  (*OnEvent)(int eventId, SH3EventFn fn, void* user);
    int  (*AddFilter)(int filterId, SH3FilterFn fn, void* user);
    /* queries, actions ... (section 5) */
} SH3ModApi;
```

- **Append-only.** New functions go at the end of `SH3ModApi`; nothing is removed or reordered. A mod checks
  `api->size` before calling a function newer than its own header.
- Every struct passed in either direction starts with its `size`. The side that receives it reads only the fields
  that both sides know.
- Plain C, `__cdecl`, fixed-width types, no C++ exceptions across the boundary, no CRT objects (`FILE*`, heap
  pointers) passed across. Strings are UTF-8 `const char*`, valid for the duration of the call.
- Licence: the header under the project licence (MIT No Attribution), so closed-source mods are fine.

### 4.3 Four kinds of calls

| Kind | Direction | Meaning |
|---|---|---|
| **Events** | game → mod | "this happened". The mod can look and act, but not change the event itself. |
| **Filters** | game → mod | "here is a value about to be used; return it, changed or not". Called at one source line each, in mod load order. |
| **Queries** | mod → game | "tell me". Data is copied into a struct the mod provides. |
| **Actions** | mod → game | "do this": post a command, draw, play a sound, store save data. |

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
fogEnd = SH3MOD_FILTER_F(SH3F_CREW_FOG_DISTANCE_SEA, fogEnd, &ctx);   // one pointer test when no mod filters it
```

- The host (in `sh3.exe`) keeps one callback list per event and filter id. Kernel.dll exports a single pointer to
  the host's dispatch table, because every module already links Kernel. A DLL's macro reads that pointer; it is
  null until the host is up and stays null when no mods are loaded.
- The vanilla reference build defines the macros as the plain value (`fogEnd`) or nothing, so its code is
  unchanged. This is the pattern the community-patch hooks (`CommunityPatches/CPHooks.h`) already use.
- Each hook point gets a row in a hook table (in this directory, once implemented) with its id, its file, its
  meaning, its context struct and the API version that introduced it. That table is the contract.

## 5. The API surface (first draft)

### 5.1 Events

| Id | When | Payload |
|---|---|---|
| `SH3EV_FRAME` | once per rendered frame, after the simulation | real dt, time compression |
| `SH3EV_SIM_STEP` | once per simulation sub-step (at most 1 s of game time, `CGameSim::Action`) | game dt |
| `SH3EV_LOGIC_STEP` | once per 91 s mission-logic step | date, time |
| `SH3EV_RENDER` | during drawing, per layer (3D overlay, 2D HUD, top) | drawing context (only valid inside) |
| `SH3EV_MISSION_START`, `SH3EV_MISSION_END` | a mission, patrol or career start/end | mission kind |
| `SH3EV_SAVE_LOADED`, `SH3EV_SAVE_WRITTEN` | after a load completed / a save was written | save path, the mod's stored data |
| `SH3EV_UNIT_SPAWNED`, `SH3EV_UNIT_REMOVED`, `SH3EV_UNIT_DESTROYED` | 3D unit created / released / sunk or shot down | unit handle, type, side |
| `SH3EV_NEW_CONTACT` | a new contact for the player | contact handle, sensor |
| `SH3EV_WEAPON_FIRED`, `SH3EV_EXPLOSION` | torpedo, shell, depth charge, bomb fired / exploded | kind, position, owner |
| `SH3EV_WEATHER_CHANGED` | the environment picked new weather | old/new weather values |
| `SH3EV_COMMAND` | a game command was executed (keyboard, menu, mod) | command id, arguments |

### 5.2 Filters (simulation-affecting unless marked)

Filters exist only where a mod needs them; this is the starting set, driven by section 6.

| Id | Value | Context |
|---|---|---|
| `SH3F_AMBIENT_LIGHT`, `SH3F_LIGHT_COLOR` | the light level / sun-moon light colour the environment computed | date, time, sun and moon elevation, moon phase, weather |
| `SH3F_MOON_PHASE` | the moon phase used for the sky and the light | date |
| `SH3F_CREW_FOG_DISTANCE_OBJECT`, `SH3F_CREW_FOG_DISTANCE_SEA` | the visibility distances that limit visual detection | weather, light |
| `SH3F_SENSOR_RANGE` (per sensor kind: visual, hydrophone, sonar, radar) | the detection range / sensitivity of one sensor check | observer unit, target unit, depths, sea state, thermal layer, recent explosions |
| `SH3F_CRASH_DIVE_DEPTH` | the depth an AI or the player crash-dives to | sea depth under the boat |
| `SH3F_GROUP_SPACING` | the spacing used when a group auto-arranges (convoy lanes) | group handle, size, formation |
| `SH3F_WEATHER_TRANSITION` | the weather step the environment applies | current and target weather |
| `SH3F_AMBIENT_VOLUME` (presentation) | the ambient sound level | listener inside/outside, depth |
| `SH3F_FILE_OPEN` (presentation, stage 3) | the path a game file is opened from | requesting module |

### 5.3 Queries

- **Time:** game date and time, real time, time compression, paused.
- **Player boat:** position (lat/lon and scene x/z), heading, speed, depth, keel depth, damage summary, sea depth
  below.
- **Units:** enumerate 3D units (`SH3_UnitFirst/Next`) and campaign units; per unit: type, class name, side,
  position, heading, speed, depth, damage, group.
- **Contacts:** the player's contact list with sensor, bearing, range, age.
- **Environment:** weather (wind, sea state, fog, rain, clouds), light level, sun and moon elevation, moon phase.
- **Configuration:** read a value from any game `.cfg`/`.ini` through the game's own file handling (so a mod reads
  its own `Sh-5.cfg` the same way the game reads `main.cfg`).

All queries copy into a mod-provided struct with a size field. **Units and contacts are handles** (the engine's own
object IDs), never pointers: a handle to a sunk ship simply stops resolving.

### 5.4 Actions

- Post a game command (`SH3Commands::PostCommand` underneath). Commands go through the normal command system and
  are recorded like the player's own input.
- Set or cap time compression for this frame (through the time-compression manager's limit, like the game's own
  causes).
- Add a message to the radio/message log; print to the debug console.
- Draw inside `SH3EV_RENDER`: text, filled rectangles, bitmaps from a file, lines; in layout pixels (the UI scaling
  of the Resolution work applies) or screen pixels.
- Play a sound file (2D or at a position).
- Mod save data: `PutSaveData(key, bytes)` / `GetSaveData(key)`, written next to the save and restored on load
  (section 7).
- Log to the mod's own log file.

### 5.5 Rules

- **One thread.** All callbacks run on the main thread in a fixed order (load order). A mod with its own threads
  (a UDP server) queues its work and touches the API only inside callbacks. API calls from other threads fail with
  `SH3MOD_E_THREAD`.
- **Drawing only inside `SH3EV_RENDER`.** Elsewhere the drawing actions fail.
- **Determinism for simulation mods:** random numbers only from `api->Random()` (the game's generator, so replay
  draws the same), no wall-clock time, no file or network input in simulation filters.
- **No re-entrancy surprises:** an action called from inside a filter is queued until the filter returns.

## 6. Driving the design with a real mod: the Night Surface Attack project v1.25

The design should be measured against a real mod, not invented. The GWX KC 2.0 edition of Rik007's mod was
analysed statically (scratch tool `sites.py`: every difference between the mod's binaries and GWX's or vanilla
1.4b's, the `sh5.act` routine each hook reaches through sh5.act's export names, and the containing function in our
source through its `FUNCTION:` annotation). Nothing from the mod is in the repository.

### 6.1 How the mod is actually built

- **`Sh5MainFlow`, called every step,** does most of the work. sh3.exe calls it from `CCrewAI::Update`
  (0x4c2115) and from the start of `CGameSim::Action` (0x4d7190, through H.sie's code area). Each call runs, in
  order: `checkPointersToObjects`, `handleInit`, `InitMLColor`, `handleWheatherTypeAndChange`, `handleMoonPhase`,
  `handleMoonHorizon`, `updateIntensity`, `updateAttenuation`, `handleSharedMemoryVoiceCommands`,
  `setNightLightFactor`, `getAddressOfLattitude`, `handleNorthernLight`, `initCrashDepthAndShallowDepth`,
  `handleCrashDepthInShallowWater`, `handleUbootNearSurface`, `handleShallowWater`, `handleDCExplosion`,
  `handleThermalLayers`, `handleImpactYearOnSensors`, `updateSensors`, `resetNan`.
- These routines **write the results straight into game objects** (light intensity and attenuation, sensor
  parameters, crash depth) that it found earlier.
- **It finds those objects by capturing pointers while the scene loads:** `findPointersToObjects` is hooked into
  `CSceneLoader::Answer` (0x4da697). A few more hooks capture one object or value each.

In API terms that is: **one per-step event, handles to a few well-known objects, and write access to a handful of
parameters.** Most of the 60 patched sites are plumbing for that pattern, not distinct features.

### 6.2 The sites and what replaces them

Hooks that call into sh5.act:

| Site (1.4b) | Our function | sh5.act routine | Feature | API replacement |
|---|---|---|---|---|
| sh3.exe 0x4c2115 | `CCrewAI::Update` (Mission/CrewAI.cpp) | `Sh5MainFlow` | all per-step features | `SH3EV_SIM_STEP` |
| sh3.exe 0x4d7190 | `CGameSim::Action` entry (game/scene.cpp) | `Sh5MainFlow` | (same) | `SH3EV_SIM_STEP` |
| sh3.exe 0x4da697 | `CSceneLoader::Answer` (game/scene.cpp) | `findPointersToObjects` | object capture | queries + handles; filters receive their objects as context |
| sh3.exe 0x5021f9 | `CWaterObject::RenderReflection` (game/WaterObject.cpp) | `handleSwitchFor5mCorrectionUnderwater` | 15: underwater-patch glitch below 5 m waves | **a native fix** (a rendering bug, section 6.3) |
| sh3.exe 0x51344e, 0x51346d | `SubCmd::ExecuteCmd` (sh3commands/InOutCmd/SubCmd.cpp) | `displayHydroSonarDebugOnConsole` | 13: sensor debug console | `SH3EV_COMMAND` + console print action |
| Sound.act 0x10007374 | `SoundInfo::Copy` (Sound/SSource.cpp) | `getAmbiantSoundController` | ambient level for thermal layers / interior | `SH3F_AMBIENT_VOLUME` |
| SH3Sim.act 0x1001ff5c | `amun_DepthCharge::Update` (SH3Sim/DepthCharge.cpp) | `RegisterDCExplosion` | 8: depth-charge turbulence on sensors | `SH3EV_EXPLOSION` (+ the explosions in `SH3F_SENSOR_RANGE`'s context) |
| EnvSim.act 0x10001be3, 0x10001c37 | `Clouds::Action` (EnvSim/Clouds.cpp) | `safeCurrentWheatherType` | 5: weather transitions | `SH3EV_WEATHER_CHANGED` / weather query |
| EnvSim.act 0x100089b3 | `SEnvMgr::UpdateTime` (EnvSim/SEnvMgr.cpp) | `FixEnvDate` | 3: moon/date after a reload | **a native fix** (section 6.3) |
| EnvSim.act 0x1000c7d1 | `SEnvMgr::Update` | `HandleCrewDetectionDistanceFogObject` | 6: crew night vision | `SH3F_CREW_FOG_DISTANCE_OBJECT` |
| EnvSim.act 0x1000c7eb | `SEnvMgr::Update` | `HandleCrewDetectionDistanceFogSea` | 6: crew night vision | `SH3F_CREW_FOG_DISTANCE_SEA` |

Self-contained edits (the mod's own code, no sh5.act call):

| Site (1.4b) | Our function | Purpose | API replacement |
|---|---|---|---|
| Kernel.dll 0x10006afe | `UpdateLightColor` (Kernel/Lights.cpp) | 1/4: moonlight and northern-lights colour | `SH3F_LIGHT_COLOR` |
| SimData.dll 0x100193e9 | `CUnitGroup::AutoArrangeGroupUnits` (SimData/Units.cpp), the 500 m constant | 2: convoy lane spacing | `SH3F_GROUP_SPACING` |
| SH3Sim.act 0x1001e667 | `cmdr_AIUnit::Update` (SH3Sim/AIUnit.cpp) | captures a per-unit value (+0xc0) for sh5.act | a unit query |
| sh3.exe 0x4d919c | `CGameSim::DrawMuseum` (game/scene.cpp), into the mod's new section | not traced; drawing-related | to be traced before the API is frozen |
| EnvSim.act 0x10008b37, 0x1000dc16, 0x1000dcba, 0x1000ddbf, 0x10009c1f and the code cave | `SEnvMgr::UpdateTime`, `Animate`, `RandomWeather` | 5: smoother weather transitions (built on GWX's Stiebler weather cave) | `SH3F_WEATHER_TRANSITION`; overlaps our native `[Stiebler] FoggyStormsWeather` |
| sh3.exe: 4.6 KB in H.sie's `.pcode` area | H.sie hook bodies | changes to H.sie features (the mod requires two H.sie options off) | our H.sie features are native; checked per option when ported |

The mod also **removes several GWX/H.sie patches** relative to GWX's own binaries (for example GWX's patch in the
`obj_Sensor` constructor and in `unit_Ship::OrderPropeller`, and about 20 H.sie hook sites in sh3.exe). Under the
API those conflicts become explicit: the mod declares which of our switches it needs off, and the host logs a
warning if they are on.

### 6.3 Not everything should go through the API

Two of the mod's features fix bugs in 1.4b rather than add behaviour:

- feature 3, the moon and environment date being wrong after a reload (`FixEnvDate`);
- feature 15, the underwater-patch visual glitch below 5 m waves.

Those belong in our stability fixes, switched like the others, so every player gets them with or without the mod
(with credit to Rik007). The mod then simply doesn't need those hooks.

### 6.4 Result

About **12 to 15 API elements** cover the whole mod: `SH3EV_SIM_STEP`, `SH3EV_EXPLOSION`, `SH3EV_WEATHER_CHANGED`,
`SH3EV_COMMAND`, the environment/time/player/unit queries, and the filters for light colour, ambient light, moon
phase, the two crew fog distances, sensor range, crash-dive depth, group spacing, weather transition and ambient
volume. The ~2,800 instructions of handler logic would be rewritten against those (perhaps 1,500 to 2,500 lines of
C), and the voice-command shared memory (feature 14) stays inside the mod unchanged.

### 6.5 Cross-check with H.sie and Stiebler

Our native H.sie and Stiebler features (`src/.../CommunityPatches/`) are a second test of generality. Their hook
macros in `CPHooks.h` already sit at the same kind of places: the start and end of `CGameSim::Action`, the
in-range test, the night fog factor, closest-contact time-compression modes, sensor state updates, radio
reports. Before freezing API 1.0, each CP hook should be checked against the filter list: a CP feature that could
not have been written as a mod shows a gap in the API. The CP features stay native; the check is only for coverage.

## 7. Saves, replay and multiplayer

A save loads by **replaying** the saved history through the simulation (the reason the old v2.0 saves broke; a
mid-patrol save gave bit-identical state in the x86 and x64 builds on 2026-12-19). A mod that changes the simulation changes the replay. So:

- Every mod declares `SH3MOD_AFFECTS_SIM` or not. **Presentation mods** (HUD, telemetry, input, sound volume) are
  not recorded; commands they post are recorded like the player's input anyway.
- The host **refuses simulation filters from a presentation mod** (`AddFilter` fails), so the declaration can't
  silently be wrong.
- A save records the simulation mods and their versions in a side file next to the save (the same mechanism as the
  parked replay checksum). Loading with a different set or version logs a warning and shows it once on screen; the
  load continues (the user decides).
- **Mod save data** (`PutSaveData`) lives in the same side file, keyed by mod name, and is handed back in
  `SH3EV_SAVE_LOADED`.
- **Multiplayer:** the host compares the simulation mod list of every machine when a session starts and refuses
  mismatches.
- The replay checksum (if implemented) catches a mod that breaks determinism anyway, and names it if only one
  simulation mod is loaded.

## 8. Robustness

- **Crash attribution:** the host records which mod callback is running; our crash handler writes it into the log
  and the dump comment. A mod that crashes is named.
- **Errors, not crashes:** invalid handles, calls outside their allowed callback, wrong thread: the call returns an
  error code and logs once per call site.
- **Logging:** `[Mods]` lines in the CP log: loaded, refused (why), filters and events registered, conflicts.
- **Off switch:** `[Mods] Enabled=0` and per-mod `Disable=`.

## 9. Implementation plan (if approved)

1. **Host and basic API** (no simulation hooks): loader, `SH3ModApi` v1 table, events `FRAME`, `SIM_STEP`,
   `LOGIC_STEP`, `RENDER`, `MISSION_*`, `SAVE_*`, `COMMAND`; time, player, unit and environment queries; commands,
   drawing, logging, sound, console; mod save data and the save side file. Enough for HUD, telemetry and input
   mods. Tests: a sample mod in `src/tests` that exercises every call; run_all keeps passing with no mods.
2. **Simulation filters** in groups, first the moon-mod set of section 6.4, each with a T7-style test that a
   pass-through filter leaves the game bit-identical (a state-dump comparison with and without the sample mod).
3. **The two moon-mod bug fixes** (section 6.3) as ordinary stability fixes with switches.
4. **Stage 3 extras** on demand: file redirection, more events, a scripting-host example.
5. **Freeze API 1.0** only after a real mod (ideally the moon mod's author) has used it; until then it is 0.x and
   may change.

Each step works on VC7.1, VS2022 x86 and x64. The vanilla reference build compiles the hooks out.

## 10. Requesting new hook points

A mod author who needs a hook that doesn't exist describes what value or event they need and why. We add it as a
new id in a new API minor version, at a source line we choose so it keeps its meaning when our code changes. That
is the trade the API makes: mod authors give up "hook anything", and in exchange their mod survives our releases.

## 11. Open decisions (the user's)

- **Whether to do this at all, and when.** It is a feature, outside the stability and modernization stages. It fits
  after the x64 close-out.
- **Scope of the first version:** stage 1 only (presentation mods), or stage 1 plus the moon-mod filters.
- **The moon mod:** whether to ask Rik007 if they want to port, and which route (their own mod on the API, or
  contributing the features to the source). Our study could be shared with them. The two bug fixes of section 6.3
  need their agreement and credit either way.
- **The mods folder and ini layout** (`mods\` next to `sh3.exe`, `[Mods]` in `communitypatches.ini`).
- **What a mismatched simulation mod set does on load:** warn and continue (proposed), or refuse.
