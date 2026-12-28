# Mod API step 5: work plan (the remaining roles, the weather mod v0.5, the graphics extension)

Branch SH3-Modding-API. Design: [MOD_API_DESIGN.md](MOD_API_DESIGN.md) (section 15 step 5 "further domains",
sections 5.3, 7, 11); earlier plans: [step 3](MOD_API_STEP3_WORKPLAN.md), [step 7](MOD_API_STEP7_WORKPLAN.md).
Planned 2026-12-23, after step 7 and its audit fixes (4cf25e2c).

The user asked for a plan of everything at once: what the Dynamic Weather Simulation v0.5 needs that API 0.3
lacks, and the functionality behind the 12 override roles that `sh3mod.h` reserves but that are not implemented
(only `SH3OV_WEATHER` is; a claim of any other role answers `SH3MOD_E_UNSUPPORTED`). Scope as always: the interface
only; samples exercise it and reproduce no analysed mod. The order of this step relative to the user's testing and
step 6 (the scripting host) is a decision (section 7).

## 1. Ground rules (in addition to steps 1 to 7)

- **The game draws first.** The game has one random generator (`Random32`, Kernel/Math.cpp:659) shared by the
  simulation, the music pick, the event camera's shake, the radio rolls, the crew casualties and the career picks.
  Every provider hook runs the game's own code with its own draws, hands the game's result to the provider in the
  context, and applies the provider's answer over it, as the weather provider already does. A provider never
  changes the number of draws, so the rest of the game sees the same sequence, presentation roles included.
- **Providers draw from their own stream.** `GetRandom(stream)`: a host generator per mod and stream, seeded from
  the mission's seed and kept in the save side file. A provider must not call anything that draws `Random32`.
- **Pass-through stays identical by construction.** No claim: one byte read (`SH3MOD_OWNED(role)`) per site. A
  claim whose callback answers `SH3MOD_DEFAULT`: the game's values stand, nothing is written. Each role gets
  `run_passthrough` cases (plain, teeth, effects) like the filters.
- **Simulation roles are off in multiplayer** (as now); every traced site is master- or server-only already.
- **Presentation stays presentation.** The graphics extension, music and the camera director are refused nothing
  for presentation mods, and change no simulation state (the "game draws first" rule covers their random draws).
- **The VC7.1 build compiles all of it out**; the VS2022 builds add no call, read or data without the host.
- **Repository rules** as always.

## 2. Findings that shape the plan (traced for this plan)

- **Scoped claims can't be found today.** `OverrideCall` (ModApi/ModConflicts.cpp:402) always searches with an
  empty match, and `FindOverride` (449) skips every claim scoped by side, class, units, weapon or sensor when the
  match lacks that field. Harmless now (the weather role has no scope); every scoped role needs a scoped call, a
  per-role dispatch (today only `WeatherCall`), and a per-unit cache of the owning claim (a class-name compare on
  every sensor check would be too slow).
- **Fog in rain.** Rain forces fog 3 in six places: SEnvMgr.cpp:1742 (`SetWeather`), 2884 (`Init`), 3161
  (`Animate`), our hooks at 121 and 227, and MissionGenerator.cpp:593. The visual range follows the fog type, not
  the rain. The mission's fog copy (`CMission::m_nFog`) stops air strikes above 1 (MisFight.cpp:54) and feeds the
  community-patch wolfpack sensor, fog warnings and weather meter. The rain intensity is continuous 0..1
  (Rain.cpp:186) but its targets are only 0, 0.5 and 1.
- **The harbour cap.** v0.5 keeps the 6 m/s cap ("works from the first moment"); its "+0x3FC" port flag is the field
  `SH3Environment.nearLand` already reads (`m_bGenActive`). Nothing to add.
- **The game's lens effect** (sh3.exe 0x4D9BCA) is the post-effect tail of `CGameSim::DrawMuseum` (scene.cpp:1170):
  `SH3RL_3D_OVERLAY` already comes after it. `SH3RL_3D_WORLD` is drawn into the effect's render target while an
  effect runs, so world-layer drawing is blurred with the scene (to document).
- **Optics.** The camera manager answers the active camera type (`Query(0xce48e00a)`, 28 types,
  camera/GameCameras.h:40), `CGameSim::m_opticalZoom` the zoom; periscope heads are `obj_Extensible` parts
  (Extensible.cpp:214 `GetHeight`). Binoculars and UZO "raised" are camera activations (types 6 and 18).
- **Sky.** The game has stars already (500, `DrawStars`, SEnvMgr.cpp:1260). `Sky::AfterRender` (Sky.cpp:89) is the
  site for a sky layer and also runs for the water's reflection camera (a moon path). The order of dome, moon and
  clouds inside the Sky node comes from scene.dat: to confirm with a run log. The moon's and sun's azimuth and
  direction are SEnvMgr fields (+0xA4/+0xA8, +0x84/+0x88). The clouds' vs.1.1 program takes the light in c9-c11
  (Clouds.cpp:346). The Kernel has occlusion queries (only the sun halo uses them).
- **Screen copy.** No permanent copy of the scene exists ("GameRenderTarget" is filled only during a lens effect).
  `GrabScreen` / `StretchRect` (TEXMGR_dx.CPP:1063) can fill a host texture before `SH3RL_3D_OVERLAY`; Kernel
  render targets survive a device reset by themselves (OTLENG_dx.CPP:542).
- **Shaders.** The game assembles vs.1.1 / ps.1.1 text with D3DX; the rest is fixed function. Mod bytecode needs
  only the core `CreateVertexShader` / `CreatePixelShader` (VC7.1 and x64 alike). A shaded draw must flush the
  Kernel's batched draws and reset its cached state afterwards (`CurPixelShader`, the vertex program, the stream).
- **Sea height.** `CWaterObject::GetHeight` (WaterObject.cpp:394) is an O(1) CPU query on the 65x65 FFT mesh
  (nearest vertex; a bilinear one in EnvSim/Float.h:36). During drawing `DrawMuseum` scales the sea's grid by the
  optical zoom (scene.cpp:1004), and far away the drawn sea adds the earth's curvature.
- **Lightning.** `Flash::Action` (Flash.cpp:~103-150): a strike every MinTime..MaxTime s at MinDistance..MaxDistance
  and Height, at a random bearing; no event.
- **Possible 1.4b bug (not part of this step).** Flooding (PageBarracks.cpp:10278) and an efficiency below 0.33
  (gameinfo.cpp:5214) call `CTimeComprManager::DoCommand(6/7)`, which handles only 0, 1, 16, 17 and 18
  (Utils/TimeCompr.cpp:117): probably meant as `SetTimeCompr`. Confirmed in the originals on 2026-12-28: sh3.exe
  calls vtable offset 0x18 with 6 (0x437526, in 0x436f40) and with 7 (0x4faade, in 0x4fa9f0), while the report
  state's causes next to it call 0x1c (`SetTimeCompr`); Steam's Utils.dll vtable (0x10009a6c) has DoCommand
  (0x10006500) at 0x18, and its switch table (0x10006604) sends 2..15 to the plain return. So in 1.4b flooding and a
  compartment below 0.33 never limit the time compression. Fixing it would be a separate, switchable native fix
  (the user's decision); the TC role does not list them as causes.

## 3. Sub-steps and work packages

Each sub-step is its own API minor version, committed and tested on its own (both builds, run_tests x86/x64,
run_passthrough with new cases, the run_all subset, an in-game check document), with a guide chapter and the hook
table updated. Cheap filters ship with their sub-step even where a whole role would be overkill for most mods.

### 5A Foundations (API 0.4)

| WP | Content |
|---|---|
| A1 | Scoped overrides: `SH3MOD_OVERRIDE_AT(role, match, call, ctx, out)` (ModFilterHooks.h, an appended host-link function for the DLLs), a dispatch table per role, the owning claim cached per unit and sensor kind (a claim generation counter), the conflict report listing scopes |
| A2 | `GetRandom(stream)` per mod and stream (a fixed algorithm, the same on x86 and x64), seeded from the mission's seed and the mod's id, saved in the side file; the "game draws first" helper used by every role; `SH3MOD_SUPPRESS` (a new return code for "drop this", used by radio and filters that veto) |
| A3 | Round handles (`SH3Round` for torpedoes, depth charges, bombs, hedgehog projectiles), per-round data, `round` in `SH3EV_WEAPON_FIRED` (appended) |
| A4 | Career data: `PutCareerData` / `GetCareerData` (stored per career next to Careers.cfg); `GetCareer` (captain, boat name and number, flotilla, base, rank, renown, patrol number, career folder) |
| A5 | Hook plumbing in SH3Collisions.act and MissionEngine.dll (the include and the link; no hooks yet), and the AI queries every AI role needs: `GetAIContact(unit, i)` (target, sensor flags, level, position, unseen time, the four detection rates) and `GetAIState(unit)` (kind, skill, target, orders, group role and timer, damage, flooding, weapons left) |
| A6 | Tests: the test host's scoped claims (overlap, refusal, cache invalidation), the random streams across a save, the career store; pass-through unchanged |

Done: A1 + A2 (API 0.4).
- `SH3MOD_OVERRIDE_AT` and `SH3ModOverrideMatch` are in ModFilterHooks.h; `OverrideAt` is appended to the host link (60 bytes on x86, 112 on x64; ModHost.cpp asserts both sizes, and run_passthrough.py's fake link follows them).
- `OverrideCallAt` dispatches per role (`RoleCall`; `ClaimEnded` too, so ModWeather.cpp's is now `WeatherClaimEnded`). `OwnerFor` caches the owner per role, unit, weapon and sensor, keyed by a claim generation that every claim and release bumps.
- The conflict report already listed scopes.
- The "game draws first" rule is in sh3mod.h's override section. Each role's context will carry the game's own result as its hooks arrive (5B onwards).
- `SH3MOD_SUPPRESS` (2) is defined; hooks say where they take it.
- `GetRandom` (ModRandom.cpp) uses PCG32 streams per mod and stream. They are seeded at each mission start from the game's `Random32` state and the mod's id. The state is read without drawing: one `Random32`, then a step back with the inverse multiplier 0x1f6931e5 and `RandomSeed`, so the game's sequence is untouched and no Kernel export is added. Only Kernel's [Debug] RandomLog sees the extra draw. The streams are saved as the host block `@random` and come back on load.
- Tests: scoped claims by side and unit through the cache, the macro and the DLL route; the streams after a save, a load and a fresh start; the cache after shutdown; the side file's `@random` blocks.

Done: A3 (rounds).
- `SH3Round` handles (ModRounds.cpp). The game's hooks name a round by its `CSimAmmo` (`SH3MOD_ROUND`): the first time it gets the next handle, after that the same one. `~CSimAmmo` tells the host when the round goes (`SH3MOD_ROUND_GONE`), but only while the host holds a handle. Handles are never reused in a run; a mission's start and end forget every round.
- `SH3EvWeaponFired.round` (the reserved field, same size) carries the torpedo or bomb the order set off; it is 0 for the racks, K-guns, hedgehogs and guns.
- A new event, `SH3EV_ROUND_LAUNCHED`, is raised for each round as it leaves its weapon: the torpedo tube, the DC rack and K-gun drops, each hedgehog bomb, and a bomb's release. The plan did not list it; it was added because per-round data is no use to a mod that never learns of a rack's or hedgehog's rounds.
- `GetRound` (kind and owner; `SH3MOD_E_NOTFOUND` once the round has gone), and `SetRoundData` / `GetRoundData` (at most 4096 bytes a value, 64 KiB a mod). Round data is not saved.
- The host link is now 72 bytes (x86) and 136 (x64); run_passthrough.py's fake link follows. Pass-through now covers 40 hooked functions (the rack, K-gun and hedgehog updates and `~CSimAmmo` are new) with 0 differ. The teeth run shows 11 differences (10 before): the extra one is `cmdr_AIFight::Detect`'s sensor filter. emucheck's inputs depend on code addresses, which moved when SH3Sim was rebuilt.

Done: A4 (the career).
- `GetCareer` (`SH3CareerInfo`, 516 bytes on both): the captain (`g_PlayerName`, also the career folder's name), the boat's `UnitName` and `ClassName` with the number taken from the name, the boat type (`g_CampaignMode`), the flotilla (`m_flotList[m_flotillaIdx]`) and the base (`m_startLocation + 750`), both as menu string ids with their names, `g_PlayerRank`, `g_PlayerRenown`, the patrol's number (`m_curPatrol + 1`: during a patrol `m_curPatrol` counts the patrols before it, as `SaveCareer` and the radio report use it), and the folder `<user>\data\cfg\Careers\<captain>\`. GameAdapter gains `GetCareer`.
- `PutCareerData` / `GetCareerData` (ModCareer.cpp): per mod, in `Careers.sh3mods` next to Careers.cfg (version 1, an FNV-1a check). It is read at a career patrol's start (`SH3GM_CAREER`, `SH3GM_CAREER_SAVE`) and written after `SH3EV_MISSION_END` or at the host's shutdown, only when a mod changed something. It is written through a temporary file; when no data is left, the file is removed. The data of mods not loaded is kept. A damaged file is set aside as `.bad` and the data starts empty. Limits: 64 KiB a value, 1 MiB a mod.
- `CGameInfo::DeleteCurrentCareer` calls `SH3MOD_CAREER_DELETED(path)` after it removes Careers.cfg, and the host deletes `Careers.sh3mods` (and a `.bad`) next to it. Like the save hooks, it always runs (a deletion is rare). Not covered: deleting a patrol from the career list (PageLoadCareer) does not roll the career data back. The guide says to key values by patrol number where that matters.
- Tests: GetCareer through the fake career; the data's isolation per mod; its absence before the patrol's end; read back in the next patrol; removed values and the file going when none are left; the deletion hook; `SH3MOD_E_STATE` outside a career patrol. Pass-through is unchanged (40 functions, 0 differ; teeth 11; effects 0).

Done: A5 (plumbing, the AI queries).
- SH3Collisions and MissionEngine include ModFilterHooks.h through their own headers (`SH3Collisions/ColModHooks.h` from ColisionableObject.cpp, `MissionEngine/MisEngModHooks.h` from MissionEngine.cpp). No hook uses them yet; both modules already get SH3MOD_DLL from vs\Directory.Build.props, and the link is the header's inline lookup, so neither image changes until a hook arrives (5E, 5F).
- `GetAIContact(unit, i, &c)` (`SH3AIContact`, 72 bytes on both) walks the unit's fight commander's `m_pContacts` (`CAIPoint`). It gives the target (the point's link targets the contact's commander, whose `m_pRecord` is the unit), `m_nFlags` & 0x7f (sensor bits 0-3, lost 0x10, new 0x20, grouped 0x40), the level, the unseen time, the four rates, the position (`m_fPos` plus the floating origin x 10, as `CSimController::FromScene`, without its wrap), the range and the speed.
- `GetAIState(unit, &s)` (`SH3AIState`, 76 bytes): `m_nKind`, `m_fSkill`, the contacts, `m_dHostile`, `m_nAttackers`. For a ship commander it adds the target point's unit, the current order (`CAIShipOrder::m_nType`) and the queue length, the group it leads (`m_pLedGroups`) or follows (`m_pFollowGroup`) with its kind and `m_fTime`, `CheckDamage`'s damage and flooding sums, `m_nTorpedoSeen`, the guns, and for a `unit_Ship` the charges left in `m_pRacks` and `m_pKGuns` and the salvos of `m_pHedgehogs`.
- So that sh3.exe can read them, `CAIShipGroup` and the base `CAIShipOrder` moved unchanged from AIShip.cpp into `Sim/AIShipParts.h`.
- Not done here: GetAIState's "orders" is the order queue, not the mission's orders; the group kinds 1..5 are reported as the game numbers them (their meaning comes with the escort role, 5D).
- Tests: the test host's fake answers passed through, the refusals (past the last contact, no commander, unknown unit, a short size). Pass-through is unchanged (40 functions, 0 differ; teeth 11; effects 0).

Done: A6 (tests, the sample, the in-game check). 5A is done in code.
- A1 to A5 brought most of their tests with them: the claims by side and unit through the cache, the macro and the DLL route; the random streams after a save, a load and a fresh start; the rounds; the career data from a patrol to the next, its removal and the career's deletion; the AI queries.
- Added: the scoped claims between missions. A unit claim and a class claim overlapping a side claim are refused, as is a class claim on a side a unit claim holds. A claim on another side and one with no unit in common are taken. After each claim and release the owner cache follows (a cached "no owner" becomes the new claim, and back). A second release, another mod's release, a scope the role lacks and an empty unit list are refused. A simulation claim during a mission is refused (`SH3MOD_E_STATE`).
- Added: a damaged `Careers.sh3mods` is kept as `.bad`, the patrol starts empty, nothing is written while no data is put, and the career's deletion removes the `.bad` file too.
- `probe_sample` (src/mods/samples): a read-only sample of the 5A calls (the career and its data, `GetRandom`, the rounds, `GetAIState` / `GetAIContact` by Ctrl+Shift+5). The ModApi test runs it in the scripted samples session.
- MOD_API_STEP5A_INGAME_CHECK.md: a state dump with the sample (bit-identical), the career's names and data, the rounds, the AI at three moments, the random stream across a load. Not yet run.
- Pass-through is unchanged: no game source changed in A6.

### 5B The weather mod v0.5, without graphics (API 0.5)

| WP | Content |
|---|---|
| B1 | Fog in rain (if decided): `SH3WS_FOG_IN_RAIN` in the provider's mask and a context flag for `SH3F_WEATHER_TRANSITION`; the six forcing sites gated; `GetFogRange`'s "1..3 under rain clouds" kept or opened (decision); the save re-apply after a load; the side effects (air strikes, community-patch fog readers) documented |
| B2 | `precipIntensity` (0..1) in the weather state: the rain's target intensity, the 0/1/2 level still derived for reports and saves; `SH3PrecipRender.kind` (rain, snow, off) |
| B3 | Optics: `GetOptics` (view = the 28 camera types or a full-screen page, zoom, eye above the local wave, periscope heads above the water and how far raised, the game's lens effect and its amount); `SH3EV_VIEW_CHANGED` and `SH3EV_MAST_MOVED`; `SH3F_GAME_LENS_EFFECT` (presentation: suppress or change the game's drops and blur) |
| B4 | The sea: `SeaHeight(x, z, flags)` (metres, bilinear or the game's nearest vertex, from the unzoomed scales), `GetSeaPatch` (the 65x65 heights, scales and period, read-only for the frame), `SH3F_WAVE_PARAMS` (the interpolated wave parameters) |
| B5 | Sky values and small filters: sun and moon azimuth and direction in `SH3Environment`; `SH3F_STARS` (on/off, brightness); `SH3F_CLOUD_LIGHT` (the clouds' light direction and colours, for moonlight); `SH3F_SUN_VISIBILITY` (disc and halo, with the view and zoom in the context, so the optics can be told apart) |
| B6 | Lightning: `SH3F_LIGHTNING_STRIKE` (veto, distance, bearing, height, effect) and `SH3EV_LIGHTNING`; tunables for its times and distances |
| B7 | Tests and docs: test host coverage, pass-through cases (a fog-in-rain provider returning the game's state, the filters at identity), `weather_sample` extended (a light-rain-light-fog mode), the in-game check, the guide |

Done: B1 + B2 (fog in rain, the rain's intensity; API 0.5).
- `SH3WS_FOG_IN_RAIN` (0x200) goes with `SH3WS_FOG`. In `ModWeatherApply` (SEnvMgr.cpp) it opens the rain clouds' fog range to 0..3 and drops "3 while it rains". The provider's last state keeps it with its fog, so the re-apply after each game step keeps it too. A fog without the flag ends it, as do the claim's end and a new mission (Init starts with no kept state; after a load the provider gives it again in Init).
- The forcing sites: the provider's state is applied after the game's own in the same frame, so `SEnvMgr::Init` (2884), `Animate`'s step (3161) and `ModWeatherStep` (the transition filter, which never runs with a provider) are left as they are. `SetWeather` (1742) has no caller in the game's code. MissionGenerator.cpp:593 makes the mission's start weather before any provider runs.
- No context flag for `SH3F_WEATHER_TRANSITION`: decision 1 gives fog in rain to a provider only, and the filter never runs while a provider owns the weather.
- `SH3WS_PRECIP_INTENSITY` (0x400) with `SH3WeatherState.precipIntensity` (appended: 304 bytes) sets `Rain::m_fTargetIntensity`; the level follows (0 at 0, 1 below 0.75, else 2). A level without the intensity after an intensity sets the target back to the level's. Otherwise the target is touched only where the level changes, as before: after a load the level and the saved target may differ, and a provider passing the game's weather through must not change them. `SH3WeatherCtx.gamePrecipIntensity` (appended: 88 bytes).
- `SetWeather` takes the 0.2 struct (without the intensity) and merges the two flags with their fields.
- `SH3PrecipRender.kind` (appended: 20 bytes): snow draws the drops as flakes (a tenth of the length, the head colour), off draws none. The drops' motion is unchanged: it draws the game's random numbers.

Done: B4 (the sea).
- `SeaHeight(x, z, flags, &h)`: the nearest vertex with `CWaterObject::GetHeight`'s own expression (FtoU), or bilinear with EnvSim's `FloatGetHeight` (the floating objects'), in metres (the mesh's y x `m_scaleY` x 10). Map metres become scene units as `GetCamera`'s inverse (/10, less the floating origin).
- `GetSeaPatch` (`SH3SeaPatch`, 16936 bytes on both): the 65 x 65 heights, the period (3 x the sea's x / z scale x 10) and the map position of the patch's centre (the floating origin: vertex 32 sits at the scene's 0).
- The zoom: `DrawMuseum` multiplies the sea's x and z scales by `m_opticalZoom` and puts them back after the overlay layer. Inside a 3D layer the host divides them by the camera manager's zoom answer (`Query(0xCE48E01E)`, as `CCameraManager::Action`).
- `SH3F_WAVE_PARAMS` (20, chain, simulation): at the end of `SEnvMgr::UpdateWaves`, before the fog scale that follows the height scale. The value is what UpdateWaves wrote (the harmonics before its 0.1 rebuild test); a changed, valid result is written back with the same rebuild test. The bump scroll's u / v targets are left out (they move at a fixed rate).
- Tests: the fake sea's answers, the refusals (a NaN position, no output, a short patch, outside a mission); `run_passthrough --effects` gives the filter its scales.

Done: B3 (the optics).
- `GetOptics` (`SH3Optics`, 52 bytes): the camera type and zoom from the camera manager (`Query(0xCE48E00A)`, as HideObj; `Query(0xCE48E01E)`); the eye and the mast heads above the sea's nearest vertex under them (B4's `SeaHeight`); the masts are `unit_Submarine::m_pParts` [0], [1], [5] of the player's boat (`CMisSelection::m_pView`), raised = `m_fCurrent`, the head = the top of the mast object's box along its own up axis. The scene flag and the lens fields are the host's, from the DrawMuseum hook below.
- `SH3EV_VIEW_CHANGED` (24) and `SH3EV_MAST_MOVED` (25): polled in `EvFrame` while a mod listens or has called `GetOptics` (the frame hook's condition gains that test). A mast's start and stop compare its fraction's change with the poll before; its head with the sign of its height.
- `SH3F_GAME_LENS_EFFECT` (21, chain, presentation): `CGameSim::DrawMuseum`, after the community patches' `CP_SCENE_POST_EFFECT`, on `m_postEffectMode` / `m_postEffect`. A changed result is drawn this frame; after the post effect the host puts back what the game's own frame would have left (DrawMuseum clears the mode of an effect it drew), so `CCameraEffects` and the glare go on from their own values.
- Tests: the query, both events over five frames of the fake optics, the filter and its restore; `run_passthrough --effects` gives the filter a blur.

Done: B5 (the sky).
- `SH3Environment` (132 bytes): `sunAzimuth` / `moonAzimuth` as compass bearings from the environment's azimuths (east towards north); `sunDirection` / `moonDirection` the normalized `m_vSunPos` / `m_vMoonPos` (the drawn sun's, clamped at `MaxUnderwaterSunLightAngle`). A 0.2 struct gets the fields before.
- `SH3F_STARS` (22, chain, presentation, f32): `EnvSim::BeforeRender` asks `ModDrawStars` first while a mod filters (not inlined); at the game's value it returns false and the original `DrawStars` call runs, otherwise it is DrawStars with the brightness in place of 1 - daylight. The context has the moon's phase, not its lit fraction (a `cos` there left the x87 stack one deeper in the pass-through emulation). `DrawStars` draws the game's `Random32` for the twinkle (the rendering uses the shared generator), so at the game's value the draws are identical, at 0 the loop still draws the numbers, and stars by day (where the game returns early) take an LCG of the host's.
- `SH3F_CLOUD_LIGHT` (23, chain, presentation): `Clouds::BeforeRender` after the constants c9 to c11; the value is c10's colour, c11's colour, c10's factor and the world direction (`m_vDir48`, the sun light's y axis), colours first so the pass-through can find them. A changed result goes into the constants of that drawing only.
- `SH3F_SUN_VISIBILITY` (24, chain, presentation): in sh3.exe (the camera and zoom are there): `DrawMuseum` asks it before the scene, next to the lens effect; no disc clears the sun object's `visible` for the frame (its halo child and `Sun::AfterRender`'s occlusion quad go with it, so `CSunHalo`'s visible fraction falls) and puts it back after the post effect; the halo factor scales `CSunHalo::m_intensity` around its `Render` and puts it back.
- Tests: the environment's new fields and the 0.2 size; the sun filter hiding the disc and scaling the glare in the periscope, the game's values elsewhere; `run_passthrough --effects`: the stars change the outcome; the clouds are a 'controls' case (`ALT_VALUES` now takes struct values, the deref reads 192 bytes), not shown with generated inputs (the shader's error text is set).

Done: B6 (lightning).
- `SH3F_LIGHTNING_STRIKE` (25, chain, presentation; `SH3LightningStrike` 20 bytes): in `Flash::Action` after the game's last random number for the strike (the out-of-view roll is drawn as the game's `&&` would: only when out of view). The value is the game's strike in metres and compass degrees, its effect and whether it is placed; a changed position is placed from the bearing, a changed effect looked up in the equipment library (kept when not found). The VC7.1 build keeps the original lines (`#ifdef FLASH_MOD`).
- `SH3EV_LIGHTNING` (26; `SH3EvLightning` 24 bytes) after the effect object is placed.
- Tunables (the table's first rows): `Lightning.MinTime`, `MaxTime`, `MinDistance`, `MaxDistance`, `Height`, simulation. The sites pass the Flash controller's property (in the tunable's unit: v * 10 / 10 gives the same float back). `TunableValue` now returns the site's value while nobody set the tunable (it returned the table's default; with the table empty until now nothing changes). The DLLs reach it through the host link, appended: `tunablesSet` (the count, so the sites ask only while one is set) and `Tunable` (80 / 152 bytes).
- Tests: an unset tunable gives the site's value, a set one wins; `run_passthrough`'s fake link has one tunable set (the sites ask, the stub answers the default; teeth: twice it) and `--effects` moves a strike.

Done: B7 (tests and docs; 5B done in code).
- `run_passthrough --provider` (also in run_all): SH3OV_WEATHER owned, the provider gives the game's targets back
  with `SH3WS_FOG_IN_RAIN` and `SH3WS_PRECIP_INTENSITY` (init and pending: SH3MOD_DEFAULT); SEnvMgr.cpp's `s_mod...`
  statics are not compared. The filters at identity are the plain run's (every filter has a pass-through handler).
- It found two writes of the game's own values on the provider path, fixed in `ModWeatherApply`: the wind target was
  written even when equal (and a negative one clamped, a heading normalized); the intensity was compared after its
  clamp. Now a wind speed or heading equal to the environment's is left alone, and the intensity is compared as
  given, as the step 3 rule says ("a target equal to the environment's changes nothing"). Only the provider path
  changes; the game without a provider is untouched.
- `sky_sample` (presentation): Ctrl+Shift+6 logs `GetOptics`, `SeaHeight` (both ways), `GetSeaPatch`'s range and
  the sun's and moon's bearings; Ctrl+Shift+7 a sky demo (`SH3F_STARS` x2, moonlit `SH3F_CLOUD_LIGHT`, no sun or glare
  in the optics under rain clouds, no lens drops); the three new events logged. In test_host's samples run, with its
  filters checked.
- `weather_sample` mode `drizzle`: rain clouds, intensity 0.25, fog 1 with the fog-in-rain flag, 5 m/s from 225.
- MOD_API_STEP5B_INGAME_CHECK.md (parts A to F). Results: (the user's run, here).

### 5C The graphics extension (API 0.7: after 5D D1 part 1)

| WP | Content |
|---|---|
| C1 | `SH3RL_3D_SKY` from `Sky::AfterRender`, in the main and the reflection pass (`SH3EvRender.reflection`), depth-tested against the units, no depth write, no fog; the order inside the Sky node checked with a run log first |
| C2 | The scene texture: `RequestSceneTexture` / `GetSceneTexture`, one StretchRect a frame only when a mod asked, in `SH3RL_3D_OVERLAY` and `SH3RL_TOP`; multisampling, letterboxed and Hor+ views handled; no depth texture |
| C3 | Mod shaders: `CreateShader(vs bytecode, ps bytecode)` (compiled by the author; the host checks the version against the caps, pairs vs_3_0 with ps_3_0, limits the size), `DestroyShader`, `SetShaderConstants` (c16 up; c0-c15 filled by the host: matrices, camera, viewport, times, sun and moon, fog, underwater, zoom), a shaded draw path with its own vertex format (`Draw3DTriangles` with a shader and up to four images), the Kernel's batches flushed and its state caches reset after |
| C4 | `QuerySkyVisibility(direction, radius)` (a host occlusion query like the sun halo's, one frame late); optionally a layer before the game's transparent faces (a Kernel hook, `sCamera::Render`) |
| C5 | Tests and docs: a sample drawing stars in the sky layer and a lens drop with a shader over the scene texture (shader bytecode built by the sample's own build step, or committed as a binary blob built from its HLSL); device loss and reset; x86/x64; the in-game check; the guide |

C1's run log (2026-12-26): the drawing order is in the engine's `sCamera::LowRender` (Kernel/OTLENG_dx.CPP; first
wrongly noted here as not reconstructed). What the source shows: `sObject::AddChild` puts a new child in front of the earlier ones (later objects are walked first),
the transparent faces are queued and drawn last, and the dome's material is opaque (`Sky::Action` clears
`transparent`), so it is drawn with depth writes (`sCamera::Render` turns them on). The rest comes from the run log:
`[Debug] SkyRenderLog=1` (ModGame.cpp, while a mod watches the optics) writes the scene tree in the order walked,
the dome's distance and the camera's planes (MOD_API_STEP5B_INGAME_CHECK.md part G). User decision 2026-12-26: C1
to C5 wait for that log; 5D goes first. The header is append-only, so the versions follow the order done: 5D is
API 0.6, 5C the version after the steps done before it.

C1 settled from the source and the scene data (2026-12-26, the log no longer needed; user: start 5C after D1 part 1):
`LowRender` draws an object (its render controllers around it), then its children, then its siblings; transparent
materials are queued and drawn last, depth-sorted; opaque ones write depth. `scene.dat` (GWX and the user's
install alike) has `Sky` with Rain, Flash, fog, Clouds, Moon, Sun and three lights; prepended, they are walked in
reverse. `LoadScene` moves `SkyColor` (the dome, SkyColors_*.dat, no parent in the file) under `Sky` afterwards
(scene.cpp:786), so the dome is `Sky`'s first child: a layer drawn in `Sky::AfterRender` comes before the sun, the
moon and the clouds, and the transparent ones blend over it. `DrawMuseum` (the scene's draw) takes the terrain node,
`Sky` and the water out of the world and adds them back each frame, so they are walked first (water, `Sky`,
terrain) and the units after them. With the layer depth-tested and not writing depth the order of the opaque
objects does not matter. `CSkyController::BeforeRender` puts the dome at the camera (height 0) each frame and it is never
culled; stars drawn with the dome's transform at its radius (read from its geometry at run time) clip as it does.
The water's reflection draws each object with a reflection controller alone (`CWaterObject::Message(1000)`), so
`Sky::AfterRender` runs there with the reflection camera too.

Done: C1 (API 0.7).
- `SH3RL_3D_SKY` (5); `SH3EvRender` 28 bytes: `reflection`, `skyRadius` (0.7). Raised only to mods built for 0.7 or
  later (`RaiseFromMinor`): a mod that draws 3D for any layer that is not 2D would otherwise draw in it.
- `Sky::AfterRender`, after its own resets and only when the dome is drawn (`render`; its early return when the
  scene hides the sky stays first): `SH3MOD_SKY_LAYER` calls the host link's new `SkyLayer` (84 / 160 bytes).
- Host: `SkyBegin` measures the dome once per geometry (its nearest vertex, ignoring those within 1% of the
  farthest's distance), scales it by the transform's smallest axis, takes 0.9 of it (a face is nearer than its
  corners) less the camera's offset from the dome's centre, caps it at 0.98 of the far plane; saves the fog
  (`sCamera::fogtype` and the rest, exported) and turns it off. `Draw3D` in the layer: depth test on, depth write off,
  only `SH3D3_ADDITIVE`. `SkyEnd`: depth test and write on (both passes draw with them on: scene.cpp turns the depth
  test on before the reflection), the fog back.
- Tests: test_host (the scene's camera, the reflection's, a dome without geometry, a dome not drawn, an 0.6 mod);
  `run_passthrough`'s DLL link has a render listener, so `Sky::AfterRender` calls the counting `SkyLayer` stub.

Done: C2 (API 0.7, two functions appended: 304 / 600 bytes).
- `RequestSceneTexture(on)` (per mod), `GetSceneTexture(SH3SceneTexture *)` (32 bytes) in `SH3RL_3D_OVERLAY` and
  `SH3RL_TOP`. No game code: `EvRender3D` copies before raising the overlay while a mod asks; the end of
  `SH3RL_TOP` (the frame's last layer) marks the copy old, so a frame without a 3D scene has none.
- The copy uses the Kernel's own screen copy: a DataFormat 3 texture (as the sun halo's `SunBackBuffer`) whose
  `sTexture::Update` calls `GrabScreen`: from the current render target, the multisampled one in the functional
  build (`MS_GRAB_SOURCE`), else the back buffer; a StretchRect of the same size, so a multisampled source is
  resolved. The source rectangle is the camera's viewport, rows counted from the bottom as `sCamera::SetActive`
  gives D3D (`Y = BackBufferHeight - viewportBottom`): the letterboxed and Hor+ views copy their 3D part. The texture
  is the viewport's size (`MatFlag 0x20`: no power-of-two rounding unless `sTexture::bForcePow2`, then the next
  power of two up; the copy lands in its bottom left corner, D3D rows top down: `v0 = (texH - h) / texH`). One
  texture per size (`ModSceneTexture<w>x<h>`); a device reset releases it and the next `Update` makes it again
  without copying, so the host calls it twice then.
- The image table keeps a uv rectangle; `DrawImage` passes it to `DrawBitmap` (start and size), the 3D quads and
  sprites map their coordinates into it.
- Tests: test_host (asked in the HUD layer; E_STATE there, E_NOTFOUND before the copy, the copy in the overlay, drawn
  in TOP with its rectangle, gone in the next TOP).

Done: C3 (API 0.7, four functions appended: 320 / 632 bytes; `SH3ShadedDraw` 64 bytes).
- `CreateShader(vsText, psText)`, `DestroyShader`, `SetShaderConstants(shader, stage, first, count, values)`,
  `DrawShaded(SH3ShadedDraw *)`. No game code.
- Changed from the plan: shaders are **assembly text**, not bytecode. The shipped Kernel exports the shader objects
  the game itself uses from sh3.exe (`sVertexProgram`, `sPixelShader`: Terrain, SunHalo, ShipWakeRender), and they
  assemble text with `D3DXAssembleShader`; bytecode would need the device in sh3.exe, which the Kernel does not
  export. `fxc /Fc` writes such text from HLSL. The host checks the kind and version token, pairs vs_3_0 with ps_3_0
  and limits the size; the engine's assembler checks the rest (its message is logged), the device the caps
  (`CreateVertexShader Error`, or no pixel shader: E_UNSUPPORTED). A shader made before `Init3DEngine` (a mod's init:
  `sVertexProgram::bAvailable` still false) is assembled at its first draw.
- The draw goes through the engine's own paths, so its state caches stay right: `ActivateMaterial` (exported) first
  draws the game's pending primitives, then the mod's pixel shader is set as the global one (mode 1, as the sun halo's
  diffraction), its vertex program as the active one, the constants with `LoadVParameters`; the triangles go through
  `sCamera::BeginDrawPrimitive(mat, 3)` / `DrawPrimitive` / `EndDrawPrimitive` (FVF 0x452: position, normal, colour,
  four texture coordinates); then the active program and global pixel shader are put back. With a pixel shader every
  stage without an image gets `Tex.voidTex`, so all four coordinate sets reach the shader.
- The host's constants (c0-c15) differ from the plan's list: projection, camera axes, view size, real time, fog, under
  water and the planes; the sun, moon and zoom are left to the mod (`GetEnvironment`, `GetOptics`, then
  `SetShaderConstants`), and c12-c15 are kept at 0 for later.
- Tests: test_host (zeta): the text checks, a fake assembler error, a card's refusal, a shader assembled late, the
  constants' range and NaN checks, the draw's checks, the images at stages 0 and 3, destroy, the 64-shader limit, the
  shutdown destroying what a mod left.

Done: C4 (API 0.7, one function appended: 324 / 640 bytes).
- `QuerySkyVisibility(slot, bearing, elevation, radius, &visible)`: 16 slots a mod; each call asks its slot to measure
  this frame and gives the slot's last answer (0..1 of the disc's part on the screen, -1 when none of it was on the
  screen; E_NOTFOUND before the first answer). Inside `SH3EV_RENDER` only, so the measuring point (which needs a
  render listener) always runs for a mod that asks.
- How it measures: two of the engine's `sOcclusionQuery` objects a slot (exported; reset handled by the engine's query
  list), around a 24-sided disc drawn with colour writes off and no depth writes, just in front of the dome (C1's sky
  radius for the scene's camera; without one 0.98 of the far plane): once without the depth test (its pixels on the
  screen), once with it. The ratio is the answer, so the screen's edge and the camera's direction need no geometry
  in the host. The point: the end of `SH3RL_3D_WORLD` in the pass above the water (the scene drawn, its depth still
  there; the overlay comes after the post effect's render target is released). The card's answers are polled before
  the mods' handlers in the next such pass; a slot still waiting is not measured again. A camera under water with no
  pass above it measures nothing.
- What hides the disc: whatever wrote depth. The engine writes a transparent material's depth only when its object
  asks (`renderFlags` bit 1, `sCamera::LowRender`), so the clouds may not hide it: documented, with
  `GetEnvironment`'s cloud cover as the mod's source for that.
- Not done: the optional layer before the transparent faces (a Kernel hook in `sCamera::Render`). Nothing in 5C needs
  it; kept for later if a mod does.
- Fixed with it (C2, C3): a refused mod's record is cleared and reused by the next mod (ModLoader), but its scene
  request and its shaders stayed (the next mod would have owned the shaders and the request); `ReleaseActionsOf` now
  drops them, and the sky queries.
- Tests: test_host (zeta): the argument checks, E_STATE outside `SH3EV_RENDER`, three frames above the water (no
  answer, the card busy and no second measurement, then 100 of 400 pixels and a disc off the screen, measured again),
  the queries freed at the shutdown. good draws its 3D test only in its first world frame (its API errors stay under
  the 50 logged).

Done: C5 (5C done in code).
- `graphics_sample` (presentation; Ctrl+Shift+8 the demo, Ctrl+Shift+9 its state): 600 stars of its own in the
  sky layer at night (fading with the sun's altitude and the cloud weather), water drops on the lens (its own vs_1_1
  and ps_2_0 in assembly over the scene's picture, a 256x256 drop map drawn by `build_samples.py`), the moon's glow
  faded by `QuerySkyVisibility`; the shader made in its init (assembled at its first draw); the device's loss and
  reset logged (the engine keeps its shaders, images and queries through a reset). The drops' quad: the vertex
  shader takes its screen corners from stage 2's coordinates (no image there: as given); the points the host sees
  are a square in front of the camera, so nothing in the engine culls the triangles.
- Changed from the plan: the shader is assembly text committed in the sample (C3), not bytecode built by a step of
  its own.
- Tests: test_host's samples session (four frames of the sky, world and overlay layers with the demo on; the log
  key; a lost and reset device), at /W4 /WX on x86 and x64. The fake image loader knows the drop map; the shaded draw's
  log tells the scene's picture at stage 0 (2) from good's image (1).
- MOD_API_STEP5C_INGAME_CHECK.md (parts A to F: the state dump, the stars, the drops and the picture's orientation,
  the moon's glow, a lost device, the cost). Results: (the user's run, here).

### 5D Sensors, guidance, air strikes (API 0.6: 5D went before 5C)

| WP | Content |
|---|---|
| D1 | `SH3OV_SENSOR` (scope sensor, side, class): AI side in `cmdr_AIFight::Detect` (AIFight.cpp:290; after the game's rate 397 and roll 398, with a second call for sensors the game's gates rejected when the provider asks), player side in `CSensorsCtl::Detect` (Sensors.cpp:293, after the roll 548); the answer written into the contact's rate and flag, so the "pinging us" flag, the ping sound, the air-strike odds and the escorts follow; sensor data queries; `SH3F_SENSOR_AVAILABLE`, `SH3F_SONAR_PING` (presentation, at SdDetect), `SH3F_CONTACT_REPORT` |
| D2 | `SH3OV_WEAPON_GUIDANCE` (scope weapon): `Launch` (torpedo copy constructor and Init, depth-charge Init, shell fuse), `Steer` after the game's `Steer` in `amun_Torpedo::Update` (Torpedo.cpp:475), `Pistol` at end of run, premature, impact and proximity (519-629), depth-charge detonation (DepthCharge.cpp:224); `SH3F_TORPEDO_FAILURE` (arming distance, dud table, premature rate, magnetic), `SH3EV_TORPEDO_HIT`, `SH3F_RELOAD_TIME` |
| D3 | `SH3OV_AIRSTRIKE`: `Session` and `Pair` in `UpdateAirStrikes` (MisFight.cpp:51; the fog skip at 55, the roll at 170), odds events (391, 398, 408); `SpawnAirStrike` (CreateAirStrike with a seed from the mod's stream, posted like the game's message); `SH3F_AIRSTRIKE_ODDS`, `SH3F_AIRSTRIKE_SIZE`, `SH3EV_AIRSTRIKE`; tunables (fog threshold, 41/10/50 km) |
| D4 | Tests, a sample per role (a sonar model with a ping cycle; a pattern-running torpedo; air cover by date), pass-through cases, in-game check, guide |

Done: D1 part 1 (the sensor role, API 0.6).
- `SH3SensorCheck` (56 bytes), `SH3SensorResult` (8), `SH3SensorProvider` (20 / 40), `SH3SG_PASSED` / `SH3SG_REJECTED`, `SH3SP_ASK_REJECTED`; host side in ModSensor.cpp (`SensorCall`: OK applies `detected` and a finite rate of 0 or more; rejected checks only with the flag).
- Sites (VS2022 only; the VC7.1 code is the original): `cmdr_AIFight::Detect` after the roll, and a pass over the switched-on sensors the gates dropped before `if (!seen) return;`; `CSensorsCtl::Detect` likewise. The point's flags gather a whole scan's checks, so a rejected check's game answer is "not detected" and only what the owner changed is written back. A rejected check gets the sensor's unfiltered range: `ModSensorRange` returns its float in xmm0 (LTCG) and the pass-through emulation takes a called function's float from the x87 stack; the bearing's atan2 is an inline polynomial for the same reason.
- Tests: test_host (a passed check, a NaN rate, a rejected one with and without the flag, other kinds and sides, overlap, a weapon scope, the release); `run_passthrough --provider` owns SH3OV_SENSOR too (the stub answers OK with the game's answer; in sh3.exe `g_roleOwned` set and the host's own `OverrideCallAt`). `CSensorsCtl::Detect`'s 12 inputs all fault or time out in both runs (as before D1), so the player site is covered by test_host and the in-game check only.
- Still in D1: sensor data queries, `SH3F_SENSOR_AVAILABLE`, `SH3F_SONAR_PING`, `SH3F_CONTACT_REPORT`.

Done: D1 part 2 (API 0.7, after 5C: one function appended, 328 / 648 bytes; filter 26).
- `GetSensor(unit, index, SH3SensorInfo *)` (92 bytes). The player's boat: its `CSensorsCtl` (the scene makes one for
  the player only, scene.cpp:268; reached through `g_pSubWeapon->m_pSonarStation->m_pSensors`), the slots with a
  `CSensorData`: kind (the type mask mapped; `SH3SK_RADIO_DF` 6 added for the direction finder), on (manned and flag
  bit 1), available (`m_bSensorActive`), ranges, windows, height, efficiency, damage, sweep. An AI unit: its fight
  commander's `m_pArmament->m_apSensors[0..3]`: on, ranges, height window, the arcs given back as the file's degrees
  (`acos` of what `obj_Sensor` Init keeps), sensitivity. No AI commander: E_UNSUPPORTED.
- `SH3F_SENSOR_AVAILABLE` (chain, simulation; `SH3CtxSensorAvailable` 28 bytes). Player: `CSensorsCtl::
  UpdateSensorStates` after the game's three gates (the water, the mount height window), so the detection pass, the
  rejected-check pass and `CSonarStation::IsHydrophoneOn` (the player's hydrophone) all follow it; the crew, damage
  and switch gates stay after it. AI: `cmdr_AIFight::Detect` answers once per sensor before its loops (the switch's
  gate), both the detection loop and the rejected-check pass use it. The game has no speed or depth gate of its own
  (own speed is only a term of the chance), so "deaf at speed" is the mod's.
- VC7.1: the player's site is `if (false)`, the AI's macro is the original `m_bSwitchedOn` test.
- Tests: test_host (GetSensor for the player, an AI unit, the refusals; zeta's filter deafens the player's hydrophone
  only); run_passthrough `--effects` flips the value (both sites change their outcome).
- Still in D1: `SH3F_SONAR_PING`, `SH3F_CONTACT_REPORT`.

Done: D1 part 3 (API 0.7; filters 27, 28; two adapter entries appended).
- `SH3F_SONAR_PING` (chain, presentation; value `SH3SonarPing` volume / interval / play, context `SH3CtxSonarPing`):
  SH3Sound `SdDetect::Action` where the ping's timer runs out. While a mod filters it, `ModPing` works out the game's
  volume (the same `RandomRangeInl` draw, only when the game plays it) and the next interval as `Ping` / `Recalc` do,
  asks the filter, and plays / sets the timer. A mod can only silence a ping (no extra random draw). VC7.1: the
  original block (the `#if` is outside it).
- `SH3F_CONTACT_REPORT` (chain, simulation; value `SH3ContactReport` bearing / range / angle on the bow / speed, context
  `SH3CtxContactReport` site / fields / target / sensor flags): `CRadioReports::AddContact` (after the bearing and
  distance, before the range class), `MisCmd::ReportContact` (the watch officer's report) and `CTDC::Observe` (both
  exits; what it set). The host's `sh3mod::ContactReport` (ModUnits.cpp) validates per field; the contact's unit and
  flags through the adapter (`ContactUnitOf`, `ContactFlags`). The include is under `SH3MOD_ENABLED` in MisCmd.cpp and
  MisTDC.cpp.
- Tests: test_host (zeta's filter: the bearing wraps, a negative range is 0, a NaN keeps the game's, only the site's
  fields change); run_passthrough `--effects` entries 27 and 28 (its random inputs do not reach these four sites, as
  with the weapons' fire sites: the pass-through runs still compare them; the effect is for the in-game check).
- D1 done in code.

Done: D2 part 1 (API 0.7; filters 29, 30, event 27).
- `SH3F_TORPEDO_FAILURE` (chain, simulation; `SH3TorpedoPistol` 44 bytes, `SH3CtxTorpedoFailure` 20): at
  `amun_Torpedo::Init`, before it scales the record (metres, the unscaled premature rate). Changed from the plan: one
  call at the run's start rather than at the copy constructor, since the copy constructor runs when the tube is
  loaded (`LoadTube` spawns the torpedo) and the player's pistol switch writes `m_bMagnetic` after that. Only the
  changed fields are written back; chances outside 0..1, non-finite or negative values keep the game's.
- `SH3EV_TORPEDO_HIT` (`SH3EvTorpedoHit` 56 bytes): `amun_Torpedo::Detonate` (with a listener it runs the manager's
  `Explode` between the hull damage before and after, as SH3EV_SHELL_IMPACT), and the failed-contact path of
  `Update` after the dud roll (before the game's dud effect and stop). Update's contact detonation tells Detonate
  its cause through two DLL statics (zero-initialised; VS2022 only).
- `SH3F_RELOAD_TIME` (chain, simulation; float, `SH3CtxReloadTime` 24): `wpn_SubTorpedoSys::Reload` (the tube's
  load time and the transfer time, each frame they run), `wpn_Cannon` (the three reload starts), `wpn_KGun::Throw`,
  `wpn_Hedgehog` (the reload after a salvo). The DC rack has no reload timer.
- The part 3 structs' layout asserts were missing; added (SH3SonarPing 12, SH3CtxSonarPing 24, SH3ContactReport 16,
  SH3CtxContactReport 20).
- Tests: test_host (zeta's filters chain; the event to the listeners); run_passthrough `--effects` entries 29, 30.
- run_passthrough: `amun_Torpedo::Detonate` is not run (DLL_NOT_RUN). It became a function of its own (before, it was
  inlined into `Update`, which no input reaches), and its existing SH3EV_EXPLOSION hook is the first the inputs reach:
  `SimModUnit`'s `Message(SIMMSG_QUERYKIND, iid, 0)` stub writes through the null argument and returns a made-up
  pointer. Without the explosion listener it passes (12 of 12, checked by hand). The SimModHooks.h helpers stay
  `inline`: out of line, LTCG gives them register arguments the emulation does not follow.
- Still in D2: the guidance role (`SH3OV_WEAPON_GUIDANCE`: Launch, Steer, Fuse).

Done: D2 part 2 (API 0.7; the role existed without a hook).
- `SH3GuidanceOrder` (20), `SH3GuidanceState` (72), `SH3GuidanceFuse` (56), `SH3GuidanceProvider` (28 / 56),
  `SH3GO_*`, `SH3FC_*`; scope weapon, side, units. Host: ModGuidance.cpp (`GuidanceCall`: the callback's answer as
  given; the game's side checks each field in its own units).
- The game's yaw is radians with the compass the other way round: Transform3D::SetRotation (mode 2) gives the forward
  axis (-sin yaw, sin pitch, cos yaw), x east and z north, so compass = -yaw (as SubCmd::AimTorpedo's
  `m_fGyroAngle = -gyro`). A course is written as the shorter turn from the heading now (SimApproach does not wrap).
- Sites (VS2022 only, behind `SH3MOD_OWNED`): `amun_Torpedo::Init`'s end (Launch), `Update` after `Steer(dt)` (Steer),
  the contact roll (the same draw, then Fuse), an unarmed contact, the magnetic test; `amun_DepthCharge::Init`'s end
  (after its depth draw) and its fall test (the same calls, then Fuse); `amun_Shell::Init`'s end. Changed from the
  plan: no `Pistol` call at the end of the run (the game's end of range is not a fuse; Steer's speed 0 or the
  distance run cover a mod's own), and depth charges are one weapon kind (the round does not know its launcher).
- Tests: test_host (Launch, Steer with a NaN field, Fuse, DEFAULT, other weapons and sides, a sensor scope, a short
  provider refused, the release); run_passthrough `--provider` owns the role too (the stub answers OK with the game's
  answer).
- D2 done in code.

Done: D3 (API 0.7; the role existed without a hook).
- `SH3F_AIRSTRIKE_ODDS` (31; `SH3CtxAirStrikeOdds`, sites PAIR / DECAY / DETECTED / RADIO / REPORT),
  `SH3F_AIRSTRIKE_SIZE` (32; context `SH3AirPair`), `SH3EV_AIRSTRIKE` (28; `SH3EvAirStrike`, source GAME / OWNER /
  SPAWN), `SH3AirStrikeProvider` (Session, Pair; `SH3AirSession`, `SH3AirPair`, `SH3AirDecision`), `SpawnAirStrike`
  (the API's last function; `SH3_STREAM_AIRSTRIKE`), tunables `AirStrike.FogLimit`, `.TargetRadius`,
  `.SubGroupRadius`, `.StartDistance`. Host: ModAirStrike.cpp (the role's calls, the spawn queue); the adapter's
  `AirStrike` checks and makes a strike through MisFight.cpp's `ModAirStrikeMake`.
- MisFight.cpp (VS2022 only): `UpdateAirStrikes` takes the queued strikes first (the server), then the session test
  through `ModAirSessionDue` when the role is owned or a tunable is set (the game counts no step in fog: a refused
  session that was due is asked again); each base and target goes through `ModAirPair` when the role is owned, a
  filter is registered or a mod listens: the game's roll with the same random numbers in the same order, then the
  filters, Pair, the strike and the event. The air logic runs between two `RandomSeed(seed)` calls of
  CMisUnitsConfig's logic step (MisUnits.cpp), so a mod's changed strikes draw no number the rest of the game sees.
  The three odds raises and the decay go through `MOD_AIR_LEVEL`.
- Changed from the plan: no separate odds events (the odds filter's DETECTED / RADIO / REPORT sites cover them, with
  the level before in the context); SpawnAirStrike is queued to the next logic step (it adds units: never in the
  middle of the mission's unit walk), and its check runs at the call (E_UNSUPPORTED for a base without aircraft).
- Tests: test_host (the role's two calls, SpawnAirStrike's errors, queue and drop at a mission's end, the event),
  zeta's two filters; the saved random streams include the host's air strike stream.

Done: D4 (no game or host code).
- `src/mods/samples/combat_sample` (simulation): the three roles, one model each (a sonar with a ping cycle, a
  pattern-running torpedo, air cover by date); in test_host's samples session; build_samples.py builds it.
- MOD_API_STEP5D_INGAME_CHECK.md: parts A to E (the state dumps repeat, the sonar, the pattern torpedo and its
  compass, the air cover, a save). The 5D filters and events are covered by zeta's cases in the tests, not by a
  sample.
- 5D done in code. Results of the in-game check go here.

Done: E1 part 1 (API 0.8).
- `SH3UnitAIProvider` (Think, Decide, flags = the decisions asked), `SH3AIThink`, `SH3AIDecide`, `SH3AIChoice`,
  `SH3AD_TARGET`, `SH3AD_LEAVE_FORMATION`, `SH3AD_RETIRE`. Host: ModUnitAI.cpp (a decision not asked for answers
  SH3MOD_DEFAULT).
- SH3Sim AIShip.cpp (VS2022 only, behind `SH3MOD_OWNED`): Think in `cmdr_AIShip::Update` before `ChooseTarget`
  when the scan ran; TARGET at the end of `ChooseTarget` (after the follow group's override, before the net
  message: the other machines learn the owner's target); LEAVE_FORMATION and RETIRE in `CheckDamage`.
- The role existed without game code; the tests that used it as such (scoped claims, the owner cache) now claim it
  with an empty `SH3UnitAIProvider`.

Done: E1 part 2 (API 0.8; E1 done in code).
- The decisions `SH3AD_ESCORT_TASK` (`SH3AT_*`, ReportContact after the role draw; a task needs the candidates
  the game found for it), `SH3AD_GIVE_UP` (RunGroups, a group whose Update reports it due: the owner can keep a
  group the game drops or drop one it keeps), `SH3AD_ASW_RELEASE` (SimAIShipAttack's release window: racks,
  K-guns, the Hedgehog, after each one's roll), `SH3AD_GUN_FIRE` (Message 0x2DD7AA03, after ReportContact: the
  owner can fire by day), `SH3AD_STAR_SHELL` (RunGroups, after the roll), `SH3AD_AIR_ATTACK` and
  `SH3AD_BOMB_RELEASE` (AIAirplane.cpp Navigate). The decisions asked only when the game acts (STAR_SHELL,
  BOMB_RELEASE, LEAVE_FORMATION) let the owner hold the act, not start one.
- Host: the ESCORT_TASK choice must be a task (0..4), else the game's; the other new decisions are yes / no.
- Tests: test_host's unit AI block asks ESCORT_TASK (a task, a choice out of range).

Done: E2 part 1 (API 0.8).
- The one-shot AI actions `UnitSetTarget`, `UnitDropCharges`, `UnitThrowCharges`, `UnitFireHedgehog`,
  `UnitStarShell`, `UnitLeaveFormation`, `UnitReleaseBombs`: the host queues them (ModUnits.cpp, at most 256, the
  unit controls' rules, dropped after 8 frames untaken); the link (92/176 bytes) gives `unitCommands` and
  `UnitCommand`; cmdr_AIShip::Update takes the unit's commands after ChooseTarget (a target set there stands until
  the next scan) and uses the weapons as SimAIShipAttack does; the bombs through AIAirplane.cpp.
- `SH3AD_GUN_FIRE` is a star shell: `cmdr_AIFight::Engage` only fires star shells (the guns choose their own targets
  per gun in FireControl, by g_aAIFirePrio).  For that reason `UnitFireGuns` is not a one-shot command: it waits
  for part 2's orders (a gun target held as an order).
- Still in E2: `UnitOrders` (go, hold station, attack run, zigzag, follow; and the guns' target), `GroupTask`,
  `UnitFlyTo`; `SH3EV_AI_STATE`, `SH3F_AI_ORDER`, `SH3F_UNIT_MAX_SPEED`; the tunables.

Done: E2 part 2 (API 0.8).
- `UnitOrders` (`SH3AIOrderEntry` 32, `SH3AO_*`, `SH3AO_APPEND`): the orders go into the ship's own order list, as the
  game's own kinds (CAIShipGo, CAIShipPos, CAIShipTurn, CAIShipWait, CAIShipZig, and kind 6 with the ship's station
  offset). Each order is one queued command (`SH3MOD_CMD_ORDER`; the first carries `SH3MOD_ORDER_REPLACE`), so the
  link stays 92/176; `SH3ModUnitCommand` gains `side` (48/48). An attack run or a follow order is made only for a
  ship that follows a group: SimAIShipAttack reads the group without a test when the stability fixes are off, and
  SimAIShipFollow always does.
- `GroupTask`: `SH3MOD_CMD_GROUP_TASK`; the ship's submarine contact of that unit goes through ReportContact with
  the task forced at the ESCORT_TASK site (no group when the task has no escorts; the game's draws are made as at a
  report).
- `UnitFireGuns` (`SH3UC_GUNS`, AIFight.cpp FireControl: the contact list is limited to the target) and
  `UnitFlyTo` (`SH3UC_FLY`, AIAirplane.cpp Navigate: the waypoint call to the mod's point) are controls.
  `SH3UnitControl` gains `gunTarget` (in the 0.3 struct's padding) and `orderAltitude` (120/120; a 0.3 caller's 112
  still works); `SH3ModUnitControl` 48/48; `SH3CE_TARGET_GONE`. They are saved in a block of their own,
  "@controls8", so "@controls" keeps the 0.3 format.
- Changed from the plan: `UnitFireGuns` is a held control, not a one-shot (part 1's note); there is no star shell
  order kind of its own besides the game's (`SH3AO_STAR_SHELL` is the game's kind 2).
- Tests: test_host (the order commands, the errors, GroupTask, the guns' target with a 0.3 struct and its end,
  UnitFlyTo refused for a ship). run_passthrough now compares cmdr_AIAirplane::Navigate too (70 hooked
  functions); its --provider run found E1's contact count walking a looped list in the emulator's memory, so that
  count (for the mod only) stops at 1000.
- Still in E2: `SH3EV_AI_STATE`, `SH3F_AI_ORDER`, `SH3F_UNIT_MAX_SPEED`; the tunables.

Done: E2 part 3 (API 0.8; filters 33, 34, event 29).
- `SH3EV_AI_STATE` (`SH3EvAIState` 28, `SH3AIST_*`): cmdr_AIShip::Update works the state out from the torpedo
  warning, the target, the group's kind and the contacts, only while a DLL listens; the host keeps each unit's last
  state (ModUnits.cpp, not saved: the first report after a load raises the event with `previous` 0) and raises the
  event on a change, so nothing is written into the game's objects. The event goes through LinkRaise to the host.
- `SH3F_AI_ORDER` (chain, `SH3CtxAIOrder` 12): at the top of cmdr_AIShip::Navigate, the head order as a
  `SH3AIOrderEntry`; a changed value within `UnitOrders`' limits is written back, kind 0 deletes the order (as
  Navigate deletes a finished one) and the next is asked.
- `SH3F_UNIT_MAX_SPEED` (min, `SH3CtxUnitMaxSpeed` 20): after Navigate's hold, the engines' top speed in knots; a
  lower answer caps the propeller order.
- Tests: test_host (an order's speed changed, a station order dropped, the speed capped, the state raised only on
  a change), zeta (the filters and the event), run_passthrough (the event listened to; effects for both filters).
  --effects gives Navigate 36 inputs instead of 12: generated memory seldom holds an order of a real kind or a top
  speed above the cap (each filter alone, 120 inputs: the order changed the outcome in 37, the cap in 11).
- Still in E2: the tunables (part 4).

Done: E2 part 4 (API 0.8; E2 done in code).
- 10 tunables and the three priority tables (49 + 147 + 7 rows, `AI.ShipPriority.o.t`, `AI.GunPriority.o.g.t`,
  `AI.LightPriority.t`): 212 rows appended to ModTunableTable.h (ModGame.cpp now checks the rows against
  `SH3TUN_COUNT_`). The sites in AIShip.cpp, AIFight.cpp and Sim.cpp (SimDark) read them through `SH3MOD_TUNED`;
  in the VC7.1 build the macro is the constant (or the table's element). The group time is written at a group's
  forming only when it differs from the constructor's 3600 s.
- Not tuned: the night threshold of sh3.exe's own sensors (outside the AI). A mod's charges (UnitDropCharges,
  UnitThrowCharges) keep the depth the mod gives, limited by the deepest setting.
- Tests: run_passthrough's fake link has a tunable set, so every new site asks (and gets the game's value back);
  --teeth doubles it. It now compares 72 functions (cmdr_AIShip::ChooseTarget, and SimDark, which the VS2022 build
  no longer inlines). A case where both runs fault with control outside the image (a generated pointer called,
  then the stack's bytes run) now counts as both faulted: FireControl's frame changed with the gun table's site,
  and the dead stack slots the stray code read differed (one of 12 inputs).

Done: E3 part 1 (API 0.8).
- `SH3F_DAMAGE` (35, multiply, `SH3CtxDamage` 20, `SH3DK_*` the game's damage types 1, 3, 4) in SH3Collisions'
  ColisionableObject.cpp: `HitDamage` asks after the hull's damage (after `CPCOL_HULL_END`) and scales
  `hit->m_fDamage` (so the direct hit's zone follows); `ZoneDamage` scales each zone by a file static that
  `HitDamage` sets around its call only for a factor other than 1. `CrashDamage` asks at the frame's first pressure
  damage and scales the zones' and the hull's.
- `SH3F_COLLISION_DAMAGE` (36, multiply, `SH3CtxCollision` 20) in SH3CollisionEffects.cpp: `OnCollision` per ship
  on `info.m_fEF` inside the game's 0.1 gates (the energy recomputed as `e`), `OnImpact` inside its gate.
- `SH3EV_DAMAGE` (30, `SH3EvDamage` 24) at the end of `HitDamage` while a DLL listens.
- ColModHooks.h: `ColModUnit` (the body's SSimFound record, as SH3Sim's `SimModUnit`) and `ColModCollision`; all
  new code is under `SH3MOD_DLL` (the VC7.1 build compiles the original).
- Tests: zeta's two filters and the event (test_host); run_passthrough has a SH3EV_DAMAGE listener and both
  filters in --effects, and takes `ColMod...` functions as hook helpers (not compared). The generated inputs seldom
  get past HitDamage's and the collision effects' early tests: with 200 inputs one reached the SH3F_DAMAGE site (the
  factor changed the outcome) and none the collision sites (OnCollision needs Zones.cfg's properties); E4's in-game
  check covers them.

Done: E3 part 2 (API 0.8).
- `SH3OV_DAMAGE` (`SH3DamageProvider`: flags, Hit, Sink, Flood, Release; ModDamage.cpp; calls `SH3MOD_DAMAGE_*`).
  The match comes from the body's record (`ColModMatch`: side, class, unit); an object of no unit is never
  asked.
- Hit (`SH3DamageHit` 32, `SH3DamageOutcome` 8) in `HitDamage` after `SH3F_DAMAGE`: the hull's hit points, and
  the zones' factor joins the filter's (blast zones through the static, the direct zone from the game's hull
  damage times the factor: `COLMOD_DIRECT`). Sink (`SH3DamageSink` 12) in `Action`'s hull-failure test (a 0 keeps
  the ship afloat; asked each frame). Flood (`SH3ZoneFlood` 40, opt-in `SH3DMG_FLOOD`) in `Action` after
  `CrashDamage`, per zone, writing the zone's flooding only when the answer differs. (In `DamageEffects::Flood`,
  next to the game's step, the ship had to be found by walking the controllers, and the hook kept state across the
  game's loop, which the pass-through's generated stack writes reached; `Action` has the body and the zones.)
  The helpers are `__declspec(noinline)` (the pass-through follows a helper's calls on generated objects), the
  flood loop makes no virtual calls (the zone count and type read as `GetZoneCount` and `GetType` do) and stops
  at 1024 zones (a model has far fewer).
- Not in the role: the part breaking off when a critical zone is destroyed (DamageEffects.cpp:603: a part of the
  model, not the ship) and the AI's leave after damage, which `SH3OV_UNIT_AI` already decides
  (`SH3AD_LEAVE_FORMATION`, `SH3AD_RETIRE`).
- Tests: test_host claims the role for zeta (answers, refusals, the flood flag, the release); run_passthrough
  --provider owns it in the DLLs too.

Done: E3 part 3 (API 0.8; E3 done in code).
- `GetZone` (`SH3ZoneInfo` 120, `SH3ZF_*`), `SetZoneState`, `SinkUnit`, appended after `UnitFlyTo` (SH3ModApi
  388/768). The host side is in ModDamage.cpp; the game's side (ModGame.cpp `Zone`, `SetZone`, `Sink`) finds the
  unit's collisionable object as `GetUnitDetails` does and reads its SH3ZonesCtrl (`m_pStates`, the count as
  `CZonesCtrl::GetZoneCount`) and the world's SH3ZonesProps (types, names, `GetCompartmentName`). Nothing is
  queued: the state is written at the call and the game's next frame acts on it (`SinkUnit` sets the hull's hit
  points to 0; `ColisionableObject::Action` breaks the ship up, asking `SH3OV_DAMAGE`'s `Sink`).
- `SetZoneState` writes the zone's damage, openness and flooding only (no `CZoneState::SetDamage`: no effects,
  links or delays). `SinkUnit` refuses an invulnerable or unbreakable ship (`E_UNSUPPORTED`).
- Tests: test_host's fake has 4 zones on unit 2 (the queries, the bad index and size, a NaN state, the sinking
  and its repeat). No pass-through change (no hook in the game's code).

Done: E4 (no game or host code).
- `src/mods/samples/fleet_sample` (simulation): an escort doctrine (`SH3OV_UNIT_AI`: hunting pairs, a due hunt
  extended once, escorts that fight on to 0.9 flooding) and progressive flooding (`SH3OV_DAMAGE` Flood); the locked
  target's zones by `GetZone` on Ctrl+Shift+Z. In test_host's samples session (the three decisions, both flood
  cases, the key); build_samples.py builds it.
- MOD_API_STEP5E_INGAME_CHECK.md: parts A to E (the state dumps repeat, the escort doctrine, the flooding and the
  zones, the damage filters with a mod of one's own, a save). The E2 actions, the E3 filters and the event are
  covered by zeta's cases and test_host, not by a sample.
- 5E done in code. Results of the in-game check go here.

Done: F1 (API 0.9).
- `SH3OV_CAMPAIGN` (`SH3CampaignProvider`: flags, Load, Init, Evolve, RandomSpawn, Materialize, Release; ModCampaign.cpp;
  calls `SH3MOD_CAMPAIGN_*`). API 0.9.
- Load in sh3.exe's `CGameInfo::LoadMission` (both campaign branches, before `FilterMissionByDates`): the window and
  one extra layer (`SH3CampaignLayers`; the host checks the layer: relative, under `data\`, `.mis`, present). Init at
  the end of `CMissionEngine::Init`, Evolve in `CMissionEngine::Evolve` after the date's side update (both inside the
  engine's seed swap), RandomSpawn in `EvolveRandomGroup`: the roll goes through `CAMPMOD_ROLL`, which gives the
  game's roll back or one that makes the test give the owner's answer (`LONG_MIN`, `LONG_MAX`). Materialize in
  MisUnits.cpp (`SpawnRandomGroups` 45 km, `ReleaseDistantUnits` 36 km twice, `SpawnUnits` and `UpdateUnits` 34 km
  twice each); the player's boats are never asked.
- The host now learns at `LoadMission` whether the mission is a multiplayer one (`MissionLoading`, only with mods
  loaded): `g_roleOwned` leaves out every simulation role from the load of a multiplayer mission to its end (before,
  from its `SH3EV_MISSION_START`; the initial evolve and the first spawns ran before that).
- Tests: test_host claims the role for zeta (each call, a refused layer, the multiplayer load); run_passthrough
  --provider owns it in sh3.exe and the DLLs.

Done: F2 (API 0.9).
- `SpawnGroup` (`SH3SpawnGroup`, `SH3SpawnUnit`, `SH3RoutePoint`; formations `SH3FM_*`), `RemoveGroup`, `SetRoute`
  (`SH3RT_*`): checked at the call (host: the definition's fields; the game: the country, the classes in service,
  the name, the unit), queued (64 at most) and carried out at the next logic step (`CampaignRun` in
  `ApplyLogicUpdate` before `UpdateUnits`, before its reseed), each reported by `SH3EV_CAMPAIGN_ACTION`; a queue
  left at a mission's end is reported as `E_STATE`. MisUnits.cpp builds a group as `CMission::CreateRndGroupInst`
  does (roster classes, free names, `ArrangeGroupUnits`, the leader's waypoints, entry now, exit at the leader's
  class's end of service), removes one as `ReleaseDistantUnits` and the engine's exit do, and reroutes the leader
  (the members' copies too). `GetRandomGroup` (`SH3RandomGroupInfo`).
- `SH3F_SPAWN` (`SH3CtxSpawn`, sh3i32; only a 0 counts) at the four spawn sites, after Materialize.
- Tunables `Campaign.SpawnRange`, `ReleaseRange` (kept 1 km above the spawn range), `RandomGroupRange`, `DaysBefore`,
  `DaysAfter` (gameinfo.cpp's window).
- Tests: test_host (the three calls' checks, the queue, the event, the drop at a mission's end, GetRandomGroup);
  run_passthrough --effects has SPAWN.

Done: F3 (no game or host code).
- `src/mods/samples/campaign_sample` (simulation): a convoy on a schedule kept in the career data (6 game hours after
  the first logic step, then every 72 hours; `SpawnGroup` with `SH3FM_CONVOY`, 38 km out, a route 3 km past the
  boat; `SH3EV_CAMPAIGN_ACTION` moves the schedule on); the random groups by `GetRandomGroup` on Ctrl+Shift+V, the
  convoy turned (`SetRoute`, Ctrl+Shift+B) and removed (`RemoveGroup`, Ctrl+Shift+N); its country and unit types in
  `settings.ini`. In test_host's samples session (the schedule, the convoy queued and spawned, the keys, the career
  data after the save's load); build_samples.py builds it.
- test_host's fake roster takes the merchant types 100..104 and a spawned group's leader (0x10055).
- sh3mod.h and the guide: `SH3SpawnUnit` takes ship classes only (warships 0..13, merchants 100..104), as the game's
  check does; the comments had said submarines too.
- The pass-through cases are F1's and F2's (the role's calls with `--provider`, `SH3F_SPAWN` with `--effects`).
- MOD_API_STEP5F_INGAME_CHECK.md: parts A to F (the state dumps, the scheduled convoy, turning and removing it, a save
  and the next patrol, the random groups and the spawn range, the role and the filter with a mod of one's own).
- 5F done in code. Results of the in-game check go here.

Done: G1 part 1 (API 0.10).
- `SH3OV_CREW` (`SH3CrewProvider`: Tick, Efficiency, Casualties, Repair, Heal, Release; ModCrew.cpp; calls
  `SH3MOD_CREW_*`), `SH3EV_CREW_TICK`, `SH3EV_CREW_CASUALTY`, `SH3EV_REPAIRED`. API 0.10.
- sh3.exe `CPageBarracks` (SH3MOD_ENABLED only; the VC7.1 macros are the game's values): Tick at the end of
  `UpdateWatch`'s 600 s block; Efficiency at `GetSkill`'s four level returns (the one site of its 40 callers);
  Casualties in `RecoverCrew`, before the game shares the hits out (hits -1: the game's share, its loop untouched);
  an owner's share: the game's two passes run on copies of the hit points (the same draws, the same tests), and the
  owner's hits go through `TickRecovery`; Repair at the
  strength of `TrainOfficer`, `TrainItem` (both forms) and `TrainSkill` (the pump-out); Heal at `TickCategory`'s
  medic step. The events at `TickRecovery` (wounded), `RefreshCrew` (lost) and the "repaired" log entries.
- run_passthrough --provider answers roles 2..7 and owns SH3OV_CREW in sh3.exe; its sh3.exe hooked functions now
  include those that read the crew events' counts or SH3OV_CREW's g_roleOwned byte (the 9 CPageBarracks sites).
- Tests: test_host claims the role for zeta (each call, the out-of-range answers, multiplayer).

Done: G1 part 2.
- Queries `GetCrewMember`, `GetCrewCompartment`, `GetCrewItem` (`SH3CrewMemberInfo`, `SH3CrewCompartmentInfo`,
  `SH3CrewItemInfo`; any mod, in a mission) and changes `SetCrewState`, `SetCrewHealth`, `SetOxygen`, `MoveCrew` (a
  simulation mod; not while a save loads, not in multiplayer; made at once). ModCrew.cpp (the checks) and
  `GameAdapter::Crew*` in PageBarracks.cpp (`ModCrew*`, SH3MOD_ENABLED only).
- `SetCrewHealth` wounds through `TickRecovery` (from hp + 1) and heals as `TickCategory`; nobody is lost this way.
  `MoveCrew` goes through `CPageBarracks::MoveCrew` as the automatic transfer (`Rebalance2`) does, then both
  compartments' `GetSkill`, skill bars and `RefreshCategory`. The drag and drop's `DropCrew` is not used: it reads
  the mouse and answers with message boxes.
- Tests: test_host's fakes for the seven adapter entries; the queries and changes (the ranges, an officer's post,
  a refused move).

Done: G1 part 3.
- `SH3F_CREW_FATIGUE` (`AddFatigue2`'s gain, `ShowWatchCrew`'s rest step in both loops), `SH3F_CREW_MORALE`
  (`Train`'s change, the morale written back only when the filter changed it), `SH3F_CREW_EFFICIENCY` (`GetSkill`'s
  strength, after the role, through the same `CREWMOD_LEVEL` sites), `SH3F_REPAIR_TIME` (the strength divided by the
  factor at the six repair sites, after the role; the damage view's compartment and item times multiplied by it).
- The tunable `Crew.TickSeconds` replaces `UpdateWatch`'s 600 s (the hour's tick stays).

Done: G2 part 1.
- `SH3OV_CAREER`: the workplan's one `PatrolResult` is split where the game decides each part, since it writes the
  patrol record and the career record at different points: `PatrolResult` in `StartNewPatrol` (renown, crew medals,
  promotions; before `SavePatrolsSection`), `CareerEnd` at `CPageFinal::Message`'s end test (the game's test
  evaluated once, then the owner), `CareerAwards` after `EvolvePlayerRank` (rank, the captain's medals; the career
  record written again only when the medals changed), `PatrolOrders` after `UpdateCareerRank`'s draw, `CanTransfer`
  at the start of `CPageTransfer::CanTransfer` (before the game's checks and their message boxes).
- Events: `SH3EV_PATROL_START` (the host, after a career patrol's `SH3EV_MISSION_START`; `GameAdapter::CareerArea`),
  `SH3EV_PATROL_END` (PageFinal), `SH3EV_CAREER_SAVED` (`::SaveCareer`'s end).
- run_passthrough: the career events' counts and SH3OV_CAREER's role byte make hooked functions too; `--provider`
  owns SH3OV_CAREER; ModCareer is a host object.
- Tests: test_host claims the role (each call; out-of-range answers; CareerEnd's refusal with the boat as a reason;
  CanTransfer's -1).

Done: G2 part 2.
- Queries `GetCareerPatrol` (`SH3CareerPatrol`, the record of a finished patrol), `GetSunkShip` (`SH3SunkShip`),
  `GetDestroyedUnit` (`SH3DestroyedUnit`, the mission's `CDestroyedUnits`); changes `SetRenown`, `AwardMedal` (the
  captain's slots, as `PlayerAwardMedals` fills them), `SetPatrolGrid` and `SetFlotilla` (between patrols;
  `SetFlotilla` repeats `CPageTransfer::Message`'s confirm without the page: `UpdateFlotillaBase`,
  `AdvanceCareerDays`, the base of the new date and the area's draw). ModCareer.cpp (the checks) and
  `GameAdapter::CareerPatrol` .. `Flotilla` in ModGame.cpp.
- Tests: test_host's fakes; the queries, the changes, the refusals in a mission.

Done: G2 part 3 (G2 done in code).
- `SH3F_RENOWN` (`UpdateRenownInPatrol`: each unit's renown and the three bonuses, the game's value exactly when a
  handler leaves it), `SH3F_PROMOTION` and `SH3F_MEDAL` (`StartNewPatrol`, after the renown and tonnage steps,
  before the caps by the men found), `SH3F_PATROL_ORDERS` (`UpdateCareerRank`'s index, before the role's
  `PatrolOrders`), `SH3F_REFIT_TIME` (`UpdatePortDate`'s days in base). The transfer page's and `SetFlotilla`'s area draws are not filtered.

Done: G3 (5G done in code).
- `src/mods/samples/career_sample` (simulation): fatigue by a watch system (`SH3F_CREW_FATIGUE`, 3/Watches at work),
  renown by tonnage class (`SH3F_RENOWN`), the career's events, Ctrl+Shift+J for the records. build_samples.py builds
  it; test_host's samples session drives its filters, events and key; run_tests checks its lines.
- The career's write-back on DEFAULT: the pass-through covers it. Plain is DEFAULT, and with `--provider` a stub owns
  `SH3OV_CREW` and `SH3OV_CAREER` and answers with the game's values. `SaveCareer`, `StartNewPatrol`,
  `CPageFinal::Message`, `UpdateCareerRank` and `CPageTransfer::CanTransfer` stay identical, the calls that write the
  career's files included.
- MOD_API_STEP5G_INGAME_CHECK.md (parts A to E); guide "The career sample"; samples README.
- 5G's full checks (at aba68521): ModApi x86 and x64 passed; run_passthrough 102 hooked functions, 0 differ;
  --teeth 31 differ with value-changing handlers; --effects 0 filter results not applied; --provider 0 differ;
  run_all 36 runs, 0 failed.

Done: H1 part 1 (API 0.11).
- `SH3OV_RADIO` (`SH3RadioProvider`: `Message`, `CanReceive`, `Step`, `ContactReport`; the host checks all four in
  ModRadio.cpp, `Step` and `ContactReport` are hooked in part 2), `SH3F_RADIO_MESSAGE`, `SH3EV_RADIO_MESSAGE`.
- `CRadioReports::ShowRadioMessage` is the funnel: the filter, `Message` and the event there; `AreRadioReportsOn`
  asks `CanReceive`. The source: each caller wraps its text in `SH3MOD_RADIO_SOURCE(source, text)`, which sets
  `sh3mod::g_radioSource` only when a mod asks about the radio (`CRadioMessageList::Update`, `CRadioReports::Update`,
  `CMisUnitsConfig::UpdateEvents`, the flotilla's notices in CareerUtils.cpp, CPStieblerCmd's `BdURadio`; the mods'
  `RadioMessage` sets it in ModGame.cpp). The time compression's drop: the campaign's three callers test
  `SH3MOD_RADIO_TC_DROP()` (the owner's answer, read once; 1 in VC7.1).
- Tests: test_host claims the role (each call, the out-of-range answers, the source only when asked, the drop read
  once, not owned in multiplayer).

Done: H1 part 2.
- `Step` at `CRadioMessageList::Update`'s start (after the game's `AreRadioReportsOn`; 0 returns before both lists),
  `ContactReport` at `CMisUnitsConfig::UpdateRadioReports`' three rolls (unit, group, random group's ship; the game's
  roll and radio evaluated once, the argument of an inline wrapper; a random group's type and side read in the helper
  with ReportRandomGroup's MIS-03 bound).
- `SH3F_PLAYER_REPORT` (48, chain `sh3i32`, `SH3CtxPlayerReport`): the BdU's answer to the patrol report
  (`SendPatrolReport`'s `m_nPatrolAnswer`, 0..2). Chosen over a second text filter: the reports' text is
  `SH3F_REPORT_TEXT`'s already; the answer is what the report decides.

Done: H1 part 3 (H1 done in code).
- `GetRadioState`, `GetRadioLog` (CMisUnitsConfig's counters and radio log), `ReportContact` (`ReportUnit`, with its
  report range checked first to answer `SH3MOD_E_REFUSED`), `RadioMessage`'s `SH3RADIO_DEFERRED` (a host queue of 64,
  delivered after `SH3EV_LOGIC_STEP` once the radio hears, not during a replay; cleared at a mission's start and end).
- SH3ModApi 472/936.

Done: H2.
- The replay checked first: a save's replay runs the history's logic steps with the game's causes; a cause changed
  there would carry into the mission's start, and the multiplayer master steps by the compression. So neither the
  filter nor the role is asked during a replay or in multiplayer.
- One sh3.exe helper `ModTcCause` (Game.cpp) behind `SH3MOD_TC_CAUSE(cause, site, unit)` (ModHooks.h; VC7.1 the
  game's `SetTimeCompr(cause, 1.0f)`): the 11 callers (crew reports x2, the report state x2, campaign messages x3 with
  the community patch's, the mission's message event, new contacts x3, land, a hit, the camera, the closest contacts,
  the weather). The helper answers 0 the game's call, 1 lifted, 2 `SetTimeCompr(18, limit)`. Maximum (14), the
  community patch's 0x80 and the game's per-frame cause (`CGame::Action`'s 14/4) pass.
- `Frame` after `SH3MOD_TIME_CAPS` (`SH3MOD_TC_FRAME`), `GetTimeCompression` (Utils.dll's manager fields as
  TimeComprManager.h has them), `SH3EV_TC_CHANGED` (EvFrame: the lowest cause of this frame and the one before,
  since the manager's EndFrame shows a drop a frame later), `SH3F_TC_CAUSE` (49, min `float`). New ModTime.cpp.
- SH3ModApi 476/944.

Done: H3 (5H done in code).
- `src/mods/samples/radio_sample` (simulation): the BdU's traffic rewritten (`SH3F_RADIO_MESSAGE`, a prefix once, for
  `SH3RS_CAMPAIGN`, `SH3RS_CONTACT_REPLY`, `SH3RS_PATROL_REPLY`), a time compression policy that ignores far contacts
  (`SH3OV_TC_POLICY`'s `Cause`: the contact causes of a unit beyond `FarContactKm` lifted), `SH3EV_RADIO_MESSAGE`
  counted, `SH3EV_TC_CHANGED`'s drops logged; Ctrl+Shift+K logs the queries. In build_samples.py, the README, the
  test_host samples session (14 samples) and run_tests' expected lines.
- Tests and pass-through cases were added with each part (H1, H2). MOD_API_STEP5H_INGAME_CHECK.md: parts A (state
  dumps, the sample with its effects off), B (the BdU's traffic), C (far contacts, x86 and x64), D (the events and
  queries), E and F (the roles' other calls, `SH3F_PLAYER_REPORT`, `SH3F_TC_CAUSE`, with a mod of your own:
  optional). Part E/F see the three sites the emulator's inputs do not reach (`Step`, `ContactReport`,
  `SH3F_PLAYER_REPORT`).
- Guide "The radio sample".
- 5H's full checks (at c7213424): ModApi x86 and x64 passed; run_passthrough 121 hooked functions, 0 differ;
  --teeth 37 differ with value-changing handlers; --effects 0 filter results not applied; --provider 0 differ;
  run_all 36 runs, 0 failed.

Done: I1 (API 0.12; event 40).
- `SH3OV_MUSIC` in SH3Sound's SdMusic: `State` in `Action` right after the game's rule (`GetState`, unchanged), with
  the rule's pick prefilled; `Track` in `StartLoad` after the game's `Random32` draw (another track of the state or
  a game-folder-relative file, absolute paths and `..` refused); the host is told of each track that starts
  (`Switch`, through the link's `Raise`, so no link change): `SH3EV_MUSIC_CHANGED` and `GetSituation` (the report
  state and the rule's "deep" read in sh3.exe, the last track). Without a claim: one byte read per frame and per
  draw; the track report only with the host. With a claim, GetState notes its game scene for the State helper (a
  helper makes no virtual call: the pass-through harness runs it on random objects). New ModMusic.cpp.
- hud_sample's claim of the music role (its demo of an unhooked role, SH3MOD_E_UNSUPPORTED) removed: the role is
  hooked now, and a claim with its 4-byte stub would log an API error.
- The role table's second `TC_POLICY` row (left by H2, shown twice in MOD_API_HOOKS.md) removed.
- SH3ModApi 480/952.

Done: I2 part 1 (API 0.12; event 41).
- `SH3OV_CAMERA_DIRECTOR` in EventCamera.act: `Event` at the end of `StartEvent` (the game's start unchanged: the
  event's waypoints, priority and lifetime), `Frame` at the end of `Action` after the game's path and shake, replacing
  the event view's transform (`m_Target`, what the main and the corner view show); the shake's and the hits' tests
  read the game's camera (`m_Camera`), so the shake's `Random01` draws stay the game's. The host converts scene
  values to map coordinates (the floating origin) and back, and refuses a matrix that is not a rotation.
  `SH3EV_CAMERA_EVENT` (started, ended), `GetEventView` (through sh3.exe's event camera page 0x23000000 and the
  camera's own messages). New ModCamera.cpp. SH3ModApi 484/960.
- `SetCamera` left out: a mod-started event view would add the shake's random draws on a hit the game would not
  have shaken for; a switch of the player's camera is a time compression cause (`SH3TC_CAMERA`) and the game's
  camera keys are commands already (`PostCommand`); a free pose is what `Frame` gives.

Done: I2 part 2 (filter 50; I2 done in code).
- `SH3F_CAMERA` (chain, presentation) in CameraBehavior's `CCameraParams::Apply` at the activation: the field of
  view and the near and far distances the data gives, on local copies (the camera's own values stay, the restore
  unchanged). Per-frame changes (periscope vibration, head tracking) would need a per-frame site of the camera
  manager: not in this step.

Done: I3 (5I done in code).
- `director_sample` (presentation): the music of its folder (`Track`), a state while deep (`State`, `DeepState`),
  a directed ship sinking raised by up to `Rise` metres, the exterior cameras' field of view (`SH3F_CAMERA`,
  `ExteriorFov`), the events logged; Ctrl+Shift+M logs `GetSituation` and `GetEventView`. In build_samples.py, the
  samples README and the samples session (15 samples).
- MOD_API_STEP5I_INGAME_CHECK.md (parts A-E); the guide's "The camera director" and "Camera parameters".
- 5I's full checks (at a6be5174): ModApi x86 and x64 passed; run_passthrough 127 hooked functions, 0 differ;
  --teeth 37 differ with value-changing handlers; --effects 0 filter results not applied; --provider 0 differ;
  test_no_fixed_paths OK; run_all 36 runs, 0 failed. The step 5 workplan is done in code.

### The audit after 5I

A Fable audit of the whole mod API (read-only, at defc45b9). Fixed:
- Bugs: an owner's file already playing silenced the music (SdMusic restart); SH3F_AIRSTRIKE_ODDS on a pair with
  no candidate squadron read an empty list; SH3RADIO_DEFERRED messages needed an SH3EV_LOGIC_STEP listener;
  SpawnAirStrike had no simulation-mod, replay or multiplayer gate; SeaHeight read outside the mesh for infinite
  positions; SH3F_AI_ORDER's station and zigzag times were unbounded; GetRandomGroup did not check out->size;
  SH3OV_CAMPAIGN Load was prefilled with the constant window, not the tunables'; a nested RadioMessage overwrote
  the delivered one (now deferred to the next logic step); a claim or release from inside a role's callback could
  move the claim the host held (now E_STATE); SimChangeAllowed during a replay and a multiplayer load; a queued
  unit command aged while paused; a mod's shutdown could reach an unloaded mod's filter (all shutdowns first);
  the weather provider's pending state and report, and the music's last track, outlived the mission; a handler
  registered during a raise could make a later mod's handler miss it; the camera director could get frames of a
  view it did not take.
- Rule 3: simulation filters do not run in a multiplayer mission (roles were already not owned there); the
  design's mod list comparison is noted as not built.
- Validation: the director's pose (1000 km of the game's, no reflection), the wound badges (at most the game's
  count), a MULTIPLY product that overflows, time compression limits between 0 and 1, the contact report's range,
  angle on the bow and speed, sprite sizes, the dud table's cosines, depth charge depths up to 11000 m.
- Docs: the header's status, the guidance role's scope, SH3AD_GIVE_UP (asked each frame), a dropped radio
  message drops no time compression (now in code too), the career calls in SH3EV_PATROL_END, OnEvent from a
  handler, SdMusic's comment.

Checks after both fix commits (c36e9315): builds x86/x64; ModApi x86 and x64 passed; run_passthrough 127 functions,
0 differ; --teeth 37 differ with value-changing handlers; --effects 0 not applied; --provider 0 differ;
test_no_fixed_paths OK; run_all 36 runs, 0 failed.

Left as they are, with the reason:
- The helper-shape rules (noinline, no virtual calls, bounded loops) on the helpers written before the rule
  (SimModHooks.h's SIMMSG_QUERYKIND matches, the EnvSim, AIShip, AIFight, AIAirplane, MisFight, Sensors helpers):
  the rule exists for the pass-through harness, and every one of these functions passes it in all four modes;
  changing them now would change the code generation of hooked functions for no behaviour.
- The music's track report with no mod loaded (once per track start): the host is always there in the VS2022
  build, and GetSituation needs the last track.
- Nits: the scene texture's material per resolution change (a few per session), SH3CE_ used by two enums, the
  random streams per mod, GetRandomGroup's error order, an owner's squadron outside the candidates (the header
  allows any squadron of the group), two SpawnGroup calls with one name (the second refused at the logic step),
  LayerOk relative to the working folder (the game's folder in the game), the crew casualty handler's changes
  during the recovery loop (not traced; the in-game checks cover it).

### 5E Unit AI and damage (API 0.8)

| WP | Content |
|---|---|
| E1 | `SH3OV_UNIT_AI` (scope side, class, units): `Think` once per scan (~1 Hz, in `cmdr_AIShip::Update` after the scan), `Decide` at the decision points the provider asks for (target AIShip.cpp:1172, escort tasking 910, giving up 1215, depth-charge release 1416, gun fire 656, star shells 831, leaving after damage 1877; aircraft approach and release AIAirplane.cpp:109) with the game's choice in the context |
| E2 | The AI actions: `UnitSetTarget`, `UnitOrders` (go, hold station, attack run, zigzag, star shell, follow; generalises `UnitOrder`), `UnitDropCharges`, `UnitThrowCharges`, `UnitFireHedgehog`, `UnitFireGuns`, `UnitStarShell`, `GroupTask`, `UnitLeaveFormation`, `UnitReleaseBombs`, `UnitFlyTo`; `SH3EV_AI_STATE`, `SH3F_AI_ORDER`, `SH3F_UNIT_MAX_SPEED`; tunables (group times, rack limits, the night threshold, the priority tables) |
| E3 | `SH3OV_DAMAGE` (scope side, class): `Hit` in `HitDamage`, `ZoneDamage`, `CrashDamage` and the collision effects (SH3Collisions), `Sink` at the sinking decision (ColisionableObject.cpp:775), a destroyed critical zone (DamageEffects.cpp:561) and the AI's leave (AIShip.cpp:1877), `Flood` per zone (opt-in); zone queries and `SetZoneState`, `SinkUnit`; `SH3EV_DAMAGE`, `SH3F_DAMAGE`, `SH3F_COLLISION_DAMAGE`; placed after the community-patch hull hooks |
| E4 | Tests, samples (an escort doctrine; progressive flooding), pass-through cases, in-game check, guide |

### 5F Campaign (API 0.9)

| WP | Content |
|---|---|
| F1 | `SH3OV_CAMPAIGN`: `Load` (the layers and the date window in `CGameInfo::LoadMission`, gameinfo.cpp:2077), `Init` after the initial evolve, `Evolve` (MissionEngine `Evolve`, MissionEngine.cpp:536, on the engine's own seed), `RandomSpawn` (396), `Materialize` (spawn within 34 km, release beyond 36 km, random groups within 45 km, MisUnits.cpp) |
| F2 | `SpawnGroup` (classes, side, country, waypoints and speeds, formation), `RemoveGroup`, `SetRoute`, a random-group list query; `SH3F_SPAWN`; tunables for the radii and the layer window |
| F3 | Tests, a sample (a convoy that appears on a schedule kept in career data), pass-through cases, in-game check, guide |

### 5G Crew and career (API 0.10)

| WP | Content |
|---|---|
| G1 | `SH3OV_CREW`: `Tick` at the end of the 600 s tick (`CPageBarracks::UpdateWatch`, PageBarracks.cpp:10193), `Efficiency` at `GetSkill` (3083; one site for its ~40 callers), `Casualties` in the casualty roll (5578, after the game's draws), `Repair` at the repair decay (3708, 3694; where H.sie's hooks are), `Heal`; crew queries (members, compartments, items), actions (fatigue, morale, health, oxygen, `MoveCrew` through the page's own transfer so its UI follows); `SH3EV_CREW_TICK`, `SH3EV_CREW_CASUALTY`, `SH3EV_REPAIRED`; `SH3F_REPAIR_TIME` (and the displayed time), `SH3F_CREW_FATIGUE`, `SH3F_CREW_MORALE`, `SH3F_CREW_EFFICIENCY`; the tunable `Crew.TickSeconds` |
| G2 | `SH3OV_CAREER`: one `PatrolResult` just before `SaveCareer` (PageFinal.cpp:300) with a write-back of renown, rank, medals, crew medals and promotions, the career's end; `PatrolOrders` at the grid pick (CareerUtils.cpp:938); `CanTransfer` (PageTransfer.cpp:58); flotilla moves; queries of the patrol records and the destroyed units; actions `SetRenown`, `AwardMedal`, `SetPatrolGrid`, `SetFlotilla`; `SH3EV_PATROL_START`, `SH3EV_PATROL_END`, `SH3EV_CAREER_SAVED`; `SH3F_RENOWN`, `SH3F_PROMOTION`, `SH3F_MEDAL`, `SH3F_PATROL_ORDERS`, `SH3F_REFIT_TIME` |
| G3 | Tests (the career write-back leaves the career files byte-identical on DEFAULT), samples (fatigue by watch system; renown by tonnage class), in-game check, guide |

### 5H Radio and time compression (API 0.11)

| WP | Content |
|---|---|
| H1 | `SH3OV_RADIO`: `Message` inside `ShowRadioMessage` (0x4917d0, the funnel of every source, with the source's kind), `Step` with the campaign messages (CampaignRadioMessages.cpp:278), `ContactReport` (483), `CanReceive` (RadioReports.cpp:462); the TC drop decided by the provider handed back to the caller; `SH3EV_RADIO_MESSAGE`, `SH3F_RADIO_MESSAGE`, `SH3F_PLAYER_REPORT`; `GetRadioState`, `GetRadioLog`; `RadioMessage` with "deferred until the radio can receive"; `ReportContact` |
| H2 | `SH3OV_TC_POLICY`: one sh3.exe helper wrapping the ~15 sh3.exe callers of `SetTimeCompr` with the cause and its unit (Utils.dll unchanged), `Cause` per call and `Frame` after `CGame::Action`'s own cap; `GetTimeCompression`, `SH3EV_TC_CHANGED`, `SH3F_TC_CAUSE` (min); before it, the replay's handling of time compression checked |
| H3 | Tests, samples (a radio filter that rewrites BdU traffic; a TC policy that ignores far contacts), pass-through cases, in-game check, guide |

### 5I Music and the camera director (API 0.12, presentation)

| WP | Content |
|---|---|
| I1 | `SH3OV_MUSIC`: `State` at `SdMusic::GetState` (SdMusic.cpp:286), `Track` after the game's draw in `StartLoad` (460); `GetSituation` (the report state), `SH3EV_MUSIC_CHANGED`; tracks from the mod's folder |
| I2 | `SH3OV_CAMERA_DIRECTOR`: `Event` at `CEventCamera::Message` (EventCamera.cpp:386; the game's start and shake still run), `Frame` overriding the event camera's transform; `SetCamera`, `SH3EV_CAMERA_EVENT`, the event view's state; `SH3F_CAMERA` (the active camera behaviour's parameters) |
| I3 | Tests, samples, in-game check, guide |

Order inside the step: 5A first (every role needs it), then 5B and 5C (the weather mod), then 5D to 5I. Sub-steps
5D to 5I are independent of each other after 5A and could be reordered by demand. Rough size: 5A medium; 5B medium;
5C large; 5D medium-large; 5E large; 5F large; 5G large; 5H medium; 5I small-medium.

## 4. What the weather mod v0.5 then has

| v0.5 feature | API |
|---|---|
| the weather, its clock, start weather, waves, swell, the harbour cap, lightning on/off | the provider (step 3), unchanged |
| lighter fog in light rain; rain only once overcast | B1; the game's rule (unchanged) |
| rain and snow seen in depth, driven by gusts | B2, the 3D drawing (step 3) or C3 shaders |
| rain splashes on the sea | B4 (`SeaHeight`, `GetSeaPatch`), C3 |
| drops, snow and salt on the optics, per station, wiped when raised, the periscope washed under water | B3, C2, C3, `SH3RL_3D_OVERLAY` |
| no sun through overcast in the optics | B5 `SH3F_SUN_VISIBILITY` |
| stars, the Milky Way, the moon's glow and its path on the water, clouds lit near the moon | C1 (with the reflection pass), C3, C4, B5 |
| lightning closer as the storm comes | B6 |
| reports, radio, BdU calls, the chronicle, the weather file with each save, keys | steps 1 to 3, A4 (the career's names) |
| Direct3D 9 / 9Ex / DXVK, Alt+Tab and resolution changes | the host |

## 5. Not in step 5

- New menu pages (design 11.8) and the network protocol.
- New object types with their own C++ behaviour (design 11.8).
- `SH3OV_OCEAN` (design 11.5): a later role if a sensor author asks.
- A depth texture for mod shaders (Direct3D 9 needs vendor formats).
- Fixing the time-compression slip of section 2 (confirmed in 1.4b; a native fix, the user's decision).

## 6. Risks

- **Size.** About 9 sub-steps, ~60 new entry points, 12 roles. Each sub-step must stay shippable on its own.
- **Mod shaders on Direct3D 9** tie mods to this renderer: the new renderer (roadmap stage 4) will need its own shader
  path, and mods would need new shaders then. This reverses design 11.8 ("the renderer only after the new renderer").
- **Data-driven order** inside the Sky node and data-driven camera types (scene.dat, cameras.dat) that mods like GWX
  change: checked at run time, documented.
- **The player's sensor check runs per rendered frame** (as in 1.4b): a provider there is as frame-dependent as the
  game; documented, not changed.
- **The crew and career run in menu pages,** so their hooks sit in sh3.exe's page code (12,000 lines of barracks).
- **Behaviour changes** (fog in rain, the TC slip) stay the user's decisions.

## 7. Decisions

Made by the user on 2026-12-23 (the recommendations taken as given):

1. **Fog in rain:** 0..3 while it rains, only for a provider that sets `SH3WS_FOG_IN_RAIN` (the game unchanged
   otherwise); the side effects (aircraft at fog 1 or less, the community-patch fog readers) documented.
2. **Rain intensity:** yes, continuous, the 0/1/2 level kept for reports and saves.
3. **Mod shaders now on Direct3D 9,** compiled bytecode only; the host fills the inputs and shaded drawing has its
   own fixed vertex format, so only a mod's bytecode changes at the renderer stage.
4. **Scene texture:** on request, one copy a frame; no depth texture.
5. **Sky layer:** in the main and the reflection pass; the order confirmed by a run log first.
6. **Optics events:** polled once per frame.
7. **Lightning:** a per-strike filter, tunables and an event.
8. **Career info:** through the API (5A).
9. **TC policy:** the sh3.exe callers wrapped, Utils.dll unchanged; the community patches that set the time
   compression directly documented.
10. **Order:** the user's testing, step 6 (the scripting host), then 5A, 5B, 5C; then the roles in the order above
    unless an author asks for one first. On 2026-12-24 the user put step 6 off until later: 5A comes next (it
    takes API 0.4 and `GetRandom` again).

The questions as they were put:

1. **Fog in rain:** may a provider set fog 0..3 while it rains, or 1..3 (rain clouds keep fog at least 1)? Either way
   aircraft can fly in rain at fog 1 or less, and the community-patch fog readers see the lower fog.
2. **Rain intensity:** a continuous intensity for the provider, the 0/1/2 level kept for reports and saves?
3. **Mod shaders now on Direct3D 9** (compiled bytecode only, ps_2_0 minimum, ps_3_0 with a caps check), knowing they
   must be redone for the new renderer; or the graphics extension (5C) deferred to the renderer stage?
4. **Scene texture:** a copy on request each frame (one StretchRect), no depth texture?
5. **Sky layer** including the water's reflection pass, with the order confirmed by a run log before the contract is
   fixed?
6. **Optics events:** polled once per frame (one frame late), or a hook in CameraManager.act?
7. **Lightning:** a per-strike filter plus tunables, or tunables and an event only?
8. **Career info** (captain, boat) through the API?
9. **TC policy:** wrap the sh3.exe callers (Utils.dll unchanged) or hook Utils.dll's setter through the DLL link?
10. **Order:** this step before or after step 6 (the scripting host); and 5A-5C first, then the roles by demand, or
    all in the order above?
