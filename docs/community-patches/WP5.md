# WP5: H.sie sensors, weapons and dive features (done)

Work package WP5 of [PLAN.md](PLAN.md) section 2: H.sie V16B1's features in the TDC, the crew AI, the
sensors, the command handlers and the per-second dispatcher, plus the exe forms of night vision and periscope
vibration, and the hook calls WP5's files host for other packages. Credit: H.sie (V16B1, with the people he
credits; night vision with Makman94 and Rubini). Re-implemented from the documented logic in
[INVENTORY.md](INVENTORY.md); no patch code is copied.

## Files
| file | content |
|---|---|
| `CommunityPatches/CPHsieSensors.h` | the CP form of the host macros, the host entry points, the pure functions (`cp::hsie`) |
| `CommunityPatches/CPHsieSensors.cpp` | the dispatcher entries (diesel, hydrophone, crash dive, fog, periscopes, snorkel), night factor, periscope vibration, the host hooks |
| `CommunityPatches/CPHsieReload.cpp` | the dispatcher entries of the internal / external torpedo reload |
| `CommunityPatches/CPHsieSensorsCalc.cpp` | the pure computations (unit-tested alone with CPHsieCoreCalc.cpp) |
| `src/tests/CommunityPatches/test_cp_hsie_sensors.cpp` | unit tests (`run_tests.py` entry) |
| hosts | Mission/MisTDC.cpp, MisUnits.cpp, CrewAI.cpp, CampaignRadioMessages.cpp; sh3commands/SH3Commands.cpp, InOutCmd/SubCmd.cpp, InOutCmd/MisCmd.cpp; Sensors/Sensors.cpp |

Every host includes CPHsieSensors.h only under `#ifdef CP_ENABLED`; its `#else` branch defines the vanilla
form (exactly the vanilla tokens or nothing), and `#line` restores the numbering (the block replaces one
blank / comment line). Without CP_ENABLED all eight objects are identical to build/objbase.json.

## How it was checked (all features)
- The caves were disassembled again from GWX's sh3.exe (read-only, capstone) and compared instruction by
  instruction with INVENTORY's pseudocode: 0x635073 (diesel), 0x635212 (hydrophone), 0x6353ad / 0x63541b
  (reloads), 0x6355e5 (crash dive), 0x63561c (fog), 0x635696 (periscopes), 0x63572c (snorkel), 0x633492
  (lockout), 0x63404a / 0x6340ac / 0x634149 (torpedo failure), 0x63326b / 0x6332aa (radar), 0x633529 /
  0x63353d / 0x633575 (hydrophone hooks), 0x633fcc / 0x634029 (pistol). Comparison directions (`fcompi` +
  `jb`/`jae`/`ja`), the bit compares, argument orders of the stdcall helpers, the message ids and the
  constants were read from the code; INVENTORY's descriptions were confirmed.
- Unit tests of every pure function with the analysis' numbers (test_cp_hsie_sensors.cpp).
- objhash of the eight hosts without CP_ENABLED: identical; CP compile of every touched TU.

## Features

### hsie.wo_range_inaccuracy (MisCmd::ReportContact)
- What: the short contact reports print the range rounded to the range_round steps.
- Where: `CP_MISCMD_REPORT_RANGE` on the sprintf argument -> `cp::hooks::WatchOfficerRange` -> pure
  `WatchOfficerRangeOf`. Key `WORangeInaccuracy`.
- Bug fix `FixWOKmRounding` (default 1): the radio-contact report (`inKm`) prints km; H.sie rounds the km
  number with the metre steps, i.e. to 0. Fixed: rounded in metres, then converted. 0 = H.sie's behaviour.
- Checked: tests (12 -> 1200, 43 -> 4500, 131 -> 14000; km 45 -> 0 unfixed, 4.5 fixed).

### hsie.wp_range_inaccuracy (CTDC::Observe)
- `m_fObsRange = CP_TDC_OBS_RANGE(...)` -> `TdcObservedRange` (RangeRoundOf). Key `WPRangeInaccuracy`.

### hsie.radar_fix (CWeaponStations::Aim)
- What: the first Aim of a scene switches the station off once (`g_cps.hsie.radarInitDone`); on the off
  path the manned flag is cleared only at or below the class depth {12, 13, 13.6, 16} m.
- Where: `!CP_CREWAI_MANNED(w)` in the test, `CP_CREWAI_UNMAN(w)` on the off path. Key `RadarFix`.
- Difference: the patch stores a dword 0 at the bool +0x4c (also clearing bytes +0x4d..+0x4f, which our
  headers do not name); only the bool is cleared here.
- Checked: tests (VII: 10 m kept, 13 / 14 m cleared).

### hsie.hydrophone_fix
- What: deaf at or above the class depth {7.7, 9, 9.5, 8.5} m or with the diesels turning (g_547080 and
  |telegraph| > 0.01); 10 quiet seconds to recover. While deaf the hydrophone station's sensor index starts
  inactive in UpdateSensorStates and CSpeedTask's follow orders (0x125 / 0x126) are cancelled.
- Where: IsGunManned records m_nGun (`CP_MISUNITS_HYDRO_SENSOR`, always, as the patch), UpdateSensorStates
  `CP_SENSORS_ACTIVE(i)`, CSpeedTask::Update `CP_CREWAI_SPEEDTASK`, dispatcher `HsieHydrophone`. Key `HydrophoneFix`.
- Checked: test of the step function (count / deaf sequence, the diesel dead band, the class depth).

### hsie.war_news (CRadioMessageList::Update)
- `CP_WARNEWS_TC_STOP()` replaces the two copies of the shared tail's SetTimeCompr(1, 1.0f) (the patch's
  hook is that tail; our source has an own copy of it, item 97.3). The repeating-message path (an own call
  at another address) is not hooked, as in the patch. Key `WarNewsNoTCDrop`.

### hsie.external_torpedo_reload (exe part)
- State machine (dispatcher `HsieExternalReload`, pure `ExtReloadStepOf`): states / messages 4819-4824 /
  cap `ExtReloadSpeedCap` / wait (Random32 & 0x1ff) + 270 s counted down by the effective TC with x87
  rounding. State and SH3Sim's event are in `CP_SHARED` (TEMPORARY, GWX's SH3Sim reads / writes them); the
  event is cleared every second. With the Steam SH3Sim the event stays 0: nothing happens.
- Lockout (SH3Commands::Action, `CP_RELOAD_LOCKOUT` on the handler list of command i -> `DiveCommandBlocked`,
  pure `DiveLockoutOf`): commands 0xa2/0xa4/0xa6/0xa7/0xad (low byte) are dropped while reloading / waiting;
  a crash dive while reloading raises the alarm; while waiting message 4823.
- Bug fix `FixReloadLockoutIndex` (default 1): the patch tests the queue's first command for every queued
  command. 0 = that behaviour.
- Checked: tests of every transition, 270 s at TC 8 in 34 steps, rounding halves to even, the lockout.

### hsie.internal_torpedo_reload (messages)
- Dispatcher `HsieInternalReloadMessages`: CP_SHARED.intReloadState (written by GWX's SH3Sim) -> now,
  cleared; 4827 on a change to 2, 4826 on 2 -> 1 (low bytes). Test over all pairs. Key `InternalTorpedoReload`
  (the depth `InternalReloadMinDepth` is SH3Sim's).

### hsie.crashdive_blues
- Dispatcher `HsieCrashDiveBlues`: Submarine +0x440 from 1 to 0 -> +0x438 = 0.5. Key `CrashDiveBluesFix`.

### hsie.fog_warning
- Dispatcher `HsieFogWarning`: a change into / out of fog code 3 (CP_SHARED.missionFog, from the weather
  snapshot) reported by station 5 (4818 / 4814) while depth - 2 < the class depth; TC above
  `FogWarningMaxTC` is cut to it; the previous code is updated also when deep. Key `FogWarning`.

### hsie.periscopes and hsie.periscope_vibration
- Dispatcher `HsiePeriscopes`: at periscope depth (depth + 4 >= table) the vibration flag from
  `PeriscopeBlurKnots`, both periscopes lowered (SubPeriscope +0xb4 = 0) from `PeriscopeLowerKnots`; the
  flag is `CP_SHARED.periscopeVibration` (TEMPORARY: GWX's CameraBehavior reads it). The boat is reached as
  the patch does (g_pSubWeapon +4 -> +4); the attack periscope is null-checked here (the patch did not).
- Exe form of the vibration: `PeriscopeVibrationActive()` -> WP3's ScenePostEffect forces the drops effect
  above water. With GWX's CameraBehavior loaded the DLL also restarts the effect (the same picture). Open, as
  in INVENTORY: the patch does not restrict the effect to the periscope views; neither does the exe form.
- Key `PeriscopesFix`.

### hsie.snorkelling
- Dispatcher `HsieSnorkelling`: diesels while deeper than 10 m; after `SnorkelDelaySeconds` the telegraph
  is capped to 0.45 / 0.25 / 0 by the wind (`SnorkelSlowWind` / `SnorkelStopWind`). Key `SnorkellingFix`.

### hsie.diesel_damage
- Dispatcher `HsieDieselDamage`: as INVENTORY (flank acknowledgement 4894, no roll in the second after a TC
  change, not astern, p = tel^exp * factor * pdso per game second, 1 - (1 - p)^TC, the engine choice with the
  50/50 roll only on a tie, damage 0.01-0.59 / 0.3-1.0, TC to 1, warning 4893); the same RandomFloat calls
  in the same order. Key `DieselDamageFix` and the model keys.
- Checked: tests (p(1.0) = 2e-4, 0.9^200 below the threshold, TC 8, every engine-choice rule, the clamp).

### hsie.torpedo_failure (SubCmd::AimTorpedo, AimGun before cleanup C5)
- `CP_SUBCMD_AIMTORPEDO` at AimTorpedo's entry: the depth setting (the `depth` parameter; `target` before cleanup C5) becomes 25 m
  for a dud; probability by pistol (the selected torpedo's +0xe8 -> +0x24 bit), date (day 525 / 1245) and
  depth vs wind/4 .. 0.4 wind; `RandomChance`. `DudShowMessage` posts 2320. Key `TorpedoFailure` + rates.
- Checked: tests with INVENTORY's numbers (wind 10: 2 m -> 0.98, 3 m -> blend, 5 m -> the rate).

### hsie.pistol_switch_all_tubes (SubCmd::ExecuteCmd)
- `CP_SUBCMD_SET_PISTOL(tdc, v)`: `PistolAllSelectedTubes` sets the pistol of tubes 0..5 in the selection
  mask, then vanilla's SetTorpedoFlag runs as before (it sets the first selected tube again; the patch's
  return value false was ignored by the caller). Tubes beyond the tube system's count are skipped (the
  patch assumed 6). Key `PistolSwitchAllTubes`. Tested on a fake tube set.

### hsie.night_vision (exe form)
- `NightFogFactor()` = `NightFactorOf(g_sunDirection[1], NightVisionFactor, 0, -0.2588)` when
  `NightVisionFix=1` and `NightVisionInExe=1`, else 1. Consumers: WP3's scene fog (DrawMuseum, above water)
  and CSensorsCtl::Action's fog term (`CP_SENSORS_NIGHT_FOG` on +0x7ac).
- Decision (coordinator): with `NightVisionInExe=0` (default) GWX's EnvSim applies it (GwxCompat::Fill
  sets switch 20 only then), so it is never applied twice; `NightVisionInExe=1` is for the Steam EnvSim.

## Hooks hosted for other packages
- WP3 `MarkerUnitCandidate(i, unit, unit->m_dX, unit->m_dZ)`: UpdateUnits' first unit loop after
  `DistanceToPlayer(unit)` (the patch's call site, return address 0x4bb902).
- WP7 `SurrenderArm()`: MisCmd::ExecuteCmd, case CMD_Report_nearest_radio_contact, after ReportContact.
- WP8 `ReduceShipSightedMode(i)`: the mode argument of CheckClosestContacts' SetTimeCompr.
- WP8 `PlayerSpeedOrder(true/false)`: around SetThrottle in CMD_Set_speed / CMD_Set_throttle
  (`CP_SUBCMD_SPEED_ORDER`, false after the call through `PlayerSpeedOrderEnd`).
