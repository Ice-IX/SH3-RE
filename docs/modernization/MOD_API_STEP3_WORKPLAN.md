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
| WP1 | The interface: `SH3WeatherState` (a mask of the fields set: the cloud type, the rain level, the fog type, the wind speed and heading targets, lightning; air and water temperature and pressure, kept for the reports; the wave fields if WP2 finds a safe way to set them), the provider's callbacks struct (`Init`, `Update`, `Release`) and its context (date, time, position, the game's own weather of this step, whether a load, the game dt), `SetWeather` (a provider only), `SH3EV_ENV_INIT` and its payload; the environment query's new fields (the port zone, which caps the wind; appended, size-versioned); the test host's coverage (claim, refusal, release, the callbacks called in order, `SetWeather` refused to others) | – |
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

## 5. Open points (to settle before or in the WP that meets them)

- **The game's random numbers while a provider owns the weather.** The game's weather step draws from Kernel's
  `Random32`, the generator the rest of the game shares. If the step is skipped, every later draw of the game
  (the AI, the campaign, the damage) comes out different from a game without the provider. Proposed: the game's
  step still runs (its draws are made, its result goes into the provider's context as "the game's weather") and
  the provider's state replaces it. A provider that returns the game's weather is then bit-identical, which is
  the test of design 15 step 3, and a provider changes only the weather. The alternative (skip the step) is what
  the design text says ("generation skipped") and what the weather mod does today; it changes the random stream.
  The user's decision.
- **The API version.** Step 2 appended `GetEnvironment` and stayed at 0.1. Step 3 adds a role, a struct, actions
  and the device events that step 1 marked "from API 0.2": proposed 0.2 for step 3, with the 0.1 table a prefix of
  it (mods built for 0.1 keep working).
- **The waves.** `m_waves[4]` are the environment's four wave sets by wind speed (Env data). The weather mod
  writes them; a provider setting them must not leave the sea's rebuild (`m_sea.Init` on a harmonics change)
  half-done. WP2 decides whether `SH3WeatherState` carries wave fields or only the wind (the game then derives
  the sea from the wind as now).
- **Multiplayer clients.** The provider runs only where simulation mods may (single player). The master/client
  weather messages stay the game's.
- **`3D_WORLD`'s site.** Candidates: the environment's own drawing pass (EnvSim, where the rain is drawn, with the
  scene camera), or Kernel's scene render after the opaque objects. WP3 picks the one with the scene's fog and
  depth state and the smallest change.

## 6. Progress

(none yet)
