# Mod API step 3: work plan

Branch SH3-Modding-API. Design: [MOD_API_DESIGN.md](MOD_API_DESIGN.md) (section 15 step 3, sections 5.3, 7 and 9);
step 2: [MOD_API_STEP2_WORKPLAN.md](MOD_API_STEP2_WORKPLAN.md). Started 2026-12-22, after step 2's in-game check
(x64 part A identical; the user judged the filters to work; a full audit follows when the whole API is done).

Step 3 is the weather provider and 3D drawing: `SH3OV_WEATHER`, `SH3WeatherState`, `SetWeather`, `SH3EV_ENV_INIT`,
the `3D_WORLD` render layer and its drawing calls, `SH3F_PRECIP_RENDER` and `SH3F_REPORT_TEXT`: what the Dynamic
Weather Simulation v0.4 (design section 7) would need. Scope as before: the interface only; the sample mods
exercise it and reproduce no analysed mod.

## 1. Ground rules (in addition to steps 1 and 2)

- **The override machinery exists.** Step 1 (WP6) defined the roles, `ClaimOverride` / `ReleaseOverride`, scopes,
  the refusal of overlapping claims and the conflict report; a role without its hook answers
  `SH3MOD_E_UNSUPPORTED`. Step 3 adds the first role with a hook: the callbacks struct, the hook sites, and
  `SetHookPresent` when EnvSim.act is loaded.
- **Pass-through stays identical by construction.** With no provider the hooks are one test of a pointer. A
  provider whose `Update` answers `SH3MOD_DEFAULT` leaves the game's weather as the game made it.
- **The weather is simulation.** The provider is a simulation role (claimed only at load or mission start, recorded
  in the save side file, refused in multiplayer like every simulation mod). `PRECIP_RENDER`, `REPORT_TEXT` and the
  3D drawing are presentation.
- **Order with our native options.** The community-patch weather options (`[Stiebler] FoggyStorms*`, H.sie's
  random first period and bad weather) shape the game's own weather step; the provider's state applies after
  them, as a filter's value does.
- **Repository rules** as always.

## 2. Where the game makes its weather (EnvSim, traced for this plan)

- **`SEnvMgr::Init`** (EnvSim/SEnvMgr.cpp): the start weather from the mission (`CMission` `m_nClouds`,
  `m_nPrecipitation`, `m_nFog`, `m_nWindHeading`, `m_fWindSpeed`) with the rules of `SetWeather` (fog clamped to
  the cloud type's range, 3 while it rains); the rain intensity (precipitation * 0.5), the fog ranges, the waves
  (`UpdateWaves(0)`). The site of `SH3EV_ENV_INIT` and the provider's `Init`.
- **`SEnvMgr::Animate`**: every frame. The multiplayer master's `RandomWeather` (season and latitude), then every
  `WeatherHours` (the weather timer, or our options' cycles) the weather step: new targets for the wind, the cloud
  type, the rain level and the fog, each drawn with Kernel's `Random32` (`RandomRange`); step 2's
  `WEATHER_TRANSITION` filter and `WEATHER_CHANGED` event sit at its end. Every frame after it the current wind
  turns and changes speed towards its target, and `UpdateWaves` sets the sea from the four wave sets (`m_waves`)
  by the wind speed. The provider's `Update` goes where the weather step decides its targets.
- **`SEnvMgr::SetWeather` / `GetWeather`**: the game's own setter and getter of the targets (fog, clouds,
  precipitation, wind heading and speed); `SetWeather` is the model for the API's `SetWeather`.
- **`Rain::BeforeRender`** (EnvSim/Rain.cpp): draws the rain as lines with Kernel's camera (`BeginLines`,
  `MoveTo3D` / `LineTo3D`, head and tail colours, length from the drop size): the site of `PRECIP_RENDER`.
- **`CRadioReports::Report`** (Menu/RadioReports.cpp, sh3.exe 0x491BE0): the watch officer's weather sentence
  (sea, clouds, wind, temperature, direction); **`CRadioReports::SendPatrolReport`** (0x491500): the patrol status
  report; the contact report in the same file. The sites of `REPORT_TEXT`.
- **`CGame::RenderMenus`** (SH3/Game.cpp) raises the 2D layers today (`2D_HUD`, `TOP`); `3D_WORLD` needs a site
  inside the scene's drawing, with the scene camera and its fog (WP3).

## 3. Work packages

| WP | Content | Depends on |
|---|---|---|
| WP1 | The interface: `SH3WeatherState` (a mask of the fields set: the cloud type, the rain level, the fog type, the wind speed and heading targets, lightning; air and water temperature and pressure, kept for the reports; the wave fields: the four wave sets, the wave height and scale), the provider's callbacks struct (`Init`, `Update`, `Release`) and its context (date, time, position, the game's own weather of this step, whether a load, the game dt), `SetWeather` (a provider only), `SH3EV_ENV_INIT` and its payload; the environment query's new fields (the port zone, which caps the wind; appended, size-versioned); the test host's coverage (claim, refusal, release, the callbacks called in order, `SetWeather` refused to others) | – |
| WP2 | The provider in EnvSim: `Init` and `SH3EV_ENV_INIT` at the end of `SEnvMgr::Init` (a new mission and a load); `Update` at the weather step of `Animate`, its state applied with the game's rules (as `SEnvMgr::SetWeather`); `WEATHER_TRANSITION` not asked while a provider owns the weather (logged once), `WEATHER_CHANGED` still raised; `SetWeather` outside `Update` (applied at the next frame of `Animate`); `Release` and the return to the game's weather (the claim released, `[Mods] Enabled=0`); the save: the game's weather is saved as it is, the provider keeps its own state in its save data | WP1 |
| WP3 | 3D drawing: the `3D_WORLD` layer (in the scene, with its camera and fog) and `3D_OVERLAY` (after the scene, before the interface); the drawing calls in world coordinates (line lists, textured quads, point sprites; batched; with or without the game's fog), through Kernel's camera drawing as the rain uses it; `SH3EV_DEVICE_LOST` / `SH3EV_DEVICE_RESET` (reserved in step 1 for API 0.2) | WP1 |
| WP4 | The presentation filters: `PRECIP_RENDER` (`Rain::BeforeRender`: on/off, head and tail colour, length factor; context: rain intensity, wind, the camera), `REPORT_TEXT` (the watch officer's weather report, the patrol status report, the contact report: the game's text in, a mod's text out, chained in load order) | WP1 |
| WP5 | Tests and documentation: the pass-through test over the new hook sites (`run_passthrough.py`, and `--effects` cases for each); a sample provider that returns the game's weather of each step unchanged (the state dump with and without it identical: design 15 step 3's test); a sample that draws in `3D_WORLD` (markers at the units, or snow points) and filters the rain and a report; the in-game check (as step 2's); the hook table; the guide's chapters | WP2-WP4 |

Order: WP1, then WP2 to WP4 in any order (each committed on its own and listed here when done), then WP5.

## 4. Not in step 3

- The radio action exists since step 1 (`RadioMessage`); weather broadcasts need nothing new.
- `SH3OV_RADIO` and the other override roles: later steps (design 15 steps 5 and 7).
- `SH3F_TEXTURE_LOAD`, `SH3F_FILE_OPEN`: as in step 2's list.
- The candidate native fixes of design 6.3 / 6.4: design step 4.

## 5. Decisions (the user, 2026-12-22)

- **The game's weather step keeps running while a provider owns the weather**: its random draws are made, its
  result is the context's "game's weather", and the provider's state is applied over it in the same frame (and
  again after each game step, so the game's targets never show between the provider's updates).
- **`SetWeather` carries the wave fields** (the four wave sets, the wave height and scale): what the Dynamic Weather
  Simulation writes today. WP2 applies them so that the sea's rebuild is never left half-done.
- **API 0.2** for step 3; the 0.1 table is a prefix of it, mods built for 0.1 keep working.

## 6. Open points (to settle in the WP that meets them)

- **The frame-by-frame code around the provider.** Outside the weather step `Animate` keeps running every frame:
  the wind turns towards its target, `UpdateWaves` sets the sea from the wind, the wind target is capped at 6 m/s
  near land with files, and `RandomWeather` recomputes the season values (minimum and maximum wind, the storm
  factor). WP2 decides which of these act on the provider's state (the land cap, for one, may be applied or
  reported in the context) and how the wave fields survive `UpdateWaves`.
- **Multiplayer clients.** The provider runs only where simulation mods may (single player). The master/client
  weather messages stay the game's.
- **`3D_WORLD`'s site** (settled in WP3): `CGameSim::DrawMuseum` (game/scene.cpp, the scene's draw for every 3D
  view), right after `sCamera::Render`: the scene's camera, its depth buffer and its fog are still set, the
  transparent faces are drawn. Not EnvSim's rain pass: the rain object is skipped in the reflection pass and only
  exists where EnvSim does.

## 7. Progress

- **WP1** (the interface, API 0.2):
  - `sh3mod.h`: `SH3MOD_API_VERSION_MINOR` 2; `SH3EV_ENV_INIT` (19) with `SH3EvEnvInit` (load, clock, position, the
    targets after the provider's Init, whether a provider set them); `SH3WeatherState` (a mask `SH3WS_*` over the
    targets as `SH3Weather`, the wind now, the wind limits, lightning, the four `SH3WaveSet`s, air and water
    temperature and pressure), `SH3WeatherCtx` and `SH3WeatherProvider` (`Init`, `Update`, `Release`, a user
    pointer); the environment query's 0.2 fields (`nearLand`, `weatherProvider`, `reportMask` and the three report
    values); `SetWeather` appended to the API table.
  - A 0.1 mod keeps working: the query helper (`FillOut`) now takes the struct's first size (a mod built for 0.1
    passes the smaller `SH3Environment` and gets the fields it knows); before, any growth of a query struct would
    have refused every older mod.
  - The DLL link (`SH3ModHostLink`, appended): `roleOwned[]` and `Override(role, call, ctx, out)`;
    `ModFilterHooks.h`: `SH3MOD_OWNED`, `SH3MOD_OVERRIDE`, the calls `SH3MOD_WEATHER_INIT / _UPDATE / _PENDING`, and
    `SH3MOD_LINKED` (the host is there; tested before a site reads its own state, so a run without the host reads
    nothing 1.4b doesn't, T7 fixb's `Animate` case, and the site compiles out of VC7.1).
  - Host: `g_roleOwned` (a claim; a simulation role is not owned in a multiplayer mission), updated after every claim
    and release and at each mission start and end; a role's callbacks struct is checked against its smallest size
    (every struct starts with its size); `ModWeather.cpp`: the provider's calls (the host fills the state, clears the
    mask, calls with the mod as the current one, keeps the report values), `SetWeather` (the owner only, in a
    mission; two calls before the next update merge), the owner's `Release` when a claim ends (`ReleaseOverride`,
    and at shutdown after `SH3EV_SHUTDOWN`, before `SH3Mod_Shutdown`). The hook table lists each role's callbacks
    struct.
  - Tests (`test_host`, `testmod.c`, `filterhook.cpp`): zeta is the provider; its Init and Update through the DLL
    route, SetWeather from its Update and the pending state taken once, a DEFAULT update that changes nothing, the
    report values, no owner in a multiplayer mission and the owner back after it, `ENV_INIT` from the DLL, the
    Release between `SH3EV_SHUTDOWN` and `SH3Mod_Shutdown`; good is refused SetWeather; a too small callbacks struct
    is invalid; a 0.1-sized environment query works and a smaller one is invalid; the plain DLL never asks.
- **WP2** (the provider in EnvSim, `SEnvMgr.cpp`):
  - `SEnvMgr::Init` marks the environment for `SH3EV_ENV_INIT` (only while a provider owns the weather or a mod
    listens). The first `Animate` after it raises it, after the provider's `Init`: on a load the save's weather has
    come in by then (the save's weather message is taken in that frame), so `load` is right and the provider sees the
    save's weather. The start weather applies at once (the clouds, the rain intensity and the fog as `Init` sets the
    mission's), not faded in.
  - Every `Animate` while a provider owns the weather, after the weather step: the step's filter
    (`WEATHER_TRANSITION`) is not asked and its `WEATHER_CHANGED` not raised; after a game step the provider's last
    targets are applied again; then `Update` (context: the game's targets after its step, the clock, the position,
    the game's wind limits, the storm factor, `nearLand`), then a pending `SetWeather` state; `WEATHER_CHANGED` when
    the targets differ from before the frame's step. The game's rules apply (the ranges of `SH3Weather`, a value
    that is not finite keeps the game's). The wind limits and the lightning switch are kept until set again or the
    claim ends (the limits set again every frame, as `RandomWeather` resets the season's). The wind now and the wave
    sets apply through `UpdateWaves(0)` (the whole sea at once; a new harmonics count rebuilds it with `m_sea.Init`,
    as the game's own wind change does). The land cap (6 m/s near a harbour) applies after the provider.
  - Lightning: the provider's switch after the game's rule, before `SH3F_LIGHTNING`.
  - When the claim ends (or in a multiplayer mission) the game's weather runs on from the provider's last state.
- **WP3** (3D drawing):
  - `SH3RL_3D_WORLD` in `CGameSim::DrawMuseum` after each pass's `sCamera::Render` (two passes when the camera is
    at the water line: under the water, then above it; `SH3EvRender.underwater`, a 0.2 field), before the fog is
    switched off; `SH3RL_3D_OVERLAY` once after the screen effects (the night vision's post effect), before the
    interface. Both are raised wherever the game draws the scene (a mission's views, the museum, the event camera).
  - `Draw3DLines`, `Draw3DQuads`, `Draw3DSprites` (API 0.2): points as float offsets in metres from an origin in
    map coordinates (double), so batches keep their precision anywhere on the map; `SH3Vertex3D` (position, colour,
    texture coordinates), `SH3Sprite3D` (centre, size, colour); flags `SH3D3_FOG`, `NO_DEPTH_TEST`, `DEPTH_WRITE`,
    `ADDITIVE`; quads and sprites take an image of `LoadImageFile` (which now loads in any layer). The host checks
    every point (finite), the counts (whole primitives, at most 65536) and the flags; the 2D calls stay 2D-only and
    the 3D calls 3D-only (`E_STATE`).
  - The game side (ModGame.cpp): every point to camera space in double (map metres to scene units, less the
    floating origin and the camera), the identity world transform, then Kernel's own drawing: the line list as
    the rain, `sCamera::DrawPrimitive` with camera-space points as the bitmap particles (quads turned to face the
    camera, so both sides show whatever the culling; sprites as the particles' camera-facing squares). Fog, depth
    test and write and the blending are set for the call and put back as the scene had them.
  - `SH3EV_DEVICE_LOST`: Kernel's `PresentFrame` when `Present` reports the device lost (through the DLL link;
    `SH3EV_DEVICE_RESET` stays WinMain's, after the reset).
  - Tests: the 3D layers through their macro (sizes, `underwater`), each call reaching the fake game with its
    origin, last point, image, flags, camera and fog; the refusals (a partial primitive, unknown flags or image, an
    infinite origin, a negative sprite size, 2D in 3D and 3D in 2D, 3D outside a render); `DEVICE_LOST` through
    the DLL route.
- **WP4** (the presentation filters, API 0.2):
  - `SH3F_PRECIP_RENDER` in `Rain::BeforeRender` (EnvSim), once per frame the rain is drawn (not in the water's
    reflection), before the streaks: value `SH3PrecipRender` (draw on / off, head and tail colour, a length factor;
    a factor that is not finite or below 0 counts as 1), context `SH3CtxPrecipRender` (intensity, streaks drawn,
    the wind at sea). With the drawing off the rain's update still sees it drawn (`m_fTimeSinceDraw`), so the drops
    move as without the mod. The VC7.1 build keeps the original code (`#if defined(SH3MOD_DLL)`).
  - `SH3F_REPORT_TEXT` at the three reports of sh3.exe: the watch officer's weather report (`CRadioReports::Report`,
    before the message log), the patrol report (`SendPatrolReport`, before the radio log) and the crew's contact
    report (`FormatContactReport`, after its text). Value `char[4096]`, cut back to the report's buffer
    (`maxLength`); context `SH3CtxReport` (the kind and the game's values behind the text: the weather's indices
    and temperature, torpedoes and tonnage, the contact's type, aspect and bearing).
  - Tests: good's rain look through the DLL route (colour and length changed, the rest kept); the report chain
    as before; the hud sample's report filter now registers (0).
- **WP5** (tests and documentation):
  - The provider's apply (`ModWeatherApply`, EnvSim): outside `Init` a target equal to the environment's changes
    nothing, the values that follow a target included (the cloud type, the rain's target intensity), and a heading
    is wrapped only outside 0..360 (the game keeps 360). So a provider that returns `ctx->game` leaves the game as
    the game set it, also after a loaded save, where the cloud type can differ from the clouds' target until the
    first weather step.
  - Samples: `weather_sample` (simulation; `Mode=game` by default: the game's targets of each frame through the
    provider, Init answers SH3MOD_DEFAULT; `calm` and `storm` fix the weather from the start) and `world_sample`
    (presentation: a mast over every ship in `SH3RL_3D_WORLD`, lines with fog and additive lights over everything,
    not in the underwater pass; the rain as snow or off; a line added to each report). `build_samples.py` builds
    both and copies their settings; the samples README.
  - The ModApi test's sample session runs both: the provider's Init (DEFAULT) and an Update returning the game's
    weather unchanged, the 3D layer under and above the water (one batch of lines and one of sprites), the rain
    filter and a patrol report; the expected log lines.
  - The pass-through test's `--effects` cases for the two filters: `PRECIP_RENDER` with the drawing off changes the
    outcome (the emulator's inputs draw no streaks, so the colours reach no call), `REPORT_TEXT` reaches the game in
    the contact and the weather report (the effects run reads 64 bytes behind every stack pointer passed to a call:
    the weather report's text goes to the message log by pointer). `SendPatrolReport` times out before its filter in
    the emulator, as before.
  - `MOD_API_STEP3_INGAME_CHECK.md` (part A: state dumps without mods, with `weather_sample` and with
    `world_sample` too; part B: the samples' counts; part C: each feature on the screen) and the guide's section 9
    (API 0.2).
