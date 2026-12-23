# Mod API step 2: work plan

Branch SH3-Modding-API. Design: [MOD_API_DESIGN.md](MOD_API_DESIGN.md) (section 15 step 2, section 6.5); step 1:
[MOD_API_STEP1_WORKPLAN.md](MOD_API_STEP1_WORKPLAN.md). Started 2026-12-21, after step 1's in-game check passed.

Step 2 is the simulation filters, first the moon-mod set of design section 6.5 (the hooks the Night Surface Attack
project v1.43 would need), with the events and actions that set names. Scope of the work, as in step 1: the
interface only; the sample mods exercise it and reproduce no analysed mod.

## 1. Ground rules (in addition to step 1's)

- **The filter machinery exists.** Step 1 (WP6) defined the 19 filter ids, their combine rules
  (`ModConflicts.cpp` `kFilters`), the registration (`OnFilter`, refused with `SH3MOD_E_UNSUPPORTED` until a hook
  is present) and the numeric dispatcher (`RunNumeric`). Step 2 adds the game side: a hook site per filter, its
  context struct, its value type, and `SetHookPresent` when the hook's module is loaded.
- **Pass-through is identical by construction.** A hook is `value = SH3MOD_FILTER_x(id, value, &ctx)`; with no
  handler it is the value itself (one test of a pointer or count). A handler that answers `SH3MOD_DEFAULT`, or 1 for
  a MULTIPLY filter, leaves the value bit-identical (`original * 1`). The context struct is built only when a handler
  exists, so building it can't change the game's floating-point state.
- **DLL hooks.** Most sites are in the DLLs (EnvSim.act, Kernel.dll, SimData.dll, SH3Sim.act, Sound.act). sh3.exe
  exports `SH3Mod_GetHost` (as it exports `CP_GetInterface` for our plugins); a DLL resolves it once with
  `GetProcAddress(GetModuleHandle(NULL), ...)` and keeps the pointer, which is null when no mod is loaded. The DLL
  side is one small header (`ModApi/ModHostDll.h`): the macros and the pointer, no host code in the DLLs.
- **Simulation filters register only at load or mission start** (step 1's `SimChangeAllowed`) and are recorded in
  the save side file like simulation mods. Presentation filters (`CLOUD_TEXTURE`, `AMBIENT_VOLUME`)
  may come and go at any time.
- **Order with our native options.** Where a site already has a community-patch or stability option (e.g.
  `[Stiebler] FoggyStormsWeather` on the weather transition), the filter sees the value after our native code: a
  mod changes what the player would otherwise get. A mod that needs an option off declares it (`requiresOff`,
  step 1).
- **Repository rules** as always.

## 2. Work packages

| WP | Content | Depends on |
|---|---|---|
| WP1 | The plumbing: the `SH3Mod_GetHost` export and `ModHostDll.h` (DLL side); `SH3MOD_FILTER_F` / `_D` / `_I` / `_COLOR` macros for exe and DLLs; typed runners for float, double, int and colour (RGBA as four floats); the value and context types in the hook table; `sim_sample` registers a pass-through on every simulation filter, `hud_sample` on the presentation ones; test host coverage (a fake module calling every filter macro, combine rules, refusal rules, the pass-through identity) | – |
| WP2 | Light and sky: `AMBIENT_LIGHT`, `LIGHT_COLOR`, `MOON_PHASE`, `ENV_COLOR`; the environment query (moved from step 1 WP3) | WP1 |
| WP3 | Visibility and sensors: `CREW_FOG_DISTANCE_OBJECT` / `_SEA` (EnvSim `SEnvMgr::Update`), `SENSOR_RANGE` per sensor kind (Sensors: visual, hydrophone, sonar, radar; context: observer, target, depths, sea state) | WP1 |
| WP4 | AI and groups: `CRASH_DIVE_DEPTH` (sh3commands `COrderAction::Execute`, the AI's dive orders), `GROUP_SPACING` (SimData `CUnitGroup::AutoArrangeGroupUnits`, the 500 m), `GROUP_SLOT` and the event `GROUP_ARRANGED` (`CUnitGroup::ArrangeGroupUnits`); the events `EXPLOSION` (depth charges, shells, torpedoes) and `WEAPON_FIRED` (SH3Sim `wpn_DCRack::Drop`, `wpn_KGun::Fire`, guns, torpedoes) | WP1 |
| WP5 | Weather: `WEATHER_TRANSITION` (EnvSim `SEnvMgr::Animate` / `RandomWeather`), `LIGHTNING` (`SEnvMgr::Update`'s storm switch), the event `WEATHER_CHANGED`, `CLOUD_TEXTURE` (EnvSim `Clouds::Action`), `ENV_PROFILE` (the environment set the sky and water use); the weather fields of the environment query | WP1 |
| WP6 | Sound and the remaining actions: `AMBIENT_VOLUME` (Sound `SoundInfo::Copy`), the hydrophone volume as a game option (`SH3OPT_VOLUME_HYDROPHONE`, traced from `SoundCmd::ExecuteCmd`) | WP1 |
| WP7 | Tests and documentation: per WP, a native test that calls the hooked function in our built module with a pass-through handler and without the host and compares the outputs bit for bit (where the function can be called alone, as the Kernel and EnvSim invariant tests do); the in-game check (a state dump with and without the pass-through `sim_sample`, x86 and x64, as step 1's part A, plus each filter seen changing the game with a test mod); the hook table; the guide's filter chapter | WP2-WP6 |

Order: WP1, then WP2 to WP6 in any order (each is committed on its own and listed here when done), then WP7.

## 3. Not in step 2

- `SH3F_PRECIP_RENDER`, `SH3F_REPORT_TEXT`: design step 3, with the weather provider.
- `SH3F_TEXTURE_LOAD`: designed together with texture-cache work (design 5.2), which is parked.
- `SH3F_FILE_OPEN`: design step 5 (file redirection).
- The console print: the 1.4b game has no console (step 1 WP4); it comes with `RegisterCommand` and a console of
  the host's own.
- The candidate native fixes of design 6.3 / 6.4 (escorts out of depth charges, missed aircraft at high compression,
  the underwater patch below 5 m waves): design step 4, as stability fixes with switches.

## 4. Open points found while planning (to settle in the WP that meets them)

- `ENV_PROFILE` swaps the environment set (Atlantic, Arctic, tropics); the moon mod does it by swapping environment
  data and textures through captured objects. WP5 traces what the game loads per set and whether a switch during a
  mission is possible without a reload; if not, the filter is asked only at mission start.
- `SENSOR_RANGE` covers four sensor kinds in different code (`Sensors/Sensors.cpp` and the AI's own checks); WP3
  lists every check and decides whether all go through the one filter id with the kind in the context.
- Values that are vectors or colours (`LIGHT_COLOR`, `ENV_COLOR`) use CHAIN: the combine rule passes the whole
  colour; a MULTIPLY on a colour is not offered.

- **`SH3F_ENV_PROFILE` (settled in WP5).** 1.4b's environment sets are its sea types: `Data/Env/Env.cfg` maps
  `SeaTypeNN` to a sea colour table (`[EnvColors]`, `EnvColorsNN.dat`, the `EnvColors` controller) and a sky colour
  table (`[SkyColors]`, `SkyColorsNN.dat`), and the scene loaders (sh3.exe `CGameSim::LoadScene`,
  `LoadMuseumScene`) load the pair of the mission's `SeaType` (a career patrol's is 0; `Env.cfg`'s sea type map
  settings, `SeaTypeImageDim*`, are read but nothing looks a position up). The tables are loaded with the scene, so a
  switch during a mission needs a reload: the filter is asked once per scene load. It is a simulation filter
  (design 5.2 had it as presentation): the colour tables set the scene's lights, which the AI's light level and the
  visual sensors read. The user kept it in step 2 (2026-12-21).

## 5. Progress

- **WP1** (the plumbing): `ModApi/ModFilterHooks.h`, one header for the hooks in sh3.exe (`SH3MOD_ENABLED`), in the
  DLLs (`SH3MOD_DLL`, in every VS2022 project's `SH3CommonDefines`) and in the builds without the API (the plain
  value): `SH3MOD_FILTERING(id)` (the one test; the context is built only after it), `SH3MOD_FILTER_F32` / `_F64` /
  `_I32` / `_VALUE`, `SH3MOD_DLL_LISTENING` / `SH3MOD_DLL_RAISE`. sh3.exe exports `SH3Mod_GetHost`, a fixed
  `SH3ModHostLink` block (handler counts per filter and event, the runners). A hook site is listed in
  `ModConflicts.cpp` `kFilters` with its value and context type; the host marks those filters present at startup,
  and the hook table shows them. A multiply product of exactly 1 returns the game's value itself.
  Tests: `filterhook.dll`, a stand-in game DLL built with `SH3MOD_DLL` and without it, called by test_host before the
  mods load (every filter id, a set of float bit patterns including zeros, a denormal, the infinities and a NaN: all
  unchanged, nothing asked) and in a mission (the same combined values as the exe's own hooks; zeta's two
  pass-throughs, a factor of 1 and `SH3MOD_DEFAULT`, keep every bit; an event raised from the DLL reaches the mods).
- **WP2** (light and sky). Sites, each asked only while a mod has the filter:
  - `SH3F_AMBIENT_LIGHT` (float, no context): SH3Sim `_SimMan::Update`, the light level (the mean luminance of the
    ambient and sun lights) right after it is computed, before the night test (`m_bNightChanged`). It is what the
    AI's night rules (below 0.21) and `IsAirWatchDark` read. The visual sensors read the scene's lights themselves,
    so a mod that wants them to see more or less changes `SH3F_LIGHT_COLOR`.
  - `SH3F_LIGHT_COLOR` (`SH3LightColor`: r, g, b, intensity; `SH3CtxLight`: ambient / sun / sun reflection, weather,
    sun altitude): EnvSim `SEnvMgr::Update`, after the colour table set each light. Drawing and simulation both read
    the result. The moon mod's own edit sits one step later, in Kernel `UpdateLightColor` (the colour sent to the
    device); the hook is in the environment so the simulation sees the same light as the screen. A result that
    isn't finite is dropped.
  - `SH3F_MOON_PHASE` (float, the lunation 0..1; `SH3CtxMoon`: the environment's clock): EnvSim `SEnvMgr`, both
    places that compute it (the sky update in `UpdateTime`, and the scene start). A mod's value is wrapped into 0..1.
    In 1.4b the moon phase picks only the moon's texture tile; the light does not depend on it.
  - `SH3F_ENV_COLOR` (`sh3u32` 0xRRGGBBAA; `SH3CtxEnvColor`: the table slot, weather, sun altitude): EnvSim
    `EnvColors::GetColor`, every read of the table (sky, water, fog, wake, sun, lights). The slot ids are the table
    offsets / 4 (`SH3EnvColorSlot`).
  - `LIGHTNING` moved to WP5 with the weather (it is the storm switch next to the weather type).
  - `GetEnvironment` (`SH3Environment`: light level, sun and moon altitude, moon phase, moon illumination), from
    step 1 WP3; the weather fields follow with WP5.
  - `ModFilterHooks.h` declares the two kernel32 functions itself instead of including `<windows.h>` (several game
    sources keep it out; filterhook.cpp includes it after the header to check the declarations match).
  - `sim_sample` registers pass-throughs on the four filters and logs at the mission end how often each was asked:
    the in-game state-dump check with and without it (WP7) shows they run and change nothing.
  Tests: the ModApi suite (the query against the fake game, the sample's registrations now accepted); the full
  solution x86 and x64; the EnvSim and SH3Sim invariant suites.
- **WP3** (visibility and sensors):
  - `SH3F_CREW_FOG_DISTANCE_OBJECT` / `_SEA` (float, the full-fog end in the game's fog units; `SH3CtxFog`: the start
    and the metres per unit): EnvSim `SEnvMgr::Update`, right after the fog table gives the ranges, so after our
    H.sie night vision (`FogTable::GetRange`). OBJECT is the fog over objects (`CGameSim::m_fogAbove`, a fraction of
    `m_fogDistance`): the simulation's visual range follows it (`_SimMan::m_fFogRange`, the AI's fog term, the
    player's lookouts). SEA is the fog over the water surface (`m_water.m_fogEnd`, a fraction of the camera's far
    plane; drawing only). A changed end pulls the start down to it if needed.
  - `SH3F_SENSOR_RANGE` (float, metres; `SH3CtxSensor`: kind, player or AI, observer, target, distance): both
    detection checks, the player's (sh3.exe `CSensorsCtl::Detect`) and the AI's (SH3Sim `cmdr_AIFight::Detect`),
    once per sensor and target. The result replaces the sensor's `MaxRange` in the range test and in the range terms
    of the detection chance (the player's range and aspect factors; the AI's range curve and fog term). H.sie's
    wolfpack sensor rule still identifies the WP_Visual sensor by its own `MaxRange` value.
    The "pinged" test (sh3.exe `CGameInfoMonitoringSensors::Action`, the crew's "Enemy is pinging us!" and the
    detected-by-ship state) asks the filter too, with the AI check's context (sonar, AI, the unit, the player, the
    range), so it agrees with a mod that lengthens or shortens an AI sonar.
    The other `MaxRange` reads are left as they are: the navigation map's circles and the crew's gun ranges
    (`CrewAI.cpp`).
  - `SH3MOD_UNIT_HANDLE` (ModFilterHooks.h): the handle a hook gives a mod for a SimData `CUnit`, the same as
    `GetUnit`'s (ModGame.cpp uses it too).
  - `sim_sample` adds pass-throughs on the three filters. The host test's unhooked-filter check now uses
    `SH3F_TEXTURE_LOAD`.
- **WP4** (AI and groups, the weapon events). Filters asked only while a mod has them, events raised only while a
  mod listens (`SH3MOD_DLL_LISTENING`):
  - `SH3F_CRASH_DIVE_DEPTH` (float, the keel depth in metres; `SH3CtxCrashDive`: the keel depth now, the sea floor's
    depth under the boat): sh3.exe `SubCmd::ExecuteCmd`'s `CMD_Crash_dive` (the player's or the crew's order, the
    site H.sie's `COrderAction` hook reaches) and its copy `StabCrashDiveRefused` (the dive alarm, A3-G2-21), so
    both agree. The AI's units never dive in 1.4b (no AI depth order exists), so "AI order" is dropped from the
    filter's description.
  - `SH3F_GROUP_SPACING` (float, metres; `SH3CtxGroup`: leader, formation, columns, units): SimData
    `CUnitGroup::ArrangeGroupUnits`, the form every formation goes through, so it covers the default formations
    (500 m convoys, 300 m column groups: `AutoArrangeGroupUnits`) and a mission's random groups (their own
    spacing). A changed value is used as whole metres, 1 to 100000.
  - `SH3F_GROUP_SLOT` (`SH3GroupSlot`, metres from the leader, x to starboard, z ahead, before the formation is
    turned to the leader's heading; `SH3CtxGroupSlot`: leader, unit, formation, role, column and row or ring
    place, grid size, spacing): once per unit the formation places (column units, the convoy's grid, escorts and
    aircraft on their rings). The unit moves only when a mod changed the offset, so a pass-through keeps its
    position bit for bit (`leader + (pos - leader)` would not).
  - `SH3EV_GROUP_ARRANGED` (`SH3EvGroupArranged`: leader, formation, columns, spacing, and each unit's role and
    final position): at the end of the same function. Formations are built while a mission or a save loads (before
    `SH3EV_MISSION_START`) and for campaign traffic later.
  - `SH3EV_WEAPON_FIRED` (`SH3EvWeaponFired`: kind, owner, count, stock before, position): at the orders of SH3Sim's
    weapons, `wpn_DCRack::Drop`, `wpn_KGun::Fire`, `wpn_Hedgehog::Fire`, `wpn_Cannon::Fire` (guns and flak), and
    when a torpedo leaves its tube (`wpn_SubTorpedoSys::FireTube`) or a bomb its aircraft (`amun_Bomb::Update`).
    Racks, K-guns and guns raise it also for an order with nothing left (count 0), the moon mod's "out of depth
    charges" sites.
  - `SH3EV_EXPLOSION` (`SH3EvExplosion`: kind, owner, unit hit, position, damage radius): where the round reaches
    the hit manager's explosion: `amun_DepthCharge::Update` (depth charges, hedgehog charges, bombs),
    `amun_Shell::Update` (time fuse and impact), `amun_Torpedo::Detonate` (not a torpedo that runs out or a dud).
  - `SH3Sim/SimModHooks.h`: the SH3Sim helpers (a sim unit's handle through its `SSimFound` record, a scene point
    on the map through `CSimController::FromScene` / `FromSceneScaled`).
  - `sim_sample` adds pass-throughs on the three filters and counts the three events; its counters now restart at
    the mission end (a mission's loading already asks the group filters). The samples session raises each event.
- **WP5** (weather):
  - `SH3F_WEATHER_TRANSITION` (`SH3Weather`: clouds, precipitation, fog, wind speed and heading, the targets the
    environment moves to; `SH3CtxWeather`: the targets before, the game's wind limits, the storm factor, the
    period): EnvSim `SEnvMgr::Animate`, once per weather period on the machine that runs the weather, after the
    game's random step and our native options (`[Stiebler] FoggyStorms*`, `[HSie] BadWeather`, ...). A changed
    result gets `SetWeather`'s rules (precipitation only under rain clouds, the fog in the cloud type's range and 3
    in rain, the rain's target intensity from the precipitation) and a wind of at least 0; it is not clamped to the
    game's maximum wind (Stiebler's options go beyond it too). It then goes into the mission record and the
    multiplayer weather message like the game's own.
  - `SH3EV_WEATHER_CHANGED` (`SH3EvWeatherChanged`: the targets before and after, `received`): after the step, and
    when the weather is taken from the multiplayer host or from a save being loaded (`received` 1).
  - `SH3F_LIGHTNING` (sh3i32 on/off; `SH3CtxLightning`: cloud weather, storm factor): `SEnvMgr::Update`, after the
    game's rule (rain clouds and a storm factor above 0.5), at each environment update.
  - `SH3F_CLOUD_TEXTURE` (presentation; `char[128]`, the file; `SH3CtxCloudTexture`: the cloud type 0..2 or 3 for
    the transition texture, the scene's name): `Clouds::Action`, when the clouds load their textures (once per
    mission). A changed file is cached under its own name (the texture cache is keyed by name).
  - The environment query's weather fields (`SH3Environment`, now 76 bytes): the cloud type drawn and the cloud
    weather the colours use, the fog type, the rain intensity, the current wind, the storm factor, the lightning
    state, and the targets (`SH3Weather`).
  - `SH3F_ENV_PROFILE` (sh3i32, the sea type 0..255; `SH3CtxEnvProfile`: `Env.cfg`'s number of sea types, the
    player's position, the mission's date): both scene loaders, before the sea and sky colour tables load; a
    result outside 0..255 keeps the game's type, and so does a type whose two colour files are not there
    (corrected in WP7 after the in-game check: the game's fallback for a type without an `Env.cfg` key is the
    fixed name `EnvColors00.dat` / `SkyColors00.dat`, which GWX and OneAlex don't have (their tables are
    `EnvColors_Atl.dat`, ... for the types 00, 80, 150); the scene then loaded no colours and the moon's quad showed
    black. Now refused, with a line in `SH3Mods.log`). The mission's `SeaType` itself is not changed (saves keep
    the mission's value).
  - `sim_sample` adds the three simulation filters and counts `SH3EV_WEATHER_CHANGED`; `hud_sample` passes the
    cloud textures through.
- **WP6** (sound):
  - `SH3F_AMBIENT_VOLUME` (presentation; float, a loop's level in percent; `SH3CtxAmbientVolume`: the loop, where
    the player listens, interior camera, the camera's height, the boat's depth): SH3Sound `SdAmbient::SetVolume`,
    where the game sets the player's ambient loops (sea, underwater, interior, hydrophone; the cross-fade between
    them over four updates, the hydrophone's level each update), and the wind gusts' level in `SdAmbient::Action`.
    The moon mod patches `SoundInfo::Copy` (Sound.act) only to find the ambient controller; `SdAmbient` is where the
    levels are decided. While a loop's level stands, the filter is asked again at each update and a different
    result is sent, so a factor that follows the depth takes effect at once; a pass-through sends nothing more than
    the game does.
  - `SH3OPT_VOLUME_HYDROPHONE` (80..100, the hydrophone's gain in percent; the game's keys keep 0.8..1.0): get and
    set the player's sonar station's gain (sent to the sound system while the hydrophone is on, as SoundCmd does).
    The game sets 0.9 when the boat's sonar station first updates, which is after `SH3EV_MISSION_START`; a value a
    mod set is used there instead (`SH3MOD_HYDROPHONE_START` in `CSonarStation::FindSensors`), for the rest of the
    run or until the mod unloads. Setting it without a player submarine is allowed (it applies to the next one).
  - `hud_sample` passes the ambient level through; the test mod sets and reads the hydrophone gain.
- **WP7** (tests and documentation; the in-game check is the user's):
  - `src/tests/ModApi/run_passthrough.py --vs2022` (in run_all, VS2022 column): instead of a native test per WP,
    one emulator test for all of them. It finds every function of the x86 build that asks a filter or raises a step
    2 event: in the DLLs the callers of `sh3mod_dll::Link()` and the readers of its statics, in sh3.exe the readers
    of the filter counts and of step 2's event slots (the host's own objects excluded). Each one runs twice from the
    same inputs (12 cases): without a host (GetProcAddress finds no `SH3Mod_GetHost`) and with a fake host whose
    handlers return every value unchanged (in sh3.exe the counts patched to 1 and the dispatchers jumped to the
    handlers). It requires the same registers, return value, memory writes and the game's calls with the same
    arguments. The API's own code (Link, the `Mod*` / `SimMod*` helpers, the host's functions, malloc / free for
    the event payloads) runs for real in both runs and its own calls are not compared; the stubs' generated results
    are keyed by call site (emucheck's new `STUB_SEED_BY_SITE`), so a helper's calls leave the game's stubs alone.
    Result: 26 functions, 0 differ; a handler is reached in 16 of them. Not reached with random inputs (the
    in-game check covers them): `Clouds::Action`, the cannon and the torpedo tube, the four `amun_*::Update`,
    `CGameInfoMonitoringSensors::Action` and the crash dive's `SubCmd::ExecuteCmd` / `StabCrashDiveRefused`.
  - `--teeth` (in run_all too): the same with handlers that change every value (a doubled float, `xor 1`, a byte
    of the value +1); it passes when the comparison sees a difference: 8 of the 26 differ. (`SEnvMgr::Animate`,
    `cmdr_AIFight::Detect`, `ArrangeGroupUnits` and `SdAmbient::Action` reach a handler but the changed value
    reaches nothing compared with these inputs.)
  - Found by the test and fixed: `SEnvMgr`'s light colour hook wrote the colour back even when the handlers left
    it unchanged (now only a changed result is written).
  - `src/mods/samples/filter_demo`: every hooked filter with a visible change and the hydrophone gain, chosen in
    its `settings.ini` (`Filters=none` by default: nothing registered). Built by `build_samples.py`, compiled and
    loaded by the ModApi test.
  - `MOD_API_STEP2_INGAME_CHECK.md`: part A, state dumps without mods, with the pass-through samples and with
    `filter_demo` loaded but idle (x86 and x64); part B, the samples' counts show every hook runs; part C, each
    filter seen changing the game with `filter_demo`.
  - The guide's chapter 8 (the game's filters), the samples' README; the hook table regenerated (unchanged).
- **WP7, after the user's first part C session (2026-12-22):**
  - `ENV_PROFILE` with filter_demo's sea type 1 drew the moon's quad black: GWX's (and OneAlex's) `Env.cfg` has the
    types 00, 80, 150 (`EnvColors_Atl.dat`, ...) and no `EnvColors00.dat`, the game's fallback name for a type
    without a key, so the scene loaded no colour tables. The hook now keeps the game's type when either colour file
    of the mod's type is missing (FileManager's `ExistFile`; a line in `SH3Mods.log`). filter_demo's default
    `SeaType` is 80 (the Mediterranean tables).
  - `LIGHT_COLOR` tints the boat, the crew and the ships, not the sky or the sea: the scene's lights light the 3D
    objects; the sky, the clouds and the water take the colour tables' colours (`ENV_COLOR`). As the game does;
    the docs said "a red world" and are corrected.
  - `run_passthrough.py --effects` (run_all "ModApi filter effects"): whether each filter works. Every filter's
    handler returns a known value and the hooked function must apply it (in its writes, call arguments or return
    value, and not in the run without a host; a transformed value must change the outcome; a range or a spacing
    must decide the outcome against the other extreme). ENV_PROFILE also runs without the colour files: the
    game's type must then load. Result: ENV_COLOR, MOON_PHASE (UpdateTime, Init), LIGHT_COLOR, both fogs,
    AMBIENT_LIGHT, AMBIENT_VOLUME (SetVolume, Action), the AI's SENSOR_RANGE and ENV_PROFILE (both loaders, and
    refused without files) applied. Not shown with generated inputs: the player's SENSOR_RANGE
    (`CSensorsCtl::Detect` faults before the range) and GROUP_SPACING (no group units); not reached at all:
    GROUP_SLOT, WEATHER_TRANSITION, LIGHTNING, CLOUD_TEXTURE, CRASH_DIVE_DEPTH. The in-game check covers those.
- **WP7, the user's in-game check (2026-12-22):**
  - Part A, x64: A1 (no mods), A3 (sim_sample + hud_sample) and A4 (A3 + filter_demo, `Filters=none`), a new
    single mission, dump after 60 s: A1 vs A3 and A1 vs A4 give 0 differences of 107050 keys (`statedump_1.txt`)
    and of 877 (`statedump_ini.txt`). The 18 rule violations are the same in all three dumps (the checker's ranges
    against the mod's data: unit type 16, `minWind` 3.0, headings a hair outside [0, 360]), not the API's.
  - Part C: the user judged the filters to work in the game; a full audit follows when the whole API is done.
