# Community patches: status, installation and test guide

Branch `SH3-Community-Patches`. What the community-patch `sh3.exe` does today, how to build and install it,
and how to check each feature in the game. The branch overview is in the [README](../../README.md). Plan and rules: [PLAN.md](PLAN.md); feature details and the
analysis of the original patches: [INVENTORY.md](INVENTORY.md); options: [communitypatches.ini.md](communitypatches.ini.md)
and the shipped [dist/communitypatches.ini](../../dist/communitypatches.ini); per-package notes:
[WP2](WP2.md) (Tycho, GWX literals), [WP3](WP3.md) (H.sie infrastructure), [WP4](WP4.md) (crew / career),
[WP5](WP5.md) (sensors / weapons / dive), [WP6](WP6.md) (radio / wolfpack), [WP7](WP7.md) (Stiebler
commands / UI), [WP8](WP8.md) (Stiebler sim / sensors).

Credit: H.sie (V16B1; with LGN1, Stiebler, Makman94, Rubini, SquareSteelBar, reaper7, FaderBerg, Sergbuto),
Stiebler (4C; icons by SquareSteelBar, ship-speed idea by Hitman, CAM ship by IABL), Tycho (Sh3 Patch v3),
the GWX team. Every feature is re-implemented in C++ from the documented behaviour; no patch code or bytes
are copied, and the work is not endorsed by the patches' authors.

**Not tested in the game yet.** Everything below is checked by unit tests (the computations, with the numbers
taken from the patches' disassembly), by build checks (layout, imports, the addresses the GWX plugins use) and
by code review against the patches; the in-game checklist in section 8 is for the first play test.

## 1. Summary
| | what | details |
|---|---|---|
| implemented in the exe | every exe-side feature of H.sie V16B1, Stiebler 4C, Tycho v3 and the GWX exe edits | sections 2, 3 |
| DLL-side (for now through GWX's patched plugins) | 13 features | section 4 |
| not done | Stiebler's two commands, `ReloadOnMissionLoad`, the native DLL-side forms | section 5 |

Missing `communitypatches.ini` or `[General] Enabled=0` = vanilla 1.4b. The shipped file = GWX's settings,
with the bugs found in the patches fixed (`Fix...` keys, section 6).

## 2. Implemented: H.sie V16B1 (exe side)
| feature | keys | package |
|---|---|---|
| realistic repair times | RealisticRepair, RepairFactor | WP4 |
| oxygen supply (renewable / bottled air, activity feed) | OxygenSupply, O2RenewableFactor, O2BottledFactor | WP4 |
| move the 1WO to the bridge on surfacing | Move1WOToBridge | WP4 |
| U-tanker resupply (the torpedo part needs GWX's SH3Sim) | UTankerResupply, UTankerMinDays, UTankerFuelFraction, UTankerMaxTorpedoes, FixUTankerDockText | WP4 |
| main-menu version text | VersionLabel, VersionLabelSuffix | WP4 |
| WO / WP range inaccuracy | WORangeInaccuracy, WPRangeInaccuracy, FixWOKmRounding | WP5 |
| radar bug fix | RadarFix | WP5 |
| hydrophone fix | HydrophoneFix | WP5 |
| torpedo failures (duds) | TorpedoFailure, Dud* | WP5 |
| torpedo pistol switch for all tubes | PistolSwitchAllTubes | WP5 |
| war news without TC drop | WarNewsNoTCDrop | WP5 |
| crash dive fix | CrashDiveBluesFix | WP5 |
| fog warning | FogWarning, FogWarningMaxTC | WP5 |
| periscopes (lowering; vibration as an exe camera effect) | PeriscopesFix, PeriscopeBlurKnots, PeriscopeLowerKnots | WP5 (+ WP3 scene effect) |
| snorkelling | SnorkellingFix, SnorkelSlowWind, SnorkelStopWind, SnorkelDelaySeconds | WP5 |
| diesel damage | DieselDamageFix, Diesel* | WP5 |
| external / internal torpedo reload (exe halves: speed cap, dive lockout, messages) | ExternalTorpedoReload, ExtReloadSpeedCap, InternalTorpedoReload, InternalReloadMinDepth, FixReloadLockoutIndex | WP5 |
| night vision (exe form, for the Steam EnvSim) | NightVisionFix, NightVisionFactor, NightVisionInExe | WP5 + WP3 |
| BdU messages | BdUMessages, BdUHullMessageId, FixBdUHullMessage | WP6 |
| wolfpack (exe part) and fewer homing reports | WolfpackMod, WolfpackLessReports, FixWolfpackDuplicateMarkers, FixWolfpackForcedLaunch, FixWolfpackFirstReportAbort | WP6 (+ WP3 markers) |
| infrastructure: weather snapshot, per-second dispatcher, scene reset, helpers, state in crew record 1 (GWX saves stay compatible) | - | WP3 |
| hsie.act's ini loader | replaced by communitypatches.ini; hsie.act skipped (`SkipActs`) | WP1 |
| "4GB patch" (large address aware) | build flag (`build_cp.py --no-laa` drops it) | WP0 |

## 3. Implemented: Stiebler 4C, Tycho v3, GWX (exe side)
| feature | keys | package |
|---|---|---|
| change patrol grid (Shift+M, GWX's RO button 0x3F290006) | ChangePatrolGrid, ChangePatrolGridMaxDepth / MinFuel / DenyChance / ReplyHours, FixPatrolGridReplyTiming, FixPatrolGridDialogTitle, FixPatrolGridTableTypo, FixPatrolGridOncePerPatrol (no effect), FixHotKeysInTextEntry | WP7 |
| minimum time compression (Shift+N) | MinimumTC, MinimumTCValue, FixMinimumTCGate | WP7 |
| surrender / abandon the boat | SurrenderOption, SurrenderScuttleMinutes, FixSurrenderTimer, FixSurrenderCrewTest, FixLanguageIndependentText | WP7 (hooks in WP4/5/6 files) |
| null grid fix | NullGridFix, FixNullGridPatrolData | WP7 |
| helpers: OK dialog, BdU radio message, per-mission reset | - | WP7 |
| BdU message improvement | BdUMessageImprovement | WP6 |
| smoke on horizon (exe part) | SmokeOnHorizon, SmokeOnHorizonIntervalHours | WP8 |
| reduce "ship sighted" | ReduceShipSighted, ReduceShipSightedHours | WP8 |
| CAM ship | CAMShip, CAMShipFreeStrikes, CAMShipRangeMarkerKm | WP8 |
| weather meter | WeatherMeter | WP8 |
| radar on turms | RadarOnTurms, FixRadarOnTurmsPointer | WP8 |
| silent running sink | SilentRunningSink | WP8 |
| shallow-water asdic (exe part: the sea depth band) | ShallowWaterAsdic, AsdicDepthBands, AsdicMinSurface | WP8 |
| ship speed guard for the player's own orders | (with ShipSpeedWind's plugin) | WP8 |
| air torpedo "Fido" (exe part) | AirTorpedoFido, FixFidoMidnightWindow | WP8 |
| Tycho: every map colour / size / decimals group, render limit 2048, needless element, scope reticle, sea foam, upgrade-page string | the [Tycho] keys | WP2 |
| Tycho: mouse sensitivity | MouseSlowdown | WP7 |
| GWX: screenshot folder, loading-map path, sea foam 5 m/s | ScreenshotFolder, LoadingPathDefault, SeaFoamMinWind | WP2 |
| GWX: periscope stopwatch activation area | StopwatchActivationId | WP7 |

## 4. DLL-side (TEMPORARY: work through GWX's patched plugins)
These live in the `.act` plugins / FileManager.dll. With GWX's plugins they behave as in GWX: the exe keeps
every address the plugins use and provides H.sie's data block at 0x63c000 (`GwxCompat`, `CP_SHARED`; all such
code is marked `TEMPORARY (GWX-DLL compatibility)`). With the Steam plugins they are absent. Where the table
says "always on" or "no effect", GWX's plugin ignores the key: such keys only take effect once our own rebuilt
plugins implement the features (WP9, PLAN.md section 3).

| feature | plugin | with GWX's plugin | key |
|---|---|---|---|
| collision damage factor | SH3Collisions.act | factor from the block (8 in GWX), needs the kept call 0x4d741f at the original's stack depth, and sObject::Action at ....e7e0 (original Kernel, or ours with its TEMPORARY filler) | CollisionDamageFactor |
| night vision (EnvSim form) | EnvSim.act | switch 20 + factor from the block (with NightVisionInExe=0) | NightVisionFix, NightVisionFactor |
| bad weather fix | EnvSim.act | **not available** (GWX's EnvSim lacks it) | BadWeatherFix, BadWeatherMax* |
| random first weather period | EnvSim.act | always on | RandomFirstWeatherPeriod |
| Stiebler's weather (no foggy storms) | EnvSim.act | always on | FoggyStormsWeather |
| internal / external torpedo reload (DLL halves) | SH3Sim.act | block switches 8 / 9, reload depth; states through CP_SHARED | (the exe keys) |
| wolfpack sensor | SH3Sim.act | always on | (WolfpackMod data) |
| battery minimum drain | SH3Sim.act | always on | BatteryFullDrain, BatteryMinDrainW |
| ship speed by wind | SH3Sim.act | always on (the exe guards the player's orders) | ShipSpeedWind |
| shallow-water asdic (applying MinSurface) | SH3Sim.act | reads CP_SHARED.asdicMinSurface | ShallowWaterAsdic |
| U-tanker torpedoes | (reads SH3Sim's torpedo array) | via CP_SHARED.sh3simBase; 0 with the Steam SH3Sim = no torpedoes | UTankerMaxTorpedoes |
| smoke / Fido speech | SH3Sound.act | speech requests through CP_SHARED | SmokeOnHorizon, AirTorpedoFido |
| user folder name, ini NewSection fix | FileManager.dll | "KC" and the fix built into GWX's DLL; the keys have no effect | UserFolderName, IniNewSectionFix |

Periscope vibration is not DLL-side any more: the exe draws the effect itself (GWX's CameraBehavior shows the
same effect as well).

## 5. Not done, and why
- **Stiebler's two commands** (`CMD_Request_New_grid` and the minimum-TC command, PLAN.md WP7): not added.
  A new ECommand entry renumbers every later command (many TUs change) and grows SH3Commands.cpp's command
  tables (`.data` / `.bss`), which the layout-keeping build forbids. The hot keys (Shift+M / Shift+N) and
  GWX's radio-operator button work as in GWX, so nothing in GWX's data needs the commands. A later
  layout-neutral way: an extra command name known to GetCommandID, dispatched above CMD_COUNT in a CP TU.
- **`[General] ReloadOnMissionLoad`**: reserved, not implemented (options are read once at start-up).
- **Native DLL-side features** (section 4): need our own plugins built from source (WP9). FileManager.dll and
  SH3Sound.act already link from source; SH3Sim, EnvSim and SH3Collisions need DIFF functions matched or a
  hybrid link first.
- (Not a feature: the ini proposals `SurrenderScuttleHullHP` / `SurrenderUseRadioContactCommand` of the
  analysis were not adopted; the hull value 2.0 and the radio-contact trigger are fixed as in the patch.)

## 6. Fix keys (patch bugs; 1 = fixed, the default; 0 = the patch's behaviour; vanilla 0)
| section | key | default | fixes |
|---|---|---|---|
| HSie | FixWOKmRounding | 1 | km ranges are rounded in metres, then converted (H.sie: to 0) |
| HSie | FixReloadLockoutIndex | 1 | the dive lockout tests the current command slot |
| HSie | FixWolfpackDuplicateMarkers | 1 | marker units registered once |
| HSie | FixBdUHullMessage | 1 | the damaged-hull answer falls back to 4837 when 4834 is empty |
| HSie | FixUTankerDockText | 1 | the dock is recognised by the base name, not by English / German text |
| HSie | FixWolfpackForcedLaunch | 1 | the pack attacks after 50 homing reports at the latest |
| HSie | FixWolfpackFirstReportAbort | 1 | no abort penalty on an episode's first report |
| Stiebler | FixPatrolGridReplyTiming | 1 | the grid answer comes at or after the reply hour |
| Stiebler | FixPatrolGridOncePerPatrol | 1 | no effect at present (GWX's scene load clears the request) |
| Stiebler | FixPatrolGridDialogTitle | 1 | proper titles for the grid dialogs |
| Stiebler | FixMinimumTCGate | 1 | minimum TC enforced by MinimumTC (not ReduceShipSighted) |
| Stiebler | FixRadarOnTurmsPointer | 1 | the saved radar pointer starts empty |
| Stiebler | FixSurrenderCrewTest | 1 | only living crew can be saved: men lost before the surrender are left out of the survivor draw |
| Stiebler | FixHotKeysInTextEntry | 1 | Shift+M / Shift+N ignored while typing |
| Stiebler | FixLanguageIndependentText | 1 | messages recognised by id, not by English text |
| Stiebler | FixPatrolGridTableTypo | 1 | "CF98" instead of "Cf98" |
| Stiebler | FixNullGridPatrolData | 1 | the null grid uses the game year and the current flotilla |
| Stiebler | FixSurrenderTimer | 1 | the scuttle countdown counts elapsed game time (works after 23:49) |
| Stiebler | FixFidoMidnightWindow | 1 | the Fido 10-minute window works across midnight |

## 7. Build and install
Build ([BUILDING.md, "Community-patch build"](../BUILDING.md#community-patch-build-branch-sh3-community-patches):
the 2003 toolchain, the build environment and your own game icon):

    python re\tools\build_cp.py OUT --icon sh3.ico --jobs 2
    python re\tools\check_cp_compat.py OUT --gwx <your GWX game folder>

build_cp.py first rebuilds the byte-identical `sh3.exe` (SHA-256 9914dace...) as the layout reference, then
`OUT\sh3.exe` with the patches; `OUT\communitypatches.ini` is a copy of the shipped file.
`--no-gwx-compat` builds without the GWX compatibility block (then GWX's patched plugins must not be used);
`--no-laa` without the large-address-aware flag.

Install, **into a copy** of a GWX installation (never into your only install; keep GWX's own sh3.exe):
1. Copy the whole GWX game folder to a new folder.
2. Replace `sh3.exe` in the copy with `OUT\sh3.exe`.
3. Put `communitypatches.ini` (from `OUT\` or `dist\`) next to it.
4. Keep GWX's plugins (SH3Sim.act, EnvSim.act, CameraBehavior.act, SH3Collisions.act, SH3Sound.act,
   FileManager.dll). `hsie.act` may stay: it is skipped (`SkipActs=hsie.act`).
5. GWX's data files supply the menu strings, menu items, sounds and units the features use (PLAN.md R5);
   on a plain Steam install several messages would be empty (the features do not crash, they say nothing).

Supported combinations:
| communitypatches.ini | plugins | result |
|---|---|---|
| missing, or `Enabled=0` | Steam 1.4b | vanilla 1.4b |
| present (GWX values) | GWX's | GWX, with the patch bugs fixed |
| present | Steam 1.4b | the exe-side features only; the DLL-side ones are absent (set NightVisionInExe=1 for night vision); safe |
| missing | GWX's | not a vanilla setup: GWX's plugins keep their own unswitched changes |

GWX careers and saves stay compatible: H.sie's state is kept in crew record 1 as before; Stiebler's grid
request / minimum-TC toggle reset on every scene load, as in GWX.

## 8. In-game test checklist
Start with the shipped ini (GWX values) in the GWX copy. Set `LogFile=cp.log` in `[General]` to see parse
warnings. To test a feature switched off (or on), change one key and restart the game (options are read
at start-up only). Each item below is one check; tick it when the game shows what it describes.

General
- [ ] The main menu shows the game's version text followed by "+ Community Patches".
- [ ] Rename `communitypatches.ini` away: the game behaves as vanilla (no version suffix, no Shift+M answer).
- [ ] A GWX career and a save made with GWX's own exe load and play on.

H.sie
- [ ] Repair: damage something; the damage control page shows whole hours, about 60 times the vanilla time.
- [ ] Ranges: the watch officer's ranges are rounded (e.g. 1200, 4500); radio-contact ranges in km are not 0.
- [ ] TDC: auto-targeting ranges are rounded the same way.
- [ ] Oxygen: stay submerged for hours: "Oxygen: NN Percent" falling from 21, then "Using oxygen supply"
      (TC drops); surfacing restores 21 percent.
- [ ] 1WO: empty the bridge watch officer post, surface: an officer from the quarters takes it.
- [ ] U-tanker: end a patrol within 25 km of a "U-..." tanker base: "Dock at: U-..."; Continue mission adds
      fuel and stores (and torpedoes with GWX's SH3Sim); a second docking within 14 days is refused.
- [ ] BdU: send patrol reports after sinking ships / with a damaged hull / low fuel: different BdU answers.
- [ ] Wolfpack (Aug 1940 - Sep 1943): shadow a convoy, send contact reports hourly: BdU asks for homing
      reports, at night other U-boats appear ahead of the convoy.
- [ ] War news no longer drops time compression.
- [ ] Pistol switch: select several tubes, switch impact / magnetic: every selected tube changes.
- [ ] Fog warning: fog begins or lifts at high TC: the watch officer reports it and TC drops to 16.
- [ ] Crash dive: after a crash dive the boat levels out normally.
- [ ] External reload: transfer torpedoes from external storage: speed is limited to 1/4; order a dive: the
      alarm and the "We must wait ... minutes to dive" message; bad weather stops the transfer.
- [ ] Internal reload in a storm at shallow depth: "paused" message; deeper than 16 m: "continues".
- [ ] Radar: in waves at shallow depth the radar station stays manned.
- [ ] Off by default in GWX (set to 1 to test): SnorkellingFix (telegraph capped while snorkelling in wind),
      PeriscopesFix (blur above 4.5 kn, periscopes lowered above 7 kn), HydrophoneFix (deaf near the surface and
      with diesels), TorpedoFailure (duds, more when set too shallow for the sea; DudShowMessage=1 shows each),
      DieselDamageFix (flank on the surface can damage a diesel), NightVisionFix (shorter visibility at night).
- [ ] Collision: ram a ship: much more damage to your boat (GWX's SH3Collisions; CollisionDamageFactor).

Stiebler
- [ ] Shift+M (surfaced, after 24 h in the grid, fuel above half): acknowledgement, about 2 game hours later
      a BdU radio message and dialog with a new grid or a denial; a second request in the same mission is
      refused; deeper than 10 m nothing happens; typing in a text field does not trigger it.
- [ ] GWX's radio operator "Request new patrol orders" button does the same.
- [ ] Shift+N: "Minimum Time Compression switched ON (min. 128)"; TC no longer stays below 128; Shift+N again
      switches it off.
- [ ] Surrender: radio operator "Abandon", then "Send patrol report": torpedo line "Abandoning U-boat", the
      scuttling dialog; 10 game minutes later the boat is lost (also when started after 23:50); the final page
      reads "Abandoning U-boat", "Saved by U-boat" or "Saved by Allies", the crew line has survivors, 0 wounded,
      the rest dead; men lost earlier in the patrol are never among the survivors (FixSurrenderCrewTest); the next
      mission's final page is normal.
- [ ] Null grid: after a flotilla / base transfer the next patrol has a real grid, not "NULL".
- [ ] Smoke on horizon: by day in clear weather, near a convoy: "Smoke on horizon, sir!" (with GWX's speech),
      TC 1; not again within 12 hours.
- [ ] Reduce ship sighted: after one contact warning drops TC, further ship warnings within 6 h do not;
      aircraft always do.
- [ ] Weather meter: the HUD meter shows the fog level (GWX labels); deeper than 20 m the first mark.
- [ ] CAM ship (GWX's CAMHurricane): a CAM fighter attacks once, then the plane is gone until a reload, after
      which five strikes are free.
- [ ] Off in GWX (set to 1 to test): SilentRunningSink (slow silent running below 100 m creeps deeper),
      ShallowWaterAsdic (escorts find you less in shallow water; needs GWX's SH3Sim), AirTorpedoFido (from June
      1943 "Incoming Torpedo!!", a hit removes 75 % of the hull), RadarOnTurms (needs turm models with a radar
      node).

Tycho / GWX
- [ ] Navigation map: red equator, blue Greenwich line, coloured longitude / latitude numbers moved inwards;
      no header strip element; map tools as vanilla.
- [ ] Periscope / UZO: GWX's reduced reticle (left vertical, top horizontal and degree marks hidden).
- [ ] Sea foam from 5 m/s wind; mouse look half as fast; F11 screenshots in `Screenshots\`; the loading-screen
      map shows no default route; GWX's periscope stopwatch dial toggles when its activation area is clicked.

## 9. Known limitations
- Not play-tested yet (section 8). Unit tests, layout / import / address checks and code review only.
- The DLL-side features follow GWX's plugins, whatever their keys say (section 4); with the Steam plugins they
  are absent. The GWX compatibility layer is temporary.
- Options are read once at start-up.
- Stiebler's per-mission state (grid request, minimum-TC toggle, Fido, radar pointer) resets on every scene /
  save load, as in GWX; `FixPatrolGridOncePerPatrol` therefore has no effect.
- The Stiebler commands are not in the command list (section 5): only the hot keys and GWX's buttons.
- Most messages need GWX's menu strings (H.sie 4814-4894, Stiebler 2919-2925 and 4995-4998, GWX's 566 / 2905 /
  4809 / 4810 wording) and GWX's menu items; without them a message is empty.
- stiebler.cam_ship hooks a function that is not byte-matched yet (CMisUnitsConfig::UpdateAirStrikes, DIFF);
  reviewed by hand.
- No exports: future native plugins will need a layout-neutral way to find the options (PLAN.md section 1).
- **With the from-source Kernel.dll (free layout, docs/dll-rebuild/QUESTIONS.md Q4) the H.sie collision-damage
  fix (hsie.collision_damage) silently stops working with GWX's SH3Collisions**: GWX's hook also checks a
  return address inside the original Kernel's `sObject::Action` (0x1000e8a0). Use the original Kernel.dll
  while relying on that fix; it must be re-verified once our own SH3Collisions is native (PLAN.md, native-DLL
  plan). **Resolved 2026-11-21 by a TEMPORARY (GWX-DLL compatibility) layout device**: our Kernel.dll
  (build_kernel.py, default; `--no-gwx-collision` turns it off) puts sObject::Action at ....e7e0 again with a
  small filler. The exe now enters SH3ColManager::Action at the original's stack depth
  (CPGwxSceneAction.cpp). Before that fix, the tested slot of our CP exe was a different, stale one, even with
  the original Kernel. Use `kernel_msaa2` with `cp_mod_msaa2` or later
  (docs/dll-rebuild/KERNEL_ASSESSMENT.md section 12; the in-game check is in KERNEL_TEST.md section 7). Both
  devices go when our own SH3Collisions applies `CollisionDamageFactor` in ColisionableObject::HitDamage.
