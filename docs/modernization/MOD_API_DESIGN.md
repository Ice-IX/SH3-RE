# Design: a C mod API for SH3-RE (plugins without binary patching)

Date: 2026-12-20. Status: **design only, nothing implemented.** The scope, the timing and every "decision" item below
are the user's to decide. This document is meant to be shareable with mod authors before any code is written.

The design is measured against two real mods: Rik007's **Night Surface Attack project v1.43** (the "moon mod",
section 6) and the **Dynamic Weather Simulation v0.4** for OneAlex Extended 1.5.2 (section 7). Both were analysed
statically; nothing from either is in the repository, and nothing of them was run.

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
  patch the rain drawing (section 8). As binary patches they coexist only by layering one on the exact bytes of the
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
   warns instead of diverging silently (section 9).
6. **Mods coexist:** defined order for filters, and exclusive roles (one weather provider) that are granted to one
   mod and refused to a second, with a log line, instead of two mods patching the same bytes.

Non-goals:

- A general-purpose binary-patching framework. A mod that needs a hook we don't offer asks for one (section 12).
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
| Scripting host | one mod embeds Lua (or similar) and exposes the API to `.lua` files: new mission triggers, dynamic campaign events, career rules | all of the above |
| File and data redirection | a mod manager that overlays mod folders virtually (no JSGME copying into the game folder) | file-open filter (stage 4) |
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
fogEnd = SH3MOD_FILTER_F(SH3F_CREW_FOG_DISTANCE_SEA, fogEnd, &ctx);   // one pointer test when no mod filters it
```

- The host (in `sh3.exe`) keeps one callback list per event and filter id, and one owner per override. Kernel.dll
  exports a single pointer to the host's dispatch table, because every module already links Kernel. A DLL's macro
  reads that pointer; it is null until the host is up and stays null when no mods are loaded.
- The vanilla reference build defines the macros as the plain value (`fogEnd`) or nothing, so its code is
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
| `SH3EV_SAVE_LOADED`, `SH3EV_SAVE_WRITTEN` | after a load completed / a save was written | save path and name, career and patrol folder, the mod's stored data |
| `SH3EV_UNIT_SPAWNED`, `SH3EV_UNIT_REMOVED`, `SH3EV_UNIT_DESTROYED` | 3D unit created / released / sunk or shot down | unit handle, type, side |
| `SH3EV_NEW_CONTACT` | a new contact for the player | contact handle, sensor |
| `SH3EV_WEAPON_FIRED`, `SH3EV_EXPLOSION` | torpedo, shell, depth charge (rack or K-gun), bomb fired / exploded; also an attempt with nothing left to fire | kind, position, owner, ammunition left |
| `SH3EV_WEATHER_CHANGED` | the environment applied new weather | old/new weather state |
| `SH3EV_GROUP_ARRANGED` | a group (convoy) arranged its units | group handle, unit positions |
| `SH3EV_COMMAND` | a game command was executed (keyboard, menu, mod) | command id, arguments |
| `SH3EV_KEY` | a key binding the mod registered was pressed (window active) | binding id |

### 5.2 Filters (simulation-affecting unless marked)

Filters exist only where a mod needs them; this is the starting set, driven by sections 6 and 7.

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
| `SH3F_ENV_PROFILE` (presentation) | which environment set (Atlantic, Arctic, tropics) the sky and water use | position, date |
| `SH3F_PRECIP_RENDER` (presentation) | the game's rain drawing: on/off, colour of head and tail, length, direction (snow look) | precipitation type and strength, wind, camera |
| `SH3F_REPORT_TEXT` (presentation) | the text of a report before it is shown: watch officer's weather report, patrol status report, contact report | report kind, the game's text |
| `SH3F_AMBIENT_VOLUME` (presentation) | the ambient sound level | listener inside/outside, depth |
| `SH3F_TEXTURE_LOAD` (presentation) | the format a texture is loaded with (compression on/off) | file name, format (**touches texture code: user decision, section 13**) |
| `SH3F_FILE_OPEN` (presentation, stage 4) | the path a game file is opened from | requesting module |

### 5.3 Overrides (exclusive roles)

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
  position, heading, speed, depth, damage, group, remaining ammunition by kind.
- **Contacts:** the player's contact list with sensor, bearing, range, age.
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
- Play a sound file (2D or at a position).
- **Mod save data:** `PutSaveData(key, bytes)` / `GetSaveData(key)`, written next to the save and restored on load
  (section 9). The weather mod's `.wxs` file is exactly this.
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
| Kernel.dll 0x1001a301 | `sTexture::Load` (Kernel/TEXMGR_dx.CPP) | `CheckSwitchTGACompressionOff` | texture compression off for TGA (for its environment and cloud textures) | `SH3F_TEXTURE_LOAD` (user decision: texture code) |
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
cause of the missed detection in the game itself is not traced yet; it is a candidate for a real fix (section 13),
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
look like 1.4b behaviour problems too; whether they get a native fix is the user's decision (section 13).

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

## 8. Two mods at once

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

## 9. Saves, replay and multiplayer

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
  mismatches.
- The replay checksum (if implemented) catches a mod that breaks determinism anyway, and names it if only one
  simulation mod is loaded.

## 10. Robustness

- **Crash attribution:** the host records which mod callback is running; our crash handler writes it into the log
  and the dump comment. A mod that crashes is named, so mods don't need their own crash handlers.
- **Errors, not crashes:** invalid handles, calls outside their allowed callback, wrong thread: the call returns an
  error code and logs once per call site.
- **Logging:** `[Mods]` lines in the CP log: loaded, refused (why), filters, events and overrides registered,
  refused claims, conflicts.
- **Off switch:** `[Mods] Enabled=0` and per-mod `Disable=`.

## 11. Implementation plan (if approved)

1. **Host and basic API** (no simulation hooks): loader, `SH3ModApi` v1 table, events `FRAME`, `SIM_STEP`,
   `LOGIC_STEP`, `RENDER` (2D layers), `MISSION_*`, `SAVE_*`, `COMMAND`, `KEY`; time, player, unit, environment,
   camera, map and path queries; commands, drawing, radio messages, key bindings, logging, sound, console; mod save
   data and the save side file. Enough for HUD, telemetry, input and radio mods. Tests: a sample mod in `src/tests`
   that exercises every call; run_all keeps passing with no mods.
2. **Simulation filters** in groups, first the moon-mod set of section 6.5, each with a T7-style test that a
   pass-through filter leaves the game bit-identical (a state-dump comparison with and without the sample mod).
3. **The weather provider and 3D drawing:** `SH3OV_WEATHER`, `SH3WeatherState`, `SetWeather`, `SH3EV_ENV_INIT`,
   the `3D_WORLD` render layer, `SH3F_PRECIP_RENDER`, `SH3F_REPORT_TEXT`. Test: a sample provider that reproduces
   the game's own weather leaves the game bit-identical.
4. **The candidate native fixes** of section 6.4 (and of 6.3, if the cause is found) as ordinary stability fixes
   with switches.
5. **Stage 4 extras** on demand: file redirection, more events, a scripting-host example.
6. **Freeze API 1.0** only after real mods (ideally both authors) have used it; until then it is 0.x and may
   change.

Each step works on VC7.1, VS2022 x86 and x64. The vanilla reference build compiles the hooks out.

## 12. Requesting new hook points

A mod author who needs a hook that doesn't exist describes what value or event they need and why. We add it as a
new id in a new API minor version, at a source line we choose so it keeps its meaning when our code changes. That
is the trade the API makes: mod authors give up "hook anything", and in exchange their mods survive our releases
and coexist with each other.

## 13. Open decisions (the user's)

- **Whether to do this at all, and when.** It is a feature, outside the stability and modernization stages. It fits
  after the x64 close-out.
- **Scope of the first version:** stage 1 only (presentation mods), stage 1 plus the moon-mod filters, or also the
  weather provider.
- **The authors:** whether to contact Rik007 and the weather mod's author, and offer them this document. The weather
  mod's licence forbids copying it, so for that mod the only route is the author porting it.
- **`SH3F_TEXTURE_LOAD`:** the moon mod v1.43 turns texture compression off for TGA files in `sTexture::Load`. A
  filter there touches texture code, which is otherwise not to be changed.
- **Native fixes:** the underwater-patch glitch below 5 m waves (feature 14); escorts out of depth charges stalking
  forever (feature 15); missed aircraft detection at high time compression (feature 16, cause to be traced first).
- **The mods folder and ini layout** (`mods\` next to `sh3.exe`, `[Mods]` in `communitypatches.ini`).
- **What a mismatched simulation mod set does on load:** warn and continue (proposed), or refuse.
