# Native community-patch plugins (replacing the GWX-DLL compatibility)

Status: design 2026-11-26; since 2026-11-27 the only build of the branch SH3-Premodernization. Interface
header: `src/silenthunter_root/silenthunter3/src/CommunityPatches/CPInterface.h`.

## Goal

In GWX the plugin-side halves of H.sie's, Stiebler's and GWX's changes come from GWX's patched plugins
(CameraBehavior.act, EnvSim.act, SH3Collisions.act, SH3Sim.act, SH3Sound.act, FileManager.dll). They talk to
sh3.exe through fixed exe addresses (the 0x63c000 block, `g_pSim`, a return address). Up to tag v1.3 our
community-patch exe imitated that block by default: the TEMPORARY GWX-DLL compatibility (PLAN.md).

All 27 game images now build from source (docs/dll-rebuild/). Our own six plugins take these features over
through a real interface, so that:

* **a vanilla Steam install** can use our plugins: with the Steam exe, or with our exe and no
  communitypatches.ini, they behave exactly like the originals;
  * One qualification for "our exe, no ini" (audit 2026-11-30): `CP_GetInterface` returns the interface in every
    case once WinMain has run `CommunityPatches::Startup` (it calls `InterfaceStartup` also when the ini is missing or
    `[General] Enabled=0`; `PluginOptionsOf` then leaves every option 0 and `collisionDamageFactor` 1.0). A hook that
    tests only the interface pointer and not its option therefore still goes through its helper. That mattered
    for SH3Sim's battery and reload hooks, whose helpers took a double (one float ulp about once in 2^29
    evaluations); since 2026-12-01 they test their option in the caller and run the original statement when it
    is off (N2.md), so "our exe, no ini" computes what the Steam exe computes there too.
* **a GWX install** can use our plugins: with our exe and GWX's communitypatches.ini, every feature behaves as
  in GWX, controlled by its ini key.

## The build (build.ps1)

Since 2026-11-27 there is one build, the former `-Native` (`-Native` is still accepted and does nothing):

| sh3.exe | Kernel.dll | the six plugins | for |
|---|---|---|---|
| `build_exe.py` (no fixed layout) | `build_kernel.py --stability` (free layout) | ours, next to sh3.exe | Steam, retail or GWX installs, all 27 images ours |

GWX's own patched plugins must not be used with this build: they need the fixed block and addresses, which it
does not keep. GWX's data files stay. The GWX-compatible mode (our sh3.exe and Kernel.dll with GWX's patched
plugins, ours in `<Out>\steam_plugins`) was dropped on 2026-11-27; tag v1.3 and the branch
SH3-Premodernization-Precrashfix still build it.

## Gating rules (user decisions 2026-11-26)

1. A plugin feature is active only when **our exe provides the interface** (`CPFindInterface()` != NULL) **and
   its ini switch is on** (`options->...`), or for the live-flag features (periscope vibration, speech
   requests, asdic MinSurface) when the exe sets the flag, which it does only with the switch on.
2. The plugins never read communitypatches.ini. The exe parses it once, at the start of WinMain, before
   `SetUserPath` and before the .act plugins load; no ini means everything off.
3. **Switch off = the original.** Off, a hooked function takes the path that is already proven FUNC-EQ to the
   original. The feature code lives in noinline helpers in separate TUs, so the original path stays as it is
   and the LTCG inline budget changes as little as possible (SH3Sim, Kernel: KERNEL_ASSESSMENT.md 9.2).
4. **Switch on = GWX's plugin.** On, the hooked function behaves as GWX's patched function, including the
   documented patch bugs. Corrections are separate `Fix...` switches, as in the exe.

## The interface (CPInterface.h, version 1)

* `CP_GetInterface()` (an exe export; `build_exe.py` checks it is there) returns `{version, size, options,
  live}`.
* `options` (`CPPluginOptions`): the ini keys marked "(plugin)" in dist/communitypatches.ini, read-only.
  Fields are only ever added at the end; a plugin requires `size >= sizeof(CPPluginOptions)` it was built with.
* `live` (`CPLiveState`): the state the two sides exchange. It keeps the layout of H.sie's .pdata block, so the
  exe's feature code (`CP_SHARED`) is unchanged (in the v1.3 GWX-compat build the same block was GWX's
  0x63e000). One new field: `sh3simTorpedoes`, which our SH3Sim fills with `&g_apSimTorpedoes[0]`. The exe's
  U-tanker check uses it (its fallback to GWX's `sh3simBase + 0x45998` was a v1.3 leftover, removed 2026-11-27; the dword at
  0x000 is `_reserved000` now).
* `CPFindInterface()` (inline in the header) looks the export up once per plugin and validates the version
  and sizes.

## The features (scope = the byte audit, INVENTORY.md "Coverage": every changed byte of GWX's six plugins)

`re/archive/experiments/cpdll/gwxdiff.py` diffs GWX's six plugins against the Steam originals. Its 27 ranges are
exactly INVENTORY.md's DLL coverage table, with no unattributed bytes. The behaviour of each feature is in
INVENTORY.md "DLL" section 2 (per feature: the hook, the cave, the constants, the fixed addresses).

| plugin | feature (INVENTORY id) | GWX hook (original function) | switch / live fields |
|---|---|---|---|
| CameraBehavior | hsie.periscope_vibration | `CCameraEffects::Action` +0x93 | `live->periscopeVibration` |
| EnvSim | hsie.night_vision | `FogTable::GetRange` +0x46 | `nightVisionFix`, `nightVisionFactor`; reads the sun height (exe `g_sunDirection[1]`: use the engine's own value) |
| EnvSim | hsie.weather_timer_random | `SEnvMgr::Animate` +0x3de | `randomFirstWeatherPeriod` |
| EnvSim | hsie.bad_weather (unreachable in GWX: Stiebler's EnvSim removed its hooks) | `SEnvMgr::Animate` (H.sie's version) | `badWeatherFix`, `badWeatherMax*Periods`; ignored while `foggyStormsWeather` is on (user decision 2026-11-26: Stiebler's weather wins, as in GWX, whose EnvSim replaced H.sie's) |
| EnvSim | stiebler.envsim_weather | `SEnvMgr::Animate` +0x356, +0x4fe | `foggyStormsWeather` |
| SH3Collisions | hsie.collision_damage | `sAmmoDamageInfo::GetDamage` (GWX identifies the collision path by a return address in Kernel / sh3.exe) | `collisionDamageFactor` (on when != 1.0); native: applied on the collision path itself (no return-address test), so the native Kernel needs no layout device. It scales every ship-ship hull hit on the player's boat; GWX's second stack test (a stale slot) is not reproduced: **accepted, user decision 2026-11-26** (N4.md) |
| SH3Sim | hsie.helper.sh3sim_base | the entry hook | replaced by `live->sh3simTorpedoes` |
| SH3Sim | hsie.internal_reload | `wpn_SubTorpedoSys::Reload` +0x188 | `internalTorpedoReload`, `internalReloadMinDepth`; `live->intReloadWeatherBlocked`, `intReloadState`; the depth: `fixReloadDepthOwnBoat` 1 = each boat's own depth, 0 = GWX (every boat uses the player's gauge, `*live->guiDials + 0x10`) (user decision 2026-11-26) |
| SH3Sim | hsie.external_reload | `Reload` +0x212, +0x2ad | `externalTorpedoReload`; `live->extReloadWeatherBlocked`, `extReloadAbort`, `extTransferState` |
| SH3Sim | hsie.wolfpack_sensor | `cmdr_AIFight::Detect` +0x2d2 | `wolfpackSensor`; `live->missionFog`, `wolfpackTargets` |
| SH3Sim | hsie.battery_min_drain | `unit_Submarine::vf42` +0x5e8 | `batteryFullDrain`, `batteryMinDrainW` |
| SH3Sim | stiebler.ship_speed_wind | `unit_Ship::vf41` +0xc2 | `shipSpeedWind`; `live->windSpeed`, `playerSpeedOrder` |
| SH3Sim | stiebler.shallow_water_asdic | `obj_Sensor` copy ctor +0x9f | `live->asdicMinSurface` (0 = off) |
| SH3Sound | stiebler smoke-on-horizon / Fido speech | `SdSpeechCtl::Speak` +0x9a | `live->smokeSpeechPending`, `fidoSpeechPending` (`smokeOnHorizonSpeech`, `fidoSpeech` for the gate); `fixSpeechRepeat` ([Stiebler] FixSpeechRepeat: the line after a substitution plays as requested instead of the silent "WaO_K_Repeat") |
| FileManager | gwx.filemanager_userfolder | `SetUserPath` ("SH3" -> "KC") | `userFolderName` ("" = "SH3") |
| FileManager, SH3Collisions, SimData | gwx.filemanager_newsection_fix: no option at all since 2026-11-29, `s->hash = 0` runs always (GW-NewSection in ../stability/STABILITY_FIXES.md; 1.4b 0x10005c72-0x10005c7d stores +0xc, +0x10, +0, +4 and leaves the hash +8 unset, GWX's copy clears all five dwords with `rep stosd`). The whitespace fixes: no plugin option since 2026-11-29, the stage-2 switch `[Stability] IniParserFix` (was [GWX] IniNewSectionFix / IniParserFix; the DLLs ask the exe's `SH3_StabilitySwitch`, [../stability/GAMEPLAY_FIXES.md INI-PARSER](../stability/GAMEPLAY_FIXES.md#ini-parser)) | `CIniFile::NewSection` +0x22, `CreateIniData` (padding before a `;` comment), the typed getters (trimmed text); `CZonesPropsData` load (Category, CargoType); `CEquipment` / `CSensorCfg` NodeName, LinkName, unit and random-unit Class | `_reservedFm` (the former `iniNewSectionFix` / `iniParserFix` byte, always 0) |

GWX's caves read sh3.exe globals at fixed addresses (`g_pSim` 0x554a88 for the game time, `g_pGuiDials`,
`g_sunDirection`). The native features get these values from the plugin's own engine objects (Kernel exports,
the unit, the sim) where an equivalent exists. A value only the exe has goes into `CPLiveState` as a new field
(appended at the end of the used area, bumping nothing: unused bytes of the block are zero). Each such field is
listed here when it is added.

## Changes outside the plugins

* **sh3.exe (modes cp and cp+mod):** the `CP_GetInterface` export and the `CPPluginOptions` filled from
  `CommunityPatchOptions` at `CP_STARTUP`; `CPLiveState` replaces `GwxPdata` (same layout; `CP_SHARED` is
  `g_gwxBlock.d` as before, an ordinary data object without a fixed placement). The U-tanker check prefers
  `live->sh3simTorpedoes`. (The v1.3 GWX-compat build also placed the block at 0x63c000 for GWX's plugins.)
* **Kernel.dll:** none in its sources. It is built in the free layout (no layout device; removed 2026-11-27); the collision
  factor moved into our SH3Collisions.

## Verification

Per plugin, on a fresh build:

* **Off (no interface, and interface with every switch off):** the hooked functions emulate equal to the
  ORIGINAL (the existing func_eq evidence re-run, EMUCHECK at both precisions), fncmp shows only the hooked
  functions changed, check_dll PASS, the call-argument audit (`re/archive/experiments/eosA/argaudit.py`) clean.
* **On:** the hooked functions emulate equal to **GWX's patched function** (emucheck with GWX's DLL as the
  "original", the exe-side fixed addresses mapped to the harness's stand-ins for `live`/`options`), with the
  feature's own test worlds covering the cave's branches.
* sh3.exe: every mode of `build_exe.py` exits 0 (exports and imports checked). (Up to v1.3 also: the
  byte-identical build unchanged (302e838e) and check_cp_compat passes.)
* In game (the user): vanilla Steam + our full set without an ini (vanilla); GWX with our full set.

## Work packages

1. **N1 exe + interface:** the export, `CPPluginOptions` filling, `CPLiveState` in GwxCompat.h, the U-tanker
   fallback, build_cp / check_cp_compat updates, unit test of the options mapping.
2. **N2 SH3Sim:** reload (internal, external), wolfpack sensor, battery, ship speed, asdic, `sh3simTorpedoes`.
3. **N3 EnvSim:** night vision, the weather timer, bad weather, Stiebler's weather.
4. **N4 the small four:** CameraBehavior, SH3Collisions (+ the native Kernel build without the layout
   device), SH3Sound, FileManager.
5. **N5 build.ps1 modes, BUILDING.md, the shipped ini's comments** ("(plugin)" means: in our plugin; since
   2026-11-27 there is no GWX-compat mode any more).
