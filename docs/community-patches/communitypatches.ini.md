# communitypatches.ini: schema and loading mechanism

This is the design of the runtime options of the community-patch features (H.sie V16B1, Stiebler 4C,
Tycho v3 and the GWX-only edits) built into our sh3.exe from source. It was written as a proposal before the
implementation; where the two differ, the shipped [dist/communitypatches.ini](../../dist/communitypatches.ini)
and the source (`CommunityPatches/CommunityPatches.h/.cpp`) are authoritative. Feature ids refer to
[INVENTORY.md](INVENTORY.md); the work order is in [PLAN.md](PLAN.md). Credit for every feature goes to its
authors: H.sie (with LGN1, Stiebler, Makman94, Rubini and others he credits), Stiebler (icons by
SquareSteelBar), Tycho, and the GWX team.

## 1. Mechanism

### File and location
- File: `communitypatches.ini`, in the game root next to `sh3.exe`. Our exe makes that folder the current
  directory at startup (`CExeDir`, `g_ExeDir.m_path`, SH3/Main.cpp), so the absolute path is
  `g_ExeDir.m_path + "\\communitypatches.ini"`. It must not use the per-user folder (`GetUserPath()`), because
  the options belong to the installation (a JSGME mod can ship its own copy).
- Format: ordinary Windows ini, read with `GetPrivateProfileStringA` (KERNEL32, already imported). Not
  `CIniFile`: the options are needed before FileManager's user path exists, and `GetPrivateProfileString`
  needs no new code. One section per patch, plus `[General]`.
- Value syntax: bool `0/1` (also `true/false`, `on/off`, `yes/no`); int decimal or `0x` hex (a leading 0 is
  decimal, not octal); float `[+-]digits[.digits][e[+-]digits]` (our own parser: locale independent, and
  `strtod` is not among sh3.exe's imports); colour `0xRRGGBBAA` stored unchanged (see "Colour convention");
  lists as comma-separated values with exactly the documented count; a trailing `; comment` is ignored
  except in strings. A malformed value keeps the default, a value outside the documented range is clamped;
  both are logged (no message box: H.sie's loader shows a modal box per bad entry, ours must not block
  startup). The log goes to the debugger output (OutputDebugString) and, with `[General] LogFile`, to that
  file in the game folder.

### Implementation (phase A, done)
- `src/silenthunter_root/silenthunter3/src/CommunityPatches/` (its own project, image `sh3exe_cp`, so the
  byte-identical build of the v1.3 line and the sh3exe matching tools never see it): `CommunityPatches.h/.cpp` (the option
  struct `g_cp`, the option table with the GWX and vanilla value of every key, the parsers, `Load`,
  `Startup`, `IsActSkipped` / `LoadAct`), `CPShared.h` (`CP_SHARED`, the live state, defined in
  CPInterface.cpp; up to v1.3 it was the `.pdata` half of `GwxCompat.h/.cpp`'s 0x63c000 block for GWX's
  plugins, the TEMPORARY GWX-compatible mode, removed on 2026-11-27).
  `CPInterface.h/.cpp`: the `CP_GetInterface` export our plugins read (section 2).
- Hooks: `SH3/input.h` defines `CP_STARTUP` (WinMain, Main.cpp, on the `SetCurrentDirectoryA` line) and
  `CP_LOAD_ACT` (CActLoader, input.cpp); without `CP_ENABLED` they expand to nothing / `LoadLibraryA`.
- The default file: [dist/communitypatches.ini](../../dist/communitypatches.ini) (every key, a comment per key,
  credits); build.cmd copies it next to the built exe.
- Tests: `src/tests/CommunityPatches/run_tests.py` (missing / empty / shipped / partial / malformed file,
  Enabled=0, every switch flipped, SkipActs, the block layout and fill).

### When it is read
- `CommunityPatches::Load()` is called in `WinMain` (SH3/Main.cpp) **right after
  `SetCurrentDirectoryA(g_ExeDir.m_path)` and before `new CActLoader`**. That is before any `.act` plugin
  loads, which matters because rebuilt plugins may ask the exe for their options during their own
  initialisation (section 3), and it is where H.sie's `hsie.act` used to inject its values (plugins load
  first in WinMain, so in GWX the values were effective from the first frame).
- All values are startup values. A few are only meaningful at startup and say so (`StartupOnly` in the tables):
  the large-address-aware flag (a link-time PE flag, not an ini key at all), the FileManager user folder name,
  the map render limit (render targets are created once in `CreateMapViews` / the `CTerrain` constructor), and
  the plugin skip list.
- Optional, not implemented (question Q3 in PLAN.md: start-up only; `ReloadOnMissionLoad` is reserved):
  re-read the gameplay sections at every `CGameSim::LoadScene` so a player can change options between
  missions without restarting. The loader is written to support this (it is idempotent and writes only the
  option struct).

### Behaviour when the file or a key is missing
- **File missing: vanilla.** Every feature is off and every constant has its vanilla value, so our exe
  without the file behaves like sh3.exe 1.4b, apart from the stage-2 fixes (`[Stability]`, on without the
  file too). This is the safe default for people who do not use a supermod.
- **File present, key missing: the documented default = GWX's effective value.** So an empty
  `communitypatches.ini` (or one with only `[General]`) gives GWX behaviour, and an old ini keeps working when
  new keys are added.
- **`[General] Enabled=0`** turns everything off without deleting the file (vanilla).
- **Old section and key names.** `[Misc]` was called `[GWX]` until 2026-11-29: a key missing from `[Misc]` is read
  from `[GWX]`. `[GWX] IniNewSectionFix` became `[Stability] IniParserFix`, which reads the old key (from `[Misc]`, then
  `[GWX]`) when it is missing itself.
- The repository ships the full default file as `dist/communitypatches.ini` (copied next to the built exe
  by build.cmd). Its values are GWX's effective settings (on the v1.3 line check_cp_compat.py compared them
  with GWX's sh3.exe switch bytes and hsie.ini).
- "GWX's effective value" means: the H.sie/Stiebler switch bytes and sliders as set in GWX's sh3.exe, the
  values of GWX's `hsie.ini` (which hsie.act wrote over the exe's `.pconst` defaults at startup; they differ
  in 11 places, see hsie.act_ini_loader in INVENTORY.md), GWX's Tycho selection and GWX's own edits. Where a
  GWX switch is "on" but has no effect in GWX (H.sie Bad Weather Fix: Stiebler's EnvSim.act removed its hooks)
  the default is the effective behaviour and the table says so.

### Storage in the exe
- One header `CommunityPatches/CommunityPatches.h` declares `struct CommunityPatchOptions` with one nested
  struct per section (`Hsie`, `Stiebler`, `Tycho`, `Gwx`, `General`), plain PODs only (bool / int / float /
  unsigned colour / small fixed arrays), and `extern CommunityPatchOptions g_cp;`.
  `CommunityPatches/CommunityPatches.cpp` holds `g_cp`, the vanilla defaults (`SetVanilla()`), the GWX
  defaults (`SetGwxDefaults()`), the parser and `Load(path, options)`.
- Each feature tests its option at the point the patch hooked, e.g.
  `if (g_cp.hsie.realisticRepair) t *= g_cp.hsie.repairFactor;`. A Tycho constant becomes
  `g_cp.tycho.equatorColor` in place of the literal. There are no function pointers, no runtime patching and
  no fixed addresses.
- Feature state (timers, counters, the wolfpack state machine, the patrol-grid request, the surrender
  countdown) lives in one `CommunityPatchState` struct (`CommunityPatches/CommunityPatchState.h`), reset where
  H.sie reset its `.pdata` block (`CGameSim::LoadScene`) and where Stiebler reset his (`CGame::ClearSlots` /
  EnterGame). State that the patches kept across saves stays where H.sie kept it, in crew record 1's Type /
  Grad / HealthStatus / Rank / Renown / Patrols fields, so GWX careers and saves stay compatible (question
  Q5 in PLAN.md; WP3.md).
- Unit-testable: the parsers are pure functions (`ParseBool`, `ParseInt`, `ParseFloat`, `ParseColor`,
  `ParseList`), and `Load` takes the path, so
  tests feed it ini text from a temp file (tests in src/tests style).

### Colour convention
The colour argument of these draw calls is a dword `0xRRGGBBAA` (red in the high byte, alpha in the low
byte). Tycho's readme states it: the RGBA colour 1F45B4FF is stored as the bytes FF B4 45 1F, i.e. the
little-endian dword 0x1F45B4FF. Check: vanilla's equator colour 0xa0111177 is red 0xa0 at alpha 0x77, a
translucent red line; Greenwich 0x1111a077 is a translucent blue line. **In the ini a colour is written as
that same `0xRRGGBBAA`**, which is also how image editors show RGBA hex, so the loader stores it unchanged.
All colour values in this document are in that form.

## 2. Exe <-> plugin interface (for the DLL-side features)
**Now (since 2026-11-27, the only build):** our own six plugins, rebuilt from source, implement the DLL-side
features. sh3.exe exports `CP_GetInterface()`, which returns `{version, size, options, live}`: the plugin
options (`CPPluginOptions`, filled from the ini at start-up) and the live state the two sides exchange
(`CPLiveState`, the layout of H.sie's `.pdata` block, `CP_SHARED`). A plugin finds it with `CPFindInterface()`;
no interface (another exe) = feature off. Design and the per-feature list:
[NATIVE_DLLS.md](NATIVE_DLLS.md). GWX's own patched plugins must not be used with this build.

**Up to tag v1.3 (dropped 2026-11-27): the GWX-compatible mode.** GWX's own patched plugins were used. The
community-patch exe provided H.sie's block at 0x63c000 (`GwxCompat::Fill` wrote the hsie.ini values,
switches, sliders and constants from the options at startup; with the file missing the "off" values: switches
0x00, collision factor 1.0) and kept every exe address the plugins use (PLAN.md section 1,
check_cp_compat.py). That code was removed from SH3-Premodernization on 2026-11-27; the keys kept their
meaning (each one now reaches our plugins through `CPPluginOptions` or is read by the exe itself).

**The first proposal (superseded by CP_GetInterface above):** the features that live in `.act` plugins (INVENTORY.md "DLL-side
features") read the options from the exe. sh3.exe exports one function

    extern "C" __declspec(dllexport) const CommunityPatchOptions* CP_GetOptions(unsigned* version);
    extern "C" __declspec(dllexport) CommunityPatchShared* CP_GetShared();   // live exe state the DLLs read

and a rebuilt plugin resolves them with `GetProcAddress(GetModuleHandleA(NULL), "CP_GetOptions")` in its
initialisation (NULL = old exe = feature off). `CommunityPatchShared` replaces H.sie's fixed addresses
(0x63e104 wind, 0x63e110/0x63e114 weather blocks, 0x63e118 fog, 0x63e138 periscope vibration, 0x63e140 /
0x63e144 / 0x63e158 reload states, 0x63f002 / 0x63f08a speech requests, 0x63f03b asdic MinSurface, 0x63f082
player speed-order guard). (At the time an export directory had to stay layout-neutral, PLAN.md section 1;
the implemented form is the single `CP_GetInterface` export.)

`[General] SkipActs` (StartupOnly) lists plugin file names CActLoader must not load (default `hsie.act`).
hsie.act's only job was writing hsie.ini into H.sie's `.pconst`; our loader does that from
communitypatches.ini. hsie.act would refuse to run anyway (our exe has 8 sections, not 7, and no "1.6B1" at
0x63cc02), but with a message box. A skipped plugin gets a NULL handle, as a plugin that fails to load does in
vanilla. With the file missing, SkipActs is empty and the loader is vanilla.

### Supported plugin combinations
This branch's build ships all 27 images; our six plugins are the ones to use:

| exe options | plugins | result |
|---|---|---|
| off (no file, or Enabled=0) | ours | vanilla 1.4b (our plugins act as the 1.4b ones; the stage-2 fixes stay on unless `[Stability] Enabled=0`) |
| on | ours | GWX, every DLL-side feature switchable by its key |
| on | Steam 1.4b | the exe-side features only; safe (the exe needs nothing from a patched plugin) |
| any | GWX's patched | not supported since 2026-11-27 (they need the fixed addresses of the v1.3 GWX-compatible mode) |

## 3. Keys

Types: bool, int, float, colour (0xRRGGBBAA, see above), string, list. "GWX" = default when the file
exists; "vanilla" = value when the feature is off / the file is missing. All keys of a patch's section are
listed; keys marked (extra) expose a constant the patch hard-codes (not an option of the original patch kit).

### [General]
| key | type | GWX | vanilla | notes |
|---|---|---|---|---|
| Enabled | bool | 1 | 0 | master switch |
| SkipActs | list | hsie.act | (empty) | StartupOnly; plugin names CActLoader skips. Never Multiplayer.act: the game needs it (single-player saves and loads too) and crashes at mission start without it (BUG_AUDIT SH3A-15, left unfixed: only reachable this way) |
| ReloadOnMissionLoad | bool | 0 | 0 | re-read the gameplay sections at each LoadScene (Q3) |
| LogFile | string | (empty) | (empty) | optional log of parse errors / clamps |

### [Stability]  (stage 2: the category A fixes, docs/stability/STABILITY_FIXES.md)
| key | type | GWX | vanilla | notes |
|---|---|---|---|---|
| Enabled | bool | 1 | 1 | one switch for every crash / hang / corruption fix in sh3.exe and our DLLs; independent of [General] Enabled; on without the file too (only an explicit `0` turns them off). Read by Stability/Stability.cpp (not by the community-patch loader); the DLLs ask the exe's `SH3_StabilityEnabled` export. In every build of this branch (the v1.3 line's `-Mode vanilla` build had no fixes) |
| Fix... (100 keys) | bool | default | default | the category B fixes (bugs a player can notice), one switch each; they need Enabled=1 as well. Names, defaults and what each changes: the summary table of [docs/stability/GAMEPLAY_FIXES.md](../stability/GAMEPLAY_FIXES.md). Read by Stability/Stability.cpp (STAB_SWITCH); the DLLs ask the exe's `SH3_StabilitySwitch` export. A missing key takes the default; re/tests/test_stab_switches.py keeps code, this file and the list in step |
| FixLargeMessages, FixSaveWindowMessages | bool | 0 | 0 | MP-20 and MP-13: both change what an in-mission save contains and default to 0. **FixLargeMessages=1 can make a save unreadable by the original game** (and by this build with Enabled=0); multiplayer: every player the same value. See GAMEPLAY_FIXES.md#mp-20 / #mp-13 |
| IniParserFix | bool | 1 | 1 | INI-PARSER, the fixes of 1.4b's ini parser (FileManager.dll, SH3Collisions.act, SimData.dll, the exe): the spaces / tabs in front of an inline `;` comment are not part of the value (values without a comment keep their blanks), the typed getters (int, float, double, Yes/No, true/false) ignore leading / trailing blanks and their length limit counts the trimmed text, the names Zones.cfg Category / CargoType, .eqp NodeName / LinkName, a unit's Class and a command name are looked up trimmed,. (The comment-only section line's lookup key, gwx.filemanager_newsection_fix / GW-NewSection, is now always defined, without a switch.) A category B switch like the others (needs Enabled=1). Until 2026-11-29 the community-patch option `[GWX] IniNewSectionFix` (then `[GWX] IniParserFix`): a file without `[Stability] IniParserFix` reads the old `IniNewSectionFix` from `[Misc]`, then from `[GWX]` (Stability.cpp). Details: [../stability/GAMEPLAY_FIXES.md INI-PARSER](../stability/GAMEPLAY_FIXES.md#ini-parser) |

### [HSie]  (H.sie V16B1; 22 switches of his options selector, the 2 oxygen sliders, the 24 hsie.ini values)
| key | type, range | GWX | vanilla | feature id | patch source |
|---|---|---|---|---|---|
| RealisticRepair | bool | 1 | 0 | hsie.realistic_repair | switch 0 |
| RepairFactor | float 10..300 | 60.0 | 1.0 | hsie.realistic_repair | ini Val1 |
| WORangeInaccuracy | bool | 1 | 0 | hsie.wo_range_inaccuracy | switch 1 |
| WPRangeInaccuracy | bool | 1 | 0 | hsie.wp_range_inaccuracy | switch 2 |
| SnorkellingFix | bool | 0 | 0 | hsie.snorkelling | switch 3 |
| SnorkelSlowWind | float 1..10 (H.sie range; GWX uses 10) | 10.0 | - | hsie.snorkelling | ini Val20 |
| SnorkelStopWind | float 2..15 | 15.0 | - | hsie.snorkelling | ini Val21 |
| SnorkelDelaySeconds | int 0..120 (extra) | 20 | - | hsie.snorkelling | constant |
| PeriscopesFix | bool | 0 | 0 | hsie.periscopes + hsie.periscope_vibration | switch 4 |
| PeriscopeBlurKnots | float 1..20 | 4.5 | - | hsie.periscopes | ini Val18 |
| PeriscopeLowerKnots | float 1..20 | 7.0 | - | hsie.periscopes | ini Val19 |
| HydrophoneFix | bool | 0 | 0 | hsie.hydrophone_fix | switch 5 |
| FogWarning | bool | 1 | 0 | hsie.fog_warning | switch 6 |
| FogWarningMaxTC | float 1..1024 (extra) | 16.0 | - | hsie.fog_warning | constant |
| CrashDiveBluesFix | bool | 1 | 0 | hsie.crashdive_blues | switch 7 |
| ExternalTorpedoReload | bool | 1 | 0 | hsie.external_torpedo_reload (+ SH3Sim part) | switch 8 |
| ExtReloadSpeedCap | float 0..1 (extra) | 0.25 | - | hsie.external_torpedo_reload | constant |
| InternalTorpedoReload | bool | 1 | 0 | hsie.internal_torpedo_reload (+ SH3Sim part) | switch 9 |
| InternalReloadMinDepth | float 1..50 | 16.0 | - | hsie.internal_torpedo_reload | ini Val24 |
| Move1WOToBridge | bool | 1 | 0 | hsie.move_1wo_to_bridge | switch 10 |
| OxygenSupply | bool | 1 | 0 | hsie.oxygen_supply | switch 11 |
| O2RenewableFactor | float 0.5..5 | 2.0 | - | hsie.oxygen_supply | slider 1 |
| O2BottledFactor | float 0.5..5 | 2.5 | - | hsie.oxygen_supply | slider 2 |
| UTankerResupply | bool | 1 | 0 | hsie.u_tanker | switch 12 |
| UTankerMinDays | int 0..60 (extra) | 14 | - | hsie.u_tanker | constant |
| UTankerFuelFraction | float 0..1 (extra) | 0.3 | - | hsie.u_tanker | constant |
| UTankerMaxTorpedoes | int 0..4 (extra) | 4 | - | hsie.u_tanker | constant |
| BdUMessages | bool | 1 | 0 | hsie.bdu_messages | switch 13 |
| WarNewsNoTCDrop | bool | 1 | 0 | hsie.war_news | switch 14 |
| RadarFix | bool | 1 | 0 | hsie.radar_fix | switch 15 |
| WolfpackMod | bool | 1 | 0 | hsie.wolfpack (+ SH3Sim wolfpack_sensor) | switch 16 |
| WolfpackLessReports | bool | 1 | 0 | hsie.wolfpack_less_reports | switch 17 |
| TorpedoFailure | bool | 0 | 0 | hsie.torpedo_failure | switch 18 |
| DudImpactPre1940 | float 0..0.99 | 0.25 | - | hsie.torpedo_failure | ini Val3 |
| DudImpactPre1942 | float 0..0.99 | 0.10 | - | " | ini Val4 |
| DudImpactLate | float 0..0.99 | 0.03 | - | " | ini Val5 |
| DudMagneticPre1940 | float 0..0.99 | 0.15 | - | " | ini Val6 |
| DudMagneticPre1942 | float 0..0.99 | 0.10 | - | " | ini Val7 |
| DudMagneticLate | float 0..0.99 | 0.02 | - | " | ini Val8 |
| DudShowMessage | bool (extra) | 0 | - | " | .pconst 0x63c0a0 (0 in both images) |
| DieselDamageFix | bool | 0 | 0 | hsie.diesel_damage | switch 19 |
| DieselPdso | float 0..1e-2 | 2e-4 | - | " | ini Val9 (H.sie: "do not change") |
| DieselPThreshold | float | 1e-6 | - | " | ini Val10 |
| DieselFactor0 / 1 / 2 | float | 1.0 / 4.0 / 8.0 | - | " | ini Val11-13 |
| DieselExponent0 / 1 / 2 | float | 200.0 / 20.0 / 10.0 | - | " | ini Val14-16 |
| NightVisionFix | bool | 0 | 0 | hsie.night_vision | switch 20 |
| NightVisionFactor | float 0.2..1.0 | 0.5 | - | hsie.night_vision | ini Val2 |
| NightVisionInExe | bool | 0 | 0 | hsie.night_vision | new: 1 = exe applies the factor (Steam EnvSim); 0 = our EnvSim does (`CPPluginOptions::nightVisionFix` = NightVisionFix && !NightVisionInExe; v1.3: H.sie's switch 20 for GWX's EnvSim) |
| BadWeatherFix | bool | 0 (GWX switch is on but has no effect in GWX) | 0 | hsie.bad_weather | switch 21; ignored while FoggyStormsWeather is on (user decision 2026-11-26: Stiebler's weather wins, as in GWX) |
| BadWeatherMaxFogPeriods | float 1..10 | 3.0 | - | hsie.bad_weather | ini Val22 |
| BadWeatherMaxStormPeriods | float 1..15 | 5.0 | - | hsie.bad_weather | ini Val23 |
| RandomFirstWeatherPeriod | bool | 1 | 0 | hsie.weather_timer_random | unswitched EnvSim change |
| CollisionDamageFactor | float 1..16 (1 = off) | 8.0 | 1.0 | hsie.collision_damage | ini Val17 |
| BatteryFullDrain | bool | 1 | 0 | hsie.battery_min_drain | unswitched SH3Sim change |
| PistolSwitchAllTubes | bool | 1 | 0 | hsie.pistol_switch_all_tubes | unswitched |
| VersionLabel | string | "" (= the game's text; H.sie: "v 1.6B1") | "" | hsie.version_string | coordinator decision |
| VersionLabelSuffix | string (extra) | "+ Community Patches" (appended after a space) | "" | hsie.version_string | coordinator decision |
| BdUHullMessageId | int 0..65535 (extra) | 4834 | 4834 | hsie.bdu_messages | the damaged-hull answer's string |
| BatteryMinDrainW | float 0..1e6 (extra) | 22000 | 22000 | hsie.battery_min_drain | constant |

The selector's "4GB patch" (LARGE_ADDRESS_AWARE) is a link flag (`/LARGEADDRESSAWARE`) of the modern build, not
an ini key (it cannot change at runtime). GWX has it set.

### [Stiebler]  (Stiebler 4C; the 13 switches of the V16B selector page, slider 1 = minimum TC)
| key | type, range | GWX | vanilla | feature id | patch source |
|---|---|---|---|---|---|
| CAMShip | bool | 1 | 0 | stiebler.cam_ship | switch 0 |
| CAMShipFreeStrikes | int 0..20 (extra) | 5 | - | " | constant |
| CAMShipRangeMarkerKm | float (extra) | 232.55 | - | " | constant (data marker) |
| SurrenderOption | bool | 1 | 0 | stiebler.surrender | switch 1 |
| SurrenderScuttleMinutes | int 1..60 (extra) | 10 | - | " | constant |
| SmokeOnHorizon | bool | 1 | 0 | stiebler.smoke_on_horizon (+ SH3Sound speech) | switch 2 |
| SmokeOnHorizonIntervalHours | int 1..48 (extra) | 12 | - | " | constant |
| SilentRunningSink | bool | 0 | 0 | stiebler.silent_running | switch 3 |
| ShallowWaterAsdic | bool | 0 | 0 | stiebler.shallow_water_asdic (+ SH3Sim part) | switch 4 |
| AsdicDepthBands | list float | 150,100,50 | - | " | constant table |
| AsdicMinSurface | list float | 100,150,200,300 | - | " | constant table |
| ReduceShipSighted | bool | 1 | 0 | stiebler.reduce_ship_sighted | switch 5 |
| ReduceShipSightedHours | int 0..48 (extra) | 6 | - | " | constant |
| ChangePatrolGrid | bool | 1 | 0 | stiebler.change_patrol_grid | switch 6 (unread in GWX: always active) |
| MinimumTC | bool | 1 | 0 | stiebler.minimum_tc (Shift+N) | switch 7 (unread; GWX gates enforcement on switch 5) |
| MinimumTCValue | float 32/64/128/256 | 128.0 | - | " | slider 1 |
| BdUMessageImprovement | bool | 1 | 0 | stiebler.bdu_message_improvement | switch 8 (unread: patch-time code) |
| NullGridFix | bool | 1 | 0 | stiebler.null_grid_fix | switch 9 |
| WeatherMeter | bool | 1 | 0 | stiebler.weather_meter | switch 10 |
| AirTorpedoFido | bool | 0 | 0 | stiebler.air_torpedo_fido (+ SH3Sound speech) | switch 11 |
| RadarOnTurms | bool | 0 | 0 | stiebler.radar_on_turms | switch 12 |
| ShipSpeedWind | bool | 1 | 0 | stiebler.ship_speed_wind (SH3Sim; exe guard) | no switch (SH3Sim.act) |
| FoggyStormsWeather | bool | 1 | 0 | stiebler.envsim_weather (EnvSim) | no switch (EnvSim.act); while on, BadWeatherFix is ignored (Stiebler's weather wins, as in GWX). The nine FoggyStorms... keys below are its parameters (2026-11-28; N3.md "Weather variants"): the GWX column is Stiebler's / GWX's weather, OneAlex Extended 1.5.2's rework is Variant 1, ChangeHours 18, MinWind 0, PolarMinWind 5.0 (dist/communitypatches_onealex.ini). Unused while FoggyStormsWeather=0. `CPPluginOptions` +0x41..+0x63 (the block is 0x64 bytes). Multiplayer: the same values on every machine |
| FoggyStormsVariant | int 0..1 (extra) | 0 | - | " | which rules: 0 = Stiebler's (GWX cave 0x10014a1b: a wind above the maximum wraps while rain fog is recent, else resets and ends the rain fog); 1 = OneAlex's (its caves 0x10014a36 / 0x10014aac: rain fog cleared with a calm wind at a weather change, a wind above the maximum re-rolled) |
| FoggyStormsChangeHours | int 0..240 (extra) | 0 | - | " | 0 = the mission's weather period (the game's timer); N = a weather change when the game-hour stamp is more than N hours after the last change's (OneAlex 18: hook 0x1000dcba, `sub eax, 0x12` at 0x10014b3d) |
| FoggyStormsMinWind | float 0..15 m/s (extra) | 3.0 | - | " | constant of GWX's cave 0x10014ac2, forced every frame; 0 = not forced (OneAlex: the hook 0x1000dc16 removed) |
| FoggyStormsPolarMinWind | float 0..15 m/s (extra) | 7.5 | 7.5 | " | the random weather's minimum wind beyond 60 degrees latitude (0x10009c17; OneAlex 5.0); with FoggyStormsMinWind > 0 it is replaced in the same frame |
| FoggyStormsRainFogHours | int 0..720 (extra) | 72 | - | " | Variant 0: constant of GWX's stamp helper (`sub eax, 0x48` at 0x10014b13) |
| FoggyStormsResetWind | float 0..15 m/s (extra) | 3.0 | - | " | Variant 0: constant of GWX's cave (0x10014a59) |
| FoggyStormsRainFogChanges | int 1..100 (extra) | 2 | - | " | Variant 1: OneAlex's `cmp byte [edx], 2` (0x10014a41): rain fog is cleared from this count of weather changes that found it; the count restarts after 5 |
| FoggyStormsCalmWindMax | int 0..15 m/s (extra) | 3 | - | " | Variant 1: OneAlex's `and eax, 3` (0x10014a57): the wind target after clearing is a random whole number 0..this |
| FoggyStormsRerollWindMax | int 0..15 m/s (extra) | 15 | - | " | Variant 1: OneAlex's `and eax, 0xf` (0x10014ace): a wind above the maximum becomes a random whole number 0..this, at least the minimum wind |
| ChangePatrolGridMaxDepth | float 0..50 m (extra) | 10.0 | - | stiebler.change_patrol_grid | constant (deepest depth for a request) |
| ChangePatrolGridMinFuel | float 0..1 (extra) | 0.5 | - | stiebler.change_patrol_grid | constant (fuel at or below: refused) |
| ChangePatrolGridDenyChance | float 0..1 (extra) | 0.25 | - | stiebler.change_patrol_grid | constant (random denial) |
| ChangePatrolGridReplyHours | int 0..24 (extra) | 2 | - | stiebler.change_patrol_grid | constant |

Slider 2 (0x63defc, GWX 1.0) is read by nothing in GWX and gets no key.

### Fix keys (bugs in the patches: 1 = fixed, the default; 0 = the patch's original behaviour)
| section | key | the original behaviour (INVENTORY) |
|---|---|---|
| HSie | FixWOKmRounding | a range reported in km is rounded with the metre steps, i.e. to 0 |
| HSie | FixReloadLockoutIndex | the external-reload command lockout tests command slot 0 instead of the current one |
| HSie | FixWolfpackDuplicateMarkers | marker units are registered again on every pass when the first is never reached |
| HSie | FixBdUHullMessage | the damaged-hull answer uses string 4834, which GWX's menu file lacks (empty message) |
| Stiebler | FixPatrolGridReplyTiming | BdU's answer comes only at the exact reply hour (lost at high TC / month change) |
| Stiebler | FixPatrolGridOncePerPatrol | one grid request per game session, not per patrol |
| Stiebler | FixPatrolGridDialogTitle | the denial dialogs are titled "XXXX" or the last grid |
| Stiebler | FixMinimumTCGate | minimum-TC enforcement is gated by the Reduce-Ship-Sighted switch |
| Stiebler | FixRadarOnTurmsPointer | the saved pointer starts as the bytes "NULL" |
| Stiebler | FixSurrenderCrewTest | the surrender crew test reads the wrong crew field (Morale +0x50 == 0, in practice nobody). Fixed (user decision): only living crew can be saved; men already lost (HealthStatus +0x58 == 2) before the surrender are left out of the survivor draw, wounded men can survive |
| Stiebler | FixHotKeysInTextEntry | Shift+M / Shift+N also fire while typing text |
| Stiebler | FixLanguageIndependentText | contacts / losses are recognised by their English message text |
| HSie | FixWolfpackForcedLaunch | the "launch the pack after 50 homing reports" test reads a register that is always 0, so it never fires |
| HSie | FixWolfpackFirstReportAbort | (default 1: H.sie's V16B1 readme penalises only irregular reports while shadowing and calls 1942 availability "very high") the gap since the previous contact report adds abort chance on the first report of a new episode, so ~82% abort at once |
| HSie | FixReloadDepthOwnBoat | (plugin: SH3Sim.act, ours only; CPPluginOptions::fixReloadDepthOwnBoat) the internal reload's minimum depth (InternalReloadMinDepth) is compared with the player's depth gauge for every boat, AI submarines included. Fixed: each boat's own depth |
| HSie | FixUTankerDockText | a U-tanker dock is recognised only by the English/German final-page text "Dock at: U-" / "Anlegen in: U-" |
| Stiebler | FixPatrolGridTableTypo | area 11 of the Change-Patrol-Grid table is "Cf98", which a case-sensitive compare never completes |
| Stiebler | FixNullGridPatrolData | the null grid's year class / flotilla are zeroed before use, so the Med / 12th flotilla / 1942 / 1945 tables are never used |
| Stiebler | FixSurrenderTimer | the scuttle countdown compares minute-of-day, so started after 23:49 it never fires |
| Stiebler | FixFidoMidnightWindow | the Fido torpedo's 10-minute window test wraps at midnight, so a torpedo dropped 23:51-00:09 expires at once |
| Stiebler | FixSpeechRepeat | (plugin: SH3Sound.act, ours only; CPPluginOptions::fixSpeechRepeat) the crew's line after a smoke-on-horizon / incoming-torpedo report is replaced by "WaO_K_Repeat", a file GWX does not ship, so it is silent. Fixed: the line plays normally |
| Stiebler | FixSpeechVoicePrefix | (plugin: SH3Sound.act, ours only; CPPluginOptions::fixSpeechVoicePrefix; BUG_AUDIT KRN-61) the smoke / torpedo speech replacement looks for the role and phrase at a fixed offset, so crew voice folders 10 and above never match. Fixed: found after the first backslash |
| Stiebler | FixFoggyStormsMonthWrap | (plugin: EnvSim.act, ours only; CPPluginOptions::fixFoggyStormsMonthWrap; BUG_AUDIT COL-29) the 72-hour rain-fog window of the foggy-storms weather is measured with the day of the month, so it breaks across a month or year end. Fixed: measured across the end. The same stamp times the `FoggyStormsChangeHours` cycle (2026-11-28): with 0, as in OneAlex's EnvSim, a new month starts a weather change at once |
| Stiebler | FixFoggyStormsCycleRewind | (plugin: EnvSim.act, ours only; CPPluginOptions::fixFoggyStormsCycleRewind, added 2026-11-28 in the block's second pad byte, the size stays 0x64; off with [Stability] Enabled=0) the FoggyStormsChangeHours cycle: after an in-mission load (SEnvMgr::ConfigObject(0)), and for a game time earlier than the last change, the cycle's clock restarts at the loaded time (no change at the load; the next one FoggyStormsChangeHours later); without it there is no change until the game time passes the last change again (OneAlex's own behaviour). bool, default 1 (GWX 1, vanilla 0); no effect while FoggyStormsChangeHours=0; needs FoggyStormsWeather=1 and [Stability] Enabled=1 |
| Stiebler | FixFoggyStormsRainTime | (plugin: EnvSim.act, ours only; CPPluginOptions::fixFoggyStormsRainTime, added 2026-11-27 at the end of the block, which is now 0x44 bytes; BUG_AUDIT COL-29 second part) the rain-fog start of the foggy-storms weather is stamped with the time of the last over-maximum wind check instead of the current game time, so the 72-hour window is often used up already. Fixed: the current game time. Changes how often long foggy storms happen. bool, default 0 (GWX 0, vanilla 0); needs FoggyStormsWeather=1 and [Stability] Enabled=1 |
Feature packages may find more; each gets a key here (PLAN.md section 0: through the WP1 owner).

### [Tycho]  (Tycho Sh3 Patch v3; every group of his map, `@@@`-disabled groups included)
Colour values are `0xRRGGBBAA` (see "Colour convention"); they equal the dword the code uses.
| key | type | GWX | vanilla | Tycho map value | feature id |
|---|---|---|---|---|---|
| MapBorderColor | colour | 0x222222f0 | 0x222222f0 | 0x111111ff | tycho.map_border_color |
| MapScaleLineColors | list colour x4 (v-out, h-out, v-in, h-in) | vanilla | 0x11111177,0x11111177,0x11111133,0x11111133 | 0xffffff00 x4 | tycho.map_scale_lines_color |
| MapScaleTextColors | list colour x4 (m, "M", km, "KM") | vanilla | 0x222222ff x4 | 0x080808ff x4 | tycho.map_scale_text_color |
| EquatorColor | colour | 0xbf1c1cff | 0xa0111177 | 0xbf1c1cff | tycho.map_equator_color |
| GreenwichColor | colour | 0x1c1cbfff | 0x1111a077 | 0x1c1cbfff | tycho.map_greenwich_color |
| GridLineColors | list colour x4 | vanilla | 0x286c50ff,0x32805a8c,0x3c8a6450,0x32805a8c | 0x706b67ff,0x7d7872f0,0x99938ce0,0x7d7872f0 | tycho.map_grid_colors |
| GridLabelColors | list colour x3 | vanilla | 0x111111ff,0x333333aa,0x333333aa | 0x010108ff,0x286c50e0,0x286c50e0 | tycho.map_grid_label_colors |
| ToolDrawColors | list colour x6 | vanilla | 0x881111fe x5, 0x33333322 | 0x2a2d30ff x4, 0x2a1cb1ff, 0x00397cff | tycho.map_tool_draw_colors |
| ToolDrawnColors | list colour x4 | vanilla | 0x55555588 x4 | 0x616b75ff,0x316b75ff,0x616b75ff,0x4c7099ff | tycho.map_tool_drawn_colors |
| ToolHighlightColor | colour | vanilla | 0x333333dd | 0xc6201fff | tycho.map_tool_highlight_color |
| CourseHighlightColor | colour | vanilla | 0x114411fe | 0x1e9930ff | tycho.map_course_highlight_color |
| MapPaperOpacity | list int x2 (nav, attack) 0x80..0xff | 0x80,0x80 | 0x80,0x80 | 0xa0,0xa0 | tycho.map_paper_opacity |
| LongLabelColor | colour | 0x1c1cbfff | 0x000000ee | 0x1c1cbfff | tycho.map_long_label_color |
| LongLabelPos | float | 30.0 | 12.0 | 30.0 | tycho.map_long_label_pos |
| LatLabelColor | colour | 0xbf1c1cff | 0x000000ee | 0xbf1c1cff | tycho.map_lat_label_color |
| LatLabelSetup | int | 9 | 6 | 9 | tycho.map_lat_label_setup |
| LatLabelPos | float | 63.0 | 20.0 | 63.0 | tycho.map_lat_label_pos |
| ToolDecimals | list int x5 0..3 (ruler start, ruler rhombs, ruler final, compass, protractor) | 1,1,1,1,0 | 1,1,1,1,0 | 1,2,3,3,1 | tycho.map_tool_decimals |
| RulerRhombs | bool | 1 | 1 | 0 | tycho.map_ruler_no_rhombs |
| ToolMarkSizes | list float x6 | 8,5,5,12,8,12 | 8,5,5,12,8,12 | 8,6,6,10,12,16 | tycho.map_tool_mark_sizes |
| MapRenderLimit | int 1024/2048, StartupOnly | 2048 | 1024 | 2048 (disabled group) | tycho.map_render_limit_2048 |
| NavMapNeedlessElement | bool | 0 | 1 | 0 (disabled group) | tycho.map_needless_element |
| ScopeReticleWidths | list float x7 (v-centre, left v, h-centre, top h, stadimeter, 5/10-deg, 1-deg) | 1,0,1,0,1,0,0 | 1,1,1,1,1,2,1 | 0 x7 (disabled group) | tycho.scope_reticle |
| SeaFoamMinWind | float 0..9 | 5.0 | 9.0 | 0.0 (alternatives 0..8) | tycho.sea_foam_min_wind |
| UpgradeNoneStringId | int | 4100 | 4100 | 2800 | tycho.upgrade_none_string_id |
| MouseSlowdown | float 1..9 | 2.0 | 1.0 | 2..9 (disabled group) | tycho.mouse_sensitivity |

### [Misc]  (edits in GWX beyond the three patches; called [GWX] until 2026-11-29)
A key missing from `[Misc]` is read from a `[GWX]` section (CommunityPatches::Load, per key; `[Misc]` wins when both
have it), so an older communitypatches.ini keeps its settings. A warning names the section the value came from.

| key | type | GWX | vanilla | feature id |
|---|---|---|---|---|
| ScreenshotFolder | string | Screenshots\ | (empty = game folder) | gwx.screenshot_folder |
| LoadingPathDefault | string | 59,999, 250,999, 550,999 | 59,690, 250,690, 550,690 | gwx.loading_map_path_y |
| StopwatchActivationId | int (hex), 0 = off | 0x3F310005 | 0 | gwx.stopwatch_activation |
| UserFolderName | string, StartupOnly (FileManager.dll); one folder inside My Documents: after trimming 1..15 characters, none of `\ / : * ? " < > \|` or a control character, not `.` / `..`, no `..` in it; otherwise a warning and the vanilla SH3 (our FileManager gets "" = SH3) | KC | SH3 | gwx.filemanager_userfolder |

### [Display]  (modernization build: native resolution and UI scaling)

Read only by builds with the modernization (`build_exe.py --mode mod` or `--mode cp+mod`), by the
modernization's own reader (`Modernization/Modernization.cpp`, `GetPrivateProfileStringA`; the key table
is `ModCalc.cpp`'s `MOD_KEY` lines); the community-patch loader ignores the section, so the MOD-only and
the MOD+CP exe read it identically and once. **Independent of `[General] Enabled`**: the resolution works
with the patches off. No file: vanilla (the values in the vanilla column; the window mode from main.cfg's
own `FullScreen` key). File present: a missing key takes the GWX value. User guide and examples:
[../modernization/RESOLUTION.md](../modernization/RESOLUTION.md).

| key | type | GWX | vanilla |
|---|---|---|---|
| Width, Height | int, 0 = desktop, else 640..7680 x 480..4320 | 1920, 1080 | 1024, 768 |
| WindowMode | Auto, Borderless, Fullscreen, Windowed (Auto = main.cfg FullScreen) | Borderless | Auto |
| RefreshRate | int Hz 0..1000 (exclusive full screen) | 0 | 0 |
| UIScaleMode | Stretch, Fit, Native | Stretch | Stretch |
| UILayoutSize | W,H | 1920,1080 | 1024,768 |
| LoadingLayoutSize | W,H | 1024,768 | 1024,768 |
| EventCameraLayoutSize | W,H or Auto | 1024,768 | Auto |
| UIFilter | Linear, Point (only when the UI is scaled) | Linear | Linear |
| FOVMode | Vanilla, HorPlus (never on reticle views) | Vanilla | Vanilla |
| AntiAliasing | int MSAA samples, 0 = off, 2..16 (needs our Kernel.dll; else off, logged); any other value (1, negative, above 16) keeps the default, it is not clamped | 4 | 0 |
| SunHaloBrightness | int 0..16: multiplies the visible-pixel count of the sun halo (game/SunHalo.cpp); a negative value keeps the default, above 16 gives 16 | 4 | 1 |

### [Debug]  (stage 3a: diagnostics for comparing two builds; STAGE3A_WORKPLAN.md section 6)

Nothing in this section changes how the game plays. Independent of `[General] Enabled` and `[Stability] Enabled`;
the community-patch loader ignores the section. Each key is read by the module that uses it, every one with the rules
of section 1 (`Stability/IniValue.h`: StabSwitchValue for the 1/0 keys, StabUIntValue for the numbers): a malformed
value (`zzz`, `2` or `00` for a 1/0 key; `1.5`, `10abc` or a sign for a number) keeps the default (TEST_DECISIONS.md
items 1-4, 2026-12-16).

| key | type | GWX | vanilla | read by |
|---|---|---|---|---|
| MessageLog | bool | 0 | 0 | MessageNet.dll (`MessageNet/MsgLog.h`, its own `GetPrivateProfileStringA` of the file next to sh3.exe, once, at the first messenger Update; StabSwitchValue's value rules). 1 = every message sent, received and delivered goes to `MessageNet.log` in the game folder (format: MsgLog.h; comparison: `re\tools\msglog_compare.py`, [../modernization/WP8_MESSAGELOG.md](../modernization/WP8_MESSAGELOG.md)). SimData.dll reads the same key with the same rules (`SimData/SimIdLog.h`, at the first mission object; until 2026-12-16 with atoi, so `on` left it off): 1 = every network ID that `CMissObjID` registers or releases goes to `SimDataIDs.log` (the ID, the object's offset and vtable, the caller as module+offset) |
| RandomLog | int 0..4294967295 (unsigned on both toolchains) | 0 | 0 | Kernel.dll (`Kernel/RandLog.cpp`, its own `GetPrivateProfileStringA` of the file next to sh3.exe, at the first RandomSeed / Random32 call). N > 0 = every RandomSeed and Random32 call and its caller (module+offset) goes to `RandomLog.log` in the game folder, at most N lines (comparison: `re\tools\randlog_compare.py`) |
| FtolLog | bool | 0 | 0 | every image of the VS2022 build (`vs\shared\ftol_compat.cpp`, its own `GetPrivateProfileStringA` of the file next to sh3.exe, at the first out-of-range conversion; StabSwitchValue's value rules; the VC7.1 build has no such code). 1 = every call site of an `(int)` or `(short)` cast whose value is outside the int range, NaN or infinite goes to `FtolLog.log` in the game folder: once per site with the value and the result, and the hits per site when the image unloads (a function that ends in the cast is logged at its caller). In the `/arch:SSE2` build (STAGE3_PLAN 3b) only the casts still done by the x87 helper are seen: a value on the x87 stack, such as `(int)floor(x)`, and libvorbis's; they keep VC7.1's results, which x64 will not give. The x87 build of commit b51d5a39 sees every such cast (the evidence run before the switch). Report by function: `vs\ftollog_report.py FtolLog.log` |
| StateDump | bool | 0 | 0 | sh3.exe (`Stability/StateDump.cpp`, its own `GetPrivateProfileStringA` at start, after the community-patch options; StabSwitchValue's value rules). 1 = `statedump_ini.txt` at start (the effective value of every key of this file, and the file's raw contents); and when a single-player game enters the 3D world (a save loaded, a new mission or patrol), StateDumpSeconds of game time on the fixed 0.01 s frame clock with the keys and mouse buttons ignored and the random generators re-seeded, then `statedump_<n>.txt` (units, environment, the player's boat, crew) in the game folder (comparison: `re\tools\statedump_compare.py`, [../modernization/WP8_STATEDUMP.md](../modernization/WP8_STATEDUMP.md)) |
| StateDumpSeconds | int, seconds 1..3600 | 60 | 60 | sh3.exe (`Stability/StateDump.cpp`, with StateDump): the length of the dump run in game seconds; 0 keeps the default, above 3600 gives 3600 |
| StateDumpPause | bool | 1 | 1 | sh3.exe (`Stability/StateDump.cpp`, with StateDump): 1 = the game is paused after the dump is written (`StopTime`, as the pause key), so that a save made then holds the dumped state (save comparison, `re\tools\savecmp.py`) |
| LoadTimeLog | bool | 0 | 0 | Kernel.dll (`Kernel/LoadTimes.cpp`, read when Kernel.dll loads; StabSwitchValue's value rules); sh3.exe and FileManager.dll report to it through Kernel's `Sh3LoadTimeApi`. 1 = `LoadTimes.log` in the game folder, rewritten at each start: per load (a mission or patrol start, an in-mission save, the museum, the game start; from its start to the end of the first frame after it) its phases, the files read (scene files, `.cfg`/`.mis`/`.upc` text, textures, file reads; by kind and extension, the 20 slowest in full) and every late-binding pass of the scene loader ([../stability/LOAD_TIMES.md](../stability/LOAD_TIMES.md)). Write-only: the game does the same with it |
| LateBindingCheck | bool | 0 | 0 | Kernel.dll (`Kernel/LoadTimes.cpp`; only with LoadTimeLog=1, where its findings go). 1 = every lookup of a full late-binding pass is made by the index of `[Stability] FixLateBindingIndex` and by the original search; a difference is written to `LoadTimes.log` and the original's result is used ([../stability/LOAD_TIMES.md](../stability/LOAD_TIMES.md)) |
| CommandLog | int, lines 0..2147483647 | 0 | 0 | sh3.exe (`Stability/StateDump.cpp`, with the other `[Debug]` keys at start; independent of StateDump). N > 0 = the commands the game is given, what the menu and camera handlers do with them, the messages to the pages and, for 90 frames after some view commands, the pages shown and what was drawn, to `CommandLog.log` in the game folder, at most N lines; above 2147483647: 2147483647 |

## 4. Default file (GWX settings)

The shipped file is [dist/communitypatches.ini](../../dist/communitypatches.ini): every key with a comment
(the unit test checks that it names every key and states exactly the built-in GWX defaults). The sketch
below is the original proposal, kept for reference only; the shipped file differs: it lists every key, adds
the extra and Fix keys, and keeps the game's version text with the suffix "+ Community Patches"
(`VersionLabel` empty, `VersionLabelSuffix`) instead of H.sie's "v 1.6B1".

    ; communitypatches.ini - community patches built into sh3.exe
    ; H.sie V16B1 (h.sie and helpers), Stiebler 4C (Stiebler), Tycho Sh3 Patch v3 (Tycho), GWX edits (GWX team).
    ; File missing = vanilla game. Key missing = the value below (GWX). See docs/community-patches/.
    [General]
    Enabled=1
    SkipActs=hsie.act
    ReloadOnMissionLoad=0

    [HSie]
    RealisticRepair=1
    RepairFactor=60.0
    WORangeInaccuracy=1
    WPRangeInaccuracy=1
    SnorkellingFix=0
    SnorkelSlowWind=10.0
    SnorkelStopWind=15.0
    PeriscopesFix=0
    PeriscopeBlurKnots=4.5
    PeriscopeLowerKnots=7.0
    HydrophoneFix=0
    FogWarning=1
    CrashDiveBluesFix=1
    ExternalTorpedoReload=1
    InternalTorpedoReload=1
    InternalReloadMinDepth=16.0
    Move1WOToBridge=1
    OxygenSupply=1
    O2RenewableFactor=2.0
    O2BottledFactor=2.5
    UTankerResupply=1
    BdUMessages=1
    WarNewsNoTCDrop=1
    RadarFix=1
    WolfpackMod=1
    WolfpackLessReports=1
    TorpedoFailure=0
    DudImpactPre1940=0.25
    DudImpactPre1942=0.10
    DudImpactLate=0.03
    DudMagneticPre1940=0.15
    DudMagneticPre1942=0.10
    DudMagneticLate=0.02
    DieselDamageFix=0
    DieselPdso=2e-4
    DieselPThreshold=1e-6
    DieselFactor0=1.0
    DieselFactor1=4.0
    DieselFactor2=8.0
    DieselExponent0=200.0
    DieselExponent1=20.0
    DieselExponent2=10.0
    NightVisionFix=0
    NightVisionFactor=0.5
    NightVisionInExe=0
    BadWeatherFix=0
    BadWeatherMaxFogPeriods=3.0
    BadWeatherMaxStormPeriods=5.0
    RandomFirstWeatherPeriod=1
    CollisionDamageFactor=8.0
    BatteryFullDrain=1
    PistolSwitchAllTubes=1
    VersionLabel=v 1.6B1

    [Stiebler]
    CAMShip=1
    SurrenderOption=1
    SmokeOnHorizon=1
    SilentRunningSink=0
    ShallowWaterAsdic=0
    ReduceShipSighted=1
    ChangePatrolGrid=1
    MinimumTC=1
    MinimumTCValue=128
    BdUMessageImprovement=1
    NullGridFix=1
    WeatherMeter=1
    AirTorpedoFido=0
    RadarOnTurms=0
    ShipSpeedWind=1
    FoggyStormsWeather=1
    FoggyStormsVariant=0
    FoggyStormsChangeHours=0
    FoggyStormsMinWind=3.0
    FoggyStormsPolarMinWind=7.5
    FoggyStormsRainFogHours=72
    FoggyStormsResetWind=3.0
    FoggyStormsRainFogChanges=2
    FoggyStormsCalmWindMax=3
    FoggyStormsRerollWindMax=15

    [Tycho]
    EquatorColor=0xbf1c1cff
    GreenwichColor=0x1c1cbfff
    LongLabelColor=0x1c1cbfff
    LongLabelPos=30.0
    LatLabelColor=0xbf1c1cff
    LatLabelSetup=9
    LatLabelPos=63.0
    MapRenderLimit=2048
    NavMapNeedlessElement=0
    ScopeReticleWidths=1,0,1,0,1,0,0
    SeaFoamMinWind=5.0
    MouseSlowdown=2.0
    ; the other Tycho keys stay at their vanilla values in GWX (see the schema)

    [Misc]
    ScreenshotFolder=Screenshots\
    LoadingPathDefault=59,999, 250,999, 550,999
    StopwatchActivationId=0x3F310005
    UserFolderName=KC

Note: keys that are omitted take the GWX default anyway; the file lists the switches so a player sees them.