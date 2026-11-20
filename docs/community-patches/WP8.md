# WP8: Stiebler 4C sim / sensor features (done)

Work package WP8 of [PLAN.md](PLAN.md) section 2. Credit: Stiebler (4C add-on; icons by SquareSteelBar).
Re-implemented from the documented logic in [INVENTORY.md](INVENTORY.md) ("Stiebler B" and
stiebler.air_torpedo_fido). For each feature the patch's cave was disassembled again from GWX's sh3.exe
(read only) and our C++ was compared with it instruction by instruction: the tests, the comparison
directions (signed / unsigned, `ja` / `jbe` / `jb`), the constants and the random-number calls. No patch code
is copied.

## Files
| file | content |
|---|---|
| `CommunityPatches/CPStieblerSim.h` | the CP form of the hook macros in WP8's own hosts and their entry points; the pure functions (`cp::stiebler`) |
| `CommunityPatches/CPStieblerSim.cpp` | the hook entry points (`cp::hooks`), including the ones CPHooks.h declares for WP8 (stubs before) |
| `CommunityPatches/CPStieblerSimCalc.cpp` | the pure computations (unit-tested alone) |
| `Mission/MisFight.cpp` | `CP_CAM_*` (UpdateAirStrikes, CreateAirStrike) |
| `Mission/MisUnitsConfig.cpp` | `CP_RADAR_TURMS` (GetUnitTexture) |
| `SH3/Pages/PageLayout.cpp` | `CP_WEATHER_METER` (Update47ce20) |
| `game/TerUtils.cpp` | `CP_ASDIC_HEIGHT` (CTerrainTiles::GetHeight) |
| `src/tests/CommunityPatches/test_cp_stiebler_sim.cpp` | unit tests (`run_tests.py` entry) |

Hosts: each one includes CPStieblerSim.h only under `#ifdef CP_ENABLED` and defines the vanilla macro forms
(nothing, `return`, or the argument itself) in `#else`. The block takes the place of padding comment lines
(MisFight.cpp, PageLayout.cpp, TerUtils.cpp) or is followed by `#line` (MisUnitsConfig.cpp). Every use is on
an existing line, so no `__LINE__` moves. objhash: the four host objects are identical to build/objbase.json.

Calls in other packages' files (the entry points in CPHooks.h): RadioReports.cpp (WP6) smoke format,
MisCmd.cpp (WP5) reduce ship sighted, SubCmd.cpp (WP5) speed guard, Game.cpp (WP7) `StieblerSimOnEnterGame`,
gameinfo.cpp (WP7) the three Fido hooks, scene.cpp (WP3) silent running / OnSceneLoad / SceneFrame.

State: `g_cps.stiebler` (zeroed at every LoadScene, as GWX does; WP3.md "Reset semantics"),
`g_cps.stieblerKeep` (CAM counter and pointer: kept), `CP_SHARED` for what GWX's plugins read
(smokeSpeechPending, asdicMinSurface, playerSpeedOrder, fidoSpeechPending; marked TEMPORARY), one TU flag
(radar image value, see below).

Each entry point tests its own option first; off = vanilla (nothing written, the vanilla value returned).
Where the patch ran a part with its switch off (CAM marker detection and the ClearSlots restore, the Fido
kind store, the reduce-ship-sighted key copy), we run nothing: with the GWX data the result is the same, and
off is then exactly vanilla.

## Features

### stiebler.smoke_on_horizon
- What: in CRadioReports::AddContact, for the format of the first visual report (string 810 "Ship spotted!
  ..."): with fog < 2, the sun above the horizon (`IsPeriscopeRaised`, the sun object's +0x94 >= 0) and at
  least `SmokeOnHorizonIntervalHours` since the last smoke report, the contact list is scanned for an enemy
  group contact (kind 0, not removed, ship / sub type, opposing side, size class >= 1). If one is found, the
  format becomes "Smoke on horizon, sir! Bearing %03d! %s range!" and the requested TC becomes 1. The scan's
  result is GWX SH3Sound's speech request (`CP_SHARED.smokeSpeechPending`). Reset at ClearSlots.
- Where: `cp::hooks::SmokeOnHorizonFormat` (call by WP6).
- Checked: cave 0x638100 / 0x638201: the 'S' test before the fog read, fog as a signed byte >= 2, the inline
  hour key (same as `HourKeyOf`), `sub 12; cmp; jl` signed, `last = 0` before the scan (a scan without a convoy
  leaves it 0), the text compare from index 1, `[mgr+8] = 1.0`. Unit tests: convoy rule (neutral / own side /
  size 0 / kind / removed / type), interval (11 h no, 12 h yes, month jump), text.
- Bug fix `FixLanguageIndependentText` (1): the report is recognised by its string id (0x32a), not by the
  English text, so it works with every language (the replacement text stays English: no menu string exists).
  0 = Stiebler's text test.
- Kept quirk: the hour key jumps at a month change, so the interval can end early then (shared helper).

### stiebler.reduce_ship_sighted
- What: MisCmd::CheckClosestContacts' `SetTimeCompr(mode, 1.0)`: mode 0x80 (no TC drop) while the hour key
  is within `ReduceShipSightedHours` of the last real drop; aircraft (category 3) always drop.
- Where: `cp::hooks::ReduceShipSightedMode` (call by WP5); pure `ReduceShipSightedModeOf`.
- Checked: cave 0x638901 (`sub 6; cmp; jg` signed; the aircraft branch copies the last computed key, stale,
  as the patch does). Unit test: drop at t0, none at t0+3 / t0+6, drop at t0+7, aircraft always.

### stiebler.cam_ship
- What: UpdateAirStrikes (strike size of a far target): a squadron whose aircraft range equals
  `CAMShipRangeMarkerKm` (232.55) is remembered (`&sq->m_nPlanes`) at the plane clamp; CreateAirStrike marks
  a created plane named "CAM..."; at every exit of CreateAirStrike, a CAM strike uses a free strike or, with
  none left, sets the counter to `CAMShipFreeStrikes` and takes the squadron's plane (count -1, >= 0).
  ClearSlots (`StieblerSimOnEnterGame`): counter = `CAMShipFreeStrikes`, the low byte of the remembered count
  = 1.
- Where: MisFight.cpp `CP_CAM_SQUADRON` (before `float r = sq->m_pDef->m_fRange * 1000`), `CP_CAM_CLAMP`
  (before the clamp), `CP_CAM_PLANE` (after the name test), `CP_CAM_RETURN` on the three early returns and
  `CP_CAM_STRIKE_END()` at the end (sh3.exe has one shared epilogue, 0x4bf4ba, which the patch hooks: all four
  exits pass it). UpdateAirStrikes is DIFF: reviewed by hand (both hooks sit in the `else` branch of the
  `nearestSub < 50000` test, as 0x4bfe45 / 0x4bfeea do).
- Checked: caves 0x638000 / 0x63802c / 0x638053 / 0x638077 / 0x6382a1. The range test is a float compare;
  the unit test proves that "232.55" parses to the patch's marker bits 0x43688ccd. Counter model tested
  (new game: first strike takes the plane; after ClearSlots five free strikes, then the plane).
- Note: the pointer into SimData stays valid: CSimData is created once with the CGameSim (scene.cpp ctor).

### stiebler.weather_meter
- What: in the half-second block of CPageLayout::Update47ce20 the value the five marks are chosen by becomes
  50 (deeper than 20 m), else by fog 3 / 2 / 1 / 0: 1, (wind > 8 ? 4 : 10), 25, 50 -> marks 4, 3 / 2, 1, 0.
  Fog and wind are H.sie's copies (`CP_SHARED.missionFog` / `windSpeed` from hsie.helper.weather_snapshot), as
  in the patch.
- Where: PageLayout.cpp `CP_WEATHER_METER(zoom)` before `int sel = -1;` -> `cp::hooks::WeatherMeterZoom`.
- Checked: cave 0x6390c0 (`fcomp 20; ja`, signed `jle 8`, the constants 0x63d359..). Unit test: INVENTORY's
  six cases through vanilla's mark rule (`LayoutMarkOf`), 20 m exactly.

### stiebler.radar_on_turms
- What: GetUnitTexture's player-settings lookup in the commander branch: on Type VII / IX a key "R?1?T"
  hides its radar (unless the name has '2' at [4]) and remembers it; "R?2?T" gets the remembered one.
- Where: MisUnitsConfig.cpp `CP_RADAR_TURMS(key, ...)` -> `cp::hooks::RadarOnTurms`; pure `RadarTurmsOf`.
- Checked: cave 0x639400. Unit test: node 1 / node 2 sequence, the '2' exception, Type II / XXI, other keys.
- Bug fix `FixRadarOnTurmsPointer` (1): the saved pointer starts as 0. 0 = Stiebler's image value, the bytes
  "NULL": until the first scene load (which clears it in GWX, WP3.md) or the first node-1 / node-2 query, a
  node-2 query gets the equipment name "NULL" (none). The patch would return the wild pointer 0x4c4c554e; we
  do not reproduce a wild pointer.

### stiebler.silent_running
- What: per-second dispatcher entry: in silent running (CGameInfo +0x1fea5c == 1) deeper than 100 m, the
  ordered depth `[gameInfo->m_281830] + 0x418` gets TC * 0.0025 (speed <= 1.8) or TC * 0.001 (<= 3.3) added,
  max 300; at the slowest band it is not shallower than the last crept value.
- Where: `cp::hooks::StieblerSilentRunning` (WP3 calls it first in the dispatcher); TC = `GetTimeCompr(0x12)`
  as the patch.
- Checked: cave 0x638750 (the chain g_pGame +0xd8 +0x83c, `jbe` 100, `ja` band loop, `ja` / `jb` tests).
  Unit test: both rates, no change at speed 5, the lock, the second band, the clamp, 1.8 in the slowest band.
- Differences: speeds above 999 use band 2 (the patch read past its table); a missing damage controller is
  skipped (the patch would fault).
- `StieblerSimSceneFrame` stays empty: no WP8 feature runs per frame in the patch.

### stiebler.shallow_water_asdic (exe part)
- What: CTerrainTiles::GetHeight's first corner sample h: band b = number of limits -150 / -100 / -50 that h
  is above; `CP_SHARED.asdicMinSurface` = 100 / 150 / 200 / 300 (GWX's SH3Sim copies it into new escorts'
  asdic). Bands and values from `AsdicDepthBands` / `AsdicMinSurface`.
- Where: TerUtils.cpp `CP_ASDIC_HEIGHT(h)` after `float h = s_heights[p[0]];`.
- Checked: cave 0x638850 (hooked load = p[0], `fcom; ja`). Unit test: -200, -150 (boundary = deeper band),
  -120, -60, -10, +500.
- Difference: above the last limit the band is 3 (300). The patch's loop ran on past its table for land
  higher than 100 m and produced garbage; no key (garbage cannot be restored).

### stiebler.ship_speed (exe guard)
- What: `CP_SHARED.playerSpeedOrder` = 1 around the player's own SetThrottle in CMD_Set_speed /
  CMD_Set_throttle (GWX's SH3Sim does not reduce that order for the wind). Runs with `[General] Enabled=1`
  (the patch had no switch; ShipSpeedWind is the DLL's).
- Where: `cp::hooks::PlayerSpeedOrder` (calls by WP5). Checked: cave 0x639150.

### stiebler.air_torpedo_fido
- What: from June 1943 an aircraft's attack (damage-report kind 2) turns the "Depth charges in the water!"
  report into "Incoming Torpedo!!", sets TC to 1 and GWX SH3Sound's speech request. While running, after
  each CheckContactsInRange: 10 game minutes later it has missed; before that, a 1/64 chance (second of two
  Random32 calls & 63 == 0) that it arrives, and it hits when (second Random32 & 15) * own speed (kn) >= 28:
  report 4995 and the hull loses 75 % of its full hit points (>= 0).
- Where: `cp::hooks::FidoDamageReportKind` / `FidoHullReportText` / `FidoAfterContactsInRange` (calls in
  gameinfo.cpp by WP7). Hull: g_pSim +0xc4 +0x2240 +0x24 +0x4c (+0xb4 full, +0xb8 remaining), as the cave;
  null-tolerant.
- Checked: caves 0x639200 / 0x639214 / 0x6392ba (16-bit date `imul ax`, `cmp ax, 54; jl`; `mul byte` hour *
  60 + minute; `jb` window; `jb 28.0`; `fmul 0.75; fsub; ja 0`). Same number of Random32 calls. Unit tests:
  dates, kinds, the window (also around midnight, both forms), hit rule, hull clamp.
- Bug fix `FixFidoMidnightWindow` (1): the window is `(minute - start) mod 1440 >= 10`. The patch's
  `(uint16)(minute - 10) >= start` wraps at midnight: a torpedo dropped after 23:50 misses as the clock passes
  midnight, one dropped 00:00-00:09 at its first check. 0 = the patch's test.
- State per scene (GWX's LoadScene loop), not per process as INVENTORY first said (WP3.md).

## Checks
- Without CP_ENABLED: objhash of MisFight, MisUnitsConfig, PageLayout, TerUtils = build/objbase.json
  (the CommunityPatches TUs compile to empty objects); build_cp.py step 1 = 9914dace...
- CP build (private out dir): see the report of the run (links, 0 unresolved, check_cp_compat.py).
- `src/tests/CommunityPatches/run_tests.py`: test_cp_stiebler_sim passes (with the other packages' tests).
