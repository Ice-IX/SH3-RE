# Community patches in GWX's sh3.exe: feature inventory

Every feature, fix and option of **H.sie's V16B1 hardcode fixes**, **Stiebler's 4C add-on** and **Tycho's Sh3
Patch v3**, plus the edits **GWX** made beyond them, as found in GWX's sh3.exe and its patched plugins. This is
the working document for re-implementing them in our reconstructed source (branch SH3-Community-Patches,
options from [communitypatches.ini](communitypatches.ini.md), work order in [PLAN.md](PLAN.md), questions for
the user in PLAN.md section 6).

Credits: H.sie (with LGN1's oxygen and wolfpack ideas, Stiebler's options selector and co-work on several
fixes, Makman94 and Rubini on night vision, SquareSteelBar, reaper7, FaderBerg, Sergbuto), Stiebler (icons
by SquareSteelBar; the ship-speed idea is Hitman's; the CAM ship is IABL's), Tycho, and the GWX team. The
player-facing descriptions below are paraphrased from the patch documentation; the implementation details
come from static analysis of the binaries (nothing was executed).

## How this was produced
- Layers: `re/patches/sh3exe_layers.json` (vanilla -> H.sie V16B1 output, `re/archive/tools/mkpatchlayers_sh3exe.py`)
  and `re/patches/sh3exe_layers_full.json` (H.sie -> Stiebler 4C -> Tycho v3 -> GWX,
  `re/archive/tools/mkpatchlayers_full.py`); see re/archive/docs/STATUS.md "GWX exe patch layers". Both files are git-ignored
  (game bytes).
- Every changed `.text` run was disassembled against vanilla and every cave routine reached from it was walked
  (recursive descent over `.pcode` 0x633000-0x63bfff, `.text` slack 0x51cf8a-0x51cfff); only 0.2 KB of cave
  bytes were unreached, all explained below (dead code or data). The patched plugins were diffed against the
  Steam originals and the H.sie supplement copies.
- Names come from our source (headers' `+0x...` member comments, the from-source link map for globals,
  re/progress/sh3exe reports for functions). "MATCH/DIFF" is the status of our function at the hook site.
- Addresses: sh3.exe VAs (image base 0x400000). H.sie's added sections: `.pcode` 0x633000 (code), `.pconst`
  0x63c000 (constants, option switches at 0x63cf00 (H.sie, 22 bytes) and 0x63df00 (Stiebler, 13 bytes), sliders
  at 0x63c074/0x63c078 and 0x63def8/0x63defc), `.pdata` 0x63e000 (state). For these, file offset = VA -
  0x4ee000; for .text/.rdata/.data file offset = VA - 0x400000.

## Important general findings
1. **hsie.ini overrides the exe.** H.sie's `hsie.act` plugin (loaded by CActLoader's `*.act` scan) writes the
   24 hsie.ini values into `.pconst` at startup. GWX's exe defaults differ from GWX's hsie.ini in 11 values
   (night vision 0.4/0.5, fog/storm periods 2,3/3,5, reload depth 40/16, the six dud rates, snorkel winds);
   the ini values are the effective ones and are our defaults.
2. **Not every selector switch is read.** Stiebler switches 6 (Change Patrol Grid), 7 (Minimum TC) and 8 (BdU
   message improvement) and Stiebler slider 2 are read by no code in the exe or any plugin. Change Patrol Grid
   and the Shift+N toggle are always active in GWX; minimum-TC enforcement is gated by switch 5 (Reduce 'Ship
   Sighted'); the BdU improvement is Stiebler's rewrite of H.sie's code (patch-time). H.sie's Night Vision and
   Bad Weather switches are read only by EnvSim.act, and in GWX Stiebler's EnvSim removed H.sie's bad-weather
   hooks, so "Bad Weather Fix = on" has no effect in GWX.
3. **GWX's effective option set** (switch bytes in GWX's exe): H.sie on: Realistic Repair, WO/WP range
   inaccuracy, Fog Warning, Crash-dive Blues, External/Internal Torpedo Reload, Move 1WO, Oxygen, U-Tanker, BdU
   Messages, War News, Radar fix, Wolfpack, Wolfpack less reports, Bad Weather (no effect); off: Snorkelling,
   Periscopes, Hydrophone, Torpedo Failure, Diesel Damage, Night Vision. Oxygen sliders 2.0 / 2.5. Stiebler on:
   CAM ship, Surrender, Smoke on Horizon, Reduce 'Ship Sighted', Change Grid, Minimum TC (128), BdU improvement,
   Null Grid, Weather Meter; off: Silent Running, Shallow-water Asdic, Air Torpedo, Radar on Turms. 4 GB flag set.
4. **Persistent state is hidden in crew record 1.** H.sie keeps BdU / wolfpack / oxygen / U-tanker state in
   fields of `g_crew[1]` (Type, Grad, HealthStatus, Rank, Renown, Patrols), which vanilla saves in the crew file.
   All other patch state (`.pdata`) is reset at every scene load (CGameSim::LoadScene cave).
5. **The exe and the patched DLLs share fixed addresses** (table in the DLL section, "exe<->DLL interface").
   The GWX-patched DLLs cannot run with an exe that lacks H.sie's block (PLAN.md R1).

## Feature index

Columns: GWX = state in GWX (on/off/value); where = exe only, exe+DLL, DLL only, build; source home = our
file / function at the main hook (MATCH unless marked **DIFF**); section = where the details are below.
"(no switch)" = always active in the patch.

### H.sie V16B1 (sh3.exe layer 1, plus hsie.act, CameraBehavior, SH3Collisions, EnvSim, SH3Sim parts)
| id | H.sie's name | GWX | where | source home | section |
|---|---|---|---|---|---|
| hsie.realistic_repair | Realistic Repair Times | on, factor 60 | exe | SH3/Pages/PageBarracks.cpp CPageBarracks::FormatHours, Decay: **implemented** (WP4, CPHsieCrew.cpp; WP4.md) | H.sie A |
| hsie.wo_range_inaccuracy | WO Range Inaccuracy | on | exe | sh3commands/InOutCmd/MisCmd.cpp MisCmd::ReportContact: **implemented** (WP5, CPHsieSensors.cpp; WP5.md) | H.sie A |
| hsie.wp_range_inaccuracy | WP Range Inaccuracy | on | exe | Mission/MisTDC.cpp CTDC::Observe: **implemented** (WP5, CPHsieSensors.cpp; WP5.md) | H.sie A |
| hsie.snorkelling | Snorkelling Fix | off (ini winds 10/15) | exe | game/scene.cpp CGameSim::Action (per-second dispatcher): **implemented** (WP5, CPHsieSensors.cpp; WP5.md) | H.sie C |
| hsie.periscopes (+ hsie.periscope_vibration) | Periscopes Fix | off (4.5 / 7 kn) | exe + CameraBehavior.act (blur) | scene.cpp dispatcher; CameraBehavior CCameraEffects: **implemented** (WP5, CPHsieSensors.cpp, vibration in the exe through WP3's post effect; WP5.md) | H.sie C, DLL |
| hsie.hydrophone_fix | Hydrophone Fix | off | exe | Sensors/Sensors.cpp UpdateSensorStates, Mission/MisUnits.cpp IsGunManned, CrewAI.cpp CSpeedTask::Update, dispatcher: **implemented** (WP5, CPHsieSensors.cpp; WP5.md) | H.sie A, C |
| hsie.fog_warning | Fog Warning | on | exe | scene.cpp dispatcher: **implemented** (WP5, CPHsieSensors.cpp; WP5.md) | H.sie C |
| hsie.crashdive_blues | CrashDive Blues Bugfix | on | exe | scene.cpp dispatcher: **implemented** (WP5, CPHsieSensors.cpp; WP5.md) | H.sie C |
| hsie.external_torpedo_reload | External Torpedo Reload | on | exe + SH3Sim.act | sh3commands/SH3Commands.cpp SH3Commands::Action; dispatcher; SH3Sim wpn_SubTorpedoSys::Reload (**DIFF**); exe part **implemented** (WP5, CPHsieReload.cpp + CPHsieSensors.cpp; WP5.md) | H.sie A, C, DLL |
| hsie.internal_torpedo_reload | Internal Torpedo Reload | on, 16 m | exe + SH3Sim.act | dispatcher (messages); SH3Sim Reload (**DIFF**); exe part **implemented** (WP5, CPHsieReload.cpp; WP5.md) | H.sie C, DLL |
| hsie.move_1wo_to_bridge | Move 1WO to bridge | on | exe | dispatcher: **implemented** (WP4, CPHsieCrew.cpp; WP4.md) | H.sie C |
| hsie.oxygen_supply | Oxygen supply Fix | on, sliders 2.0 / 2.5 | exe | PageBarracks.cpp UpdateWatch, Decay; dispatcher: **implemented** (WP4, CPHsieCrew.cpp; WP4.md) | H.sie A, C |
| hsie.u_tanker | U-Tanker Fix | on | exe (+ reads SH3Sim internals) | SH3/Pages/CareerUtils.cpp CountCrewGrades, PageFinal.cpp CPageFinal::Message: **implemented** (WP4, CPHsieCrew.cpp; WP4.md) | H.sie A |
| hsie.bdu_messages | BDU Messages | on | exe | Menu/RadioReports.cpp CRadioReports::Update: **implemented** (WP6, CPHsieRadio.cpp; WP6.md) | H.sie B |
| hsie.war_news | War News Fix | on | exe | Mission/CampaignRadioMessages.cpp CRadioMessageList::Update: **implemented** (WP5, CPHsieSensors.cpp; WP5.md) | H.sie A |
| hsie.radar_fix | Radar Bugfix | on | exe | Mission/CrewAI.cpp CWeaponStations::Aim: **implemented** (WP5, CPHsieSensors.cpp; WP5.md) | H.sie A |
| hsie.wolfpack (+ hsie.wolfpack_sensor) | Wolfpack Mod | on | exe + SH3Sim.act (+ Campaign_SCR.mis units, AI_Sensors_WP.dat) | RadioReports.cpp Update / SendContactReport; MisUnits.cpp DistanceToPlayer; SH3Sim cmdr_AIFight::Detect (**DIFF**); exe part **implemented** (WP6, CPWolfpack.cpp; WP6.md; markers WP3) | H.sie B, A, DLL |
| hsie.wolfpack_less_reports | Wolfpk less contact reports | on | exe | (wolfpack state machine): **implemented** (WP6, CPWolfpackCalc.cpp; WP6.md) | H.sie B |
| hsie.torpedo_failure | Torpedo Failure Fix | off (ini rates) | exe | sh3commands/InOutCmd/SubCmd.cpp SubCmd::AimTorpedo (AimGun before cleanup C5): **implemented** (WP5, CPHsieSensors.cpp; WP5.md) | H.sie A |
| hsie.diesel_damage | Diesel Damage Fix | off | exe | dispatcher: **implemented** (WP5, CPHsieSensors.cpp; WP5.md) | H.sie C |
| hsie.night_vision | Night Vision Fix | off (0.5) | EnvSim.act (movable to exe) | EnvSim FogTable / exe fog consumers: exe form **implemented** behind `NightVisionInExe` (WP5, CPHsieSensors.cpp: scene fog via WP3, Sensors.cpp; WP5.md) | DLL |
| hsie.bad_weather | Bad Weather Fix | switch on, **no effect** (hooks removed by Stiebler's EnvSim) | EnvSim.act | EnvSim SEnvMgr::Animate (**DIFF**) | DLL |
| hsie.weather_timer_random | (part of Bad Weather Fix: random first weather period) | active (no switch) | EnvSim.act | SEnvMgr::Animate (**DIFF**) | DLL |
| hsie.battery_min_drain | Battery Discharge Bugfix | active (no switch) | SH3Sim.act | unit_Submarine::vf42 (**DIFF**) | DLL |
| hsie.collision_damage | Ship Collision Damage Fix | factor 8 (no switch) | SH3Collisions.act | ColisionableObject::HitDamage (**DIFF**) | DLL |
| hsie.pistol_switch_all_tubes | Torpedo Pistol Switch BugFix | active (no switch) | exe | SubCmd::ExecuteCmd -> CTDC::SetTorpedoFlag: **implemented** (WP5, CPHsieSensorsCalc.cpp; WP5.md) | H.sie A |
| hsie.version_string | (version "v 1.6B1" in the main menu) | active | exe | SH3/Pages/PageMain.cpp CPageMain::SaveScrollOrigin: **implemented** (WP4, CPHsieCrew.cpp; WP4.md) | H.sie A |
| hsie.large_address_aware | 4GB-Patch (selector) | set | build (link flag) | - | GWX / headers |
| hsie.act_ini_loader | hsie.ini parameters | active | hsie.act | new loader (communitypatches.ini): **implemented** (WP1, CommunityPatches/CommunityPatches.cpp + CPInterface.cpp; hsie.act skipped) | DLL |
| helpers | per_second_gate, dispatcher, weather_snapshot (CGameSim::IsInRange rewrite), state_init (LoadScene), report, day_number, random, range_round, marker_units, savegame_store, telegraph_cap, sh3sim_base | - | exe (+SH3Sim) | game/scene.cpp etc.: **implemented** (WP3, CommunityPatches/CPHsieCore.cpp + CPHsieCoreCalc.cpp, state CommunityPatchState.h, hooks CPHooks.h; sh3sim_base is GWX's SH3Sim -> CP_SHARED.sh3simBase); docs/community-patches/WP3.md | H.sie A, B, C, DLL |

### Stiebler 4C (sh3.exe layer 2a, plus EnvSim, SH3Sim, SH3Sound parts)
| id | Stiebler's name | GWX | where | source home | section |
|---|---|---|---|---|---|
| stiebler.cam_ship | CAM-ship Mod | on | exe | Mission/MisFight.cpp CreateAirStrike, UpdateAirStrikes (**DIFF**); Game.cpp ClearSlots | Stiebler B |
| stiebler.surrender | Surrender Option | on | exe | RadioReports.cpp SendPatrolReport, menubase/menucontrols.cpp MenuStaticText::Draw, MisCmd::ReportContact (trigger) | Stiebler A, B |
| stiebler.smoke_on_horizon (+ speech) | Smoke-on-Horizon Mod | on | exe + SH3Sound.act | RadioReports.cpp CRadioReports::AddContact; SH3Sound SdSpeechCtl::Speak | Stiebler B, DLL |
| stiebler.silent_running | Silent-Running Fix | off | exe | Stiebler per-second dispatch (from H.sie's dispatcher) | Stiebler B |
| stiebler.shallow_water_asdic | Shallow-water Asdic mod | off | exe + SH3Sim.act | game/TerUtils.cpp CTerrainTiles::GetHeight; SH3Sim obj_Sensor copy ctor | Stiebler B, DLL |
| stiebler.reduce_ship_sighted | Reduce 'Ship Sighted' mod (warning dialog box) | on | exe | MisCmd.cpp MisCmd::CheckClosestContacts | Stiebler B |
| stiebler.change_patrol_grid | Change Patrol Grid mod | on (switch unread) | exe | input.cpp CGameInput::PutChar, menucontrols.cpp MenuButton::Action, per-second dispatch | Stiebler A |
| stiebler.minimum_tc | Minimum TC fix | on, 128 (gated by switch 5) | exe | input.cpp PutChar, scene.cpp CGameSim::Action end | Stiebler A |
| stiebler.bdu_message_improvement | BdU message improvement | on (patch-time) | exe | RadioReports.cpp CRadioReports::Update (H.sie code): **implemented** as an option (WP6, CPHsieRadioCalc.cpp; WP6.md) | H.sie B |
| stiebler.null_grid_fix | Null Grid Fix | on | exe | CareerUtils.cpp UpdateCareerStatus, gameinfo.cpp ReadPatrolsFile, MisEvTrigObj.cpp UpdatePatrolOrders | Stiebler A |
| stiebler.weather_meter | Weather Meter | on | exe | SH3/Pages/PageLayout.cpp CPageLayout::Update47ce20 | Stiebler B |
| stiebler.air_torpedo_fido (+ speech) | Air Torpedo (Fido) | off | exe + SH3Sound.act | game/gameinfo.cpp CheckHullReports, UpdateMonitoring | Stiebler A, DLL |
| stiebler.radar_on_turms | Radar on Turms fix | off | exe (+ Anvart turm models) | Mission/MisUnitsConfig.cpp GetUnitTexture | Stiebler B |
| stiebler.ship_speed_wind | Ship-Speed Mod | active (no switch) | SH3Sim.act + exe guard | SH3Sim unit_Ship::vf41; SubCmd::ExecuteCmd guard | Stiebler B, DLL |
| stiebler.envsim_weather | EnvSim weather (foggy storms fix, NYGM weather) | active (no switch) | EnvSim.act | SEnvMgr::Animate (**DIFF**) | DLL |
| helpers | show_ok_dialog, bdu_radio_message, mission_reset (ClearSlots), game_hour_key, per_second_dispatch | - | exe | various; game_hour_key and per_second_dispatch **implemented** (WP3: cp::core::GameHourKey, the dispatcher in CPHsieCore.cpp) | Stiebler A, B |

### Tycho v3 and GWX
26 Tycho option groups (colours, sizes, digits, render limit, reticle, sea foam, upgrade-page string, mouse) and
5 GWX-only edits (screenshot folder, loading-map path, stopwatch activation area, FileManager user folder and
NewSection fix): section "Tycho v3 and GWX" below. All exe-side ones are literal replacements in MATCH
functions; the two FileManager edits are DLL-side.

### Counts
| layer | features (excluding helpers) | exe only | exe + DLL | DLL only | build |
|---|---|---|---|---|---|
| H.sie V16B1 | 29 | 17 | 5 (periscopes, ext./int. reload, wolfpack, u_tanker reads SH3Sim) | 5 (night vision, bad weather, weather timer, battery, collision) | 2 (LAA flag, ini loader -> our loader) |
| Stiebler 4C | 15 | 10 | 4 (smoke speech, Fido speech, asdic, ship speed) | 1 (EnvSim weather) | - |
| Tycho v3 | 26 groups | 26 | - | - | - |
| GWX beyond | 5 (+ sea foam value, counted under Tycho) | 3 | - | 2 (FileManager) | - |

## Layout of the detail sections
- **H.sie A**: hooks in pages, TDC, sensors, crew AI, commands, scene (agent hsie-a).
- **H.sie B**: radio, BdU messages, wolfpack, Stiebler's BdU rewrite (agent hsie-b).
- **H.sie C**: the once-per-second dispatcher in CGameSim::Action (agent hsie-c).
- **Stiebler A**: keyboard, patrol grid, minimum TC, surrender, null grid, Fido (agent stiebler-a).
- **Stiebler B**: smoke on horizon, ship-sighted, CAM ship, asdic, turms, weather meter, silent running, ship
  speed guard, Stiebler's per-second dispatch, Stiebler data map (agent stiebler-b).
- **DLL**: hsie.act, CameraBehavior, SH3Collisions, EnvSim, SH3Sim, SH3Sound, FileManager; the exe<->DLL
  address interface (agent dll).
- **Tycho v3 and GWX**, then the **coverage table** (every changed byte run of every layer -> feature id).
Where sections overlap (a feature with parts in several hooks), each part is documented where its code is and
the entries cross-reference each other by the shared state addresses.


---

# H.sie A: pages, TDC, sensors, crew AI, commands, scene hooks

Scope: the 22 hooks and 31 cave entries assigned to hsie-a (see the coverage list at the end).
I compared every hook and cave byte between the H.sie output (HSIE) and GWX. They are identical except
in the LoadScene init cave (0x633fa1, 0x633fa6-0x633fb4), which Stiebler 4C changed (see hsie.helper.state_init).
All the hooked functions are MATCH in our source. "flag[i]" means the byte at 0x63cf00+i (0xff = on).
Addresses are GWX VAs.

Shared helpers come first, then the features.

---

#### hsie.helper.report
- status: **implemented** (WP3): `cp::core::Report(station, id, value)` (CommunityPatches/CPHsieCore.cpp)
- patch / author name: H.sie, a shared helper (no option of its own)
- player effect: none by itself. It posts a crew message line in the message box.
- switch: none
- hooks: none (called from caves only)
- cave code: 0x637000-0x63702c (variant A), 0x6371d4-0x6371f6 (variant B)
- logic:
  - A: `void __stdcall HsieReportA(int station, int msgId, float value)`. It shuffles its own stack and
    calls `OrdersQueue::Report(station, msgId, -1, value)` (0x516b20), then pops its 3 args (it acts like
    `ret 0xc`). eax, ecx and edx are clobbered.
  - B: the same call through an ebp frame, saving eax/ecx/edx, then `ret 0xc`.
  - OrdersQueue::Report does `sprintf(text, MenuString(msgId), (double)(int)value)` and
    `m_msgBox->PostLogMessage(text, station, gi, type=-1, false, 0)`. The value is truncated to an int
    before formatting.
- new state: none
- source home: one C++ helper next to `OrdersQueue::Report`
  (sh3commands/InOutCmd/AI_SM_Actions.cpp, MATCH). Callers just call `OrdersQueue::Report(st, id, -1, v)`.
- dependencies: the H.sie menu strings (en_menu 4815..4835)
- ini proposal: none
- test idea: not needed (a plain forwarder)
- open questions: none

#### hsie.helper.day_number
- status: **implemented** (WP3): `cp::core::DayNumber()` / pure `DayNumberOf` (CPHsieCoreCalc.cpp, tested)
- patch / author name: H.sie helper
- player effect: none by itself
- switch: none
- cave code: 0x637033-0x637087
- logic: `int HsieDayNumber()`, using `g_pSim` (0x554a88) and `m_time` (SYSTEMTIME at +0x82c):
  `(wYear - 1939) * 360 + (wMonth - 1) * 30 + wDay`.
  - wYear is read as a word at +0x82c.
  - wMonth is read as a byte at +0x82e, wDay as a byte at +0x832.
  - The two products use 16-bit `imul ax`. They are exact for the game's years.
  - A day-precision "30-day month" calendar. 1939-01-01 = 1. Examples: 525 = 15 Jun 1940, 1245 = 15 Jun 1942.
- new state: none
- source home: a static helper (e.g. a new file of community patch helpers)
- test idea: pure function: (1939,1,1) -> 1, (1940,6,15) -> 525, (1942,6,15) -> 1245
- open questions: none

#### hsie.helper.random
- status: **implemented** (WP3): `cp::core::Random(n)`, `Chance(pct)`, `RandomChance(p)`, pure `RandomOf` (tested)
- patch / author name: H.sie helper
- cave code: 0x6370f4-0x63712c
- logic: `unsigned __stdcall HsieRandom(int n)`:
  - if `n <= 0`, n = 1
  - `r = Random32()`: the Kernel.dll import `?Random32@@YAIXZ`, through IAT 0x51d57c
  - `r = rol32(r, g_pSim->m_time.wMilliseconds & 0x1f)` (byte at +0x83a)
  - return `r % n` (unsigned), i.e. 0..n-1
- source home: a static helper. Use Random32() plus the same rotate if bit-faithfulness matters;
  otherwise any uniform 0..n-1.
- test idea: the range check for n = 1, 4, 16
- open questions: none

#### hsie.helper.range_round (shared by WO and WP range inaccuracy)
- status: **implemented** (WP3): pure `cp::core::RangeRoundOf(x)` (CPHsieCoreCalc.cpp, tested with the numbers below)
- cave code: 0x6331e7-0x633246
- logic: it rounds x87 st0 in place:
  ```
  int xi = (int)lrint(x);                 // fist, current rounding mode (nearest)
  int step = xi <= 1000 ? 50 : xi <= 2000 ? 100 : xi <= 4000 ? 200
           : xi <= 9000 ? 500 : xi <= 12000 ? 1000 : 2000;
  x = rint(x / step) * step;             // frndint = round half to even
  ```
  eax and ebx are preserved.
- test idea: a pure function. 1234 -> 1200, 1260 -> 1300, 4100 -> 4000, 4300 -> 4500,
  13100 -> 14000, 975 -> 1000, 4.5 -> 0.

#### hsie.helper.weather_snapshot (CGameSim::IsInRange rewritten)
- status: **implemented** (WP3): scene.cpp IsInRange -> `cp::hooks::SceneIsInRange` (pure `InRangeOf`, tested); the
  float wind / precipitation in `g_cps.hsie`, the int wind, fog and the two flags in `CP_SHARED` (GWX's SH3Sim reads them)
- patch / author name: H.sie. It is infrastructure for Fog Warning, U-tanker, torpedo failure, the radio
  report features (hsie-b), the per-frame routine (hsie-c) and Stiebler's weather meter.
- player effect: none by itself. IsInRange keeps its vanilla result.
- switch: always on (no switch)
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x4d7670 (86 bytes) | CGameSim::IsInRange (game/scene.cpp, MATCH) | the whole function | `jmp 0x63303e` + NOPs; the cave is the complete function |

- cave code: 0x63303e-0x633118
- logic:
  ```
  bool CGameSim::IsInRange(sObject* obj, bool career) {
    if (!obj) return false;                                   // no state written
    float range;
    if (career) range = m_mission->m_fWeather2778;            // wind speed of the mission (+0x7e4 -> +0x2778)
    else {
      g_hsieFog        = g_pSim->m_mission->m_nWeather275c;   // int fog 0..3 (note: g_pSim, not this)
      g_hsiePrecip     = m_820;                               // float
      g_hsiePrecipX2   = lrint(m_820 * 2.0f);                 // int (fistp, round to nearest)
      g_hsieWind       = m_water.m_sea.m_windSpeed;           // float, this+0x3d0
      g_hsieWindInt    = lrint(windSpeed);                    // int (fist, round to nearest)
      range = m_water.m_sea.m_windSpeed;
    }
    if (range > obj[+0xb0]) { g_hsieBadWx = 1; g_hsieBadWxWind = 1; return true; }
    if (m_820 > obj[+0xb4]) { g_hsieBadWx = 1; g_hsieBadWxWind = 0; return true; }
    g_hsieBadWx = 0; g_hsieBadWxWind = 0; return false;
  }
  ```
  The return value and the comparisons are those of vanilla. The fcomp/fnstsw "test ah,0x41" means strictly
  greater. Vanilla's first branch returns true when range > obj+0xb0.

  The snapshot is refreshed whenever anyone calls IsInRange(obj, false). Menu.cpp's command-colour
  update, Game.cpp's UZO attach and MisTargeting do this.
- new state (.pdata; all zeroed by hsie.helper.state_init, none saved):
  - 0x63e100 float wind speed in m/s. Read by torpedo failure (0x634063) and by the per-frame routine (0x635778, hsie-c).
  - 0x63e104 int wind speed rounded. Read by the U-tanker (0x6335ea), the radio reports (0x633b12.., hsie-b)
    and Stiebler's weather meter (0x639105).
  - 0x63e108 float m_820 (precipitation?), and 0x63e10c int round(2*m_820). No reader in the exe caves;
    possibly unused or read by a DLL.
  - 0x63e110 int "bad weather" result, and 0x63e114 int "bad weather by wind". No exe reader found.
  - 0x63e118 int fog level (CMission+0x275c). Read by the U-tanker (0x6335dd), the per-frame fog warning
    (0x635628/0x63568b, hsie-c), the radio reports (0x633ee4) and Stiebler's weather meter (0x6390eb..).
- source home: game/scene.cpp `CGameSim::IsInRange` (MATCH). It currently returns
  `range > obj[0xb0] || m_820 > obj[0xb4]` with range = career ? mission wind : sea wind. The snapshot is
  better kept as a `CommunityPatchState` struct (a global) updated here, or computed on demand by the consumers.
- dependencies: none
- ini proposal: none (infrastructure; active whenever any consumer is on)
- test idea: run IsInRange on a fake sim and object with wind 12 / obj+0xb0 = 10. Expect true and the
  snapshot (12.0, 12, fog), badWx = 1, badWxWind = 1.
- open questions: what m_820 is (rain or precipitation intensity?). Who reads 0x63e108/10c/110/114.

#### hsie.helper.state_init (CGameSim::LoadScene: zeroing the H.sie state block)
- status: **implemented** (WP3): scene.cpp LoadScene entry -> `cp::hooks::SceneLoad` (GWX's form: `g_cps.hsie`,
  `g_cps.stiebler` and CP_SHARED 0x63e100-0x63feff zeroed; then the packages' OnSceneLoad hooks; pure
  `ResetSceneState`, tested)
- patch / author name: H.sie V16B1. Changed by Stiebler 4C in GWX.
- player effect: every H.sie per-scene state is reset whenever a 3D scene (mission, patrol start, loaded
  savegame) is loaded.
- switch: always on
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x4d7fe0 | CGameSim::LoadScene (game/scene.cpp, MATCH) | `sub esp,0x700` | `jmp 0x633f91` + NOP |

- cave code: 0x633f91-0x633fb0 (GWX, live). In the H.sie original it is 0x633f91-0x633fc5.
  0x633fb1-0x633fcb in GWX is int3 + dead bytes.
- logic:
  - H.sie original (HSIE image):
    ```
    for (dword* p = 0x63e100; p < 0x63f000; ++p) *p = 0;   // H.sie state block
    for (dword* p = 0x63f100; p < 0x640000; ++p) *p = 0;   // rest of .pdata, skipping 0x63f000-0x63f0ff
    sub esp,0x700; jmp 0x4d7fe6                             // the overwritten prologue
    ```
  - GWX (Stiebler 4C): one loop `for (p = 0x63e100; p < 0x63ff00; ++p) *p = 0;`, then `sub esp,0x700;
    jmp 0x4d7fe6`. Bytes 0x633fb1-0x633fb4 are int3. 0x633fb5-0x633fcc are the tail of H.sie's second loop
    (`..640000; jb; sub esp,0x700; jmp`), which is now unreached.
  - Effect of the change:
    - 0x63f000-0x63f0ff is now zeroed. Stiebler's caves (0x638000+) keep their per-scene state there
      (about 40 addresses 0x63f000-0x63f0xx).
    - 0x63ff00-0x63ffff is now preserved. Stiebler's persistent words 0x63ff00/04/08/0c are used by
      0x638043.., 0x63809e.., 0x6382c9.., 0x63831b.., and the "Null" text at 0x63ff10. Stiebler moved his
      persistent data there.
    - H.sie itself never references 0x63f000-0x63ffff (its only reference is the loop bound), so the
      change does not affect H.sie features.
  - 0x63e000-0x63e0ff is never zeroed. It holds 0x63e000, the U-tanker torpedo source pointer below.
- the state block:
  - H.sie's runtime state is .pdata 0x63e100-0x63e1d8. Used dwords: 0x63e100-0x63e16c and 0x63e17c-0x63e190,
    plus the array 0x63e190-0x63e1bf and 0x63e1d0-0x63e1d8.
  - .pconst (0x63c000-) holds constants, ini values and the switches. It is not touched.
  - Owners of the dwords (hsie-a unless noted):
    - 0x63e100-0x63e118: weather snapshot
    - 0x63e11c: per-frame, hsie-c
    - 0x63e120-0x63e128: oxygen
    - 0x63e12c: per-frame 1 s accumulator (0x635000, hsie-c)
    - 0x63e130-0x63e13c: per-frame, hsie-c
    - 0x63e140-0x63e14c: external torpedo reload
    - 0x63e150-0x63e158: per-frame
    - 0x63e15c-0x63e164: hydrophone
    - 0x63e168: U-tanker
    - 0x63e16c: radar
    - 0x63e17c/180: hsie-b/c
    - 0x63e184-0x63e1bf: marker units
    - 0x63e1d0-0x63e1d8: per-frame
- save/load implications:
  - None of this block is written to a savegame. Loading a save, or starting the next patrol, resets every
    timer and latch: oxygen report latches, reload state, hydrophone deafness, the radar one-shot, the marker
    list, the 1 s accumulator.
  - The persistent H.sie values live elsewhere and do survive: g_crew[1] Renown/Patrols (see oxygen and
    U-tanker) and career m_1fea60 (career serialize).
- source home: `CGameSim::LoadScene` start (game/scene.cpp, MATCH). Call `CommunityPatchState::ResetScene()`
  there. Keep Stiebler's persistent part separate (a second struct that is not reset).
- test idea: set fields, call ResetScene, check that they are all 0 and that the persistent struct is untouched.
- open questions: why H.sie skipped 0x63f000-0x63f0ff (reserved for something not in this image?).

#### hsie.version_string
- status: **implemented** (WP4): PageMain.cpp `CP_MAIN_VERSION` -> `cp::hooks::MainVersionLabel` (keys VersionLabel /
  VersionLabelSuffix; pure `VersionLabelOf`, tested); docs/community-patches/WP4.md
- patch / author name: H.sie ("v 1.6B1" version label)
- player effect: the main menu's version text shows "v 1.6B1" instead of "v 1.4" (vanilla menu string 213
  "v %d.%d" with the exe file version).
- switch: always on
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x44b655 | CPageMain::SaveScrollOrigin (SH3/Pages/PageMain.cpp, MATCH) | `push eax; push edi; call [sprintf]` | `jmp 0x633000` (+NOPs) |

- cave code: 0x633000-0x633011
- logic: `sprintf(m_version, "v 1.6B1", hi, lo)`. The format string 0x63cc00 has no conversions, so the
  two pushed version words are ignored. It only runs when GetExeVersion succeeded, as in vanilla.
- new state: .pconst 0x63cc00 "v 1.6B1" (constant).
- source home: PageMain.cpp `CPageMain::SaveScrollOrigin`, the `sprintf(m_version, format, HIWORD, LOWORD)`
  line. Append or replace a community-patch label there.
- dependencies: hsie.act compares the bytes at 0x63cc02 with "1.6B1" (6 bytes) and checks the PE section
  count (7) before it writes the hsie.ini values into the exe. Our C++ build reads communitypatches.ini
  directly, so this signature is only needed if hsie.act is kept.
- ini proposal: `VersionLabel` string, default "v 1.6B1", or empty = vanilla.
- test idea: none needed.

#### hsie.realistic_repair
- status: **implemented** (WP4): PageBarracks.cpp ShowCategoryInfo item line / TrainItem / Decay ->
  `cp::hooks::BarracksRepairHours`, `BarracksRepairItem`, `BarracksDecayStep` (pure `RepairHoursOf`, `RepairStepOf`,
  tested); docs/community-patches/WP4.md
- patch / author name: H.sie "Realistic Repair Times"
- player effect: damaged equipment repairs take Val1 (60) times longer. The damage control page shows the
  repair time of each item as whole hours.
- switch: flag[0] 0x63cf00, GWX on.
  Parameter: Val1 0x63c000 float repair factor (GWX hsie.ini 60; .pconst default 60; sensible 1..100).
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x41dbe4 | CPageBarracks::FormatHours (PageBarracks.cpp, MATCH) | `push esi; fadd [0.5]` | `jmp 0x633156` |
  | 0x41dc45 | CPageBarracks::FormatHours | `push esi; push ecx; mov ecx,[esp+0x18]` | `jmp 0x63317b` |
  | 0x41dfb6 | CPageBarracks::Decay (MATCH) | `fsubr [ecx]; fst [ecx]; fcomp [0]` | `jmp 0x63311f` |

- cave code: 0x633156-0x633178, 0x63317b-0x63319b, 0x633132-0x633153 (the Decay part; 0x63311f-0x633131
  belongs to hsie.oxygen_supply)
- logic: H.sie tells the call site apart by the caller's ebx.
  - FormatHours(t, buf):
    - `if (flag[0] && ebx >= 0xffff) t *= Val1;` then vanilla `s = (int)(t + 0.5)`.
    - At the final sprintf: `if (flag[0] && ebx >= 0xffff) sprintf(buf, "%02d:%02d", h + 1, 0); else` vanilla
      `(h, m)`.
    - ebx is a pointer only at the call site 0x42ed76 (CPageBarracks::ShowCategoryInfo, the per-item line
      `FormatHours(g_gaugeRecord2[item] / rate * 60, buf)`; ebx = &m_32d8[cat][i]).
    - At the category line 0x42eadd (morale/fatigue `m_38[cat] / rate * 60`), ebx is a small strlen value,
      so that line is not affected.
    - Item times are therefore shown as (hours + 1):00, scaled by Val1.
  - Decay(dt, v): vanilla `d = k * dt * 0.2; *v -= d / 60`. With the patch:
    `if (flag[0] && ebx == v) d_term /= Val1;` then `*v -= d_term`, clamped at 0.
    - ebx == v only for the call from CPageBarracks::TrainItem (0x42a19d: ebx holds the v pointer), i.e. the
      repair progress of damaged items.
    - The call from TrainOfficer (0x429e9b) has ebx = dt bits, so it is unaffected.
- new state: none
- source home: PageBarracks.cpp
  - `CPageBarracks::Decay(dt, v)`: add a `bool repairItem` parameter (true from TrainItem) or a separate
    DecayRepair.
  - `FormatHours`: add a `bool repairItem` parameter, passed from the item branch of ShowCategoryInfo
    (the line `FormatHours(g_5fd860[m_32d8[cat][i]] / rate * 60.0f, buf)`).
  - Both functions are MATCH. Keep the vanilla paths byte-equal by using new wrappers.
- dependencies: hsie.act (Val1). Otherwise none.
- ini proposal: `RealisticRepair` bool (default 1, off 0); `RepairFactor` float 1..200 (default 60).
- test idea:
  - FormatHours(1800 s, item, factor 60) -> t = 108000 -> h = 30 -> "31:00".
  - Decay(dt = 1, v = 0.5, item) with factor 60 and k = 1: v decreases by 0.2/60/60.
- open questions: the "h+1, 00" rounding always adds an hour, even for exact hours. This is faithful.

#### hsie.oxygen_supply
- status: **implemented** (WP4): PageBarracks.cpp UpdateWatch -> `cp::hooks::BarracksOxygenTick` /
  `BarracksOxygenSurfaced`, Decay -> `BarracksDecayStep` (activity 3), dispatcher `HsieOxygenFeed` (pure
  `OxygenTickOf`, `OxygenSurfacedOf`, `O2ActivityFeedOf`, tested); deficit kept in g_crew[1] "Renown"; WP4.md
- patch / author name: H.sie "Oxygen supply Fix"
- player effect:
  - Submerged, the air first degrades from renewable air: it is reported as "Oxygen: NN Percent", falling
    from 21 % toward 17.5 %.
  - Then the crew switches to bottled oxygen ("Oxygen too low. Using oxygen supply.", time compression
    reset). The bottled reserve (the vanilla career air counter m_1fea60) is consumed and is not refilled
    on surfacing.
  - Consumption scales with the number of healthy crew, the boat type and the crew activity (repairs).
  - Surfacing restores 21 % ("Oxygen back to normal: 21 Percent.").
- switch: flag[11] 0x63cf0b, GWX on. Parameters:
  - slider1 0x63c074 float "O2 renewable factor" (GWX 2.0; H.sie default 1.0)
  - slider2 0x63c078 float "O2 bottled factor" (GWX 2.5; H.sie 1.0)
  - .pconst tables indexed by j = 3 - g_CampaignMode (Type XXI, IX, VII, II):
    - 0x63c034 base rate {0.0017, 0.0034, 0.0038, 0.0047}
    - 0x63c044 renewable-air limit {0.0786, 0.1429, 0.1429, 0.1538}
    - 0x63c054 nominal crew {50, 44, 37, 25}
  - 0x63c064 activity factor[4] {0.7, 1.0, 1.3, 1.5}
  - 0x63c42c = 3.5, 0x63c44c = 21.0
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x4371a6 (137) | CPageBarracks::UpdateWatch (MATCH) | the 4-way `switch (g_CampaignMode)` adding 1/180, 1/216, 1/240, 1/276 to career m_1fea60 | `jmp 0x6332dd` + NOPs up to 0x43722e |
  | 0x43731d (28) | CPageBarracks::UpdateWatch | `career->m_1fea60 = 0` (the else branch: surfaced or air unlimited) | `jmp 0x633414` |
  | 0x41dfb6 | CPageBarracks::Decay | (see realistic repair) | its first part sets the activity level |

- cave code: 0x6332dd-0x63340f, 0x633414-0x63348b, 0x63311f-0x633131
- logic:
  - Context: UpdateWatch runs this every 600 game seconds (or on a day change), only when limited O2 is
    on (settings[2]) and level < 1 (submerged), as in vanilla.
    ```
    // in Decay (any call, no flag test):
    if (g_hsieActivity < 3) g_hsieActivity = 3;          // 0x63e120 (also written by the per-frame code 0x6357ac.., hsie-c)

    // UpdateWatch tick (eax = g_CampaignMode):
    j = 3 - g_CampaignMode;
    float* air = &career->m_1fea60;                      // vanilla air counter (0 = full, 1 = exhausted)
    int crew = units->m_6c;                              // CMisUnitsConfig+0x6c = healthy crew count
                                                          // (CountCrewGrades' first output; scene.h calls it m_nCampaignDay, wrong)
    if (!flag[11]) { *air += vanillaRate[j]; /* 0x520594 table, = vanilla */ }
    else {
      float x = rate[j] * crew / nominalCrew[j] * activity[g_hsieActivity & 3];
      g_hsieActivity = 0;
      float& D = g_crew[1].m_3c;                         // 0x5f6358 "Renown" field of crew record 1, reused as renewable-air deficit
      if (D > limit[j]) {                                // bottled oxygen phase
        *air += x / slider2;
        if (g_hsieBottledMsg != 1) {                     // 0x63e128
          HsieReportA(0, 4817, 0);                       // "Oxygen too low. Using oxygen supply."
          GetTimeComprManager()->m_8 = 1.0f;             // the compression factor field set to 1
          g_hsieBottledMsg = 1;
        }
      } else {
        g_hsieBottledMsg = 0;
        D += x / slider1;
        float pct = rint(21.0f - D * 3.5f / limit[j]);
        if (pct != g_hsieLastPct && pct < 21.0f) {       // 0x63e124 (float)
          g_hsieLastPct = pct;
          HsieReportA(0, 4815, pct);                     // "Oxygen: %02.0f Percent."
        }
      }
    }
    // vanilla continues at 0x43722f: if (*air >= 1) { *air = 1; log 0x79e "No more oxygen!" ... }

    // surfaced / unlimited branch (0x43731d):
    if (!flag[11]) career->m_1fea60 = 0;                 // vanilla
    else {
      g_hsieBottledMsg = 0;
      if (*(int*)&D != 0) {
        D = 0;
        if (g_hsieLastPct != 0) { g_hsieLastPct = 0; HsieReportA(0, 4816, 21.0f); }   // "Oxygen back to normal: 21 Percent."
      }
      // NOTE: m_1fea60 (bottled O2 used) is NOT reset -> the bottled reserve stays consumed for the patrol
    }
    ```
  - Messages go to station 0 (via OrdersQueue::Report).
  - The O2 dial (Dials m_values[39] = m_1fea60) and MisCmd::CheckWeather's "Oxygen down to %d%%"
    announcements (1 - m_values[39]) therefore show the bottled reserve.
- new state:
  - 0x63e120 int activity level 0..3 (per scene, consumed per tick)
  - 0x63e124 float last reported O2 percent (per scene)
  - 0x63e128 int bottled-message latch (per scene)
  - 0x5f6358 = g_crew[1].m_3c (crew record 1's "Renown"): float renewable deficit. It is saved and loaded with
    the crew cfg (CREW_MEMBER_1 Renown), so it survives saves, and it overwrites that crew record's renown.
  - career m_1fea60: now bottled O2 used. It is serialized by the career and reset only at a new patrol
    (gameinfo.cpp line ~1073 `m_1fea60 = 0`).
- source home: PageBarracks.cpp `CPageBarracks::UpdateWatch`, the `switch (g_CampaignMode)` block and the
  `else m_1fea60 = 0.0f` line (MATCH). Decay gets the activity hook.
  For C++, keep D in a proper community-patch persistent field (e.g. a new career key) instead of g_crew[1].
- dependencies: menu strings 4815, 4816, 4817 (GWX en_menu has them). The activity input is also set by
  hsie-c's per-frame routine (0x6357ac-0x6357e2).
- ini proposal: `OxygenSupply` bool (default 1); `O2RenewableFactor` float 0.5..5 (default 2.0);
  `O2BottledFactor` float 0.5..5 (default 2.5).
- test idea: write a pure `TickOxygen(state, mode, crew, activity, sliders)` and check:
  - Type VII, crew 44, activity 1, slider1 2: D rises by 0.0038*44/37/2 = 0.00226 per tick.
  - It reaches 0.1429 after 64 ticks, then air rises by 0.00181 per tick.
  - pct sequence 21 -> 20 at D >= 0.0204 (round(21 - D*24.49)).
- open questions:
  - Whether crew record 1 is always an empty or unused slot. If it is a real officer, his Renown and
    Patrols values get corrupted (also by the U-tanker feature).
  - TimeComprManager+8 is the current compression (set to 1.0). The meaning is inferred.

#### hsie.u_tanker
- status: **implemented** (WP4): CareerUtils.cpp CountCrewGrades -> `cp::hooks::UTankerClearDock`; PageFinal.cpp
  ResetAlpha -> `UTankerDockFound` / `UTankerDockCheck`, Message "Continue mission" -> `UTankerContinueMission`
  (pure `UTankerRefusalOf`, `UTankerFuelOf`, `UTankerStoreOf`, `UTankerLoadOf`, dock tests, tested); bug fix
  `FixUTankerDockText`; torpedoes only with GWX's SH3Sim (`CP_SHARED.sh3simBase`); WP4.md
- patch / author name: H.sie "U-Tanker Fix" (pseudo docking at a U-tanker)
- player effect:
  - When the end-of-patrol page finds a "base" whose name starts with "U-" within 25 km, it shows
    "Dock at: U-…" ("Anlegen in: U-…" in German).
  - If the player then chooses "Continue mission", the boat is resupplied: fuel +30 % of capacity, a second
    store +5..20 % of its maximum, and 1-4 torpedoes put into empty slots of a 4-slot store.
  - The day is remembered: another docking is refused for 14 days.
  - Refused for Type II/XXI, in fog level 3 or in wind above 10 m/s.
- switch: flag[12] 0x63cf0c, GWX on. Parameters: .pconst 0x63c410 = 0.3 (fuel fraction), 0x63c404 = 0.01;
  .pdata 0x63e000 = torpedo source pointer (GWX 0x02180000, H.sie 0).
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x440184 | CountCrewGrades (SH3/Pages/CareerUtils.cpp, MATCH) | `call InitCrewRanges` | `jmp 0x633743` (the cave calls InitCrewRanges and jumps back) |
  | 0x455cb4 | CPageFinal::Message (SH3/Pages/PageFinal.cpp, MATCH), case 0x20000003 "Continue mission" | `push "Final"` | `jmp 0x6335a1` (the cave ends with `push "Final"` and returns) |

- cave code: 0x633743-0x6337a0 (detection), 0x6335a1-0x63373e (resupply). Uses helpers 0x637033, 0x6370f4, 0x637000.
- logic:
  - Detection (on every CountCrewGrades call; it relies on the caller's registers):
    ```
    g_hsieTankerDock = 0;                                       // 0x63e168
    if (flag[12] && ebp == 2 && edi >= 0x10000 &&
        (memcmp(edi, "Dock at: U-", 11) == 0 || memcmp(edi, "Anlegen in: U-", 14) == 0))
      g_hsieTankerDock = 1;
    InitCrewRanges();
    ```
    The only caller with ebp == 2 and edi = text is CPageFinal::ResetAlpha 0x4564fc:
    - edi = m_44cc, the dock text built from menu string 151 "Dock at: %s" and the name of
      FindNearbyBase(..., 25000 m)
    - ebp = 2 after the button loop

    Any other CountCrewGrades call (barracks refresh, OnPatrolEnd, LoadScene) clears the latch.
  - Resupply (button 0x20000003 "Continue mission"):
    ```
    if (g_hsieTankerDock == 1) {
      if (g_CampaignMode <= 0 || g_CampaignMode >= 3) Report(0, 4833);         // "Docking not possible for Uboat types II and XXI."
      else if (HsieDayNumber() - g_crew[1].m_40 < 14) Report(0, 4832);         // "Repeated docking not possible." (0x5f635c = crew rec 1 "Patrols")
      else if (g_hsieFog == 3 || g_hsieWindInt > 10) Report(0, 4831);          // "Weather too bad. Docking not possible."
      else {
        Submarine* s = g_pGuiDials->m_4;                                       // player sub
        s->fuel(+0x360, double) = min(s->fuel + 0.3 * s->fuelMax(+0x358, double), fuelMax);
        X* o = g_pSim->m_loader(+0xc4)->[+0x2240]->[+0x24]->[+0x4c];
        o->+0xb8 (float) = min(o->+0xb8 + (HsieRandom(16) + 5) * 0.01 * o->+0xb4, o->+0xb4);   // +5..20 %
        int added = 0;
        int* slots = g_pSubWeapon->[0]->m_2c(WeaponSystem)->[+0xb8];           // 4 torpedo slot pointers
        if (*(int*)0x63e000) {
          void* torp = *(void**)(*(char**)0x63e000 + 0x45998);
          int n = HsieRandom(4) + 1;                                           // 1..4
          for (int i = 0; i < 4 && n > 0; i++) if (!slots[i]) { slots[i] = torp; n--; added++; }
        }
        g_crew[1].m_40 = HsieDayNumber();
        Report(0, 4830, (float)added);   // "Repairs and refuelling at U-Tanker finished. %1.0f Torpedoes loaded."
      }
    }
    g_hsieTankerDock = 0;
    // vanilla: if (IsContextActive("Final")) PopContext(); PostCommand(12); career->m_1feaca = 1;
    ```
    The fuel identification is from Dials (m_values[34] = m_360/m_358 is the fuel gauge, "Diesel fuel reserve").
- new state:
  - 0x63e168 int dock latch (per scene)
  - 0x5f635c = g_crew[1].m_40 ("Patrols" of crew record 1): int day of the last tanker docking. It persists in
    the crew cfg and survives saves.
  - 0x63e000 pointer (not zeroed; static image value)
- source home:
  - PageFinal.cpp `CPageFinal::Message`, case 0x20000003 (it currently pops the "Final" context, posts
    command 12 and sets m_1feaca).
  - Detection belongs in `CPageFinal::ResetAlpha`, where m_44cc is built from string 0x97 and the base found
    by FindNearbyBase. A C++ version tests `strncmp(base->m_name, "U-", 2)` directly instead of the
    localized text.
  - CountCrewGrades (MATCH) needs no change.
- dependencies:
  - Menu strings 4830-4833.
  - Campaign data that places U-tanker "bases" named "U-…" (GWX campaign).
  - The torpedo object pointer at 0x63e000 (GWX-specific constant). A C++ re-implementation should take
    the torpedo type from an existing loaded torpedo or from the boat's ammo config.
- ini proposal: `UTankerResupply` bool (default 1); `UTankerMinDays` int (14); `UTankerFuelFraction` float
  (0.3); `UTankerMaxTorpedoes` int (4).
- test idea: write a pure decision function `TankerDecision(mode, today, lastDay, fog, wind)` returning a
  message id. Check the fuel clamp and the slot fill with fixed random values.
- open questions:
  - The object reached by m_loader+0x2240 ->+0x24 ->+0x4c with max +0xb4 / current +0xb8. Probably hull
    integrity ("Repairs"), possibly compressed air. Not verified.
  - WeaponSystem+0xb8: settled (audit 2026-12-01): the storage places of the FORWARD torpedo room inside the boat
    (wpn_SubTorpedoSys +0xb4 = bank 0 {count, places}; 0 = empty place), of which the cave fills the first four.
    Evidence: original SH3Sim.act 0x10012660 (start an external transfer, side 0 / 1): the external reserve is
    [this + side*12 + 0xf4], and the free places it counts are [this + side*0x20 + 0xb8][0 .. count at +0xb4);
    side 1 is the tubes with a negative position (0x100126f5). Not the external / deck storage.
  - 0x63e000 = 0x02180000 in GWX (a GWX layer edit; H.sie leaves 0, which disables the torpedo part). It is
    the address of an object whose +0x45998 holds a torpedo object pointer. It is a fixed heap/DLL address
    in the user's process and looks fragile; what it points to is unknown (agent dll found no writer in
    hsie.act).
  - Strictly, the "< 14" test compares day numbers. On the first docking g_crew[1].m_40 is whatever that
    crew record's "Patrols" holds.

#### hsie.wo_range_inaccuracy
- status: **implemented** (WP5): MisCmd.cpp `CP_MISCMD_REPORT_RANGE` -> `cp::hooks::WatchOfficerRange` (pure
  `cp::hsie::WatchOfficerRangeOf`, tested); the km bug fixed by default (`FixWOKmRounding`). WP5.md
- patch / author name: H.sie "WO Range Inaccuracy"
- player effect: the watch officer's spotting reports give ranges rounded to coarse steps (50 m up to 1 km,
  then 100/200/500/1000/2000 m).
- switch: flag[1] 0x63cf01, GWX on
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x513ca3 (17) | MisCmd::ReportContact (sh3commands/InOutCmd/MisCmd.cpp, MATCH) | `fstp [esp+8]; mov ecx,&g_MenuStrings; fld [esp+0x28]; fstp [esp]; push eax` | `jmp 0x6331a2`; the cave runs the same 5 instructions |

- cave code: 0x6331a2-0x6331c5 (+ helper 0x6331e7)
- logic: in the short-form branch, `v = inKm ? hundreds * 0.1f : hundreds * 100.0f; if (flag[1]) v =
  RangeRound(v);` then `sprintf(buf, msg, bearing, v)`. The value is the one printed in "… bearing %.0f,
  range %.0f".
- new state: none
- source home: MisCmd.cpp `MisCmd::ReportContact`, the line
  `sprintf(buf, …, bearing, inKm ? hundreds * 0.1f : hundreds * 100.0f)`.
- ini proposal: `WORangeInaccuracy` bool (default 1)
- test idea: RangeRound on report values (see helper)
- open questions: with inKm == true the value is in km (e.g. 4.5), and the 50-step rounding turns it into
  0. This is a faithful H.sie bug; probably inKm is never set in practice. Apply the rounding before the
  unit conversion in C++, or reproduce it.

#### hsie.wp_range_inaccuracy
- status: **implemented** (WP5): MisTDC.cpp `CP_TDC_OBS_RANGE` -> `cp::hooks::TdcObservedRange` (RangeRoundOf). WP5.md
- patch / author name: H.sie "WP Range Inaccuracy" (weapons officer)
- player effect: the range the weapons officer feeds to the TDC (auto targeting) is rounded to the same
  coarse steps, so torpedo solutions are less exact.
- switch: flag[2] 0x63cf02, GWX on
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x4b76e7 | CTDC::Observe (Mission/MisTDC.cpp, MATCH) | `fstp [esi+0x64]; mov eax,[edi+0x64]` | `jmp 0x6331ca` |

- cave code: 0x6331ca-0x6331e2 (+ 0x6331e7)
- logic: `m_fObsRange = flag[2] ? RangeRound(sqrt(dx²+dy²+dz²)) : sqrt(...)`. This is the non-realistic or
  "full" observation path only.
- source home: MisTDC.cpp `CTDC::Observe`, the line `m_fObsRange = (float)sqrt(...)`.
- ini proposal: `WPRangeInaccuracy` bool (default 1)
- test idea: as for the helper
- open questions: none

#### hsie.radar_fix
- status: **implemented** (WP5): CrewAI.cpp `CP_CREWAI_MANNED` / `CP_CREWAI_UNMAN` -> `cp::hooks::RadarStationManned`
  / `RadarStationOff` (pure `RadarClearMannedOf`, tested). WP5.md
- patch / author name: H.sie "Radar Bugfix"
- player effect:
  - The station handled by CWeaponStations::Aim no longer loses its "manned/on" state when it becomes
    temporarily unusable at shallow depth (waves). It is switched off only once the boat is deeper than a
    type-dependent depth.
  - After every scene load it starts off.
- switch: flag[15] 0x63cf0f, GWX on. Parameter: .pconst 0x63c004 float[4] depth threshold by g_CampaignMode
  (II 12 m, VII 13 m, IX 13.6 m, XXI 16 m). The depth is g_pGuiDials->m_values[0] (depth gauge, metres).
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x4c1127 | CWeaponStations::Aim (Mission/CrewAI.cpp, MATCH) | `mov al,[edi+0x4c]; test al,al` (w->m_bManned) | `jmp 0x6332aa` |
  | 0x4c119d | CWeaponStations::Aim | `je +4; mov byte [edi+0x4c],0` (the off path: `if (w) w->m_bManned = false`) | `jmp 0x63326b` |

- cave code: 0x6332aa-0x6332d6, 0x63326b-0x6332a7
- logic:
  ```
  // after w was fetched (w != 0):
  if (flag[15] && g_hsieRadarInit != 1) { w->m_bManned = false; g_hsieRadarInit = 1; }    // 0x63e16c, once per scene
  ... vanilla test of w->m_bManned / enabled ...
  // off path:
  if (w) {
    if (!flag[15]) w->m_bManned = false;                              // vanilla
    else if (g_pGuiDials->m_values[0] >= depthLimit[g_CampaignMode]) w->m_bManned = false;
    // shallower: the state is kept, the turret is still deactivated (vanilla SetActive(0) above runs)
  }
  ```
- new state: 0x63e16c int "initial switch-off done" (per scene)
- source home: CrewAI.cpp `CWeaponStations::Aim` (MATCH), at `if (w) w->m_bManned = false;` and after the
  w lookup.
- dependencies: none
- ini proposal: `RadarFix` bool (default 1)
- test idea: a pure `ShouldClearManned(flag, depth, mode)`. Depth 10, Type VII -> keep; 14 -> clear.
- open questions: our source calls this class the deck/flak weapon-stations helper (MisFight.h). H.sie's
  option name says radar. Its m_pWeapons shares the CSensorsCtl layout (+0x40 slots, +0x1f8 enabled[10]),
  so it is plausibly the radar station as well. Confirm which object is passed at runtime (MisTargeting.cpp
  451 creates one).

#### hsie.hydrophone_fix
- status: **implemented** (WP5): MisUnits.cpp IsGunManned -> `HydrophoneStation`, Sensors.cpp `CP_SENSORS_ACTIVE` ->
  `HydrophoneSensorActive`, CrewAI.cpp CSpeedTask::Update -> `HydrophoneFollowOrder`, dispatcher `HsieHydrophone`
  (pure `HydrophoneStepOf`, tested). WP5.md
- patch / author name: H.sie "Hydrophone Fix"
- player effect: the hydrophone is deaf while the boat is near the surface or running its diesels. Follow
  orders (follow nearest sound contact / warship) are cancelled. It recovers 10 s after the condition ends.
- switch: flag[5] 0x63cf05, GWX off. The deaf condition 0x63e164 is computed in hsie-c's per-frame routine
  (0x635215-0x635290):
  - depth <= .pconst 0x63c014 {7.7, 9, 9.5, 8.5} m by type, or
  - g_547080 (the diesel-room crew swap = surfaced/diesel state) and |0x63e1d4| > 0.01

  It stays at 1 until 10 consecutive 1 s ticks without the condition.
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x4bc060 | CGunTargeting::IsGunManned (Mission/MisUnits.cpp, MATCH) | `mov eax,[ecx+8]; test eax,eax` | `jmp 0x633529` (stores m_nGun, then the vanilla code) |
  | 0x51829b | CSensorsCtl::UpdateSensorStates (Sensors/Sensors.cpp, MATCH) | `m_bSensorActive[i] = true` | `jmp 0x63353d` |
  | 0x4c3e80 | CSpeedTask::Update (Mission/CrewAI.cpp, MATCH) | `mov eax,[ecx+8]; cmp eax,0x125` | `jmp 0x633575` |

- cave code: 0x633529-0x633538, 0x63353d-0x633570, 0x633575-0x63359a
- logic:
  ```
  // IsGunManned: really "is sensor m_nGun of the hydrophone station active". CMenu::Update calls it via
  // sub->m_pGuns to colour the hydrophone commands 0x124-0x126; m_pStations has the CSensorsCtl layout.
  g_hsieHydroSensor = this->m_nGun;                   // 0x63e15c, recorded on every call (no flag test)
  // UpdateSensorStates, per sensor i:
  m_bSensorActive[i] = (flag[5] && i == g_hsieHydroSensor && g_hsieHydroDeaf != 0) ? false : true;
  // CSpeedTask::Update (the hydrophone follow task; m_nOrder 0x125/0x126):
  if (flag[5] && g_hsieHydroDeaf == 1) m_nOrder = 0;   // cancels "follow nearest" orders
  if (m_nOrder >= 0x125 && m_nOrder <= 0x126) Execute(...);   // vanilla
  ```
- new state:
  - 0x63e15c int hydrophone sensor index (per scene)
  - 0x63e164 int deaf flag (hsie-c)
  - 0x63e160 int recovery counter (hsie-c)
- source home:
  - Sensors.cpp UpdateSensorStates (the `m_bSensorActive[i] = true;` line)
  - CrewAI.cpp CSpeedTask::Update
  - in C++ the hydrophone index is better taken from the sensor type (SENSOR_HYDROPHONE) than from the
    menu-side capture
- dependencies: the hsie-c per-frame condition
- ini proposal: `HydrophoneFix` bool (default 0 = GWX)
- test idea: UpdateSensorStates with a fake deaf flag clears only the hydrophone slot
- open questions:
  - What 0x63e1d4 is (hsie-c: probably a speed or rpm delta).
  - Our names CGunTargeting/IsGunManned and CSpeedTask are misleading for these objects.

#### hsie.war_news
- status: **implemented** (WP5): CampaignRadioMessages.cpp `CP_WARNEWS_TC_STOP` (the shared tail's two copies) ->
  `cp::hooks::WarNewsKeepTC`. WP5.md
- patch / author name: H.sie "War News Fix"
- player effect: campaign radio messages (war news) no longer drop time compression to 1x.
- switch: flag[14] 0x63cf0e, GWX on
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x4c910c | CRadioMessageList::Update (Mission/CampaignRadioMessages.cpp, MATCH) | `push 1; call [edx+0x1c]` = `GetTimeComprManager()->SetTimeCompr(1, 1.0f)` | `jmp 0x63324d` |

- cave code: 0x63324d-0x633264
- logic: `if (!flag[14]) GetTimeComprManager()->SetTimeCompr(1, 1.0f); else` discard the already-pushed 1.0f
  (add esp,4). This is the shared tail after ShowRadioMessage, so both message kinds (m_n04 == 1 and others)
  are affected.
- source home: CampaignRadioMessages.cpp `CRadioMessageList::Update`, the two
  `GetTimeComprManager()->SetTimeCompr(1, 1.0f)` statements (one is an inlined copy at line 460).
- ini proposal: `WarNewsNoTimeComprStop` bool (default 1)
- test idea: none (a call guard)
- open questions: none

#### hsie.external_torpedo_reload (command lockout part)
- status: **implemented** (WP5): SH3Commands.cpp `CP_RELOAD_LOCKOUT` -> `cp::hooks::DiveCommandBlocked` (pure
  `DiveLockoutOf`, tested); the index-0 quirk fixed by default (`FixReloadLockoutIndex`). WP5.md
- patch / author name: H.sie "External Torpedo Reload". The state machine itself is in the per-frame routine
  (hsie-c, 0x63541e-0x6355e5).
- player effect: while external torpedoes are being reloaded (state 1) or during the forced wait after an
  alarm (state 2), the dive commands are blocked:
  - Set_depth 162, Dive 164, Periscope_depth 166, Snorkel_depth 167, Crash_dive 173
  - A crash dive during reloading raises the alarm request.
  - In state 2 the officer answers "We must wait %2.0f minutes to dive."
- switch: implicitly flag[8] 0x63cf08 (GWX on). The state is only set by the per-frame code under that flag;
  this hook does not test the flag.
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x50f01c | SH3Commands::Action (sh3commands/SH3Commands.cpp, MATCH), in the execute loop | `mov edi,[SH3Commands::s_pCmdList]` | `jmp 0x633492` |

- cave code: 0x633492-0x633522
- logic: before dispatching queued command i to the handler list:
  ```
  h = s_pCmdList;
  if (g_hsieReload == 1 || g_hsieReload == 2) {               // 0x63e140
    int c = m_cmds[1][0] & 0xff;                               // NOTE: always element 0, low byte only
    if (c == 0xa4 || c == 0xa6 || c == 0xa7 || c == 0xa2 || c == 0xad) {
      if (c == 0xad && g_hsieReload == 1) g_hsieAlarm = 1;     // 0x63e14c, the per-frame code then goes to state 2
      h = NULL;                                                // the command is not executed by any handler
      if (g_hsieReload == 2)
        HsieReportA(2, 4823, 1.0f + g_hsieWaitSec / 60.0f);    // 0x63e148 int seconds left
    }
  }
  ```
- new state (all per scene, owned by hsie-c):
  - 0x63e140 int reload state (0 idle, 1 reloading, 2 alarm wait, 3 bad weather)
  - 0x63e148 int wait seconds
  - 0x63e14c int alarm request
- source home: SH3Commands.cpp `SH3Commands::Action`, the dispatch loop `for (i …) for (h = s_pCmdList; …)
  h->Execute(m_cmds[1][i], …)`. The lockout should test m_cmds[1][i] (the C++ fix of H.sie's index-0
  quirk; or reproduce it).
- dependencies: hsie-c's reload state machine; menu string 4823; station 2 messages
- ini proposal: part of `ExternalTorpedoReload` bool (default 1)
- test idea: a pure `IsDiveCommandBlocked(state, cmd)`, plus the alarm latch
- open questions:
  - In the original, if any later command in the same frame is a dive command, it still executes unless
    element 0 is one.
  - Commands carrying high flag bits whose low byte matches are blocked too.

#### hsie.torpedo_failure
- status: **implemented** (WP5): SubCmd.cpp AimTorpedo `CP_SUBCMD_AIMTORPEDO` -> `cp::hooks::TorpedoLaunchDepth` (pure
  `DudProbabilityOf`, tested). WP5.md
- patch / author name: H.sie "Torpedo Failure Fix"
- player effect: each fired torpedo may fail (a dud running deep at 25 m).
  - The probability depends on the pistol (impact or magnetic), the date (before Jun 1940, before Jun 1942,
    later) and the set running depth versus the sea state.
  - Running shallower than wind/4 metres fails at 98 %.
  - Between wind/4 and 0.4*wind the probability blends linearly down to the date rate.
- switch: flag[18] 0x63cf12, GWX off. Parameters:
  - Val3-Val5 0x63c084/88/8c impact rates (<6/40, <6/42, >6/42); Val6-Val8 0x63c090/94/98 magnetic.
    GWX ini 0.25 0.10 0.03 0.15 0.10 0.02 (the GWX .pconst defaults differ; the ini is effective).
  - 0x63c09c = 0.98 shallow-run failure rate
  - 0x63c07c = 0.25 and 0x63c080 = 0.4 wind multipliers
  - 0x63c0a0 = 0: the "Dud torpedoes" message switch. It is 0 in both images, so there is no message.
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x510a90 | SubCmd::AimGun (sh3commands/InOutCmd/SubCmd.cpp, MATCH) | `push ebx; mov ebx,[esp+8]` | `jmp 0x63404a` |

- cave code: 0x63404a-0x6340a7, 0x6340ac-0x634144, 0x634149-0x63418b, 0x6371fd-0x63722a
  (+ 0x637033, 0x6371d4)
- logic:
  - AimGun(sub, index, runSpeed, depthBits, angle, p6, spread) is the torpedo launch.
    - Our parameter `target` is fed from `*(int*)&tdc->m_fTorpSpeed`, which is really the torpedo depth:
      CMD_Set_torpedo_depth calls SetTorpSpeed.
    ```
    if (flag[18]) {
      int day = HsieDayNumber();
      int magnetic = TorpPistolBit(index);          // 0x634149: g_pSubWeapon->[0]->m_2c->entries[index].object->[+0xe8]->byte[+0x24] & 1 (0 if any pointer is null)
      float wind = g_hsieWind;                      // 0x63e100 (weather snapshot)
      float rate = table[magnetic*3 + (day >= 1245 ? 2 : day >= 525 ? 1 : 0)];
      float lo = wind * 0.25f, hi = wind * 0.4f, d = depth;   // compared as raw float bits (unsigned), valid for d,lo,hi >= 0
      float p = d < lo ? 0.98f : d > hi ? rate : 0.98f - (0.98f - rate) * (d - lo) / (hi - lo);
      bool dud = (bits(p) != 0) && RandomFloat(0.0f, 1.0f) <= p;   // 0x417ee0
      if (dud) {
        depthArg = 25.0f;                           // the torpedo runs at 25 m
        if (*(int*)0x63c0a0) HsieReportB(1, 2320, 0);   // "Dud torpedoes", disabled
      }
    }
    // vanilla AimGun continues with the (possibly changed) depth argument
    ```
- new state: none of its own (reads the weather snapshot)
- source home: SubCmd.cpp `SubCmd::AimGun` (MATCH), or better its two callers in ExecuteCmd before
  `AimGun(m_sub, first/i, …, *(int*)&tdc->m_fTorpSpeed, …)`.
- dependencies: hsie.act (Val3-8); the weather snapshot (wind)
- ini proposal: `TorpedoFailure` bool (default 0 = GWX); six floats `DudImpactPre0640`, `DudImpactPre0642`,
  `DudImpactLate`, `DudMagneticPre0640`, `DudMagneticPre0642`, `DudMagneticLate` (0..1; defaults = GWX
  hsie.ini values); `DudShallowRate` 0.98; `DudMessage` bool 0.
- test idea: a pure `DudProbability(depth, wind, magnetic, day, table)`. Wind 10, depth 2 -> 0.98; depth 3
  -> 0.98 - (0.98 - r) * 0.5/1.5; depth 5 -> r.
- open questions: confirm that entries[index].object+0xe8 ->+0x24 is the pistol (impact 0 / magnetic 1). Our
  CTDC::SetTorpedoFlag writes the same byte under the name m_pWire->m_bActive, so our naming is suspect
  there as well.

#### hsie.pistol_switch_all_tubes
- status: **implemented** (WP5): SubCmd.cpp `CP_SUBCMD_SET_PISTOL` -> `cp::hooks::PistolAllSelectedTubes` (pure
  `PistolAllSelectedTubesOf`, tested on a fake tube set), then vanilla's SetTorpedoFlag. WP5.md
- patch / author name: H.sie (no option; part of the torpedo pistol handling)
- player effect: switching the torpedo pistol (impact/magnetic) applies to every selected tube, not only to
  the first selected tube.
- switch: always on (no switch)
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x512e67 | SubCmd::ExecuteCmd (SubCmd.cpp, MATCH), case CMD_Set_torpedo_pistol | `call CTDC::SetTorpedoFlag` | `call 0x633fcc` |

- cave code: 0x633fcc-0x634024, 0x634029-0x634043
- logic (thiscall on the CTDC, 1 arg v, `ret 4`):
  ```
  for (int t = 0; t <= 5; t++) {
    if (!(g_pSubWeapon->[0]->[+0x30] & (1 << t))) continue;   // 0x634029: tube selection bit mask
    WeaponSystem* ws = this->[+0x2c];                         // the same pointer vanilla uses
    if (!ws) continue;
    obj = ws->entries[t].object; if (!obj || !obj->[+0xe8]) continue;
    obj->[+0xe8]->byte[+0x24] = (v == 1);                     // pistol
  }
  return false;                                               // al = 0 (vanilla returns true when set; the caller ignores it)
  ```
  Vanilla: only `GetTorpedo(GetNextTube(-1))`. The cave clobbers edi and ebp without restoring them, but the
  caller pops both right after the call, so this is harmless.
- new state: none
- source home: MisTDC.cpp `CTDC::SetTorpedoFlag` (MATCH; currently "first selected tube's torpedo,
  m_pWire->m_bActive = v == 1"). Add a loop variant used by ExecuteCmd.
- ini proposal: `PistolAllSelectedTubes` bool (default 1)
- test idea: a fake tube set with mask 0b101 -> tubes 0 and 2 changed
- open questions: whether g_pSubWeapon->[0]->+0x30 is the same mask GetNextTube reads (likely).

#### hsie.helper.marker_units (collection of off-map marker units)
- status: **implemented** (WP3): `cp::hooks::MarkerUnitCandidate(index, unit, x, z)` (pure `MarkerStep`, tested;
  FixWolfpackDuplicateMarkers); called from Mission/MisUnits.cpp UpdateUnits' first unit loop, right after the
  `DistanceToPlayer(unit)` call that the patch hooked (WP5, `CP_MISUNITS_MARKER`)
- patch / author name: H.sie, infrastructure for the BdU / wolfpack radio features (the consumer is
  0x633cef in the SendContactReport chain, hsie-b)
- player effect: none by itself
- switch: always on (no switch)
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x4b9c36 | CMisUnitsConfig::DistanceToPlayer (Mission/MisUnits.cpp, MATCH) | `fld [edx+8]; fsub [eax+8]` | `jmp 0x633d9a` |

- cave code: 0x633d9a-0x633e1c
- logic: only when called from UpdateUnits (return address 0x4bb902). ebp is UpdateUnits' unit loop index
  i, edx the CUnit*.
  ```
  if (ret == 0x4bb902 && g_hsieMkPass < 2) {          // 0x63e184
    if (i == 0) {
      if (++g_hsieMkPass >= 2) goto done;
      g_hsieMkPass = 1; g_hsieMkCount = 0;           // 0x63e188
    }
    if (g_hsieMkCount < 12 && unit->pos.x(+8, double) == -10000000.0 && unit->pos.z(+0x10, double) == 7000000.0)
      g_hsieMk[g_hsieMkCount++] = unit;              // 0x63e190[12]
  }
  done: vanilla distance computation
  ```
  So during the first full UpdateUnits pass after a scene load, it collects up to 12 mission units placed
  at the magic off-map position (X = -1e7, Z = 7e6). The .pconst doubles are 0x63c808 = -1e7 and
  0x63c800 = 7e6.
- new state: 0x63e184 int pass counter, 0x63e188 int count, 0x63e190-0x63e1bf CUnit*[12] (per scene)
- source home: MisUnits.cpp `CMisUnitsConfig::UpdateUnits` loop (better than DistanceToPlayer): collect the
  marker units on the first pass.
- dependencies: campaign layers with such marker units (GWX/H.sie campaign files)
- ini proposal: none (enabled with the consuming feature)
- test idea: a unit list with 2 markers -> the array holds them; the second pass adds nothing.
- open questions: the meaning of the marker units is for hsie-b.

---

### Features named in the brief that are NOT in this assignment
I found no code in my hooks/caves for these:
- Move 1WO to bridge: flag[10], the per-frame routine at 0x635294 (hsie-c)
- CrashDive Blues: flag[7]
- Periscope fix and snorkel fix: flags 4 and 3
- Fog Warning (string 4818) and night vision: hsie-c, and the dll agent for the night vision factor
- Collision damage: Val17

Crash-dive-related text (4822 "Alaaaarm! We must wait…") belongs to the external reload state machine (hsie-c).

### Changes noticed that belong to other groups
- 0x635000 (CGameSim::Action hook): 1 s accumulator 0x63e12c, calling the per-frame routine 0x635049 (hsie-c).
- Stiebler's persistent .pdata 0x63ff00-0x63ff0f and the "Null" text at 0x63ff10: preserved by the modified
  init. Stiebler's state 0x63f000-0x63f0ff: zeroed per scene in GWX.
- 0x63e000 = 0x02180000: a GWX layer edit (layer2 offset 0x150002).
- hsie.act checks the "1.6B1" signature at 0x63cc02 (dll agent).

### Coverage (assignment -> feature id)
| range (inclusive) | feature |
|---|---|
| 0x633000-0x633011 | hsie.version_string |
| 0x63303e-0x633118 | hsie.helper.weather_snapshot |
| 0x63311f-0x633131 | hsie.oxygen_supply (activity level) |
| 0x633132-0x633153 | hsie.realistic_repair (Decay) |
| 0x633156-0x633178, 0x63317b-0x63319b | hsie.realistic_repair (FormatHours) |
| 0x6331a2-0x6331c5 | hsie.wo_range_inaccuracy |
| 0x6331ca-0x6331e2 | hsie.wp_range_inaccuracy |
| 0x6331e7-0x633246 | hsie.helper.range_round |
| 0x63324d-0x633264 | hsie.war_news |
| 0x63326b-0x6332a7, 0x6332aa-0x6332d6 | hsie.radar_fix |
| 0x6332dd-0x63340f, 0x633414-0x63348b | hsie.oxygen_supply |
| 0x633492-0x633522 | hsie.external_torpedo_reload (command lockout) |
| 0x633529-0x633538, 0x63353d-0x633570, 0x633575-0x63359a | hsie.hydrophone_fix |
| 0x6335a1-0x63373e, 0x633743-0x6337a0 | hsie.u_tanker |
| 0x633d9a-0x633e1c | hsie.helper.marker_units |
| 0x633f91-0x633fb0 (GWX; HSIE 0x633f91-0x633fc5) | hsie.helper.state_init |
| 0x633fb1-0x633fcb | dead (int3 + remnants of H.sie's second loop) |
| 0x633fcc-0x634024, 0x634029-0x634043 | hsie.pistol_switch_all_tubes |
| 0x63404a-0x6340a7, 0x6340ac-0x634144, 0x634149-0x63418b, 0x6371fd-0x63722a | hsie.torpedo_failure |
| 0x637000-0x63702c, 0x6371d4-0x6371f6 | hsie.helper.report |
| 0x637033-0x637087 | hsie.helper.day_number |
| 0x6370f4-0x63712c | hsie.helper.random |

Every gap between these ranges is int3 (0xcc) padding. No byte of the assignment is unattributed.


---

# H.sie B: radio, BdU messages, wolfpack (and Stiebler's BdU rewrite)

Scope: hooks 0x491b0a, 0x491ba7 (CRadioReports::Update), 0x492a8d, 0x492b3c, 0x492b4a, 0x492b7e, 0x492cf4
(CRadioReports::SendContactReport) and every cave reached from them; the unreached block 0x637153-0x6371a8.
All functions hooked here are MATCH in our source (silenthunter3\src\Menu\RadioReports.cpp).
HSIE image and GWX image are byte-identical in every range of this assignment except the BdU block
0x634192-0x634413 (Stiebler rewrite, see stiebler.bdu_message_improvement).

Common facts used below:
- `Random32()` = Kernel.dll `?Random32@@YAIXZ` through IAT 0x51d57c (our Kernel/Kernel.h `Random32`), raw 32-bit.
- String ids are en_menu.txt ids: 0x1064 = 4196, 0x12e2 = 4834, 0x12e3 = 4835 ... 0x131c = 4892.
- `g_crew` = SCrewRec[121] at 0x5f6238 (0xe4 bytes each; SH3/GameShared.h, game/gameinfo_decls.h field names
  for the crew-file view). H.sie stores its persistent state in record **g_crew[1]** (0x5f631c), see
  hsie.helper.savegame_store.
- `.pdata` 0x63e100-0x63fefc is zeroed on every CGameSim::LoadScene by H.sie cave 0x633f91 (hook 0x4d7fe0,
  another agent's group) -> every 0x63e1xx variable here is reset at mission start / savegame load.

---

#### hsie.helper.savegame_store
- status: **implemented** (WP3) as kept by the user decision (crew record 1, GWX save compatibility): `HsieSaved`
  (CommunityPatchState.h), `cp::core::Saved()`
- patch / author name: H.sie V16B1, the "store data in the savegame" method credited by H.sie (used by BDU
  Messages and Wolfpack Mod).
- player effect: none by itself; lets the BdU/wolfpack state survive save/load and (for the BdU tonnage) patrols.
- switch: always on (implicit).
- hooks: none of its own. Mechanism: the state lives in four int fields of crew record 1, which vanilla
  CGameInfo::SaveCrewFile 0x4e0cc0 / LoadCrewFile 0x4e0770 (game/gameinfo.cpp, also SaveCrewTemplate 0x4e15f0)
  write/read as ints of section `[CREW_MEMBER_1]` of the crew file that every career save / in-mission save
  contains (callers CareerUtils.cpp 1119, PageLoadCareer 655, PageLoadInMission 206, PageSaveInGame 236).
  | VA | field (crew-file key) | H.sie meaning |
  | 0x5f6360 | g_crew[1].m_type (+0x44, "Type") | pending BdU reply string id for the next contact-report reply (0 = none) |
  | 0x5f6364 | g_crew[1].m_grade (+0x48, "Grad") | BdU: net tonnage at the last BdU patrol-report reply |
  | 0x5f6374 | g_crew[1].m_58 (+0x58, "HealthStatus") | wolfpack episode word (count / required / fail bit) |
  | 0x5f6380 | g_crew[1].m_rank (+0x64, "Rank") | wolfpack: day index of the end of the last episode |
- cave code: none (addresses referenced from the caves below; no other GWX/HSIE code writes them).
- logic: plain loads/stores of those ints.
- new state: the four fields above; they DO survive save/load (crew file) and also survive across patrols.
- source home: n/a; in our C++ give these values their own savegame keys (e.g. a `[COMMUNITY_PATCHES]` section in
  the crew file or the mission save) instead of reusing crew record 1.
- dependencies: assumes crew record 1 is never a real crew member. Record 1 is officer post 1 (category 1, one of
  the single-post rooms per docs/mechanics/crew-barracks.md); vanilla reads record 1 in
  CPageBarracks::ShowQualPage 0x41b5a2 (tests g_crew[1].id at 0x5f6354, then reads g_crew[1].grade 0x5f6364) and
  moves records in MoveToCareer 0x426237 / DropCrew 0x42d940 (memmove of record i+1 to i). If post 1 is ever
  occupied, H.sie overwrites that man's Type/Grad/HealthStatus/Rank (and LoadCrewFile reads qualifications only
  when Type != 0, SpecialAbility when Type == 2). Not verified in-game whether post 1 is always empty.
- ini proposal: none (internal); implementation should NOT reuse g_crew[1].
- test idea: serialize/deserialize round trip of the four values through the chosen save keys.
- open questions: whether record 1 is ever occupied on any boat type (if so this is a real H.sie bug).

#### hsie.helper.random / chance / day_index / player_unit / in_rect (shared helpers used here)
- status: **implemented** (WP3: `cp::core::Random` / `Chance` / `RandomChance` / `DayNumber`, CPHsieCore*.cpp;
  the player-unit and rectangle tests in the features that use them)
- patch / author name: H.sie V16B1 helpers (637033 and 6370f4 are also called from other H.sie caves, e.g. 0x6335a1).
- switch: n/a.
- cave code and logic:
  - 0x637033-0x637087 `int DayIndex()`: `(g_pSim->m_time.wYear - 1939) * 360 + (wMonth - 1) * 30 + wDay`
    (g_pSim+0x82c SYSTEMTIME; 16-bit imul, 360-day years, 30-day months). 1940-08-20 = 590 etc.
  - 0x6370f4-0x63712c `unsigned Random(int n)` (stdcall, ret 4): `if (n <= 0) n = 1; r = rol(Random32(),
    g_pSim->m_time.wMilliseconds(+0x83a) & 31); return r % n` (unsigned div).
  - 0x637133-0x63714c `bool Chance(int pct)` (stdcall): `return Random(100) < pct` (signed compare, 0/1 in eax).
  - 0x6370d8-0x6370ed `void* PlayerUnit()`: `base = (IAT 0x51d940 value = StateMachine.dll
    ??1CGraphElem@SME@@UAE@XZ, RVA 0x1230) & 0xffff0000` (= StateMachine.dll module base, preferred 0x10000000);
    `return (*(void***)(base + 0x10d24))[0]->+0xc`. StateMachine.dll+0x10d24 is, in our StateMachine.cpp layout,
    the first-pointer word of `SME::s_condActions_0` (std::vector<ActionEntry>, 0x10010d20); so the chain is
    "first registered condition action, its +0xc member". The result is used as an object with double x at +8
    and double z at +0x10 (the CUnit / CEarthCoords layout of SimData/SimData.h `m_dX`, `m_dZ`) and is the
    reference position of the player -> semantically the player's mission CUnit. In C++ use
    CMisUnitsConfig::m_pPlayerUnit (+0x88). The pointer chain itself is unverified at runtime.
  - 0x63708e-0x6370d1 `bool InRect(int zmin, int xmax, int zmax, int xmin)` (stdcall, ret 0x10; args in push
    order reversed): `p = PlayerUnit(); x = fistp(p->m_dX); z = fistp(p->m_dZ);
    return x >= xmin && x <= xmax && z >= zmin && z <= zmax` (signed ints, metres).
- new state: none.
- source home: new helper file for community patches (e.g. SH3/CommunityPatches.cpp).
- test idea: DayIndex(1943-05-01) == 1561; Random/Chance with an injected RNG.

#### hsie.bdu_messages
- status: **implemented** (WP6): `cp::hooks::BdUReply` (CPHsieRadio.cpp), pure `cp::radio::BdUReplyOf`
  (CPHsieRadioCalc.cpp); hook `CP_RADIO_BDU_REPLY` in Menu/RadioReports.cpp; Fix `FixBdUHullMessage`. WP6.md.
- patch / author name: H.sie V16B1 "BDU Messages".
- player effect: BdU's answer to a patrol report (vanilla: one of 3 fixed answers 4197/4198/4199) becomes one of
  28 answers (4835-4862) chosen by the tonnage sunk since the previous answer, the tonnage category reached,
  hull state and fuel, with random variants; "Well done, return to base" (4199) stays vanilla.
- switch: 0x63cf0d HSIE_FLAG[13] "BDU Messages", GWX 0xFF. No parameters (constants in .pconst, below).
- hooks:
  | hook VA | our function | original | patch |
  | 0x491ba7 | CRadioReports::Update (Menu/RadioReports.cpp, MATCH) | `push eax; call CMenuStrings::GetString` (eax = MSTATE->m_54 + 0x1065, ecx = &g_MenuStrings) | `jmp 0x634192; nop` |
- cave code (H.sie original, HSIE image): 0x634192-0x6342fc (main), 0x634301-0x634397 (collect), 0x63439c-0x6343cf
  (category), 0x6343d4-0x6343e0 (mask), int3 padding between. GWX (Stiebler-modified) layout: 0x634192-0x634324,
  0x634329-0x6343c5, 0x6343ca-0x6343fd, 0x634402-0x63440e.
- logic (H.sie original; the hook runs where Update shows the BdU answer to a patrol report, i.e. after
  `m_48 != m_nPatrolReports && minutes > 10` and either `minutes > 60` or `RandomInt(100) <= 5`, radio on):
  ```
  int id = ms->m_54 + 0x1065;                       // eax at the hook
  if (flag[0x63cf0d] == 0xFF && (id == 0x1065 || id == 0x1066)) {   // not for 0x1067 ("return to base")
      // collect (0x634301):
      int ton  = ms->m_2804 - ms->m_2800 - ms->m_2808;   // Allied - Neutral - Axis tonnage (string 582 order)
      int last = g_crew[1].m_grade;                       // 0x5f6364, tonnage at previous BdU answer
      int lastCat = Cat(last), curCat = Cat(ton);         // dl, dh
      bool hull = hullObj->m_hull(+0xb8) / hullObj->m_maxHull(+0xb4) < 0.5f;   // 0x63c418
      bool fuel = sub->m_360 / sub->m_358 < 0.333333f;    // 0x63c414 (doubles; = Dials slot 34, fuel gauge)
      int dmgFuel = (hull << 8) | fuel;                   // ebx (HSIE)
      // main:
      if ((Random32() & 15) == 0) { id = 4836; goto done; }        // "Error in transmission" (1/16)
      int delta = ton - last;
      g_crew[1].m_grade = ton;                                      // H.sie: remember current tonnage
      if (dmgFuel && (Random32() & 1) == 0) { id = 4837; goto done; }   // "Start return!" (1/2)
      if (delta > 0) {
          if (curCat > lastCat && curCat >= 2) { id = 4838 + curCat - 2; goto done; }  // new category 4838..4842
          if ((Random32() & 7) == 0) goto ack;                      // 1/8 plain acknowledgement
          if (delta >= 15000) id = 4843 + (Random32() & 1);
          else if (delta >= 10000) id = 4845 + (Random32() & 1);
          else if (delta >= 5000)  id = 4847 + (Random32() & 3);
          else if (delta < 2000) goto ack;
          else if ((Random32() & 3) == 0) goto ack;                 // 2000..4999: 3/4 -> 4847..4850
          else id = 4847 + (Random32() & 3);
          goto done;
      }
      if (delta < 0 && ton < 0) { id = 4835; goto done; }         // "Only sink hostile ships, you amateur!"
      if (dmgFuel) goto ack;
      r = Random32(); mask = (2 << curCat) - 1;                    // helper 0x6343d4 (esi)
      if ((r & mask) == 0) { id = 4859 + (Random32() & 3); goto done; }   // "be more aggressive" 1/2^(curCat+1)
  ack: id = 4851 + (Random32() & 7);                               // 4851..4858
  done: ;
  }
  ShowRadioMessage(..., g_MenuStrings.GetString(id), ...);         // continues at 0x491bad
  ```
  `Cat(t)` (0x63439c): `t < 1000 ? 0 : 1 + clamp(t / 20000, 0, 5)` (0x63ca00 = int 20000) -> 0 (<1000),
  1 (1000-19999), 2 (20000-39999), 3, 4, 5, 6 (>=100000). The hull object is reached by
  `g_pSim+0xc4 (engine scene) -> +0x2240 (root sector, Kernel.h) -> +0x24 (its first controller) -> +0x4c`, an object
  with the SHullInfo layout (game/gameinfo_decls.h: +0xb4 m_maxHull, +0xb8 m_hull); in C++ use the player's hull
  object as CGameInfo::UpdateHull does (model FindByID(0, 0x3420f55b)). The fuel object is
  `g_pGuiDials->m_4` (Dials.cpp SDialsSubV / SubCmd_decls.h Submarine): `m_360 / m_358` is Dials slot 34 (fuel).
  FPU compare via fnstsw C0, so NaN counts as "low". Random32 is used directly (not Random()).
- new state: g_crew[1].m_grade 0x5f6364 (int, init = crew-file value, 0 for new careers; saved, survives
  patrols -> at the first answer of a new patrol `delta` is negative and lastCat is the previous patrol's category).
- source home: Menu/RadioReports.cpp CRadioReports::Update (MATCH), the second block: "if (on) { id =
  m_54 + 0x1065; ShowRadioMessage(... GetString(id) ...) }" in both the >60 min and the 5 % branches (both reach the
  single hooked call site in the binary). Add `id = BdUReply(id)` before GetString.
- dependencies: menu strings 4835-4862 (H.sie en_menu/de_menu additions; present in GWX en_menu.txt).
- ini proposal: `HSIE_BdUMessages` bool, default 1 (GWX), off = vanilla.
- test idea: pure function `BdUReply(id, ton, last, hullFrac, fuelFrac, rng)` -> (id, newLast); table tests on
  category boundaries 999/1000/19999/20000/100000, delta bands 1999/2000/4999/5000/9999/10000/14999/15000.
- open questions: none for the logic. H.sie's tonnage memory is per career, not per patrol (looks unintended).

#### stiebler.bdu_message_improvement
- status: **implemented** (WP6) as the runtime option `[Stiebler] BdUMessageImprovement` inside
  `cp::radio::BdUReplyOf`; the damaged-hull id is `BdUHullMessageId`. WP6.md.
- patch / author name: Stiebler 4C "BdU message improvement" (congratulations by whole-patrol tonnage).
- player effect: tonnage congratulations and tonnage-band messages are graded on the whole patrol's net
  tonnage at every patrol report instead of the tonnage since the previous BdU answer; acknowledgement odds and the
  damage/fuel answer are also changed (below).
- switch: **patch-time, not a runtime flag.** 0x63df08 STIEBLER_FLAG[8] (GWX 0xFF, HSIE 0x00) is never read by any
  code in GWX or HSIE (searched the whole images for the dword 0x0063df08: no reference). Stiebler's option
  selector writes the alternative bytes into H.sie's cave; the flag byte only records the selector state. GWX =
  option on. Whether the selector's "off" restores exactly the H.sie bytes is not known (assume yes).
- hooks: none of its own; rewrites H.sie's cave (diff 0x63419b, 0x6341ae, 0x6341b5, 0x6341c6 = relocated branch
  displacements; 0x6341d2-0x6341d4 and 0x6341d8-0x6343f5 rewritten; 0x6343f9-0x634413 new tail).
- cave code: GWX 0x634192-0x634324, 0x634329-0x6343c5, 0x6343ca-0x6343fd, 0x634402-0x63440e.
- logic (differences from hsie.bdu_messages, everything else identical):
  1. `g_crew[1].m_grade = 0` instead of `= ton` (0x6341d2). Hence `last` is 0 from the second answer on: lastCat = 0,
     `delta = ton` (whole patrol net tonnage). Congratulation 4838+curCat-2 is given at EVERY answer while the patrol
     total is >= 20000 t (curCat >= 2), not only when a new category is reached; "be more aggressive" only while
     the patrol total is <= 0. (The very first answer after loading an H.sie-era save still uses the stored value.)
  2. Damage/fuel word: `dmgFuel = (hull << 16) | (fuel << 8)`; on the 1/2 roll: `id = (dmgFuel == 0x100) ? 4837
     : 4834`, i.e. fuel low with hull OK -> "Start return!", hull < 50 % (with or without low fuel) -> string
     4834. **4834 does not exist in GWX en_menu.txt** (CMenuStrings::GetString returns the "" default) -> an empty
     BdU message. Probably Stiebler intended a hull-damage text; GWX never shipped it.
  3. Plain acknowledgement shortcut with delta > 0: `(Random32() & 3) == 0` (1/4) instead of `& 7` (1/8).
  4. Band 2000-4999 t: `(Random32() & 1) == 0` -> 4847..4850 else ack (1/2) instead of 3/4.
- new state: same field 0x5f6364 (now always 0 after use).
- source home: same as hsie.bdu_messages (a branch inside BdUReply).
- dependencies: hsie.bdu_messages on; string 4834 (missing in GWX: add one or map to 4837).
- ini proposal: `Stiebler_BdUMessageImprovement` bool, default 1 (GWX), off = H.sie behaviour. Optional
  `BdUHullMessageId` int, default 4834 (GWX) so a text can be supplied.
- test idea: same pure function with a `stiebler` flag; check last is reset and the 0x100 / 0x10000 split.
- open questions: wording of the intended 4834 text; whether changes 2-4 belong to the option or to Stiebler's
  base patch (they are in the same rewritten block, so treat them as part of the option).

#### hsie.wolfpack
- status: exe part **implemented** (WP6): hooks in CPWolfpack.cpp (`CP_RADIO_*` macros in Menu/RadioReports.cpp),
  pure state machine `cp::wolfpack::StepOf` (CPWolfpackCalc.cpp); marker units WP3. Found in WP6: the
  50-report forced launch is dead code in the cave (`cmp al,0x32` after `and eax,0x10000`): Fix
  `FixWolfpackForcedLaunch` (default 1); the gap thresholds also abort a just-started episode (about 82 %):
  possible fix `FixWolfpackFirstReportAbort` (default 0). SH3Sim's hsie.wolfpack_sensor stays in GWX's DLL. WP6.md.
- patch / author name: H.sie V16B1 "Wolfpack Mod".
- player effect: contact reports can be sent hourly (min. 55 min) instead of every 12 h; for convoys the
  reported course/speed are the values the player set on the TDC dials. Every contact report advances a
  wolfpack episode: BdU answers (4863-4892) ask for more homing reports, and once enough reports have been sent
  (at night, weather permitting) up to 4 AI U-boats (mission units Wolf1..Wolf12 from Campaign_SCR.mis) are moved
  25 km ahead of the player along the convoy course; availability depends on date (Aug 1940 - Sep 1943), sea area,
  convoy speed and chance. Episode state survives savegames.
- switch: 0x63cf10 HSIE_FLAG[16] "Wolfpack Mod", GWX 0xFF. Sub-option hsie.wolfpack_less_reports (0x63cf11).
  Constants (.pconst, no ini): 0x63c444 13.0f (max convoy speed kn), 0x63c440 12.0f and 0x63c454 37.0f (pack
  bearing offsets deg), 0x63c408 0.0174533f (deg->rad), 0x63c808 double -10,000,000.0 and 0x63c800 double
  7,000,000.0 (parking position x / z of the pack units), push-immediates 25000.0f (0x46c35000, pack distance m).
- hooks:
  | hook VA | our function | original | patch |
  | 0x491b0a | CRadioReports::Update (MATCH) | `push 0x1064` (BdU answer to a contact report, 3 %-per-call branch only) | `jmp 0x633f36` |
  | 0x492a8d | CRadioReports::SendContactReport (MATCH) | `add esp,0x10; cmp eax,0x2d0` (minutes since last report vs 720) | `jmp 0x633f09; nop x3` |
  | 0x492b3c | SendContactReport | `je 0x492b67` (skip contact unless `c->m_flags & 1`) | `nop nop` |
  | 0x492b4a | SendContactReport | `ja 0x492b67` (skip contact if `now - c->m_time > 300` s) | `nop nop` |
  | 0x492b7e | SendContactReport | `push ebp; push 0x1068` (start of report text, list non-empty) | `jmp 0x633a20; nop` |
  | 0x492cf4 | SendContactReport | `push edi; lea edx,[esp+0x38]` (convoy line, fmt 0x106a) | `jmp 0x633f62` |
  | (0x4b9c36) | CMisUnitsConfig::DistanceToPlayer (Mission/MisUnits.cpp, MATCH) | `fld [edx+8]; fsub [eax+8]` | `jmp 0x633d9a; nop` (NOT in my assignment list but it is the pack-unit registration of this feature; documented here, coordinator please match with the owner) |
  | (0x4d7fe0) | CGameSim::LoadScene (game/scene.cpp, MATCH) | -- | cave 0x633f91 zeroes .pdata 0x63e100-0x63fefc (other agent; resets the volatile wolfpack state) |
  The two nops (0x492b3c, 0x492b4a) are unconditional (not gated by the flag) in both HSIE and GWX.
- cave code: 0x633f36-0x633f5d, 0x633f09-0x633f31, 0x633a20-0x633a38, 0x633a3d-0x633c46, 0x633c4b-0x633cea,
  0x633cef-0x633d95, 0x633e21-0x633ea0, 0x633ea5-0x633edf, 0x633ee4-0x633f04, 0x633f62-0x633f8a,
  (0x633d9a-0x633e1c registration), helpers 0x63708e-0x6370d1, 0x6370d8-0x6370ed, 0x637133-0x63714c,
  0x637033-0x637087, 0x6370f4-0x63712c.
- logic:
  ```
  // --- 0x633f36, Update, contact-report answer (only the "minutes in (10,360] && on && RandomInt(100)<=2" branch;
  //     the >360 min branch at 0x491ad3 still shows vanilla 0x1064). NOT gated by the flag.
  id = g_crew[1].m_type ? g_crew[1].m_type : 0x1064;  g_crew[1].m_type = 0;   // (cleared only if it was set)

  // --- 0x633f09, SendContactReport, only evaluated when ms->m_nReports != 0
  m = MinutesBetweenDates(ms->m_lastDate, ms->m_lastTime, date, time);
  if (flag16) { g_minSinceLastReport /*0x63e180*/ = m; if (m < 55) return; }  else if (m < 720) return;

  // --- 0x492b3c / 0x492b4a: contact filter loses `(c->m_flags & 1)` and `now - c->m_time <= 300`; kept:
  //     !m_11c, !m_110, warship-or-merchant class (0..13, 100..104), enemy side, m_10c >= 1.

  // --- 0x633a20 (list non-empty, before the header text): if (flag16) WolfpackStep();

  // --- 0x633f62, each convoy line (class not 0..13, fmt 0x106a "Convoy sighted ... speed %d ... course %d"):
  if (flag16) { speedArg = fistp(g_pGuiDials->m_values[28]);   // +0x80, TDC target speed dial (tdc->m_fSpeed)
                courseArg = fistp(g_pGuiDials->m_values[24]); } // +0x70, TDC dial our Dials.cpp calls tdc->m_fBearing,
                // used by H.sie as the convoy course the player entered. fistp = round-to-nearest (vanilla truncates).
                // Task-force lines (fmt 0x106b) are unchanged.

  // --- 0x633a3d WolfpackStep()  (S = g_crew[1].m_58: bits 0-7 count, 8-15 required, bit 16 fail;
  //     D = g_crew[1].m_rank = day index of last episode end; all string ids decimal)
  if (g_63e17c /*never written: always 0*/) goto launch;
  if (dial[28] > 13.0f) { pending = 4863 + Random(4); return; }          // convoy too fast, no reset
  if (DayIndex() - D < 3) { pending = 4863 + Random(4); return; }         // 3-day cooldown, no reset
  if (S == 0 || g_minSinceLastReport >= 1440) {                            // new episode
      if (!Available()) { pending = 4863 + Random(4); goto reset; }        // -> also restarts the cooldown
      n = flag17 ? 11 : 23;
      S = ((Random(n) + 2) << 8) | (PackFails() << 16);                    // required 2..12 (GWX) or 2..24
  }
  S++;                                                                      // count this report
  if ((signed char)count >= (signed char)required) {
      if (S & 0x10000) { pending = 4889 + Random(4); goto reset; }         // contact to pack lost / attack alone
      if (count >= 50 || AttackTime()) {
  launch: if (PlacePack() <= 0) pending = 4885 + Random(4);                // pack can't come
          else                  pending = 4881 + Random(4);                // pack assembled, attack tonight
          goto reset;
      }
  }
  // still shadowing: abort chance
  p = 2 + (g_63e104 > 9) + (g_63e104 > 12) + (g_63e104 > 14)              // 0x63e104 = (int)g_pSim->m_3d0
        + 20 * ((m > 181) + (m > 300) + (m > 480) + (m > 720));            // m = g_minSinceLastReport
  if (Chance(p)) { pending = 4885 + Random(4); goto reset; }
  pending = (signed char)count <= 1 ? 4867 + Random(4)                     // first report: you are contact holder
                                    : 4871 + Random(10);                   // continue hourly transmissions
  return;
  reset: S = 0; D = DayIndex(); return;
  // pending = g_crew[1].m_type (0x5f6360), shown later by the 0x633f36 hook as BdU's answer.

  // Available() 0x633e21:
  if (g_packCount /*0x63e188*/ <= 0) return 0;
  pct = 80;
  if (!InRect(z 5,000,000..8,000,000, x -6,000,000..-1,400,000)) {         // North Atlantic
      pct = 40;
      if (!InRect(z 3,200,000..5,000,000, x -6,000,000..-1,400,000)) return 0;   // mid Atlantic
  }
  d = DayIndex();
  if (d < 590) return 0;                       // before ~20 Aug 1940
  else if (d < 1275) pct /= 2;                 // until ~15 Jul 1942
  else if (d < 1560) ;                         // until ~end Apr 1943: full
  else if (d < 1710) pct /= 2;                 // until ~end Sep 1943
  else return 0;                               // later: no packs
  return Chance(pct);

  // PackFails() 0x633ea5: d = DayIndex(); pct = d < 1455 ? 5 : d < 1605 ? 40 : 80;  return Chance(pct);
  //   (1455 ~ 15 Jan 1943, 1605 ~ 15 Jun 1943)
  // AttackTime() 0x633ee4: return g_63e118 < 3 && !IsPeriscopeRaised();
  //   g_63e118 = int copy of CMission(m_7e4)+0x275c (weather state, MisFight.cpp comment), written by H.sie's
  //   CGameSim::IsInRange cave 0x63303e (other agent). IsPeriscopeRaised 0x473850 (PeriscopeState.cpp, MATCH) tests
  //   g_pGame->m_sim->m_80c (+0x94) >= 0; scene.h names sim+0x80c the Sky's "Sun" object, so this is "sun above the
  //   horizon" -> AttackTime = night and weather < 3.

  // PlacePack() 0x633c4b: p = PlayerUnit(); c = dial[24];   n = 0;
  //   for a in (c+12, c-12, c+37, c-37): n += PlaceOne(a, 25000.0f, p);   return n;
  // PlaceOne(deg, dist, p) 0x633cef:
  //   if (g_regPhase /*0x63e184*/ < 2 || g_packCount <= 0) return 0;
  //   u = g_packUnits[g_packCount - 1] /*0x63e190[]*/; if (!u) return 0;
  //   if (u->m_dX != -10,000,000.0 || u->m_dZ != 7,000,000.0) return 0;   // already moved
  //   u->m_dX = sin(deg*pi/180) * dist + p->m_dX;  u->m_dZ = cos(deg*pi/180) * dist + p->m_dZ;
  //   g_packCount--; return 1;                        // heading/speed of the unit are left unchanged

  // Registration 0x633d9a (hook in DistanceToPlayer; edx = unit, eax = m_pPlayerUnit; only when the call comes
  // from CMisUnitsConfig::UpdateUnits' unit loop, return address 0x4bb902, ebp = loop index i):
  if (ret == 0x4bb902 && g_regPhase < 2) {
      if (i == 0) { if (++g_regPhase >= 2) goto orig; g_regPhase = 1; g_packCount = 0; }
      if (g_packCount < 12 && unit->m_dX == -10,000,000.0 && unit->m_dZ == 7,000,000.0)
          g_packUnits[g_packCount++] = unit;
  }
  orig: original distance code.
  ```
  How the AI subs are steered: no AI orders are given. The pack are 12 ordinary mission units of GWX
  Campaign_SCR.mis, `[Unit 7419]`..`[Unit 7430]`, Name=Wolf1..Wolf12, Class=SSTypeVIIF, Type=200, German, Side=2,
  dates 1939-07-01..1945-12-31, parked at Long=-10000000 Lat=7000000, speed 0, heading 0, no waypoints. The cave
  finds them by that exact parking position (not by name) during the first UpdateUnits pass after a scene load
  (only non-persistent units in their time window reach DistanceToPlayer) and later rewrites their CUnit
  m_dX/m_dZ; being then 25 km from the player (< 34 km spawn radius of UpdateUnits) they are spawned as normal
  AI U-boats and act on their own AI. 12 units = at most 3 full packs per loaded scene; moved units are not
  re-registered (no longer at the parking spot).
  RNG: Random() (= rotated Random32 mod n) and Chance() for all wolfpack rolls.
  Timers: 55 min minimum between reports, episode continues only if the previous report was < 24 h ago, 3-day
  cooldown after any episode end (including a failed availability roll), abort chance grows +20 % at >181, >300,
  >480, >720 min gaps, forced launch after 50 reports.
- new state:
  | addr | type | meaning | init | survives save/load |
  | 0x5f6360 g_crew[1].m_type | int | pending BdU answer id | crew file | yes (crew file "Type") |
  | 0x5f6374 g_crew[1].m_58 | int | episode word (count, required, fail bit16) | crew file | yes ("HealthStatus") |
  | 0x5f6380 g_crew[1].m_rank | int | DayIndex of last episode end (cooldown) | crew file | yes ("Rank") |
  | 0x63e17c | int | "launch now" override; never written by any code -> always 0 | 0 | zeroed at LoadScene |
  | 0x63e180 | int | minutes between the previous and this contact report (only set when m_nReports != 0) | 0 | no (LoadScene) |
  | 0x63e184 | int | registration phase 0 / 1 collecting / 2 done | 0 | no |
  | 0x63e188 | int | number of registered, not yet placed pack units | 0 | no |
  | 0x63e190[12] | CUnit* | registered pack units | 0 | no |
  Read-only from other H.sie features: 0x63e104 (int)g_pSim->m_3d0 (probably wind speed m/s; written by the
  IsInRange cave 0x63309d), 0x63e118 (weather int, 0x633073). Coordinator: match these with hsie-c / the owner of
  0x63303e and 0x633f91.
- source home: Menu/RadioReports.cpp CRadioReports::SendContactReport (MATCH): "if (ms->m_nReports && minutes <
  720) return" (interval), the contact filter "(c->m_flags & 1) && now - c->m_time <= 300", before
  "sprintf(header, ... GetString(0x1068))" (WolfpackStep), the convoy line "GetString(0x106a) ... (int)c->m_speed,
  (int)c->m_heading" (TDC values); CRadioReports::Update first block, the "RandomInt(100) <= 2" branch
  "ShowRadioMessage(... GetString(0x1064) ...)"; Mission/MisUnits.cpp CMisUnitsConfig::UpdateUnits (MATCH) unit
  loop for registration (better than hooking DistanceToPlayer); reset of the volatile state in
  game/scene.cpp CGameSim::LoadScene.
- dependencies: menu strings 4863-4892 (in GWX en_menu.txt); Campaign_SCR.mis Wolf1..Wolf12 units at the parking
  position (GWX data); hsie.helper.savegame_store; 0x63e104/0x63e118 producers (other H.sie features, active
  regardless of their own flags? - check with that agent); TDC dial slots 24/28 of CGuiDials.
- ini proposal: `HSIE_WolfpackMod` bool, default 1 (GWX), off = vanilla (12 h interval, vanilla filter, vanilla
  texts). Optional floats/ints with GWX defaults: `WolfpackMaxConvoySpeed` 13.0, `WolfpackPackDistance` 25000.0,
  `WolfpackMinReportMinutes` 55, `WolfpackCooldownDays` 3.
- test idea: pure state machine `WolfpackStep(state, inputs{speed, dayIndex, minutes, wind, weather, isDay,
  playerPos, rng}) -> (state, pendingId, placements)`; scripted RNG sequences for each exit; `Available()` table over
  the rectangle edges and dates 589/590/1274/1275/1559/1560/1709/1710; PlaceOne geometry (course 0 -> dz = 25000).
- open questions: the exact StateMachine.dll pointer chain for the player unit (0x6370d8) is unverified;
  meaning of g_pSim->m_3d0 (wind?) and CMission+0x275c scale (other agent); whether H.sie's selector also removes
  the two unconditional nops when Wolfpack is off (in our C++ tie them to the flag). Registration quirk: if mission
  unit 0 never reaches DistanceToPlayer (persistent or outside its time window) the phase never advances and the
  same parked units are appended again on every pass until 12 entries (duplicates); PlaceOne then returns 0 for a
  duplicate already moved, so a pack may be smaller than 4.

#### hsie.wolfpack_less_reports
- status: **implemented** (WP6, `StepInput::lessReports` in `cp::wolfpack::StepOf`). WP6.md.
- patch / author name: H.sie V16B1 "Wolfpk less contact reports".
- player effect: a wolfpack needs 2-12 homing reports instead of 2-24 before it can attack.
- switch: 0x63cf11 HSIE_FLAG[17], GWX 0xFF (HSIE reference image: off).
- hooks: none (read inside WolfpackStep).
- cave code: 0x633aa1-0x633ab4 (inside hsie.wolfpack).
- logic: `required = Random(flag17 == 0xFF ? 11 : 23) + 2`.
- new state: none.
- source home: the wolfpack state machine.
- dependencies: hsie.wolfpack.
- ini proposal: `HSIE_WolfpackLessReports` bool, default 1 (GWX), off = 0.
- test idea: required range with RNG stub returning 0 and n-1.
- open questions: none.

#### unreached block 0x637153-0x6371a8 (dead code)
- No reference in GWX or HSIE: no absolute dword 0x00637153 anywhere in either image, no rel32 call/jmp/jcc and no
  rel8 branch from outside into 0x637134-0x6371a7 (the only hit, "jcc8 at 0x6371bc", is a byte inside the
  `mov eax,[0x51d678]` of 0x6371bb, not an instruction). Identical in HSIE -> H.sie leftover.
- Content: `sign = 1; f = g_pGuiDials->m_4->m_props(+0x320)->[0]; if (f < 0) sign = -1; if (|f| > *ebx)
  s_pCmdList->m_4->+0x84 ->vtbl[+0xa4](sign * *ebx, -1); ret` (limit passed in ebx; leaves one FPU register on the
  stack when not clamping). It is an earlier register-argument version of the live 0x637231 (called from the
  per-frame routine 0x635049, agent hsie-c: clamps a shaft/propulsion order to a limit). Not part of this group;
  no implementation needed.

#### Coverage
| range | feature |
| 0x491b0a hook, 0x633f36-0x633f5d | hsie.wolfpack (pending BdU answer) |
| 0x491ba7 hook, GWX 0x634192-0x634324 / HSIE 0x634192-0x6342fc | hsie.bdu_messages (+ stiebler diffs) |
| GWX 0x634329-0x6343c5 / HSIE 0x634301-0x634397 | hsie.bdu_messages collect (+ stiebler bit layout) |
| GWX 0x6343ca-0x6343fd / HSIE 0x63439c-0x6343cf | hsie.bdu_messages Cat() |
| GWX 0x634402-0x63440e / HSIE 0x6343d4-0x6343e0 | hsie.bdu_messages mask helper |
| GWX diffs 0x63419b..0x634413 | stiebler.bdu_message_improvement |
| 0x492a8d hook, 0x633f09-0x633f31 | hsie.wolfpack (report interval) |
| 0x492b3c, 0x492b4a nops | hsie.wolfpack (contact filter) |
| 0x492b7e hook, 0x633a20-0x633a38 | hsie.wolfpack (entry) |
| 0x633a3d-0x633c46 | hsie.wolfpack state machine (0x633aa1-0x633ab4 hsie.wolfpack_less_reports) |
| 0x633c4b-0x633cea, 0x633cef-0x633d95 | hsie.wolfpack PlacePack / PlaceOne |
| 0x633e21-0x633ea0, 0x633ea5-0x633edf, 0x633ee4-0x633f04 | hsie.wolfpack Available / PackFails / AttackTime |
| 0x492cf4 hook, 0x633f62-0x633f8a | hsie.wolfpack (TDC course/speed in convoy line) |
| 0x63708e-0x6370d1, 0x6370d8-0x6370ed, 0x637133-0x63714c | hsie.helper (in_rect, player_unit, chance) |
| 0x637153-0x6371a8 | dead code (hsie-c's helm/propulsion clamp family) |
Unattributed bytes: none. int3 padding between routines not listed.

Changes belonging to other groups noticed: hook 0x4b9c36 (CMisUnitsConfig::DistanceToPlayer, cave 0x633d9a, the
wolfpack registration, documented above); CGameSim::LoadScene cave 0x633f91 (.pdata zeroing); CGameSim::IsInRange
cave 0x63303e (producer of 0x63e104/0x63e118/0x63e108/0x63e10c/0x63e110/0x63e114); helpers 0x637033/0x6370f4 are
also used by the CPageFinal::Message cave 0x6335a1.


---

# H.sie C: the once-per-second dispatcher (CGameSim::Action)

Scope: hook 0x4d7190 -> gate cave 0x635000-0x635044 -> dispatcher 0x635049-0x6357ee and helpers 0x6357f5,
0x635818, 0x6371a8, 0x637231 (plus 0x6371d4 / 0x6371fd, which the dispatcher calls; they are listed under
0x63404a in caves.txt). Every instruction is covered below. GWX and H.sie V16B1 bytes of 0x635000-0x6357f0
and of all helpers are identical except 0x63504b-0x63504f (H.sie: 5 nops; GWX/Stiebler 4C: `call 0x638df4`).

**Result in brief.** The routine is NOT where Oxygen consumption, Bad Weather, Battery, Night Vision,
U-tanker or Wolfpack timers live. It contains, in this order: Stiebler's call, a telegraph sampler, Diesel
Damage, Hydrophone, Move 1WO to bridge, Internal Reload messages, External Reload state machine, CrashDive
Blues, Fog Warning, Periscopes, Snorkelling, and an O2 activity level feed that has no switch (the O2
consumption itself is in the CPageBarracks::UpdateWatch cave 0x6332dd, which another agent covers). The
other features in the brief's list have no instruction in this routine.

Conventions used below:
- `SUB` = `(Submarine*)g_pGuiDials->m_4` (the player boat. SubCmd_decls.h `Submarine`. CGuiDials::m_4 at +4).
  The helper 0x637231 reaches the same object as `((SubCmd*)s_pCmdList->next)->m_sub`.
- `TEL` = `SUB->m_telegraph->m_fSpeed` (SubTelegraph +0x00, ordered speed -1..1, sign = ahead/astern).
- `DEPTH` = `g_pGuiDials->m_values[0]` (+0x10, keel depth in m, Dials.cpp slot 0).
- `TCM` = `GetTimeComprManager()` (0x50eccc thunk -> Utils). `TCM+8` is `CTimeComprManager::m_fCompr` (the
  requested compression. The interface pointer is the object +0x24, verified in Utils.dll: GetTimeComprManager
  returns 0x10010d8c, GetTimeCompr(>=15) reads 0x10010d90 = m_fPrevCompr, so +8 = 0x10010d94 = m_fCompr).
  `GetTimeCompr(0x12)` = m_fPrevCompr (the effective compression, as CGameSim::Action uses it).
- `Report(st, id, v)` = helper 0x6371d4 = `OrdersQueue::Report(st, id, -1, v)` (0x516b20, AI_SM_Actions.cpp:
  sprintf(GetString(id), (double)(int)v), posted to the message box under station st).
- `RandomFloat(lo,hi)` = 0x417ee0 (PageBarracks.cpp, `(hi-lo)*Random32()*2^-32+lo`, Kernel Random32).
- Table lookups `[g_CampaignMode*4 + T]`: g_CampaignMode 0x5f603c = boat class 0 II, 1 VII, 2 IX, 3 XXI.
- All float constants were read from the GWX image (identical in the H.sie image unless noted).

---

#### hsie.helper.per_second_gate
- status: **implemented** (WP3): scene.cpp Action entry -> `cp::hooks::SceneActionBegin(dt)` (pure `PerSecondStep`, tested)
- patch / author: H.sie V16B1 (infrastructure for all features below).
- player effect: none by itself. It runs the dispatcher about once per real second.
- switch: always on (no switch).
- hooks:

| hook VA | our function | original | patch |
|---|---|---|---|
| 0x4d7190 (5 bytes) | CGameSim::Action (game/scene.cpp, MATCH) | `mov al, byte ptr [g_bSceneDirty]` (a0 44 66 56 00) | `jmp 0x635000` |

- cave code: 0x635000-0x635044 (0x635045-0x635048 int3 padding).
- logic:
  ```
  // at function entry, before vanilla's first instruction
  s_acc(0x63e12c) += *(float*)(esp+8);       // see note on esp+8
  if (s_acc >= 1.0f) {                         // fld1; fcompi; ja skip  -> runs when !(1.0 > acc)
      s_acc = 0.0f;                            // reset, not subtract (the remainder is lost)
      if (g_pGuiDials && g_pOwnContact) HsieDispatcher();   // call 0x635049
  }
  // replayed instruction: mov ax, word ptr [0x566644]   (AL = g_bSceneDirty. AH gets byte 0x566645,
  //   harmless: vanilla next does sub esp,0x10; test al,al and later overwrites AX with fnstsw)
  jmp 0x4d7195
  ```
  esp+8 note: at the hook (function entry) [esp+4] is Action's dt and [esp+8] is a slot in the caller's frame.
  In the normal call path, CPageGame::Action (0x44c460) calls `m_sim->Action(dt)` at 0x44c761 with
  [esp] = its saved EDI. CPageGame::Action is called from MenuItem::Action's child loop (0x4cc7e2
  `push edi; call [edx+0x24]`, edi = that loop's dt). So [esp+8] holds the same frame dt (real time,
  not compressed) as Action's own argument. The C++ version should use `dt` (Action's argument). It differs
  only for exotic callers, e.g. Action(0.001f) while time is stopped, where the original still adds the menu
  dt. The gate runs BEFORE vanilla's early return (`!g_bSceneDirty && dt != 0 && TC == TC[0]`), so the
  dispatcher also runs on frames that vanilla then skips.
- new state: 0x63e12c float accumulator (init 0). LoadScene cave 0x633f91 zeroes all of 0x63e100-0x63feff on
  every CGameSim::LoadScene, so no state of this routine is saved or survives a load.
- source home: game/scene.cpp `CGameSim::Action(float dt)` line ~1356 (MATCH). Insert as the very first
  statement, before `if (!g_bSceneDirty && dt != 0.0f && GetTimeCompr(0x12) == GetTimeCompr(0)) return;`:
  `CommunityPatches::PerSecond(dt);` (accumulator, reset to 0 at >= 1.0, guarded by g_pGuiDials && g_pOwnContact).
- test idea: feed dt sequences and check the call count (e.g. 0.3 x 4 -> one call at the 4th frame, acc reset to 0).
- open questions: none for the gate. Implementers should keep the "reset to 0" behaviour (drift is part of
  the original timing).

#### hsie.helper.dispatcher (0x635049-0x6357ee)
- status: **implemented** (WP3): `PerSecond()` in CPHsieCore.cpp, in this order; the telegraph sampler is WP3's,
  every feature block is an entry point of CPHooks.h (stubs in the owners' TUs: WP4 / WP5 / WP7 / WP8)
- `pushal; pushfd` ... `popfd; popal; ret`. Every block starts with 3 nops (patch slots, no effect).
- Order of evaluation (the C++ function must keep it):
  1. 0x63504b `call 0x638df4`: **Stiebler 4C per-frame routine** (GWX only. H.sie had 5 nops here. It is the
     first thing in the dispatcher. 0x638df4 = pushal; if g_pGuiDials: call 0x638750, call 0x638dca; popal;
     analysed by stiebler-b). 0x635050-0x635051 two nops.
  2. 0x635052-0x63506c telegraph sampler (no switch): `s_prevTel(0x63e1d8) = s_curTel(0x63e1d4);
     s_curTel = TEL` (raw dword copy). Runs even when the Diesel switch is off. s_curTel is also used by Hydrophone.
  3. Diesel Damage Fix (flag 19) 0x635073-0x635211
  4. Hydrophone Fix (flag 5) 0x635212-0x635290
  5. Move 1WO to bridge (flag 10) 0x635291-0x6353ac
  6. Internal Torpedo Reload messages (flag 9) 0x6353ad-0x63541a
  7. External Torpedo Reload state machine (flag 8) 0x63541b-0x6355e4
  8. CrashDive Blues Bugfix (flag 7) 0x6355e5-0x63561b
  9. Fog Warning (flag 6) 0x63561c-0x635695
  10. Periscopes Fix (flag 4) 0x635696-0x63572b
  11. Snorkelling Fix (flag 3) 0x63572c-0x63579f
  12. O2 activity level feed (no switch) 0x6357a0-0x6357eb
- Recommended C++: one function `HsiePerSecond()` with these blocks in this order, each gated by its ini bool.

#### hsie.helper.telegraph_cap (0x637231)
- status: **implemented** (WP3): `cp::core::CapTelegraph(limit)` (pure `TelegraphCapOf`, tested), on g_pGuiDials->m_4
- `CapTelegraph(float limit)` (stdcall, ret 4, preserves eax/ecx/edx):
  ```
  t = TEL; neg = (t < 0.0f);
  if (limit >= fabs(t)) return;                    // jae skip
  v = neg ? -limit : limit;
  Submarine* s = ((SubCmd*)SH3Commands::s_pCmdList->next)->m_sub;   // [[0x6307bc]+4]+0x84
  s->SetThrottle(v, -1);                           // vtable +0xa4 = slot 41 (SubCmd_decls.h)
  ```
  This assumes that the second handler in s_pCmdList is SubCmd (registration order). C++ should take the
  SubCmd handler via FindCmdHandler(SubCmd::CLASS_ID) or use SUB directly.
- 0x637153-0x6371a1 (in uncovered.txt) is an older variant of the same routine that is never reached:
  `fabs(TEL) > [ebx] -> SetThrottle(sign*[ebx]...)`. It is dead code and needs no port.

#### hsie.helper.pow / one_minus (0x6371a8, 0x635818, 0x6357f5, 0x6371fd)
- status: **implemented** (WP3) except CountDamage (diesel-only, WP5): `cp::core::AtLeastOnceOf` (tested),
  `RandomChance`; Pow is the CRT pow (imported as _CIpow)
- 0x6371a8 `Pow(float x, float y)` (stdcall 8): returns `pow((double)x, (double)y)` in ST0. The address of
  MSVCR71 `pow` is computed as `[IAT atol 0x51d678] - 0xdd50`. Verified against GWX\msvcr71.dll: atol RVA
  0x11d80, minus 0xdd50 gives 0x4030 = `pow`. This only works with that exact msvcr71 build. C++: `pow()`.
- 0x635818 `AtLeastOnce(float p, float n)` = `1 - pow(1 - p, n)` (probability of at least one success in n trials).
- 0x6357f5 `CountDamage(float d)` (stdcall 4, operates on caller's EBX/EBP): bit-exact compare:
  `d == 0.0f` -> nothing. `d == 1.0f` -> ebp++ (destroyed). Otherwise ebx++ (damaged).
- 0x6371fd `RandomChance(float p)` (stdcall 4): returns `p == 0 ? 0 : (RandomFloat(0,1) <= p)` (and ZF = !result).

---

#### hsie.diesel_damage
- status: **implemented** (WP5): dispatcher `cp::hooks::HsieDieselDamage` (CPHsieSensors.cpp; pure `DieselCountOf`,
  `DieselProbabilityOf`, `DieselPerRealSecondOf`, `DieselEngineOf`, `DieselDamageOf`, tested). WP5.md
- patch / author: H.sie V16B1 "Diesel Damage Fix".
- player effect: running the diesels at flank on the surface can damage a diesel engine at random. The
  chance depends on throttle and on how many engines are already damaged. A hit drops TC to 1, and the
  chief engineer warns. Ordering flank produces an acknowledgement message.
- switch: 0x63cf13 (flag 19), GWX value **off** (0x00). H.sie test image: on. Parameters (hsie.ini via
  hsie.act, floats): Val9 0x63c0a4 p_dso 2e-4 (base probability per game second at full throttle). Val10
  0x63c0a8 1e-6 (threshold below which no roll is made). Val11/12/13 0x63c0ac/b0/b4 factor for 0/1/2 damaged
  engines (1/4/8). Val14/15/16 0x63c0b8/bc/c0 throttle exponent for 0/1/2 damaged engines (200/20/10).
  Constant 0x63c464 = 0.0.
- hooks: none of its own (dispatcher).
- cave code: 0x635073-0x635211, helpers 0x6357f5, 0x635818, 0x6371a8, 0x6371fd, 0x6371d4.
- logic:
  ```
  if (flag19 != 0xFF) goto end;                         // (lastTC is then not updated)
  if (g_547080 == 1) {                                  // PageBarracks.cpp: engine-room swap state, true = diesel room manned (surface layout)
      if (s_curTel == 1.0f && s_prevTel != 1.0f)        // bit compares
          Report(0, 4894 /*LI: everything we've got*/, 0);
      if (TCM->m_fCompr == s_lastTC(0x63e1d0)) {         // no roll in the second after a TC change (bit compare)
        if (g_pGuiDials->m_values[2] + m_values[3] >= 0.0f) {   // +0x18/+0x1c shaft rpm: not going astern
          float* e0 = SUB->m_30c[0]; float* e1 = SUB->m_30c[1];  // Submarine +0x30c -> {float*, float*}: damage of the 2 diesels (0 intact .. 1 destroyed; inferred)
          int nDam = 0, nDest = 0;  CountDamage(*e0); CountDamage(*e1);
          double p = pow(s_curTel, Val14[nDam]) * Val11[nDam] * Val9;   // Val14[i] = 0x63c0b8+4i, Val11[i] = 0x63c0ac+4i
          if (p > Val10) {
              float tc = TCM->m_fCompr;
              if (tc != 1.0f) p = 1 - pow(1 - (float)p, tc);   // 0x635818, per real second = tc game seconds
              if (RandomFloat(0, 1) < p && nDest < 2) {
                  float* e = e1;
                  if (nDest == 1)      { if (*e1 == 1.0f) e = e0; }       // the engine that is not destroyed
                  else if (*e1 == *e0) { if (RandomChance(0.5f)) e = e0; } // equal: 50/50
                  else if (*e0 >= *e1) e = e0;                            // otherwise the more damaged one
                  float dmg = nDam == 0 ? RandomFloat(0.01f, 0.59f) : RandomFloat(0.3f, 1.0f);
                  *e = min(*e + dmg, 1.0f);                               // fcomi/fcmovnb
                  TCM->m_fCompr = 1.0f;                                   // direct write into Utils' manager
                  if (*e != 1.0f) Report(0, 4893 /*LI: cut power or risk breakdown*/, 0);
              }
          }
        }
      }
  }
  s_lastTC = TCM->m_fCompr;                             // 0x635204 (reached on every path inside the switch)
  end:
  ```
  The roll uses s_curTel (the telegraph sampled this second). With exponent 200, only TEL near 1.0
  matters (0.9^200 = 7e-10 < Val10). Astern is excluded by the rpm test. Constants: 0.5 (0x3f000000),
  0.01 (0x3c23d70a), 0.59 (0x3f170a3d), 0.3 (0x3e99999a), 1.0. Note: when nDest == 1, nDam counts only the
  surviving engine's state (0 if it is intact).
- RNG: RandomFloat (Kernel Random32) up to 3 calls: the roll, the optional 50/50, the damage amount.
- new state: 0x63e1d4 s_curTel, 0x63e1d8 s_prevTel (float bits, shared with Hydrophone). 0x63e1d0 s_lastTC
  (float bits). All are init 0, zeroed on LoadScene, not saved.
- game members: CGuiDials::m_values[2], [3] (+0x18/+0x1c), m_4. Submarine::m_telegraph (+0x320),
  Submarine +0x30c (unnamed in our headers: pointer to two float* engine damage values; H.sie's use implies
  diesel 0/1 damage). g_547080 (PageBarracks.cpp bool). CTimeComprManager::m_fCompr. Strings 4893, 4894
  (en_menu.txt: the LI warns about a breakdown / acknowledges flank. Note: outside the 4814-4891 block).
- source home: new code called from CGameSim::Action (scene.cpp). Writing TC: use
  `GetTimeComprManager()->vf06(1, ...)`/SetTimeCompr equivalent, or a documented raw write of m_fCompr. H.sie
  writes the field directly, which bypasses the manager's limits and network sync.
- dependencies: hsie.act (Val9-Val16 overwritten from hsie.ini at run time). Menu strings 4893, 4894.
- ini proposal: `DieselDamageFix` bool (GWX 0). `DieselPdso` float 2e-4 (0..1e-2). `DieselPThreshold`
  float 1e-6. `DieselFactor0/1/2` float 1/4/8. `DieselExp0/1/2` float 200/20/10.
- test idea: pure function `DieselRoll(tel, e0, e1, tc, r1, r2, r3, params) -> (which, newDamage, tcReset,
  msg)`. Check p(1.0, 0 dmg) = 2e-4, p(0.9) below the threshold, tc = 8 -> 1-(1-2e-4)^8, the selection rules.
- open questions: the exact meaning of Submarine+0x30c and +0x30c[0]/[1] is inferred from the code (two
  engine damage floats). g_547080 is used as "diesels in use". Its exact semantics are inferred in
  PageBarracks.cpp (SwapWatch).

#### hsie.hydrophone
- status: **implemented** (WP5): dispatcher `cp::hooks::HsieHydrophone` (pure `HydrophoneStepOf`, tested). WP5.md
- patch / author: H.sie "Hydrophone Fix".
- player effect: the hydrophone is deaf at or above hydrophone depth (it is out of the water or in surface
  noise) and while the diesels run. It needs 10 s of quiet submerged running before it works again.
- switch: 0x63cf05 (flag 5), GWX **off**. Table 0x63c014 float[4] by boat class = {7.7, 9.0, 9.5, 8.5} m (depth
  where the hydrophone becomes usable). Constant 0x63c404 = 0.01 (telegraph dead band).
- cave code: 0x635212-0x635290 (this routine's part). Consumers: 0x63353d (CSensorsCtl::UpdateSensorStates
  hook 0x51829b) and 0x633575 (CSpeedTask::Update hook 0x4c3e80), with 0x63e15c recorded at 0x633529
  (CGunTargeting::IsGunManned hook 0x4bc060). These are other agents' hooks, summarised for context only.
- logic:
  ```
  if (flag5 == 0xFF) {
      bool reset = !(DEPTH > Tab14[g_CampaignMode])            // depth <= table: shallow
                || (g_547080 != 0 && fabs(s_curTel) > 0.01f); // diesels in use and engines turning
      if (reset) s_hydCnt(0x63e160) = -1;
      s_hydCnt++;                                               // unsigned compare below
      if (s_hydCnt >= 10) { s_hydDeaf(0x63e164) = 0; s_hydCnt = 10; }
      else                 s_hydDeaf = 1;
  }
  ```
  Consumers: when flag5 is on and s_hydDeaf != 0, UpdateSensorStates writes sensor-state byte 0 (off) for the
  sensor whose id matches 0x63e15c instead of 1. When s_hydDeaf == 1, CSpeedTask::Update zeroes the task's
  [ecx+8] before its 0x125 test.
- new state: 0x63e160 int counter, 0x63e164 int deaf flag (0/1). Init 0, zeroed on LoadScene, not saved.
  Note: after a load s_hydDeaf = 0 until the first dispatcher run.
- source home: dispatcher. Consumers in Sensors/Sensors.cpp CSensorsCtl::UpdateSensorStates (MATCH) and
  Mission/CrewAI.cpp CSpeedTask::Update (MATCH).
- ini proposal: `HydrophoneFix` bool (GWX 0). `HydrophoneDepthII/VII/IX/XXI` float 7.7/9/9.5/8.5.
  `HydrophoneQuietSeconds` int 10.
- test idea: a state-machine step function `(depth, mode, dieselRoom, tel, cnt) -> (cnt, deaf)`. 10 deep,
  quiet steps -> deaf goes 1 ... 1, then 0 at the 10th.
- open questions: none for this block.

#### hsie.move_1wo_to_bridge
- status: **implemented** (WP4): dispatcher entry `cp::hooks::HsieMove1WOToBridge` (pure `Move1WOZoneOf`,
  `Move1WOSourceOf`, tested); docs/community-patches/WP4.md
- patch / author: H.sie "Move 1WO to bridge".
- player effect: on surfacing, if the bridge watch officer post is empty, an officer from the crew quarters
  officer posts is moved there automatically (unless the conning-tower zone is badly damaged). If the crew
  page is open, it is refreshed.
- switch: 0x63cf0a (flag 10), GWX **on**. Constant 0x63c41c = 0.9 (zone damage limit).
- cave code: 0x635291-0x6353ac.
- logic:
  ```
  if (flag10 == 0xFF) {
      CPageBarracks* pb = (CPageBarracks*)g_pGame->m_100;       // CGame +0x100 = page 0x67000000
      uint8 cur = (uint8)pb->m_1d38[0]->m_state;                // MenuItem +0x8c, low byte. ShowOfficerButtons(on) sets it (bridge category shown = surfaced)
      uint8 prev = s_bridge(0x63e134); s_bridge = cur;
      if (cur == 1 && prev == 0 && g_crew[0].id == -1) {        // bridge officer post (record 0) empty
          SZoneNode* n = (SZoneNode*)g_FullSelNodes;
          SDamageZone* z = n->next->m_zone;                     // 2nd node's zone
          int d = (int)z - (int)n->m_zone; if ((d ^ (d >> 31)) >= 0x1000) z = n->m_zone;   // "abs" via cdq/xor (off by one for negatives), unsigned compare
          if (z->m_damage < 0.9f) {
              int src = g_crew[8].id != -1 ? 8 : g_crew[9].id != -1 ? 9 : -1;   // officer posts 8/9 = crew quarters (categories 6/7)
              if (src >= 0) {
                  g_crew[0] = g_crew[src];  /* 0xe4 bytes, rep movsd 0x39 */
                  g_crew[src].id = -1;  g_crew[0].id = 0;           // id = category: 0 bridge
                  MenuCmd* mc = (MenuCmd*)SH3Commands::s_pCmdList;  // first handler assumed MenuCmd
                  if (mc->m_curCmd == CMD_Crew_control /*0x30*/) {
                      mc->HandleCommand(CMDF_VOICE|CMD_Navigation_2D_map /*0x40024*/, 0, 0);
                      mc->HandleCommand(CMDF_VOICE|CMD_Crew_control      /*0x40030*/, 0, 0);
                  }
              }
          }
      }
  }
  ```
  H.sie apparently intends the zone test to pick the conning tower / bridge zone out of the first two nodes,
  based on how close they are in memory. This is a fragile heuristic. It dereferences g_FullSelNodes and ->next
  without null checks. No crew counters, no morale/fatigue change, no message.
- new state: 0x63e134 byte previous bridge-button state (init 0, zeroed on LoadScene). The first run after a
  load while surfaced counts as a transition.
- game members: CGame::m_100 (SH3/Game.h), CPageBarracks::m_1d38[13] (+0x1d38), MenuItem::m_state (+0x8c),
  g_crew[0/8/9] (SCrewRec 0xe4, id +0x38), g_FullSelNodes (SZoneNode/SDamageZone::m_damage +0x14),
  MenuCmd::m_curCmd (+0x50), MenuCmd::HandleCommand 0x50fef0.
- source home: dispatcher. A cleaner C++ would hook CPageBarracks::UpdateWatch/ShowOfficerButtons(true)
  (PageBarracks.cpp) but must keep "polled once per second" semantics if exactness matters.
- ini proposal: `Move1WOToBridge` bool (GWX 1). `Move1WOMaxZoneDamage` float 0.9.
- test idea: crew-array function `MoveOfficerToBridge(crew[], zoneDamage)` -> record 8 or 9 copied, ids
  as above. Check the priority (8 before 9) and that nothing happens if record 0 is manned.
- open questions: which zone the first two g_FullSelNodes entries are (the conning tower is assumed); the
  0x1000 distance rule is not explained.

#### hsie.internal_torpedo_reload (message part)
- status: **implemented** (WP5): dispatcher `cp::hooks::HsieInternalReloadMessages` (CPHsieReload.cpp; pure
  `InternalReloadMessageOf`, tested over all pairs). WP5.md
- patch / author: H.sie "Internal Torpedo Reload".
- player effect: if the sea is too rough at shallow depth, internal reloading pauses with a message asking to
  go deeper. When it can continue, a second message announces that reloading continues.
- switch: 0x63cf09 (flag 9), GWX **on**. Val24 0x63c0e4 min depth (image 40, GWX ini 16 m) is used by the
  SH3Sim.act part, not here.
- cave code: 0x6353ad-0x63541a.
- logic:
  ```
  if (flag9 == 0xFF) {
      s_intNow(0x63e150) = s_intTick(0x63e158);  s_intTick = 0;
      if (s_intNow != s_intPrev(0x63e154)) {                     // dword compare
          uint8 cur = (uint8)s_intNow, prev = (uint8)s_intPrev;
          if (cur == 2) Report(2, 4827 /*sea too harsh, dive deeper to reload*/, 0);
          if (cur == 1 && prev == 2) Report(2, 4826 /*reloading torpedoes*/, 0);
      }
      s_intPrev = s_intNow;
  }
  ```
  Producer (SH3Sim.act patch, file offset 0x44102, cross-reference only): during a tube reload step, if flag 9
  and sea state too rough (0x63e114 != 0, set by the IsInRange cave 0x63303e) and DEPTH < Val24 ->
  s_intTick = 2 and the reload progress store is skipped (paused). Otherwise the progress is stored and
  s_intTick = 1. So s_intNow is 1 while some tube reloaded during the last second, 2 while blocked, and 0 when idle.
- new state: 0x63e158 int per-tick event (written by SH3Sim.act, cleared here). 0x63e150 int state of the last
  second (also read by the O2 block). 0x63e154 int previous state. Init 0, zeroed on LoadScene, not saved.
- dependencies: patched SH3Sim.act (another agent). The IsInRange cave (0x63e114). Strings 4826, 4827.
- ini proposal: `InternalTorpedoReload` bool (GWX 1). `InternalReloadMinDepth` float 16.
- test idea: transition table `(prev, cur) -> message` for all pairs of 0/1/2.
- open questions: station number 2 is presumably the torpedo-room speaker (OrdersQueue station). Not verified.

#### hsie.external_torpedo_reload (state machine)
- status: **implemented** (WP5): dispatcher `cp::hooks::HsieExternalReload` (CPHsieReload.cpp; pure
  `ExtReloadStepOf`, tested: every transition, 270 s at TC 8 in 34 steps). WP5.md
- patch / author: H.sie "External Torpedo Reload".
- player effect: while external torpedoes are transferred, speed is limited to 1/4. Bad weather stops the
  transfer. Ordering a dive during the transfer raises an alarm: the crew needs a random 4.5-13 game minutes
  to get below. Diving is blocked until then (the SH3Commands hook), and a message announces when diving is possible.
- switch: 0x63cf08 (flag 8), GWX **on**. Constant 0x63c030 = 0.25 (speed cap). Wait time
  `(Random32() & 0x1ff) + 270` game seconds (270..781 s). Displayed minutes `(int)(W/60.0f + 1)` (5..14).
- cave code: 0x63541b-0x6355e4. Related (other agents): SH3Commands::Action cave 0x633492 (hook 0x50f01c)
  and SH3Sim.act patch (file offsets 0x44031, 0x44096).
- logic (S = s_extState 0x63e140, E = s_extEvent 0x63e144, W = s_extWait 0x63e148 int seconds,
  D = s_extDiveReq 0x63e14c):
  ```
  if (flag8 == 0xFF) {
    switch (S) {
    case 0:  if (E == 3) { S = 3; Report(2, 4821 /*bad weather, cannot reload ext.*/, 0); }
             else if (E == 1) { S = 1; Report(2, 4819 /*reloading external torpedoes*/, 0); }
             break;
    case 3:  if (E == 0) S = 0;                               // silently
             else if (E == 1) { S = 1; Report(2, 4819, 0); }
             break;
    default: // 1, 2 (and any other value)
             CapTelegraph(0.25f);                             // helper 0x637231
             if (S == 1) {
                 if (E == 0) { S = 0; Report(2, 4820 /*external torpedoes reloaded*/, 0); }
                 else if (D == 1) { D = 0; S = 2;
                     W = (Random32() & 0x1ff) + 0x10e;         // Kernel Random32 via IAT 0x51d57c
                     Report(2, 4822 /*alarm! wait %2.0f minutes to dive*/, W / 60.0f + 1.0f); }
                 else if (E == 3) { S = 3; Report(2, 4821, 0); }
             } else {                                          // S == 2: count down
                 W = lrint((float)W - GetTimeCompr(0x12));     // fild/fsubp/fistp (FPU round-to-nearest)
                 if (W <= 0) { S = 0; W = 0; Report(2, 4824 /*we can dive now*/, 0); }
             }
    }
    E = 0;                                                     // 0x6355db, every path
  }
  ```
  Producers and consumers (cross-reference):
  - SH3Sim.act external-reload step: per frame, writes E = 3 when the reload timer holds the sentinel
    1.0000001f (0x63c424 = 0x3f800001, "blocked by weather"). Writes E = 1 while the timer is strictly
    between 0 and 1 (in progress). In bad weather (0x63e110 == 1) it freezes the timer at the sentinel when
    the timer is above 0.25 and otherwise sets it to 0 (the "75% rule"). While S == 2 it forces the timer
    to 0. This needs patched SH3Sim.act.
  - SH3Commands::Action cave 0x633492: while S is 1 or 2, a command whose id low byte is 0xa2/0xa4/0xa6/0xa7/0xad
    (Set_depth, Dive, Periscope_depth, Snorkel_depth, Crash_dive) is dropped (edi = 0). If S == 1 it sets D = 1.
    If S == 2 it reports 4823 (wait %2.0f minutes) with W/60+1.
  - The 0.25 cap is applied every second while S is 1 or 2 (including the dive wait).
- RNG: Kernel `Random32()` (IAT 0x51d57c) & 0x1ff.
- new state: 0x63e140 int state (0 idle, 1 reloading, 2 dive alarm wait, 3 blocked by weather). 0x63e144 int
  event (set by SH3Sim.act per frame, cleared each second here). 0x63e148 int remaining wait in game seconds.
  0x63e14c int dive-requested flag. All init 0, zeroed on LoadScene, NOT saved. A reload or wait in progress is
  forgotten on load.
- dependencies: patched SH3Sim.act; IsInRange cave (0x63e110 sea-state flag); SH3Commands::Action cave; strings
  4819-4824.
- ini proposal: `ExternalTorpedoReload` bool (GWX 1). `ExtReloadSpeedCap` float 0.25.
  `ExtReloadDiveWaitMin` int 270 s. `ExtReloadDiveWaitRandMask` int 511.
- test idea: pure step function `(S, E, D, W, tc, rnd) -> (S, D, W, msg, cap)`, run through each
  transition. W counts down from 270 with tc = 8 in 34 steps (rounding).
- open questions: station 2 as speaker (see above). The "75% rule" is in SH3Sim.act and not verified here.

#### hsie.crashdive_blues
- status: **implemented** (WP5): dispatcher `cp::hooks::HsieCrashDiveBlues` (pure `CrashDiveEndOf`, tested). WP5.md
- patch / author: H.sie "CrashDive Blues Bugfix".
- player effect: when a crash dive ends, a dive-control value of the boat is set back to 0.5. The fix presumably
  ends the steep or endless diving after a crash dive.
- switch: 0x63cf07 (flag 7), GWX **on**.
- cave code: 0x6355e5-0x63561b.
- logic:
  ```
  if (flag7 == 0xFF) {
      uint8 cur = *(uint8*)((char*)SUB + 0x440), prev = s_crash(0x63e130);
      if (cur == 0 && prev == 1) *(float*)((char*)SUB + 0x438) = 0.5f;   // `cmp bx,1`: bh=cur, bl=prev
      s_crash = cur;
  }
  ```
- new state: 0x63e130 byte previous value (init 0, zeroed on LoadScene).
- game members: Submarine +0x440 (byte, unnamed: by the fix's logic the crash-dive-active flag, presumably set by
  Message(2, depth, crash = 1) from SubCmd CMD_Crash_dive) and +0x438 (float, unnamed: probably the dive-plane
  or dive-rate setting). Neither is in our headers. They are inside SH3Sim.act's submarine object.
- source home: dispatcher (scene.cpp).
- ini proposal: `CrashDiveBluesFix` bool (GWX 1).
- test idea: transition 1 -> 0 writes 0.5. Other transitions write nothing.
- open questions: the names of Submarine +0x438/+0x440. Someone should check them in SH3Sim.act.

#### hsie.fog_warning
- status: **implemented** (WP5): dispatcher `cp::hooks::HsieFogWarning` (pure `FogWarningOf`, `TCCapOf`, tested). WP5.md
- patch / author: H.sie "Fog Warning".
- player effect: the watch officer reports when fog begins or lifts (only when the boat is at or above about
  periscope depth), and time compression above 16 is cut to 16 at that moment.
- switch: 0x63cf06 (flag 6), GWX **on**. Table 0x63c004 float[4] by boat class = {12, 13, 13.6, 16} m. Constant
  0x63c428 = 2.0. TC cap 16.0 (0x41800000, immediate).
- cave code: 0x63561c-0x635695.
- logic:
  ```
  if (flag6 == 0xFF) {
      bool cur = s_weather(0x63e118) == 3, prev = s_weatherPrev(0x63e11c) == 3;   // 3 = fog
      if (cur != prev && DEPTH - 2.0f < Tab04[g_CampaignMode]) {
          Report(5, prev ? 4814 /*fog has cleared*/ : 4818 /*fog sighted*/, 0);
          if (*(uint32*)&TCM->m_fCompr > 0x41800000) TCM->m_fCompr = 16.0f;   // unsigned bit compare
      }
      s_weatherPrev = s_weather;                     // updated even when deep (a change while deep is not reported later)
  }
  ```
  s_weather (0x63e118) is written by the CGameSim::IsInRange cave 0x63303e (another agent):
  `= g_pSim->m_mission (+0x7e4) -> +0x275c` (a CMission weather/precipitation code. 3 = fog by this use). It
  updates only when IsInRange runs its non-visual path. Other readers: 0x6335dd, 0x633ee4, 0x6390eb (Stiebler weather meter).
- new state: 0x63e11c int previous weather code (init 0, zeroed on LoadScene). 0x63e118 is owned by the IsInRange cave.
- dependencies: IsInRange cave (weather code). Strings 4814, 4818. Station 5 (presumably the watch officer).
- ini proposal: `FogWarning` bool (GWX 1). `FogWarningMaxTC` float 16. `FogWarningDepthII/VII/IX/XXI` float
  12/13/13.6/16 (shared table with Periscopes). `FogWarningDepthMargin` float 2.
- test idea: transitions 0->3 at depth 5 -> 4818 + cap. 3->2 -> 4814. 0->3 at depth 30 -> nothing, and prev still updated.
- open questions: what the meaning of CMission+0x275c values other than 3 is.

#### hsie.periscopes
- status: **implemented** (WP5): dispatcher `cp::hooks::HsiePeriscopes` (pure `PeriscopesOf`, tested); the vibration
  flag in `CP_SHARED.periscopeVibration` for GWX's CameraBehavior and WP5's `PeriscopeVibrationActive`. WP5.md
- patch / author: H.sie "Periscopes Fix".
- player effect: at periscope depth, the periscope view blurs above Val18 knots (blur done by patched
  CameraBehavior.act). Above Val19 knots both periscopes are lowered.
- switch: 0x63cf04 (flag 4), GWX **off**. Val18 0x63c0c8 blur speed kn (4.5). Val19 0x63c0cc lower speed kn (7).
  Constant 0x63c430 = 4.0. Table 0x63c004 as in Fog.
- cave code: 0x635696-0x63572b.
- logic:
  ```
  if (flag4 == 0xFF) {
      s_periBlur(0x63e138) = 0;
      if (DEPTH + 4.0f >= Tab04[g_CampaignMode]) {                // `ja skip` when table > depth+4
          float kn = fabs(g_pOwnContact->m_samples[0].m_fRange);   // +0x68. For the own contact this is GetSpeedKnots (MisTargeting.cpp UpdatePlayerContact call)
          if (kn >= Val18) s_periBlur = 1;
          if (kn >= Val19) {
              Submarine* s = (Submarine*)g_pSubWeapon->m_pSelection->m_pView;   // CSubTargeting+4 -> CMisSelection+4
              *(float*)((char*)s->m_periscope + 0xb4) = 0.0f;
              if (s->m_obsPeriscope) *(float*)((char*)s->m_obsPeriscope + 0xb4) = 0.0f;
          }
      }
  }
  ```
  Consumer: CameraBehavior.act patch (file offset 0xbfd0): if s_periBlur == 1, a value is replaced by -1.0
  instead of [esi+0x58] (the blur). It is outside sh3.exe.
- new state: 0x63e138 int blur flag (0/1), init 0, zeroed on LoadScene.
- game members: g_pOwnContact samples[0].m_fRange (+0x68, own speed in knots). SubPeriscope +0xb4 (unnamed. By
  analogy with SubSnorkel's m_fPos +0xb4, it is the periscope's height/position). Writing 0 lowers it.
  m_periscope is not null-checked.
- dependencies: patched CameraBehavior.act for the blur.
- ini proposal: `PeriscopesFix` bool (GWX 0). `PeriscopeBlurKnots` float 4.5. `PeriscopeLowerKnots` float 7.
- test idea: speed sweep 0..10 kn at depth 12 -> (blur, lower) = (0,0) below 4.5, (1,0) from 4.5 to below 7, (1,1) from 7.
- open questions: whether SubPeriscope +0xb4 is the current or the target height (instant drop vs order).

#### hsie.snorkelling
- status: **implemented** (WP5): dispatcher `cp::hooks::HsieSnorkelling` (pure `SnorkelStepOf`, `SnorkelCapOf`, tested). WP5.md
- patch / author: H.sie "Snorkelling Fix".
- player effect: 20 s after snorkelling begins (diesels while deeper than 10 m), the telegraph is capped by the
  wind: <= Val20 m/s -> 0.45, up to Val21 -> 0.25, above -> 0 (stop).
- switch: 0x63cf03 (flag 3), GWX **off**. Val20 0x63c0d0 (image 5, GWX ini 10 m/s). Val21 0x63c0d4 (image 10,
  GWX ini 15). Table 0x63c024 float[3] = {0.45, 0.25, 0.0}. Constant 0x63c43c = 10.0 m.
- cave code: 0x63572c-0x63579f.
- logic:
  ```
  if (flag3 == 0xFF) {
      if (g_547080 == 1 && DEPTH > 10.0f) {
          if (++s_snorkCnt(0x63e13c) >= 20) {                    // unsigned. Keeps counting
              uint32 w = *(uint32*)&s_wind(0x63e100);              // float bits, unsigned compare (valid for w >= 0)
              int i = (w > bits(Val20)) + (w > bits(Val21));
              CapTelegraph(Tab24[i & 3]);
          }
      } else s_snorkCnt = 0;
  }
  ```
  s_wind (0x63e100) is written by the IsInRange cave: `CGameSim +0x3d0` (inside m_water +0x2a8, i.e.
  CWaterObject +0x128. H.sie's wind speed in m/s).
- new state: 0x63e13c uint counter (init 0, zeroed on LoadScene).
- dependencies: IsInRange cave (0x63e100). hsie.act for Val20/21.
- ini proposal: `SnorkellingFix` bool (GWX 0). `SnorkelSlowWind` float 10. `SnorkelStopWind` float 15.
  `SnorkelDelaySeconds` int 20. `SnorkelCapNormal/Slow/Stop` float 0.45/0.25/0.
- test idea: `SnorkelCap(wind, v20, v21)` -> 0.45/0.25/0. Counter delay of 20 calls.
- open questions: the name of CGameSim+0x3d0 (the wind speed is assumed). It is in m_water.

#### hsie.oxygen_supply (activity feed part only)
- status: **implemented** (WP4): `cp::hooks::HsieOxygenFeed` (runs with OxygenSupply); docs/community-patches/WP4.md
- patch / author: H.sie "Oxygen supply Fix" (consumption is computed in the UpdateWatch cave 0x6332dd, other
  agent).
- player effect: crew activity raises O2 use: silent running 0.7, normal 1.0, torpedo reloading 1.3, repairs 1.5
  (table 0x63c064 {0.7, 1.0, 1.3, 1.5} indexed by s_o2Level & 3 in the UpdateWatch cave).
- switch: this block has NO switch (it always runs. Harmless, the consumer is gated by flag 11 0x63cf0b, GWX on).
- cave code: 0x6357a0-0x6357eb.
- logic:
  ```
  if (s_intNow(0x63e150) == 1 && s_o2Level(0x63e120) < 2) s_o2Level = 2;          // internal reload in progress
  if (g_pGame->m_sim->m_career->m_1fea5c != 1 && s_o2Level < 1) s_o2Level = 1;   // not silent running
  ```
  Other writers and readers: CPageBarracks::Decay cave 0x63311f raises it to 3 (repair). The UpdateWatch cave
  0x6332dd reads it and resets it to 0. s_intNow is updated only while flag 9 is on, so with Internal Reload off
  the 1.3 level never comes from reloading.
- game members: CGameInfo::m_1fea5c (gameinfo.h. MenuCmd_decls.h names it m_silentRunning; Menu.cpp greys the
  silent-running commands 140/141 by it).
- ini proposal: part of `OxygenSupply` (GWX 1).
- test idea: max-merge semantics: (reload, silent) -> level.

---

### Not in this routine (verified by reading every instruction)
Oxygen consumption, O2 messages 4815-4817, sliders 0x63c074/0x63c078, CO2 gauge: UpdateWatch cave 0x6332dd and
others. Bad Weather (Val22/23, weather timer): not here (see the IsInRange cave and other hooks). Battery discharge,
Night Vision (Val2), U-tanker and Wolfpack timers: not here. Torpedo Reload 75% rule: SH3Sim.act.

### Coverage
| range | feature |
|---|---|
| 0x4d7190-0x4d7194 (hook) | hsie.helper.per_second_gate |
| 0x635000-0x635044 | hsie.helper.per_second_gate (0x635045-0x635048 int3 pad) |
| 0x635049-0x63504a, 0x6357ec-0x6357ee | dispatcher prologue/epilogue |
| 0x63504b-0x63504f | Stiebler 4C call 0x638df4 (H.sie: nops) -> stiebler-b |
| 0x635050-0x635051 | nops |
| 0x635052-0x63506c | telegraph sampler (diesel / hydrophone) |
| 0x635073-0x635211 | hsie.diesel_damage |
| 0x635212-0x635290 | hsie.hydrophone |
| 0x635291-0x6353ac | hsie.move_1wo_to_bridge |
| 0x6353ad-0x63541a | hsie.internal_torpedo_reload |
| 0x63541b-0x6355e4 | hsie.external_torpedo_reload |
| 0x6355e5-0x63561b | hsie.crashdive_blues |
| 0x63561c-0x635695 | hsie.fog_warning |
| 0x635696-0x63572b | hsie.periscopes |
| 0x63572c-0x63579f | hsie.snorkelling |
| 0x6357a0-0x6357eb | hsie.oxygen_supply (activity feed) |
| 0x6357ef-0x6357f4 | int3 padding |
| 0x6357f5-0x635811 | helper CountDamage (diesel) |
| 0x635818-0x63583d | helper AtLeastOnce (diesel) |
| 0x6371a8-0x6371cd | helper Pow (diesel) |
| 0x6371d4-0x6371f6 | helper Report (all) |
| 0x6371fd-0x63722a | helper RandomChance (diesel) |
| 0x637231-0x637283 | helper CapTelegraph (ext. reload, snorkel) |
| 0x637153-0x6371a1 | dead older CapTelegraph variant (unreached, uncovered.txt) |

No byte of the assignment is left unattributed.

### Changes noticed that belong to other groups
- IsInRange cave 0x63303e (writes 0x63e100 wind, 0x63e104, 0x63e108/0x63e10c, 0x63e110/0x63e114 sea-state
  flags, 0x63e118 weather code).
- SH3Commands::Action cave 0x633492 (dive block during external reload, msg 4823).
- Sensors/CrewAI hydrophone consumers 0x63353d / 0x633575 / 0x633529.
- Decay 0x63311f and UpdateWatch 0x6332dd (O2).
- LoadScene 0x633f91 zeroes 0x63e100-0x63feff. This is the only "save/load" handling of all the state above.
- Patched DLLs that are partners of these features: SH3Sim.act (file offsets 0x44016-0x441d0: ext/int reload
  producers, an 0x63e174/0x63e178 user), CameraBehavior.act (0xbfd0, periscope blur).


---

# Stiebler A: keyboard, patrol grid, minimum TC, surrender, null grid, Fido

Scope: hooks 0x40162b, 0x4d03c6, 0x4d7611, 0x4cf5d3, 0x441433, 0x4fa31b, 0x4fa5e9, 0x4fa6ae, 0x403a84,
0x4e71ae, 0x4e7316, 0x4b5736, 0x491271 and all caves they reach. Two findings change the assignment's
working assumptions:
- 0x639214 / 0x6392ba / 0x639200 (CheckHullReports / UpdateMonitoring) are **Air Torpedo (Fido)**, not
  Surrender. They are gated by flag 11 (GWX off).
- The Minimum-TC enforcement (0x6389c1) is gated by flag **5** "Reduce 'Ship Sighted'", not flag 7. Flags 6
  (Change Patrol Grid), 7 (Minimum TC) and 8 (BdU message) are read by no code in the exe or any GWX .act/.dll.
  So in this image Change Patrol Grid and the Shift+N toggle are always active, and the stiebler-b agent agrees.

Conventions used below:
- `minute_of_day()` is the inline pattern `(uint8)g_pSim->m_time.wHour * 60 + g_pSim->m_time.wMinute` as a
  16-bit value (`mov eax,60; mul byte [sim+0x834]; add ax,[sim+0x836]`). CGameSim::m_time is the SYSTEMTIME at
  +0x82c (wYear +0x82c, wMonth +0x82e, wDay +0x832, wHour +0x834, wMinute +0x836).
- `hour_key()` = stiebler.helper.game_hour_key (0x638a31), documented by stiebler-b. Its result goes to
  0x63f040: ((wYear-1938)&0xff)<<24 | (wMonth&0xff)<<16 | (uint16)(24*wDay+wHour).
- `Random32()` = Kernel.dll `?Random32@@YAIXZ`, through IAT 0x51d57c.
- `PlayerHull` = the player boat's CColisionableObject (SH3Collisions/ColisionableObject.h), reached as
  `g_pSim->+0xc4 (m_loader) ->+0x2240 ->+0x24 ->+0x4c`. Fields: +0xb4 m_fHitPoints (the full hit points),
  +0xb8 m_fMaxHitPoints (despite the name, the REMAINING hit points).
- TC manager: GetTimeComprManager() (0x50eccc -> Utils.dll) returns the ITimeComprManager sub-object at
  CTimeComprManager+0x24 (object 0x10010d68, interface 0x10010d8c). So iface+8 = m_fCompr (requested
  compression), +0xc = m_fPrevMax, +0x10 = m_fMax (the current limit). Utils/TimeCompr.cpp.

---

#### stiebler.helper.show_ok_dialog
- status: **implemented** (WP7): `cp::stiebler::ShowOK` (CPStieblerCmd.cpp; nothing for an empty text)
- patch / author name: Stiebler 4C, an inline idiom (not a routine).
- player effect: shows the standard one-button message box.
- switch: none.
- hooks / cave code: inline at 0x638ac6-0x638aeb (Shift+N), 0x6383ff-0x638415 (surrender), 0x638d50-0x638d65
  (patrol-grid reply).
- logic: `pushal; pushfd; g_pExitPrompt_r3 (0x54499c, CPageMessage*)->ShowOK(title, GetMenuString(id))
  (0x43dd20, 0x403ed0); popfd; popal`. ShowOK(title, text) runs the modal page with one button
  (menu string 12). Title is 0, except for the patrol-grid reply, which uses the 4-char buffer 0x63f052.
- source home: SH3/Pages/PageMessage.cpp CPageMessage::ShowOK (MATCH). Use it directly.
- dependencies / ini: none.
- test idea: none (UI).

#### stiebler.helper.bdu_radio_message
- status: **implemented** (WP7): `cp::stiebler::BdURadio` (CPStieblerCmd.cpp); the grid goes into a copy of
  2923 (pure `GridTextOf`, tested), the string table is not modified
- patch / author name: Stiebler 4C, shared helper of Change Patrol Grid.
- player effect: a radio message "From: BdU" appears in the radio log (no sound).
- switch: none.
- cave code: 0x638d6f-0x638dc5. It is called from 0x638b47 (request acknowledgement) and 0x638d4b (delayed reply).
- logic (eax = menu string id, pushal/pushfd):
  ```
  char* from = g_MenuStrings.GetString(0x1061);   // 4193 "BdU"  (CMenuStrings::GetString 0x4ca800, ecx=&g_MenuStrings 0x566058)
  char* text = g_MenuStrings.GetString(id);       // relies on ecx surviving the first call (it does: GetString only reads this)
  if (id == 0xb6b)                                // 2923 "New patrol grid XXXX assigned. Good luck!"
      memcpy(text + 0x10, (char*)0x63f052, 4);    // overwrites the "XXXX" IN THE GLOBAL STRING TABLE (permanent until reload of the strings)
  CLogbook* log = (CLogbook*)((char*)g_pSim->m_7ec + 0x27d8);   // the mission-units radio log (m_log2)
  CRadioReports::ShowRadioMessage(g_pSim, log, text, /*sound*/false, /*from*/from, /*title*/0);   // 0x4917d0
  ```
  The call is made with ecx = the log pointer (a garbage `this`; ShowRadioMessage does not use `this`). The
  stack trick: the two GetString calls each leave one dummy `push 0` behind, which become the `sound` (0) and
  `title` (0) arguments.
- source home: Menu/RadioReports.cpp; call `g_pRadioReports->ShowRadioMessage(sim, &MSTATE(sim)->m_log2...)` as
  the existing BdU code does (RadioReports.cpp lines 542-559 use the same pattern with m_logRadio).
- dependencies: string 4193.
- test idea: format the 2923 text with a grid without touching the string table (sprintf-style substitution).
- open questions: none.

#### stiebler.helper.mission_reset
- status: **implemented** (WP7): `cp::hooks::StieblerEnterGame` (CPStieblerCmd.cpp; called in SH3/Game.cpp
  CGame::EnterGame just before SetupSlots, i.e. before ClearSlots), which calls WP8's StieblerSimOnEnterGame
- patch / author name: Stiebler 4C, per-mission state reset.
- player effect: none by itself.
- switch: always on.
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x403a84 (6) | CGame::ClearSlots (SH3/Game.cpp, MATCH) | `mov edi,[0x51d5e8]` (IAT sAutoPointer::Assign) | `jmp 0x6382a1; nop` |
- cave code: 0x6382a1-0x6382ed. The bytes 0x6382ee-0x6382ef are int3 and 0x6382f0-0x6382f1 are the "CD CE"
  marker (never executed). The assignment's "code up to 0x6382f2" is only this padding.
- logic:
  ```
  g_63f009 = 0;  g_63f002 = 0;        // smoke-on-horizon timer / speech flag (stiebler-b)
  g_63f011 = 0;  g_63f012 = 0;  g_63f015 = 0;   // surrender state machine, final-page patch flag, armed flag
  g_63ff00 = 5;                        // CAM-ship counter (stiebler-b)
  if (g_63ff04) *(char*)g_63ff04 = 1;  // CAM-ship pointer (stiebler-b)
  edi = __imp_sAutoPointer::Assign; continue ClearSlots
  ```
  ClearSlots is called only from CGame::SetupSlots, which is called from CGame::EnterGame. So this runs each
  time the 3D game is entered (new patrol, loaded save, single mission).
  It does NOT reset 0x63f048 (patrol-grid request used), 0x63f049 (reply pending), 0x63f057 (minimum-TC
  toggle), 0x63f087 (Fido), 0x63ff08/0x63ff0c (surrender text pointers) or 0x5f631e (null-grid buffer).
- source home: SH3/Game.cpp CGame::EnterGame (or a CommunityPatches::OnEnterGame() called there). ClearSlots is
  MATCH; do not put it inside ClearSlots.
- ini proposal: none.
- test idea: a reset function on a state struct. Check every field listed.

---

#### stiebler.change_patrol_grid
- status: **implemented** (WP7): Shift+M in `cp::hooks::StieblerHotKey` (SH3/input.cpp PutChar), the button
  in `MenuButtonReleased` (menubase/menucontrols.cpp MenuButton::Action), `RequestNewGrid` and the reply timer
  `StieblerPatrolGridReply` (CPPatrolGrid.cpp), pure `GridAreaOf` / `PickGridOf` / `GridRequestOf` /
  `GridDenyOf` / `GridReplyDueOf` / `GridTextOf` (tested). No new commands (WP7.md). State per scene (GWX)
- patch / author name: Stiebler 4C "Change Patrol Grid" (request new patrol orders from BdU).
- player effect: Shift+M, or the new radio-operator button "Request new patrol orders" (MnID 0x3F290006), asks
  BdU for a new grid. It works only at a depth of 10 m or less. BdU acknowledges at once (2925). About 2 game hours
  later a dialog and a radio message give the answer: denied (not yet patrolled 2920 / already requested 2921 /
  random 2922 / fuel 2924) or a new grid (2923 with the grid name). If a new grid is given, the boat's
  patrol order string is replaced in memory and the "reached / 24 h done" flags are cleared.
- switch: none in the code. Flag 0x63df06 "Change Patrol Grid mod" (GWX on) is never read. Parameters are
  hard-coded: depth 10.0 (.pconst 0x63d0d9, float), fuel fraction 0.5 (immediate), denial chance 1/4, reply
  delay 2 hour-keys.
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x40162b (7) | CGameInput::PutChar (SH3/input.cpp, MATCH) | `mov [ecx+edx*4+0x80c], esi` (store char) | `jmp 0x638a91; nop; nop` |
  | 0x4d03c6 (6) | MenuButton::Action (menubase/menucontrols.cpp, MATCH) | `mov eax,[esi+0xc]; mov ecx,[esi+0x54]` | `jmp 0x638af9; nop` |

  The reply timer runs from H.sie's once-per-second routine (0x635049 -> 0x638df4 -> 0x638dca/0x638d2b,
  documented by stiebler-b as stiebler.helper.per_second_dispatch).
- cave code: 0x638a91-0x638af6 (key dispatch, shared with minimum_tc), 0x638af9-0x638b0f (button),
  0x638b12-0x638d26 (request), 0x638d27-0x638d2a int3, 0x638d2b-0x638d6c and 0x638dca-0x638def (reply timer),
  0x638d6f-0x638dc5 (stiebler.helper.bdu_radio_message). Tables: .pconst 0x63d0d9-0x63d0dc and
  0x63d0dd-0x63d1ec (17 x 4 grids).
- logic:
  ```
  // CGameInput::PutChar(int c) (0x638a91): only when the char was queued (inside the "buffer not full" test)
  m_charBuf[m_charTail] = c;                       // replayed original store (CGameInput +0x80c)
  if (g_pGuiDials /*0x5543dc*/) {                  // i.e. in the 3D game
      if (c == 'M') RequestNewGrid();              // 0x4d: WM_CHAR 'M' = Shift+M (or Caps Lock + M, or typing 'M' anywhere)
      else if (c == 'N') ToggleMinimumTC();        // 0x4e: see stiebler.minimum_tc
  }
  // MenuButton::Action (0x638af9), in the "left button released over the button" branch, before the
  // parent gets Message(0xaaaa0004, id, 0):
  if (this->ID[0] /*+0xc*/ == 0x3F290006) RequestNewGrid();   // then the vanilla message is still posted

  void RequestNewGrid() {                          // 0x638b12; saves eax,ebx,ecx,edx,ebp,esi
      if (g_pGuiDials->m_values[0] > 10.0f) return;            // +0x10: depth gauge value; deeper than 10 m: nothing happens
      g_63f040 = hour_key();  g_63f04e = g_63f040;             // request time
      BdURadio(0xb6d);                                         // 2925 "Request to change patrol area acknowledged..."
      if (g_63f048 == 1) { reply(0xb69); return; }             // 2921 already requested
      CMisUnitsConfig* u = g_pGame->m_sim(+0xd8)->m_7ec;       // the mission units config (Mission/MisEvTrigObj.h view)
      if (u->m_bDone /*+0x32*/ != 1) { reply(0xb68); return; } // 2920 patrol the assigned area first (24 h in grid)
      SDialsSubV* s = (SDialsSubV*)g_pGuiDials->m_4;           // the player boat
      if (s->m_360 / s->m_358 <= 0.5) { reply(0xb6c); return; }  // doubles: fuel remaining / fuel capacity -> 2924
      g_63f048 = 1;                                            // the ONE request is used up from here on
      if ((Random32() & 3) < 1) { reply(0xb6a); return; }      // 25 %: 2922 follow existing orders
      char* g = (char*)u->m_pszGrid /*+0x64*/;                 // current patrol order, e.g. "BE34"
      int area = AreaOf(g[0], g[1]);                           // see table below
      int k = Random32() & 3;
      while (memcmp(table[area][k], g, 4) == 0) k = (k + 1) & 3;   // never the current grid
      *(uint32*)0x63f052 = *(uint32*)table[area][k];
      *(uint32*)g = *(uint32*)table[area][k];                  // patch the order string IN PLACE (4 chars, NUL kept)
      *(uint32*)&u->m_bReached /*+0x31*/ = 0; *(uint32*)&u->m_bDone /*+0x32*/ = 0;  // clears bytes +0x31..+0x35
      reply(0xb6b);                                            // 2923 "New patrol grid XXXX assigned. Good luck!"
  }
  void reply(int id) { g_63f04a = id; g_63f049 = 1; }

  int AreaOf(char a, char b) {   // signed char compares
      switch (a) {
      case 'A': return b == 'N' ? 1 : 2;
      case 'B': return b < 'D' ? 3 : 4;
      case 'C': return b < 'C' ? 5 : (b <= 'G' ? 6 : 7);
      case 'D': return b < 'E' ? 8 : (b < 'K' ? 9 : (b < 'Q' ? 10 : 11));
      case 'E': return b < 'F' ? 12 : (b < 'L' ? 13 : 14);
      case 'G': return 15;
      default:  return a >= 'F' ? 16 : 0;      // F, H..Z -> 16; anything below 'A' -> 0
      }
  }

  // reply timer (0x638dca + 0x638d2b, once per real second while g_pGuiDials exists):
  if (g_63f049 == 1) {
      g_63f040 = hour_key();
      if (g_63f040 - 2 == g_63f04e) {          // two tests (jg / jl) = EQUALITY: exactly 2 hour-keys later
          g_63f049 = 0;
          BdURadio(g_63f04a);                  // for 0xb6b the grid replaces "XXXX" at text+0x10
          g_pExitPrompt_r3->ShowOK((char*)0x63f052 /*title: last assigned grid, "XXXX" initially*/,
                                   GetMenuString(g_63f04a));
      }
  }
  ```
  Area table (.pconst 0x63d0dd + 16*area, four 4-char grids each):

  | area | VA | grids | | area | VA | grids |
  |---|---|---|---|---|---|---|
  | 0 | 0x63d0dd | BE21 BE45 BE86 BE91 | | 9 | 0x63d16d | DH33 CF32 CF98 CF64 |
  | 1 (AN) | 0x63d0ed | AN17 AN76 AN51 AN58 | | 10 | 0x63d17d | DN78 DN16 EC39 ED14 |
  | 2 (A*) | 0x63d0fd | AL66 AL32 AK66 AL38 | | 11 | 0x63d18d | CG88 **Cf98** CG79 CG11 |
  | 3 (BA-BC) | 0x63d10d | CA73 BB97 BB79 BB59 | | 12 | 0x63d19d | ED99 DN78 ED14 EC66 |
  | 4 (BD-BZ) | 0x63d11d | BE63 BE93 BE34 BE87 | | 13 | 0x63d1ad | EJ93 EJ66 EJ11 EJ23 |
  | 5 (CA-CB) | 0x63d12d | CA54 CA76 CA28 CA87 | | 14 | 0x63d1bd | ET43 ES69 ET98 ET11 |
  | 6 (CC-CG) | 0x63d13d | CF32 CF98 CG79 CG87 | | 15 (G*) | 0x63d1cd | GR82 GR89 GR91 GR83 |
  | 7 (CH-CZ, Med) | 0x63d14d | CN63 CJ87 CH93 CN26 | | 16 (F*, H-Z) | 0x63d1dd | ES19 ES32 ET51 ES63 |
  | 8 (DA-DD) | 0x63d15d | DN25 DC79 DB94 DN16 | | | | |

  "Cf98" (area 11, lowercase f) is a typo in the table. That order can never be "reached": the grid strcmp in
  UpdatePatrolOrders is case-sensitive, so the boat can never complete the new order.
  The new grid is not related to the current area by distance. Area 0 (BE..) is used only for first letters below 'A'.
- new state (all process-lifetime, never saved, init 0 unless noted):
  0x63f040 dword hour key (shared helper output); 0x63f048 byte "request used" (set once, NEVER reset, so one
  request that passes the fuel test per exe run, across patrols and loads); 0x63f049 byte reply pending; 0x63f04a
  dword reply string id; 0x63f04e dword request hour key; 0x63f052 char[4] last assigned grid (image init "XXXX",
  0x63f056 = 0 terminator).
  Save/load: the order string is patched only in memory (CMisUnitsConfig::m_pszPatrolArea, a StrDup of
  [PLAYER_SUBMARINE] PatrolArea read in CMisUnitsConfig::Init / MisUnitsConfig.cpp:46). Nothing writes it to the
  save or the career files. Loading a save restores the original grid (this matches Stiebler's note). m_bReached
  and m_bDone are cleared in memory only. The menu string 2923 stays modified (it now holds the last grid instead of
  XXXX) until the strings are reloaded.
- quirks to decide on:
  (1) m_fTimeInGrid (+0x68) is not reset. It is already >= 86400 when the request is allowed, so the new grid
  counts as "done" on the first UpdatePatrolOrders tick inside it: entering the grid is enough.
  (2) The reply fires only on exact equality of the hour key. If a game hour is skipped between two
  per-second ticks (high TC) or a month boundary falls in between, the reply never comes and 0x63f049 stays
  1. While it stays 1 a new request still overwrites 0x63f04a/0x63f04e.
  (3) A 25 % random denial also uses up the one request.
  (4) Denial dialogs carry the title "XXXX" (or the last granted grid).
  (5) The PutChar hook fires on any typed 'M'/'N' in the 3D game, including text entry.
- source home: implement as a real command. Add `CMD_Request_New_grid` and `CMD_Minimum_time_compression`
  (names free) to sh3commands/Commands.h and CommandList.h. Handle them in MisCmd::ExecuteCmd
  (sh3commands/InOutCmd/MisCmd.cpp, MATCH) or in a small new InOutCmd handler. The request logic needs
  g_pGuiDials (Menu/Gui/GuiDials.h), the CMisUnitsConfig view (Mission/MisEvTrigObj.h: m_bReached +0x31,
  m_bDone +0x32, m_pszGrid +0x64, m_fTimeInGrid +0x68) and SDialsSubV fuel m_358/m_360 (Menu/Gui/Dials.cpp:268).
  Put the reply timer in the same per-second hook that H.sie's features use (CGameSim::Action, game/scene.cpp,
  MATCH). Use `>= 2` hours (game time), not equality. Replace the grid string by freeing it and doing
  StrDup(newGrid) on m_pszPatrolArea, not by patching the bytes in place.
  How vanilla dispatches: Commands_<lang>.cfg `[CmdN] Name / Ctxt / Key0="0xKK,flags,label" / MnID`. Key codes
  are DirectInput scan codes with flag letters (s = Shift). CMenu::Init (Menu/Menu.cpp) maps MnID -> command via
  GetCommandID(Name). CPageLayout::Message (SH3/Pages/PageLayout.cpp OPEN_BUTTON_MENU) turns a click on a
  bound button into `SH3Commands::PostCommand(cmd | 0x60000)` (a crew order, voiced). GWX already ships
  `[Cmd455] Name=Request_New_grid, Ctxt=1, MnID=0x3F290006` with the binding commented out
  (`;Key0=0x4d,s,"SHIFT M"`; 0x4d would be DIK_NUMPAD6). Vanilla GetCommandID does not know the name, so
  CMenu::Init skips the entry, which is why Stiebler hooked MenuButton::Action. Once the name is in
  CommandList.h, the cfg entry plus `Key0=0x32,s,"Shift+M"` (DIK_M) works without any hook.
- dependencies: menu strings 2919 (button label / name), 2920-2925, 4193 (GWX en_menu.txt). The menu ini item
  `[G3F I211] Name=&Request_New_grid, Type=1032 button, ItemID=0x3F290006, Parent 0x3F290000 (RO Report)`,
  Pos -202,-525,30,30, texture data/menu/gui/layout/orders2.tga (crop 0.4763,0.5 / 0.621). Commands_en.cfg
  Cmd455. No hsie.act dependency.
- ini proposal: `[Stiebler] ChangePatrolGrid` bool, default true (GWX: always active), off = vanilla.
  Optional: `ChangePatrolGridMaxDepth` float m (10.0, 0-50), `ChangePatrolGridMinFuel` float (0.5, 0-1),
  `ChangePatrolGridDenyChance` float (0.25, 0-1), `ChangePatrolGridReplyHours` int (2, 0-24),
  `ChangePatrolGridOncePerSession` bool (true = GWX behaviour; false = once per patrol, the likely intent).
- test idea: pure functions. AreaOf(a,b) for every border letter (AN/AM, BC/BD, CB/CC, CG/CH, DD/DE, DJ/DK, DP/DQ,
  EE/EF, EK/EL, G*, F*, H*, '@'). PickGrid(area, current, rnd) never returns the current grid and wraps. A request
  state machine with stubbed depth, fuel, done flag and RNG gives the expected reply ids 2920/2921/2922/2923/2924.
- open questions: the unit of g_pGuiDials->m_values[0] (depth dial: `-(pos.y + draft) * 10` in Dials.cpp:332)
  is taken as metres. 0x63f048 never resetting may be a bug, not a design choice.

#### stiebler.minimum_tc
- status: **implemented** (WP7): toggle in `cp::hooks::StieblerHotKey` ('N', SH3/input.cpp PutChar),
  `MinimumTCEnforce` (CPStieblerCmd.cpp, called by WP3 at every exit of CGameSim::Action), pure `MinimumTCOf`
  (tested); keys MinimumTC, MinimumTCValue, FixMinimumTCGate. Toggle reset per scene (GWX, WP3.md)
- patch / author name: Stiebler 4C "Minimum TC" (Shift+N).
- player effect: Shift+N toggles a "minimum time compression" mode and shows 4997 "Minimum Time Compression
  switched ON (min. 128)" or 4998 "... OFF". While it is ON (and flag 5 is on), the game raises the time compression
  to 128x at the end of every sim frame, overriding the event-driven TC drops.
- switch: the toggle 0x63f057 (byte, init 0 = off) is always available. Enforcement checks 0x63df05
  "Reduce 'Ship Sighted' mod" (GWX on); 0x63df07 "Minimum TC fix" is never read. Parameter: slider 0x63def8 float
  (GWX 128.0) = the minimum TC. Slider 0x63defc (GWX 1.0) has no reader in the exe or any GWX module.
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x40162b | CGameInput::PutChar (MATCH) | see change_patrol_grid | key 'N' |
  | 0x4d7611 (3+2) | CGameSim::Action (game/scene.cpp, MATCH) | `ret 4` (function end) | `jmp 0x6389c1` |
- cave code: 0x638abd-0x638af1 (toggle, inside the 0x638a91 dispatcher), 0x6389c1-0x6389fc. Unreached bytes
  0x6389fd-0x6389fe int3, 0x6389ff-0x638a00 "CD CE" marker, 0x638a01-0x638a05 (`fstp [ebx+0xc]; popal; ret`:
  the dead tail of an older version that ended with `ret` instead of `ret 4`), 0x638a06-0x638a07 int3,
  0x638a08-0x638a09 marker. Nothing jumps there.
- logic:
  ```
  void ToggleMinimumTC() {                       // 0x638abd
      g_63f057 ^= 1;
      g_pExitPrompt_r3->ShowOK(0, GetMenuString(g_63f057 == 1 ? 4997 : 4998));
  }
  // end of CGameSim::Action(float dt) (0x6389c1), every sim frame:
  if (flag[0x63df05] == 0xff && g_63f057 == 1) {
      ITimeComprManager* t = GetTimeComprManager();
      float m = *(float*)0x63def8;               // 128.0
      if (t->m_fCompr /*iface+8*/ < m)
          t->m_fCompr = t->m_fMax /*+0x10*/ = t->m_fPrevMax /*+0xc*/ = m;
  }
  return;                                        // ret 4
  ```
  Writing m_fMax raises the current limit over every cause limit of this frame (Utils/TimeCompr.cpp SetTimeCompr
  only lowers it). In effect TC cannot go below 128x while the mode is on, even with enemies near (only the
  next frame's limit causes clamp it again before the next forcing).
- new state: 0x63f057 byte toggle (init 0; process-lifetime; not reset per mission; not saved).
- source home: the toggle becomes a command (see change_patrol_grid "How vanilla dispatches"; `Key0=0x31,s,
  "Shift+N"`, DIK_N, Ctxt=1). The enforcement goes at the end of CGameSim::Action (game/scene.cpp, MATCH; last
  statement before return). Better, use an explicit ITimeComprManager call: there is no setter for m_fMax in the
  interface, so it needs a small Utils change or writing through CTimeComprManager.
- dependencies: strings 4997, 4998.
- ini proposal: `[Stiebler] MinimumTC` bool (enables the Shift+N command; GWX true; vanilla false). Gate it on its
  own key, not on ReduceShipSighted, and state that GWX gates enforcement on flag 5.
  `MinimumTCValue` float (128.0, range 1-1024).
- test idea: pure function ApplyMinimumTC(compr, prevMax, max, minTC, enabled) -> new triple.
- open questions: whether Stiebler meant flag 7 (the coupling to flag 5 may be an error in his switch table).

#### stiebler.surrender
- status: **implemented** (WP7): `cp::hooks::SurrenderArm` (call in MisCmd.cpp: WP5), `SurrenderPatrolReport`
  (RadioReports.cpp: WP6), `StieblerCmdSceneFrame` (the countdown, called by WP3), `SurrenderFinalText` /
  `SurrenderFinalCrew` (PageFinal.cpp: WP4), all in CPStieblerCmd.cpp; pure `ScuttleDueByMinuteOf` /
  `ScuttleDueByTimeOf` / `SavedByUboatOf` / `SurvivorSplitOf` / `SurrenderCrewExcludedOf` /
  `SurrenderExcludedOf` (tested). No MenuStaticText::Draw hook: the final page texts are copies (bug 1 not
  reproduced). Bug 2: FixSurrenderTimer. Bug 4 (user decision): FixSurrenderCrewTest=1 excludes the men
  already lost (HealthStatus +0x58 == 2) from the survivor draw, so only living crew (fit or wounded) can
  survive; 0 = the patch's Morale == 0 count
- patch / author name: Stiebler 4C "Surrender option" (abandon / scuttle the boat). The trigger part is
  documented by stiebler-b as stiebler.surrender_option (hooks 0x513ac2 / 0x513cea).
- player effect: the radio operator's "Abandon" button (vanilla CMD_Report_nearest_radio_contact, MnID
  0x3F290002, relabelled; reports 4809/4810 "Prepare to abandon the boat!") arms the option. Then "Send patrol
  report" starts it. The report's torpedo line reads "Abandoning U-boat" and a dialog says 566 "Scuttling charges
  set! 10 minutes to abandon boat! Set U-boat to crash-dive!". Ten game minutes later the hull is set to 2 hit
  points, so the boat is lost (crash dive). On the final page "U-boat destroyed by ..." reads "Abandoning
  U-boat". The ending crew line shows a random number of survivors, wounded 0, the rest dead. The "Mission
  Summary" heading reads "Saved by U-boat" (chance about hull % at the moment of abandoning) or "Saved by Allies".
- switch: 0x63df01 "Surrender Option" (GWX on), checked in the SendPatrolReport cave only. The MenuStaticText
  cave runs whenever 0x63f011 != 0. Constants: delay 10 minutes (immediate in 0x638458), hull 2.0 (0x40000000
  immediate at 0x63847c), probability scale 0.390625 = 100/256 (0x3ec80000 at 0x638524).
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x491271 (9) | CRadioReports::SendPatrolReport (Menu/RadioReports.cpp, MATCH) | `lea eax,[esp+0x11c]; mov esi,eax` (start of strcat(text, line) for the torpedo line 4172) | `jmp 0x638300; nop x4` |
  | 0x4cf5d3 (5) | MenuStaticText::Draw (menubase/menucontrols.cpp, MATCH) | `mov ecx,esi; call MenuItem::Draw` | `jmp 0x638428` (the cave does the call and the epilogue) |
  | 0x403a84 | CGame::ClearSlots | see stiebler.helper.mission_reset | |
  | 0x513ac2, 0x513cea | MisCmd::ReportContact | stiebler-b (arming: g_63f015 = 1 when the ExecuteCmd case index is 1 = radio contact) | |
  | 0x4b5736 | CMisUnitsConfig::UpdatePatrolOrders | stiebler.null_grid_fix stores &m_pszGrid in 0x63f07e; surrender clears it | |
- cave code: 0x638300-0x638423, 0x638428-0x63858d, 0x638591-0x638686 (crew line), 0x63868a-0x6386cd (crew count).
  Strings .pconst 0x63d03c-0x63d093, constants 0x63d060, 0x63d094-0x63d096.
- logic:
  ```
  // SendPatrolReport, after "\n" was appended, before strcat(text, line) (line = the "Torpedoes left: %d" text):
  if (flag[0x63df01] == 0xff) {
      if (g_63ff08) {                              // restore the final-page title from the last time
          g_63f015 = g_63f011 = g_63f012 = 0;
          char* t = g_63ff08; g_63ff08 = 0;
          strcpy(t, "U-boat destroyed ");          // 17 chars (0x63d04e)
          t[17] = 'b';                             // the NUL lands on the 'b' of "by": "U-boat destroyed by ..." is back
          if (g_63ff0c) strcpy(g_63ff0c, "Mission Summary");   // 0x63d084; g_63ff0c is not cleared
      }
      g_63f011 = 0;
      if (g_63f015) {                              // armed
          g_63f016 = PlayerHull->remaining / PlayerHull->full * 100.0f;   // float hull %
          g_63f011 = 1;                            // waiting for the final page
          g_63f013 = minute_of_day();              // uint16 start time
          strcpy(line, "Abandoning U-boat");       // 0x63d03c: replaces the torpedo line of the report
          CountCrew();                             // 0x63868a -> g_63f021
          ShowOK(0, GetMenuString(566));
      }
  }
  // the report then continues (needs the vanilla 120-minute gap since the last patrol report, or it returns
  // early, before the hook, and nothing happens).

  // MenuStaticText::Draw, after the text was drawn; T = the drawn text pointer (the cave uses ECX as the font's
  // DrawText left it: the item's m_text +0x48, which is the GLOBAL menu string when the text comes from the table)
  if (g_63f011 != 0) {
      if (g_63f015 && (int16)(minute_of_day() - 10) > (int16)g_63f013) {   // 10 game minutes elapsed
          PlayerHull->remaining = 2.0f;            // +0xb8
          g_63f015 = 0;
      }
      if (g_63f011 == 1) {
          if (memcmp(T, "U-boat destroyed ", 17) == 0) {      // only 561-563 ("... by collision/pressure/flooding."); 560 "U-boat destroyed." has '.' at [16]
              g_63f012 = 1; g_63ff08 = T;
              strcpy(T, "Abandoning U-boat");                 // same length + NUL
              g_63f011 = 2;
          }
      } else if (g_63f012 == 1) {                  // count the following static texts drawn
          if (g_63f011 == 3) { g_63f023 = T; RewriteCrewLine(); }          // the 3rd: crew line (string 513)
          else if (g_63f011 == 4) {                                        // the 4th: heading 584 "Mission Summary"
              g_63ff0c = T;
              float r = (Random32() & 0xff) * 0.390625f;
              strcpy(T, r > g_63f016 ? "Saved by Allies" : "Saved by U-boat");
              g_63f011 = 0xff; g_63f012 = 0; g_63f015 = 0;
              if (g_63f07e) *(char**)g_63f07e = 0;                         // CMisUnitsConfig::m_pszGrid = NULL (see null_grid_fix)
          }
          g_63f011++;                              // 2->3, 3->4, 0xff->0 (done)
      }
  }
  MenuItem::Draw(cam);

  void CountCrew() {                               // 0x63868a
      g_63f021 = 0;
      for (SCrewRec* r = g_crew; r < (SCrewRec*)0x5fcdf0; r++)          // 121 records of 0xe4
          if (r->name[0] && r->id /*+0x38 NrComp*/ != -1 && *(int*)&r->m_morale /*+0x50*/ == 0) g_63f021++;
  }
  void RewriteCrewLine() {                         // 0x638591; T = "%2d healthy, %2d wounded, %2d dead|%2d healthy, ..." (513)
      // fields of 12 chars: start crew at T+0, +12, +24; end crew at T+32, +44, +56; each a 2-digit "%2d"
      g_63f01d = num(T+0) + num(T+12) + num(T+24); // start crew total. num(p) = (p[0]==' ' ? 0 : (p[0]-'0')*10) + p[1]-'0'
      int16 d = g_63f01d - g_63f021;               // NOTE the guard "if (d < 0) skip" is dead (cmp ax,0 + jb)
      g_63f01f = round((Random32() & 0xff) / 256.0 * d);   // fild/fidiv 256/fimul/fistp (round to nearest)
      g_63f021 = g_63f01d - g_63f01f;              // dead
      put2(T+32, g_63f01f);                        // healthy = survivors ("%2d": tens digit or ' ', units)
      T[44] = ' '; T[45] = '0';                    // wounded = 0
      put2(T+56, g_63f021);                        // dead
  }                                                // put2 uses div byte 10: a value >= 2560 would fault
  ```
  The career/end state is not changed: the game still ends the patrol as "U-boat destroyed" (whatever vanilla
  does with that). Only the texts change.
- new state (.pdata, process-lifetime, not saved; reset per mission by stiebler.helper.mission_reset where
  noted): 0x63f011 byte state (0 idle, 1 abandon running, 2-4 final-page sequence, 0xff -> 0) [reset];
  0x63f012 byte final page being patched [reset]; 0x63f013 uint16 abandon minute-of-day; 0x63f015 byte armed
  [reset; set by stiebler-b's 0x6386da]; 0x63f016 float hull % at abandon; 0x63f01d / 0x63f01f / 0x63f021 uint16
  start total / survivors / count then dead; 0x63f023 char* crew-line text; 0x63f027 dword ExecuteCmd case index
  (stiebler-b); 0x63ff08 char* patched title text (restored at the next patrol report); 0x63ff0c char* patched
  heading text (never cleared).
- bugs to decide on:
  (1) The modified texts are global menu strings (561-563, 584, and 513 is only a formatted copy). They stay
  modified until the next patrol report is sent with the option on. A boat lost in the next mission before any
  patrol report shows "Abandoning U-boat" and "Saved by ..." (0x63ff0c is restored but never cleared; harmless).
  (2) The 10-minute test uses minute-of-day: starting after 23:50 delays it to the next evening.
  (3) The order of the static texts drawn after the title is assumed (3rd = crew line, 4th = heading).
  (4) CountCrew tests Morale == 0.0 (+0x50, our header gameinfo_decls.h:241), which looks like a wrong offset
  (HealthStatus is +0x58). In practice the count is probably 0, so survivors = rand fraction of the whole start crew.
  Decided (user): the intent is "the men already lost cannot be saved": FixSurrenderCrewTest=1 counts used
  records with HealthStatus == 2 (lost; 0 fit, 1 wounded: CountCrewGrades' cases, docs/mechanics
  career-campaign.md), record 1 (H.sie's store) skipped, at most the end-crew dead count.
- source home: arming in MisCmd::ExecuteCmd case CMD_Report_nearest_radio_contact (MisCmd.cpp, MATCH). The start
  in CRadioReports::SendPatrolReport (Menu/RadioReports.cpp, MATCH), at the "Torpedoes left" strcat (line built
  from string 0x104c). The 10-minute timer goes in a per-frame game-time hook (CGameSim::Action), not in a Draw
  routine. The final page: SH3/Pages/PageFinal.cpp, CPageFinal::ResetAlpha (the subtitle SetText(titles[st-0x4e]),
  strings 0x230-0x233) and CPageFinal::FormatStats (the crew line, format 0x201 = 513, mission state m_6c..m_80;
  the last three are the end-crew counts). Set the texts there with copies, without patching the string table.
  CPageFinal is FITTED/MATCH per function; check.
- dependencies: GWX en_menu strings 560-563 (Stiebler's wording "U-boat destroyed by ..."), 566, 584, 513,
  2905/4809/4810 (button, reports), menu ini item `[G3F I211?] Name=&Abandon ItemID=0x3F290002` in RO Report
  (GWX menu_1024_768.ini), Commands_en.cfg Cmd451 Report_nearest_radio_contact MnID=0x3F290002 Str=2905.
- ini proposal: `[Stiebler] SurrenderOption` bool (true; off = vanilla). `SurrenderScuttleMinutes` int (10, 1-60),
  `SurrenderScuttleHullHP` float (2.0), `SurrenderUseRadioContactCommand` bool (true: GWX trigger; false: a
  dedicated new command CMD_Abandon_boat).
- test idea: pure functions. SurvivorSplit(startTotal, aliveCountArg, rnd8) -> (healthy, 0, dead). SavedByUboat(rnd8,
  hullPct) = rnd8*0.390625 <= hullPct. Crew-line patch on the string "12 healthy,  3 wounded,  0 dead|..." gives the
  expected bytes. Timer: start 600, now 610 -> no, 611 -> yes.
- open questions: what the vanilla flow does after the boat is lost (the career may end as normal for "destroyed").
  The code does not change it, and Stiebler's documentation would tell whether the career should continue.

#### stiebler.null_grid_fix
- status: **implemented** (WP7): `cp::hooks::NullGridPatrolRead` (game/gameinfo.cpp ReadPatrolsFile),
  `NullGridName` (call in CareerUtils.cpp: WP4), `NullGridOrder` (Mission/MisEvTrigObj.cpp UpdatePatrolOrders;
  a heap copy, hazards 2/3 not reproduced), all in CPPatrolGrid.cpp; pure `NullGridYearClassOf` /
  `NullGridFlotillaOf` / `NullGridPickOf` (tested); FixNullGridPatrolData
- patch / author name: Stiebler 4C "Null Grid Fix".
- player effect: after a flotilla / base transfer, vanilla gives the next patrol the order "NULL" (no patrol grid).
  With the fix the patrol gets a random grid that suits the year, the flotilla and the boat type.
- switch: 0x63df09 "Null Grid Fix" (GWX on), checked only in UpdateCareerStatus. The ReadPatrolsFile and
  UpdatePatrolOrders parts are unconditional.
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x441433 (6) | UpdateCareerStatus (SH3/Pages/CareerUtils.cpp, MATCH) | `mov edx,[0x51fd84]` ("NULL" dword for strcpy(m_baseName,"NULL")) | `jmp 0x638f00; nop` |
  | 0x4e71ae (7) | CGameInfo::ReadPatrolsFile (game/gameinfo.cpp, MATCH) | `mov ecx,[edi+esi*4+0x1d9944]` after GetPrivateProfileInt(section,"EndYear") | `jmp 0x639003; nop; nop` |
  | 0x4e7316 (7) | CGameInfo::ReadPatrolsFile (MATCH) | same, after GetPrivateProfileInt(section,"Flotilla") | `jmp 0x639052; nop; nop` |
  | 0x4b5736 (6) | CMisUnitsConfig::UpdatePatrolOrders (Mission/MisEvTrigObj.cpp, MATCH) | `je 0x4b57fb` (return when m_pszGrid == NULL) | `je 0x638f30` |
- cave code: 0x638f00-0x638f2b, 0x638f30-0x638f48, 0x638f4d-0x638ffe, 0x639003-0x63904d, 0x639052-0x639092
  (0x639093-0x639094 int3, 0x639095-0x639096 marker). Tables .pconst 0x63d1ef-0x63d34e (11 x 8 grids) and
  0x63d34f-0x63d358 (year table).
- logic:
  ```
  // ReadPatrolsFile, for every [PATROL nnn] read (the last one wins). P = the stale stack slot E-0x54
  // (E = esp after the call) = the argument of atoi inside FileManager CIniFile::GetPrivateProfileInt = the value text.
  // If the key was missing, the slot holds 0x20 (< 0x1000) and the test fails.
  after "EndYear":   v = 0; if (P >= 0x1000 && P[0]=='1' && P[1]=='9' && P[3] in '0'..'9') {
                         *(uint32*)&P[3] &= 0xf;  v = yearTable[P[3]]; }        // modifies the dead buffer
                     g_63f07b = v;               // yearTable (0x63d34f) = {0,0,1,0,0,2,0,0,0,0} for 19x0..19x9
  after "Flotilla":  v = 4; if (P >= 0x1000 && P[0]=='9' && P[1]=='0' && P[2] in '2'..'9') v = P[2]-'0';
                     g_63f07d = v;               // flotilla menu id 902..909 -> 2..9 (Flotilla.cfg: 907 = 23rd/29th Med, 908 = 12th)
  // UpdateCareerStatus, at strcpy(GIC()->m_baseName /*+0x1d9ced, the patrol-area name*/, "NULL")
  // (runs when the patrol's start base m_16c != the current base m_1d9e48):
  if (flag[0x63df09] == 0xff) {
      if (*(uint32*)0x5f631e == 0) MakeGrid();
      *(uint32*)m_baseName = *(uint32*)0x5f631e; m_baseName[4] = 0;     // instead of "NULL"
  }
  void MakeGrid() {                                // 0x638f4d
      if (g_63f07d == 7) g_63f07b = 3;             // Med flotilla
      if (g_63f07d == 8) g_63f07b = 4;             // 12th flotilla
      int t = g_CampaignMode /*0x5f603c: boat type 0 II, 1 VII, 2 IX, 3 XXI*/; if (t == 3) t = 2;
      if (g_63f07b >= 3) t = 0;
      g_63f07c = t;
      g_63f07a = (Random32() & 7) * 4;
      int off = g_63f07b * 0x60; if (g_63f07b >= 4) off -= 0x40;
      off += t * 0x20; if (off >= 0x156) off = 0x20;
      *(uint32*)0x5f631e = *(uint32*)(0x63d1ef + off + g_63f07a);  *(char*)0x5f6322 = 0;
  }
  // UpdatePatrolOrders, when m_pPos != 0 and m_pszGrid == NULL (career patrols only; MisUnits.cpp:783):
  this->m_pszGrid = (char*)0x5f631e;  g_63f07e = (int)&this->m_pszGrid;  return;
  ```
  Grid table 0x63d1ef: group = off/0x20 = 3*yearClass + type for yearClass 0-2; 9 for the Med flotilla; 10 for the
  12th flotilla:

  | group | VA | year class / type | grids |
  |---|---|---|---|
  | 0 | 0x63d1ef | default / II | AN17 AM39 AM29 AM27 AM25 AM32 AN51 AN58 |
  | 1 | 0x63d20f | default / VII | AL66 AL32 AL38 BE63 BE93 BE34 CF32 CG79 |
  | 2 | 0x63d22f | default / IX, XXI | DH33 CF32 ET43 CF64 CG88 CF98 EJ93 EJ11 |
  | 3 | 0x63d24f | 1942 / II | AM39 AM29 AM27 AM25 AM32 BE37 AM79 AM19 |
  | 4 | 0x63d26f | 1942 / VII | CG79 CG87 AK13 BG34 AL93 BE62 AL66 AE87 |
  | 5 | 0x63d28f | 1942 / IX, XXI | CA73 BB97 EC39 DN78 CA76 DC79 DN25 DB94 |
  | 6 | 0x63d2af | 1945 / II | AN17 AN76 AN51 AN58 AN26 AN81 AN84 AN31 |
  | 7 | 0x63d2cf | 1945 / VII | AN17 AN76 AN51 BE21 BE45 BE33 BE35 AM89 |
  | 8 | 0x63d2ef | 1945 / IX, XXI | CA73 BB97 BB79 BB59 CG79 CG87 CF98 CF32 |
  | 9 | 0x63d30f | flotilla 907 (Med), any type | CN63 CJ87 CH93 CN26 CH57 CO17 CO51 CJ76 |
  | 10 | 0x63d32f | flotilla 908 (12th), any type | GR82 GR89 ES19 FQ58 FQ79 EW78 GR91 GR83 |

  Year class: the LAST digit of the last patrol's EndYear through the year table: 1942 -> 1, 1945 -> 2, all
  other years -> 0 (the table bytes as shipped).
- new state: 0x63f07a byte random offset; 0x63f07b byte year class; 0x63f07c byte type column; 0x63f07d byte
  flotilla digit (default 4); 0x63f07e dword address of CMisUnitsConfig::m_pszGrid (when the static buffer was
  installed); **0x5f631e-0x5f6322 = a 4-char + NUL grid buffer inside the .bss crew array g_crew[1]
  (SCrewRec +0xe4; bytes +2..+6 of crew record 1's name)**. It is generated once and reused for every later
  NULL case in the session. Persistence: the grid copied into m_baseName goes into the career (SaveCareer
  strcpy(PATS.m_patrolArea, m_baseName), Patrols cfg "PatrolArea"; CampaignUtils.cpp:455 writes it to the
  player-sub ini, because it is no longer "NULL"). So the generated grid is saved like a normal order.
- hazards (do not reproduce):
  (1) The buffer at 0x5f631e lies inside g_crew[1].name. If crew record 1 has a name, the "grid" is name chars
  2-5, and Change Patrol Grid then writes into that crew name. I could not verify statically whether record 1 is
  always empty.
  (2) Installing a static pointer as m_pszPatrolArea means CMisUnitsConfig::Reset (MisUnits.cpp:85,
  EngFree(m_pszPatrolArea)) frees a non-heap pointer at the next reset, unless the surrender path cleared it first
  (that is probably why surrender writes *0x63f07e = 0).
  (3) The UpdatePatrolOrders part is unconditional and installs the buffer even when it is still empty (""),
  which can never match a grid name.
  (4) The flotilla read is that of the last patrol, i.e. normally the OLD flotilla before the transfer that
  caused the NULL grid.
  (5) The year/flotilla values come from reading a dead stack buffer. In our C++ read
  m_patrols[career][count-1].m_endYear and .m_5f3c directly.
- source home: SH3/Pages/CareerUtils.cpp UpdateCareerStatus (MATCH), the `strcpy(GIC()->m_baseName, "NULL")` at
  line 1022 (also lines 975-977: the patrol-assignment code that picks m_flotillas[flot].m_names[..] or "NULL".
  Check whether the GWX fix should also cover that path: Stiebler hooks only line 1022). Inputs: the last patrol
  record (game/gameinfo.cpp ReadPatrolsFile fills m_patrols[career][idx].m_endYear / m_5f3c "Flotilla"),
  g_CampaignMode. Drop the UpdatePatrolOrders part (Mission/MisEvTrigObj.cpp, MATCH), or give it a heap
  StrDup if a fallback is wanted.
- dependencies: none outside the exe (the grid names must exist on the map grid).
- ini proposal: `[Stiebler] NullGridFix` bool (true; off = vanilla "NULL").
- test idea: pure function NullGridPick(endYear, flotillaId, boatType, rnd3) -> grid, checked against the table
  (e.g. 1942/VII/rnd 2 -> "AK13"; flotilla 907 -> group 9 whatever the year; type XXI -> IX column; type II with
  1944 -> group 0).
- open questions: whether the year table {1942 -> 1942 set, 1945 -> late set, else default} is intended (for
  example, the IX "default" set DH/ET/EJ suits 1943-44 while the 1945 set looks like home waters). Also whether
  g_crew[1] is ever populated.

#### stiebler.air_torpedo_fido
- status: **implemented** (WP8): `cp::hooks::FidoDamageReportKind` / `FidoHullReportText` /
  `FidoAfterContactsInRange` (CPStieblerSim.cpp; calls in game/gameinfo.cpp by WP7), pure `FidoArmedOf` /
  `FidoExpiredOf` / `FidoHitOf` / `FidoHullAfterHitOf` (tested); bug fix `FixFidoMidnightWindow`; state per
  scene (WP3.md); see WP8.md
- patch / author name: Stiebler 4C "Air Torpedo (Fido)".
- player effect (flag on; GWX off): from June 1943, when an aircraft attack produces the "Depth charges in the
  water!" crew report, the report reads "Incoming Torpedo!!" instead, the speech becomes "SoM_K_IncomingTorpedo"
  (SH3Sound.act patch) and TC drops to 1x. For up to 10 game minutes the homing torpedo may hit (chance per check
  1/64, then hit if rand(0..15) * own speed (kn) >= 28). A hit gives report 4995 "Torpedo has hit us! We have severe
  damage!!" and removes 75 % of the full hull hit points (clamped at 0, i.e. sunk at once if already damaged).
- switch: 0x63df0b "Air Torpedo (Fido)" (GWX 0x00 = off). It is checked at the trigger; the monitor cave runs
  while 0x63f087 == 1, which can only be set with the flag on. No ini parameters.
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x4fa31b (6) | CGameInfo::CheckHullReports (game/gameinfo.cpp, MATCH) | `call [eax+0x948]` = SIMSTR(0x25b) (603 "Depth charges in the water!") in the side!=0 / m_1fea9c branch | `jmp 0x639214; nop` |
  | 0x4fa5e9 (5) | CGameInfo::UpdateMonitoring (MATCH) | `call CheckContactsInRange` (first statement) | `jmp 0x6392ba` |
  | 0x4fa6ae (5) | CGameInfo::UpdateMonitoring (MATCH) | `call CheckDamageReports` (the m_1fea8c && m_1fea98 <= 0 branch, first call; eax = kind) | `jmp 0x639200` |
- cave code: 0x639200-0x63920f, 0x639214-0x6392b5, 0x6392ba-0x6393db (0x6393dc-0x6393dd int3, 0x6393de marker).
  String 0x63d371 "Incoming Torpedo!!".
- logic:
  ```
  // UpdateMonitoring, before CheckDamageReports(kind, ...):
  g_63f083 = kind;          // 1 = m_1fead0 (detected by a warship/sub-type unit), 2 = m_1fead1 (detected by any other unit, i.e. aircraft), 0
  // CheckHullReports, after text = SIMSTR(0x25b):
  if (flag[0x63df0b] == 0xff) {
      int k = g_63f083; g_63f083 = 0;
      if (k == 2 && g_63f087 != 1 && (wYear - 1939) * 12 + wMonth >= 54) {     // June 1943 or later
          text = "Incoming Torpedo!!";             // replaces the report text (eax is overwritten)
          g_63f087 = 1;  g_63f08a = 1;             // active; SH3Sound.act speech substitution armed
          GetTimeComprManager()->m_fCompr = 1.0f;  // iface+8
          g_63f088 = minute_of_day();
      }
  }
  // UpdateMonitoring, after CheckContactsInRange (each call):
  if (g_63f087 == 1) {
      if ((uint16)(minute_of_day() - 10) >= g_63f088) { g_63f087 = g_63f08a = 0; g_63f088 = 0; }   // missed (wraps at midnight: expires early)
      else { Random32(); if ((Random32() & 0x3f) == 0) {                                       // 1/64 per call
          g_63f087 = g_63f08a = 0; g_63f088 = 0;
          Random32(); int r = Random32() & 0xf;
          if (r * ((SimUnit*)g_pOwnContact)->speed /*+0x68, knots*/ >= 28.0f) {
              OrdersQueue::Report(0, 0x1383 /*4995*/, -1, 0.0f);   // via H.sie helper 0x637000 (hsie group)
              PlayerHull->remaining -= 0.75f * PlayerHull->full;
              if (PlayerHull->remaining <= 0) PlayerHull->remaining = 0;
          } } }
  }
  ```
  SH3Sound.act (GWX file, patched by Stiebler): SdSpeechCtl::Speak (SH3Sound/SdSpeechCtl.cpp, 0x10006340) jumps at
  0x100063da to 0x1000a218. There, if *(char*)0x63f08a == 1 and the speech file name has 'S' at [2] and
  "Depth_charges_in_the_water_sir" at [8] (e.g. "1\SoM_K_Depth_charges_in_the_water_sir"), the file becomes
  "SoM_K_IncomingTorpedo" (DLL data 0x1000a351) and the DLL clears 0x63f08a. The same block substitutes
  "Ship_spotted" -> "WaO_K_SmokeHorizon" for 0x63f002 (stiebler-b, smoke on horizon). Files:
  data/Sound/Speech(/_En)/SoM_K_IncomingTorpedo.ogg (GWX).
- new state: 0x63f083 dword last damage-report kind; 0x63f087 byte active; 0x63f088 uint16 start minute;
  0x63f08a byte speech-substitution request (read/cleared by SH3Sound.act). Not reset per mission (a torpedo
  active at mission end stays "active" until its 10 minutes pass in the next mission). Not saved.
- source home: game/gameinfo.cpp CheckHullReports / UpdateMonitoring (MATCH) for the logic;
  SH3Sound/SdSpeechCtl.cpp Speak for the speech substitution (better: pick the speech in the exe, not by file-name
  matching in the DLL).
- dependencies: patched SH3Sound.act; SoM_K_IncomingTorpedo.ogg; string 4995; English hard-coded
  "Incoming Torpedo!!" (should become a menu string).
- ini proposal: `[Stiebler] AirTorpedoFido` bool (GWX false; off = vanilla). Optional `FidoStartYearMonth` (1943-06),
  `FidoWindowMinutes` (10), `FidoHitChancePerCheck` (1/64), `FidoHitSpeedThreshold` (28 = r*kn), `FidoDamageFraction`
  (0.75).
- test idea: pure functions FidoArmed(kind, date) and FidoResolve(r6, r4, speedKn) -> none/miss/hit;
  ApplyHit(remaining, full).
- open questions: how often UpdateMonitoring runs (sets the real hit rate); the exact meaning of m_1fead1
  ("detected by a non-warship unit", GameInfoSensor.cpp:135) taken as "aircraft".

---

#### Notes for the BdU congratulations / other groups
- No code of my assignment touches the BdU congratulation code (0x634192, hsie-b). stiebler.helper.bdu_radio_message
  is used only by Change Patrol Grid.
- The 0x638df4 per-second dispatcher also calls 0x638750 (stiebler.silent_running, stiebler-b).
- "Reduce 'Ship Sighted'" (0x638901, stiebler-b) shares 0x63f040 (hour key) with the patrol-grid timer.
- 0x6390c0 (Weather Meter, from 0x47cf47) is not in my assignment; its constants are 0x63d359-0x63d370.

### .pconst 0x63d000-0x63d388 roles

| range | content | role |
|---|---|---|
| 0x63d000-0x63d00c | "Ship spotted" | smoke_on_horizon (stiebler-b) |
| 0x63d00d-0x63d03b | "Smoke on horizon, sir! Bearing %03d! %s range!" | smoke_on_horizon (stiebler-b) |
| 0x63d03c-0x63d04d | "Abandoning U-boat" | surrender: report line + final-page title |
| 0x63d04e-0x63d05f | "U-boat destroyed " (17 + NUL) | surrender: title match / restore |
| 0x63d060-0x63d063 | dword 17 | surrender: compare length |
| 0x63d064-0x63d073 | "Saved by Allies" | surrender heading |
| 0x63d074-0x63d083 | "Saved by U-boat" | surrender heading |
| 0x63d084-0x63d093 | "Mission Summary" | surrender: heading restore (= string 584) |
| 0x63d094 | byte 10 | surrender crew line: digit base (mul/div) |
| 0x63d095-0x63d096 | word 256 (overlaps) | surrender crew line: fidiv 256 |
| 0x63d097-0x63d098 | 00 00 | filler |
| 0x63d099-0x63d0d8 | floats | silent_running / shallow_water_asdic (stiebler-b) |
| 0x63d0d9-0x63d0dc | float 10.0 | change_patrol_grid max depth |
| 0x63d0dd-0x63d1ec | 17 x 4 grid names | change_patrol_grid area table |
| 0x63d1ed-0x63d1ee | cc cc | padding |
| 0x63d1ef-0x63d34e | 11 x 8 grid names | null_grid_fix table |
| 0x63d34f-0x63d358 | bytes 0,0,1,0,0,2,0,0,0,0 | null_grid_fix year table (index = last digit of EndYear) |
| 0x63d359-0x63d370 | floats 1,4,10,25,50,20 | weather_meter (other) |
| 0x63d371-0x63d383 | "Incoming Torpedo!!" | air_torpedo_fido report text |
| 0x63d384-0x63d388 | "NULL" | unreferenced |
| 0x63def8 | float 128.0 | minimum_tc value |
| 0x63defc | float 1.0 | unreferenced anywhere |

### .pdata roles (my features; the others are in stiebler-b's table)
0x63f011, 0x63f012, 0x63f013, 0x63f015, 0x63f016, 0x63f01d, 0x63f01f, 0x63f021, 0x63f023, 0x63ff08, 0x63ff0c:
surrender. 0x63f040 (shared hour key), 0x63f048, 0x63f049, 0x63f04a, 0x63f04e, 0x63f052-0x63f056:
change_patrol_grid. 0x63f057: minimum_tc. 0x63f07a-0x63f07d, 0x63f07e: null_grid_fix (0x63f07e also used by
surrender). 0x63f083, 0x63f087, 0x63f088, 0x63f08a: air_torpedo_fido. 0x5f631e-0x5f6322 (.bss inside g_crew[1]):
null_grid_fix buffer. Unreferenced: 0x63f059-0x63f079 "Very longest base I can think of", 0x63ff10 "Null",
0x63e002 (H.sie pointer slot, see stiebler-b). No .pdata state of mine is in any save-game path (I found no save
hook in my caves). H.sie's savegame_store helper (hsie-b) is not called by any of my caves.

### Coverage

| range | feature |
|---|---|
| 0x638a91-0x638af6 | change_patrol_grid ('M') + minimum_tc ('N', 0x638abd-0x638af1) key dispatch |
| 0x638af9-0x638b0f | change_patrol_grid (button) |
| 0x638b12-0x638d26 (+int3 0x638d27-0x638d2a) | change_patrol_grid request |
| 0x638d2b-0x638d6c, 0x638dca-0x638def | change_patrol_grid reply timer (also listed by stiebler-b as per_second_dispatch) |
| 0x638d6f-0x638dc5 | stiebler.helper.bdu_radio_message |
| 0x638df4-0x638e0e | stiebler-b per_second_dispatch (calls my 0x638dca) |
| 0x6389c1-0x6389fc | minimum_tc enforcement |
| 0x6389fd-0x638a0a | dead tail + markers (uncovered.txt), minimum_tc leftover, never executed |
| 0x638a31-0x638a6c | stiebler.helper.game_hour_key (stiebler-b) |
| 0x6382a1-0x6382ed (+0x6382ee-0x6382f1 pad/marker) | stiebler.helper.mission_reset |
| 0x638300-0x638423, 0x638428-0x63858d, 0x638591-0x638686, 0x63868a-0x6386cd | surrender |
| 0x638f00-0x638f2b, 0x638f30-0x638f48, 0x638f4d-0x638ffe, 0x639003-0x63904d, 0x639052-0x639092 | null_grid_fix |
| 0x639200-0x63920f, 0x639214-0x6392b5, 0x6392ba-0x6393db | air_torpedo_fido |

Every instruction of the assigned caves is attributed. Not attributable: none. Changes seen that belong to other
groups: SH3Sound.act speech-substitution patch (0x100063da -> 0x1000a218, smoke + Fido: the DLL agent);
0x513ac2 / 0x513cea surrender arming (stiebler-b); the GWX data files (menu ini buttons 0x3F290002 "&Abandon" and
0x3F290006, Commands_en.cfg Cmd451 / Cmd455, en_menu strings) that the features need.


---

# Stiebler B: smoke on horizon, ship sighted, CAM ship, asdic, turms, weather meter, silent running

Scope: the Stiebler hooks/caves listed in the assignment (contacts / air strikes / terrain / unit texture /
layout / SubCmd / per-second routine) and the Stiebler data ranges named there.
All addresses are GWX sh3.exe VAs. "TC" = time compression. Field names come from our headers.

Two corrections to the assignment's guesses, found while reading the code:
- The CreateAirStrike / UpdateAirStrikes hooks are **CAM-ship only**. Air Torpedo (Fido) lives elsewhere: flag
  0x63df0b is read only at 0x63921a, inside the caves reached from CGameInfo::CheckHullReports 0x4fa31b ->
  0x639214 and CGameInfo::UpdateMonitoring 0x4fa5e9 / 0x4fa6ae -> 0x6392ba / 0x639200 ("Incoming Torpedo!!"
  0x63d371 is pushed at 0x639270). Those hooks are another group's.
- The SubCmd::ExecuteCmd hooks (0x5126f1 / 0x51272a -> 0x639150) are **not** the Silent-Running fix. They set a
  guard byte that SH3Sim.act reads (the DLL's weather speed reduction, i.e. Stiebler's "Ship-Speed" item).
  The Silent-Running fix is the per-second routine 0x638750.
- The ReportContact hooks (0x513ac2 / 0x513cea) belong to the **Surrender/Abandon** option. They are not part of
  Smoke-on-Horizon or Reduce 'Ship Sighted'.

Time-compression manager layout used below (checked in GWX Utils.dll): the ITimeComprManager pointer returned by
GetTimeComprManager (0x50eccc thunk) has +4 m_fPrevCompr, +8 m_fCompr (requested TC), +0xc m_fPrevMax,
+0x10 m_fMax (current limit), +0x14 m_aCompr[15]. SetTimeCompr(mode, f) (vtable +0x1c): mode < 15 ->
m_fMax = min(m_fMax, m_aCompr[mode]); mode == 18 -> m_fMax = min(m_fMax, f); any other mode leaves m_fMax
unchanged. After that, m_fCompr = min(m_fCompr, m_fMax). GetTimeCompr(0x12) (0x50ecc6) returns m_fPrevCompr,
which is the current TC.

---

#### stiebler.helper.game_hour_key
- status: **implemented** (WP3): `cp::core::GameHourKey()` (stores g_cps.stiebler.hourKey), pure `HourKeyOf`,
  `MinuteOfDay()` / `MinuteOfDayOf` (tested)
- patch / author name: Stiebler 4C, shared helper (used by Reduce 'Ship Sighted' and by Change Patrol Grid).
- player effect: none by itself. It turns the game clock into a comparable "hour stamp".
- switch: none.
- hooks: none. It is called from 0x638913 (stiebler.reduce_ship_sighted), 0x638dd3 (patrol-grid timer, see
  stiebler.helper.per_second_dispatch) and 0x638b31 (Change Patrol Grid, other group).
- cave code: 0x638a31-0x638a6c (pad 0x638a6d-0x638a6e, marker "CD CE" 0x638a6f-0x638a70).
- logic (pushal/popal, so no register changes):
  ```
  SYSTEMTIME& t = g_pSim->m_time;                 // CGameSim +0x82c (wYear +0x82c, wMonth +0x82e, wDay +0x832, wHour +0x834)
  key = ((t.wYear - 1938) & 0xff) << 24 | (t.wMonth & 0xff) << 16 | (uint16)(24 * (uint8)t.wDay + t.wHour);
  g_63f040 = key;
  ```
  Differences within one month are in hours. When the month or year changes, the key jumps by about 65536 or
  more, so any "N hours since" test made across a month boundary counts as a long time.
  Smoke-on-Horizon has its own inline copy of this computation (0x638152-0x638188, result to 0x63f005).
- new state: 0x63f040 dword (last computed key, init 0, not saved).
- source home: a small free function (e.g. CommunityPatches::GameHourKey(const SYSTEMTIME&)) next to the features
  that use it.
- ini proposal: none.
- test idea: a pure function. 1940-05-31 23h -> (2<<24)|(5<<16)|(31*24+23). Check the month-boundary jump.
- open questions: none.

#### stiebler.smoke_on_horizon
- status: **implemented** (WP8): `cp::hooks::SmokeOnHorizonFormat` (CPStieblerSim.cpp; call in
  Menu/RadioReports.cpp by WP6), reset in `StieblerSimOnEnterGame`; pure `SmokeConvoyContactOf` /
  `SmokeIntervalOk` / `SmokeTextMatches` (tested); `FixLanguageIndependentText` (string id 810); see WP8.md
- patch / author name: Stiebler 4C, "Smoke on Horizon" mod.
- player effect: in daytime and good visibility, when an enemy convoy (a group contact of size class >= 1) is in the
  contact list, a new visual "Ship spotted" report reads "Smoke on horizon, sir! Bearing NNN! <range> range!"
  instead, and TC drops to 1. At most once per 12 game hours.
- switch: 0x63df02 "Smoke-on-Horizon Mod", GWX on (0xff). No parameters.
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x4920e4 (6 bytes) | CRadioReports::AddContact (Menu/RadioReports.cpp, MATCH) | `call [esi+0x948]` (SIMSTR, the menu-string getter, here for id 0x32a = 810 "Ship spotted! Bearing %03d! %s range!") | `jmp 0x638100; nop` |

  The hooked call is the format-string fetch of the first report in AddContact's visual branch
  (`(c->m_flags & 1) && !(c->m_104 & 1)`, kind not 0/3). Its result is passed to sprintf, then to
  PostLogMessage(buf, 5, sim, 0, true, v).
- cave code: 0x638100-0x6381fe (pad 0x6381ff-0x638200), 0x638201-0x63829c (pad 0x63829d-0x6382a0).
- logic:
  ```
  char* fmt = SIMSTR(0x32a);                     // the original call, repeated in the cave
  if (flag[0x63df02] != 0xff) return fmt;
  if (fmt[0] != 'S') return fmt;
  g_63f00d = (uint16)g_pSim->m_mission->m_nWeather275c;        // CMission +0x275c, the Fog level
  if ((int8)g_63f00d >= 2) return fmt;                         // medium or heavy fog: no smoke
  if (!IsPeriscopeRaised()) return fmt;          // 0x473850. Despite our name, it tests sim->m_80c (the "Sun"
                                                 // object, scene.h) +0x94 >= 0, i.e. the sun is above the horizon: DAYTIME
  now = hour_key(g_pSim->m_time);  g_63f005 = now;             // inline copy of the helper
  if ((int)(now - 12) < (int)g_63f009) return fmt;             // less than 12 h since the last smoke report
  g_63f009 = 0;
  ScanConvoy();                                  // 0x638201, sets g_63f002
  if (g_63f002 != 1) return fmt;
  if (strncmp-like: fmt[1..] starts with "hip spotted") {      // compares "Ship spotted" (0x63d000) from index 1
      GetTimeComprManager()->m_fCompr = 1.0f;    // [mgr+8]: requested TC := 1 (the limit is not touched)
      g_63f009 = g_63f005;                       // remember the time of this smoke report
      return "Smoke on horizon, sir! Bearing %03d! %s range!";   // 0x63d00d, hard-coded English
  }
  return fmt;

  void ScanConvoy() {                            // 0x638201
      g_63f002 = 0;  g_63f003 = 0xffff;
      for (sUnitContact* c = g_pContactList; c; c = c->next /* +4 */) {
          if (c->m_kind != 0) goto next;         // +0x11c: kind 0 (our MisContacts.h: CONTACT_OWN; MisNet.cpp's
                                                 // naming makes class 0x20001001 a *group*: this is the group contact)
          if (c->m_bRemoved) goto next;          // +0x110
          int t = c->m_type;                     // +0xfc
          if (!((t >= 0 && t <= 13) || (t >= 100 && t <= 104))) goto next;   // ships or submarines
          int own = g_pOwnContact->m_side;       // +0x108
          if (own == 2) { if (c->m_side != 1) goto next; }
          else if (own == 1) { if (c->m_side != 2) goto next; }
          else goto next;                        // only the opposing Axis/Allied side; neutrals never count
          (void)(c->m_flags & 1);                // test byte [+0x100],1 followed by 2 NOPs: a removed check, no effect
          if (c->m_nSizeClass >= 1) g_63f002 = 1;   // +0x10c, size class >= "Small" (GWX Contacts.cfg: 4+ units)
      next:
          g_63f003++;                            // counter, never read
      }
  }
  ```
  Notes: the text test compares the menu text, so the feature only works when string 810 begins with "Ship
  spotted" (English menu). The replacement text is English. The report's v[] values (the speech selector
  arguments) are unchanged. Nothing in the exe picks the speech file WaO_K_SmokeHorizon.ogg.
- new state (.pdata, none saved in the savegame):
  0x63f002 byte (convoy found), 0x63f003 word (scan counter, write-only), 0x63f005 dword (hour key now),
  0x63f009 dword (hour key of the last smoke report; 0 = none), 0x63f00d word (fog copy).
  0x63f009 and 0x63f002 are reset to 0 by the CGame::ClearSlots cave 0x6382a1 (hook 0x403a84, other group's
  entry), which runs when a game is entered or loaded.
  Constants: 0x63d000 "Ship spotted", 0x63d00d the smoke format.
- source home: Menu/RadioReports.cpp CRadioReports::AddContact (MATCH), the first `sprintf(buf, SIMSTR(0x32a), ...)`
  in the visual branch. Today it formats "Ship spotted" and posts it with category 5.
  Implementation: pick the format through a hook function (`CP_SmokeFormat(fmt)`). Better: compare string ids,
  not text (fmt id 0x32a), so it also works in other languages, and take the smoke text from a new menu string
  id (falling back to the English constant).
- dependencies: none (no DLL). Contacts.cfg size classes decide what counts as a convoy.
- ini proposal: `SmokeOnHorizon` bool, default true (GWX), vanilla false. Optional `SmokeOnHorizonIntervalHours`
  int 1..48 default 12; `SmokeOnHorizonMaxFog` int 0..3 default 1.
- test idea: pure function `ShouldReportSmoke(fog, sunUp, nowKey, lastKey, contacts[])`, given a contact array
  (kind, removed, type, side, sizeClass) and the own side. Cases: neutral convoy -> false; own side 2 with an
  Allied group of size class 1 -> true; fog 2 -> false; nowKey-12 < lastKey -> false.
- open questions: the speech file (WaO_K_SmokeHorizon.ogg) is not selected by exe code. Probably GWX speech data
  or another mechanism; not found here.

#### stiebler.reduce_ship_sighted
- status: **implemented** (WP8): `cp::hooks::ReduceShipSightedMode` (CPStieblerSim.cpp; call in
  sh3commands/InOutCmd/MisCmd.cpp by WP5), pure `ReduceShipSightedModeOf` (tested); see WP8.md
- patch / author name: Stiebler 4C, "Warning Dialog Box" / Reduce 'Ship Sighted' mod.
- player effect: after a new-closest-contact warning has dropped TC once, further ship/sub/land warnings within 6
  game hours no longer drop TC. Aircraft warnings always drop it. The warning message itself is still sent.
- switch: 0x63df05 "Reduce 'Ship Sighted' mod", GWX on. The same flag also gates the Minimum-TC enforcement cave
  0x6389c1 (CGameSim::Action 0x4d7611, other group). Flag 7 "Minimum TC fix" (0x63df07) is not read by any code
  in the exe or the GWX DLLs.
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x513a19 (9 bytes) | MisCmd::CheckClosestContacts (sh3commands/InOutCmd/MisCmd.cpp, MATCH) | `push 0x3f800000; push 1; mov ecx,eax` (the arguments of GetTimeComprManager()->SetTimeCompr(1, 1.0f)) | `jmp 0x638901; nop x4` |
- cave code: 0x638901-0x638959 (pad 0x63895a-0x63895d). It calls stiebler.helper.game_hour_key 0x638a31.
- logic (edi = loop index i = unit category of GetUnitCategory: 0 ships, 1 subs, 2 land?, 3 aircraft 300-306, 4 bases):
  ```
  for (i = 0..4) if (c = g_pContactsMgr->GetClosest(i)) {
      int mode = 1;
      if (flag[0x63df05] == 0xff && i != 3) {
          g_63f040 = hour_key();
          if ((int)(g_63f040 - 6) <= (int)g_63f044) mode = 0x80;  // within 6 h of the last drop: mode 128 = no limit change
          else g_63f044 = g_63f040;
      } else
          g_63f044 = g_63f040;                    // (flag off or aircraft: copies the *last computed* key, which may be stale)
      GetTimeComprManager()->SetTimeCompr(mode, 1.0f);   // mode 1 = "RealTime" cause, limit 1.0
      SendGameMessage(0x3f000000, 0xaaaa1003, 0x200, c, &sent);  ... (unchanged)
  }
  ```
  Effect of mode 0x80: Utils.dll's SetTimeCompr ignores modes >= 15 other than 18, so TC is not lowered at
  all. The readme's "TC max 128" wording describes the argument, not what the call does.
- new state: 0x63f044 dword (hour key of the last real TC drop, init 0, not saved, not reset by ClearSlots);
  0x63f040 (helper output).
- source home: MisCmd.cpp MisCmd::CheckClosestContacts (MATCH). Today it calls SetTimeCompr(1, 1.0f) for every
  closest new contact, then sends message 0xaaaa1003.
- dependencies: none.
- ini proposal: `ReduceShipSighted` bool, default true, vanilla false; `ReduceShipSightedHours` int 0..48, default 6.
- test idea: a pure state machine `bool DropTC(int cat, int nowKey, int* lastKey)`. Sequence: drop at t0, no drop
  at t0+6, drop at t0+7, always drop for cat 3.
- open questions: the flag-off / aircraft branch copies a possibly stale 0x63f040 (harmless; reproduce or simplify
  to "update on every real drop").

#### stiebler.surrender_option (exe trigger part; the main logic belongs to the other group)
- status: **implemented** (WP7): `cp::hooks::SurrenderArm` (CPStieblerCmd.cpp), called by WP5 in MisCmd.cpp
  ExecuteCmd case CMD_Report_nearest_radio_contact (no register trick)
- patch / author name: Stiebler 4C, Surrender / Abandon-the-boat option.
- player effect: the vanilla "report nearest radar contact" command (GWX relabels it via strings 2905 "Abandon the
  boat!" and 4809/4810 "Prepare to abandon the boat!") now also arms the abandon sequence.
- switch: the trigger has no switch. Arming happens whatever the switch says. The consumer (0x638300 in
  CRadioReports::SendPatrolReport, 0x638428 in MenuStaticText::Draw) checks 0x63df01 "Surrender Option" (GWX on).
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x513ac2 (9 bytes) | MisCmd::ReportContact (MisCmd.cpp, MATCH) | `xor eax,eax; test esi,esi; mov byte [esp+0x20],0` | `jmp 0x6386fa; nop x4` |
  | 0x513cea (5 bytes) | MisCmd::ReportContact (MATCH) | `mov eax,[g_pGame]` | `jmp 0x6386da` |
- cave code: 0x6386fa-0x63870d (pad 0x63870e-0x638710, marker 0x638711-0x638712), 0x6386da-0x6386f6 (pad
  0x6386f7-0x6386f9).
- logic:
  ```
  // entry (0x6386fa): replays the 3 original instructions, then
  g_63f027 = edx;   // edx still holds MisCmd::ExecuteCmd's jump-table index (movzx edx,[0x514454+cmd-0x10f]);
                    // FindNearestContact does not touch edx when its filter is 0. Index 1 = case 0x114 =
                    // CMD_Report_nearest_radio_contact: ReportContact(FindNearestContact(0x40,0), 3, 0x12c9, 0x12ca, true, true)
  ...
  // just before PostLogMessage (0x6386da):
  if (g_63f027 == 1) g_63f015 = 1;          // abandon requested
  ```
  The flag is set whether or not a contact was found (4809 or 4810 is shown). Other callers of ReportContact
  (indices 0, 5, 6) leave it unchanged.
- new state: 0x63f027 dword (last ExecuteCmd case index), 0x63f015 byte (abandon armed). 0x63f015 is read and
  cleared by 0x638300 / 0x638428 and reset by ClearSlots 0x6382a1 (all other group's).
- source home: MisCmd.cpp MisCmd::ExecuteCmd, case CMD_Report_nearest_radio_contact. Set the flag explicitly
  there; do not rely on the register. ReportContact itself needs no change.
- dependencies: menu strings 2905, 4809, 4810, 566 (GWX en_menu). The rest is in the other group's
  stiebler.surrender entry.
- ini proposal: shared with the other group's `SurrenderOption` bool (default true).
- test idea: ExecuteCmd(CMD_Report_nearest_radio_contact) sets the armed flag; other report commands do not.
- open questions: none for this part.

#### stiebler.cam_ship
- status: **implemented** (WP8): hooks `CP_CAM_*` in Mission/MisFight.cpp (UpdateAirStrikes, CreateAirStrike)
  -> `cp::hooks::CamSquadron` / `CamClamp` / `CamPlaneName` / `CamStrikeEnd`, ClearSlots part in
  `StieblerSimOnEnterGame` (call in SH3/Game.cpp by WP7); pure `CamStrikeStepOf` (tested); see WP8.md
- patch / author name: Stiebler 4C, CAM-ship mod.
- player effect: the CAM-ship fighter (a squadron whose aircraft definition has range 232.55 km, i.e. GWX's
  "CAMHurricane") is used up. The first CAM strike after a new game removes the squadron's plane. After a
  reload the plane is back and five further CAM strikes are free before it is removed again.
- switch: 0x63df00 "CAM-ship Mod", GWX on. It is checked only at the decrement (0x638077). Marker detection and
  the ClearSlots restore run with the switch off as well.
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x4bfe45 (6) | CMisUnitsConfig::UpdateAirStrikes (Mission/MisFight.cpp, **DIFF**) | `fmul dword [0x52650c]` (r = sq->m_pDef->m_fRange * 1000) | `jmp 0x638000; nop` |
  | 0x4bfeea (5) | UpdateAirStrikes (DIFF) | `mov eax,[edi+0xc]; cmp esi,eax` (`planes >= sq->m_nPlanes`) | `jmp 0x63802c` |
  | 0x4bf05a (5) | CMisUnitsConfig::CreateAirStrike (MisFight.cpp, MATCH) | `push 0x12b` (EngAlloc line of the plane object) | `jmp 0x638053` |
  | 0x4bf4c0 (5) | CreateAirStrike (MATCH) | `ret 0x54` | `jmp 0x638077` |
- cave code: 0x638000-0x638029 (pad 0x63802a-0x63802b), 0x63802c-0x638050 (pad 0x638051-0x638052),
  0x638053-0x638074 (pad 0x638075-0x638076), 0x638077-0x6380c7 (pad 0x6380c8-0x6380c9).
- logic:
  ```
  // UpdateAirStrikes, strike-size branch (target farther than 50 km from a sub), ecx = sq->m_pDef:
  g_63f000 = 0; g_63f001 = 0;
  if (*(uint32*)&def->m_fRange /* +0x70 */ == 0x43688ccd /* 232.55f */) g_63f000 = 1;
  r = def->m_fRange * 1000.0f;                       // original
  ...
  // at the clamp, edi = sq:
  if (g_63f000 == 1) { g_63f000 = 0; g_63ff04 = &sq->m_nPlanes; /* +0x0c */ }
  if (planes >= sq->m_nPlanes) planes = sq->m_nPlanes;   // original
  // CreateAirStrike, per created plane, esi = name from CUsedNamesMap::GetNextAvailableName:
  if (name[0]=='C' && name[1]=='A' && name[2]=='M') g_63f001 = 1;
  ... EngAlloc(0xc8, ".\\MisFight.cpp", 0x12b) ...   // original continues
  // CreateAirStrike epilogue:
  if (flag[0x63df00]==0xff && g_63ff04 != 0 && g_63f001 == 1) {
      g_63f001 = 0;
      if (g_63ff00 != 0) g_63ff00--;                 // byte counter
      else { g_63ff00 = 5; if (--*(int*)g_63ff04 < 0) *(int*)g_63ff04 = 0; }
  }
  return;   // ret 0x54
  // CGame::ClearSlots cave 0x6382a1 (other group's entry, CAM part):
  g_63ff00 = 5; if (g_63ff04) *(uint8*)g_63ff04 = 1;   // restore one plane (writes the low byte only)
  ```
  Notes: the marker pointer is captured only in the "far" strike-size branch (the < 50 km path at 0x4bfdf7
  skips both hooks). The counter is a byte at 0x63ff00 with image value 0, so the very first CAM strike already
  decrements. 0x63ff01 holds 0x05 in the image, but nothing reads 0x63ff01-0x63ff03 (05 cc cc), so those bytes are
  probably left over from an earlier layout. 0x63ff04 points into SimData (the squadron of the CAM base's air
  group). It is never cleared, so a stale pointer survives a reload; this is safe only if SimData is not
  reallocated.
- new state: 0x63f000 byte (CAM squadron seen in this calculation), 0x63f001 byte (a CAM plane was created),
  0x63ff00 byte (strike counter, image 0, ClearSlots sets 5), 0x63ff04 dword (pointer to sq->m_nPlanes, image 0).
  None are saved. The squadron's plane count is changed in place and comes back to 1 via ClearSlots.
- source home: Mission/MisFight.cpp UpdateAirStrikes (DIFF; the code around `float r = sq->m_pDef->m_fRange *
  1000.0f` and the clamp `if (planes >= sq->m_nPlanes)`) and CreateAirStrike (MATCH; after
  GetNextAvailableName and at the end). A cleaner implementation: identify the CAM squadron by its aircraft
  class name or range, keep a per-mission "CAM uses left" counter instead of editing the SimData count, and reset
  it on mission load (SH3/Game.cpp CGame::ClearSlots).
- dependencies: GWX air data (a CAM aircraft definition with range exactly 232.55 km; aircraft unit names
  starting "CAM", e.g. CAMHurricane; squadron size 1).
- ini proposal: `CamShip` bool default true, vanilla false; `CamShipRangeMarkerKm` float default 232.55;
  `CamShipFreeStrikes` int 0..20 default 5.
- test idea: a pure counter model `OnCamStrike(counter, planes)` -> (counter', planes'). Starting from counter 0,
  planes 1: (5, 0). After a reload (5, 1): five strikes (4..0), then (5, 0).
- open questions: the readme's "5 attempts" matches the reload counter value. The new-game counter is 0 (first
  strike consumes), maybe unintended.

#### stiebler.shallow_water_asdic (exe part)
- status: **implemented** (WP8): hook `CP_ASDIC_HEIGHT` in game/TerUtils.cpp CTerrainTiles::GetHeight ->
  `cp::hooks::AsdicHeightSample` -> `CP_SHARED.asdicMinSurface`; pure `AsdicMinSurfaceOf` (tested; heights
  above the last band clamp to band 3); see WP8.md
- patch / author name: Stiebler 4C, Shallow-water Asdic mod (the exe computes a value; SH3Sim.act applies it).
- player effect: escorts' Asdic minimum target surface depends on the sea depth: deeper than 150 m -> 100 m^2,
  100-150 m -> 150, 50-100 m -> 200, shallower than 50 m -> 300 (worse detection in shallow water).
- switch: 0x63df04 "Shallow-water Asdic mod", GWX **off**. The DLL has no own switch: with the flag off,
  0x63f03b stays 0 and the DLL does nothing.
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x507fd8 (7) | CTerrainTiles::GetHeight (game/TerUtils.cpp, MATCH) | `fld dword [edx*4+0x530ac0]` (the height-table value of the first corner sample, table entry 0 = -1500) | `jmp 0x638850; nop; nop` |
- cave code: 0x638850-0x638898 (pad 0x638899-0x63889a).
- logic:
  ```
  float h = g_heightTable[idx];              // the original load stays on the FPU stack
  if (flag[0x63df04] != 0xff) goto back;
  g_63f037 = h;
  int b = 0; while (h > band[b]) b++;        // band = 0x63d0b9: -150, -100, -50, 100 (sentinel)
  g_63f03f = (uint8)b;
  g_63f03b = minSurface[b];                  // 0x63d0c9: 100, 150, 200, 300 (float m^2)
  back: continue GetHeight
  ```
  The value always comes from the most recent GetHeight call made by anyone, at any position, and uses the first
  corner sample, not the interpolated height. For land above 100 m the loop runs on past the table into 0x63d0c9
  and beyond (garbage value, harmless only because the DLL uses it for sea units).
- exe/DLL interface: SH3Sim.act reads 0x63f03b at DLL VA 0x10032a7d. There, if the source sensor value
  [edi+0xd0] == 100.0f and 0x63f03b != 0, it writes [esi+0xd0] = 0x63f03b (the Asdic "MinSurface" field of the
  copied sensor parameters). The DLL does not read 0x63f037 or 0x63f03f.
- new state: 0x63f037 float (last height), 0x63f03b float (MinSurface), 0x63f03f byte (band index); none saved.
- source home: in C++, do not hook GetHeight. Compute the depth at the sensor-owning unit's position where the
  Asdic MinSurface is used (SH3Sim sensor code, the DLL agent's part) via CTerrainTiles::GetHeight. The exe
  part only supplies a table function.
- dependencies: SH3Sim.act patch (the DLL agent's analysis).
- ini proposal: `ShallowWaterAsdic` bool default false (GWX), vanilla false; `AsdicDepthBands` float list
  "150,100,50"; `AsdicMinSurface` float list "100,150,200,300".
- test idea: pure `MinSurfaceForDepth(h)`: h=-200 -> 100, -120 -> 150, -60 -> 200, -10 -> 300, h=-150 -> 100
  (the boundary belongs to the deeper band).
- open questions: which caller's GetHeight value is current when the DLL reads it (timing). Leave to the DLL agent.

#### stiebler.radar_on_turms
- status: **implemented** (WP8): hook `CP_RADAR_TURMS` in Mission/MisUnitsConfig.cpp GetUnitTexture ->
  `cp::hooks::RadarOnTurms`; pure `RadarTurmsOf` (tested); `FixRadarOnTurmsPointer`; see WP8.md
- patch / author name: Stiebler 4C, Radar on Turms fix.
- player effect: on Type VII/IX boats, a radar configured for the first radar node is shown on the second (turm)
  node instead, unless its equipment name has '2' at index 4.
- switch: 0x63df0c "Radar on Turms fix", GWX **off**.
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x4b9536 (5) | CMisUnitsConfig::GetUnitTexture (Mission/MisUnitsConfig.cpp, MATCH) | `call [edx+0x20]` = ini->GetPrivateProfileStringPtr("PLAYER_SUBMARINE", name, 0) in the commander (player) branch | `jmp 0x639400` |
- cave code: 0x639400-0x639461 (pad 0x639462-0x639467).
- logic (esi = key = the 3D node/equipment key, eax = r = the configured equipment string or 0):
  ```
  r = ini->GetPrivateProfileStringPtr("PLAYER_SUBMARINE", name3, 0);   // original
  if (flag[0x63df0c]==0xff && key[0]=='R' && key[4]=='T'
      && g_CampaignMode != 0 /* II */ && g_CampaignMode != 3 /* XXI */) {
      if (key[2] == '1') {
          if (r && r[4] != '2') { g_63f08b = r; r = 0; }    // hide it on node 1 and remember it
      } else if (key[2] == '2') {
          r = g_63f08b; g_63f08b = 0;                         // show node 1's radar on node 2
      }
  }
  if (r) return r;  else fall through to the equipment/sensor lookups (original `test eax,eax; jne`)
  ```
  g_CampaignMode 0x5f603c = boat type (0 II, 1 VII, 2 IX, 3 XXI).
- new state: 0x63f08b dword (saved string pointer). Its image value is the ASCII bytes "NULL" (0x4c4c554e), not 0.
  If node 2 is queried before node 1 ever was, the function would return the bogus pointer 0x4c4c554e. Initialise
  it to 0 in C++.
- source home: MisUnitsConfig.cpp GetUnitTexture (MATCH), after `char* r = ini->GetPrivateProfileStringPtr(...,
  name, 0)` in the commander branch. Today it returns r if non-zero, otherwise it looks up the equipment or sensor.
- dependencies: GWX models and upgrade data with radar node keys of the form R?1?T / R?2?T. Menu ids 0x3F2B0003/4
  (other group's or menu-file part).
- ini proposal: `RadarOnTurms` bool default false (GWX), vanilla false.
- test idea: pure `RemapRadar(key, r, boatType, &saved)` with a sequence of node-1 then node-2 queries.
- open questions: the exact key names (R?1?T...) and what r[4]=='2' means. It may keep radars like "FuMO2x" on
  node 1, but this is not verified against the GWX data.

#### stiebler.weather_meter
- status: **implemented** (WP8): hook `CP_WEATHER_METER` in SH3/Pages/PageLayout.cpp Update47ce20 ->
  `cp::hooks::WeatherMeterZoom`; pure `WeatherMeterZoomOf` / `LayoutMarkOf` (tested); see WP8.md
- patch / author name: Stiebler 4C, Weather Meter.
- player effect: the HUD's 5-mark meter (vanilla zoom/noise marks 0x3f380001..5; GWX relabels them "Visibility:
  No fog / Distant haze / Medium fog / Medium fog / Heavy fog!", strings 5014-5017) shows the fog level (and high
  wind with medium fog) instead. Deeper than 20 m (depth dial > 20) it always lights the first mark (0x3f380001,
  "No fog").
- switch: 0x63df0a "Weather Meter", GWX on.
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x47cf47 (6) | CPageLayout::Update47ce20 (SH3/Pages/PageLayout.cpp, MATCH) | `mov eax,[edi+0x598]` (first statement after `zoom` is computed) | `jmp 0x6390c0; nop` |
- cave code: 0x6390c0-0x639139 (pad 0x63913a-0x63913d).
- logic (runs inside the half-second timer block; st0 = the vanilla `zoom` value):
  ```
  if (flag[0x63df0a] == 0xff) {
      discard zoom;
      if (g_pGuiDials->m_values[0] > 20.0f) zoom = 50;            // depth dial (m)
      else switch (g_63e118 /* H.sie copy of CMission Fog +0x275c */) {
          case 3: zoom = 1.0f; break;
          case 2: zoom = (g_63e104 /* H.sie int wind m/s, sim +0x3d0 */ > 8) ? 4.0f : 10.0f; break;
          case 1: zoom = 25.0f; break;
          default: zoom = 50.0f;
      }
  }
  // unchanged code: sel = last i with zoom <= g_layoutZoom[i]; g_layoutZoom = {1000,30,15,5,3}
  // (the marks' names are "Fog_None;" etc., atoi -> 0, so the defaults stay)
  // => 50 -> mark 0 (No fog), 25 -> 1 (haze), 10 -> 2 (medium), 4 -> 3 (medium + high winds), 1 -> 4 (heavy)
  ```
  Constants 0x63d359 1.0, 0x63d35d 4.0, 0x63d361 10.0, 0x63d365 25.0, 0x63d369 50.0, 0x63d36d 20.0.
- new state: none of its own. It reads H.sie's 0x63e118 / 0x63e104, written by the H.sie cave 0x63303e (other
  group; updated when that range-test function runs with its bool argument false).
- source home: PageLayout.cpp CPageLayout::Update47ce20 (MATCH), the computation of `zoom` (from the bridge
  object 0x3924fc6b or g_layoutZoom[0]). In C++: `if (cfg.weatherMeter) zoom = WeatherMeterValue(depth, fog, wind);`.
  Read fog from g_pSim->m_mission->m_nWeather275c and wind from the sim directly, not from H.sie's copies.
- dependencies: GWX menu_1024_768.ini group 0x3F380000 relabelled (items 0x3F380001-5 texts 5014-5017), en_menu
  5014-5017; H.sie weather-state copies (or direct reads). The visibility of the group still follows the realism
  switch m_bSwitch[15] (NoNoiseMeter), unchanged. The colouring is done by the menu data or by GWX's
  MenuStatBmpArray::Action edit (0x4cf44a, GWX group), not by this cave.
- ini proposal: `WeatherMeter` bool default true, vanilla false; `WeatherMeterHighWind` int m/s default 8;
  `WeatherMeterMaxDepth` float m default 20.
- test idea: pure `WeatherMeterValue(depth, fog, wind)` -> mark index via the g_layoutZoom rule: (30,0,0)->0,
  (5,3,0)->4, (5,2,9)->3, (5,2,8)->2, (5,1,0)->1, (5,0,0)->0.
- open questions: the brief's "depth > 20 m -> yellow". The cave only selects mark 0 below 20 m. Any colour comes
  from data or the GWX edit.

#### stiebler.ship_speed (exe guard part; the DLL logic belongs to the SH3Sim.act agent)
- status: **implemented** (WP8): `cp::hooks::PlayerSpeedOrder` -> `CP_SHARED.playerSpeedOrder` (call in
  sh3commands/InOutCmd/SubCmd.cpp by WP5); see WP8.md
- patch / author name: Stiebler 4C, Ship-Speed item (implemented in SH3Sim.act). The exe supplies a guard byte.
- player effect: in the DLL, a speed value between 1.5 and 40 is multiplied by 1.0 / 0.85 / 0.7 for wind
  (H.sie's 0x63e104) < 10 / >= 10 / >= 14 m/s, except while the guard byte 0x63f082 == 1. The guard is set only
  around the player's own "set speed" / "set throttle" orders, so those orders are not reduced at that moment.
- switch: none in the exe (always on). Any switch is in the DLL.
- hooks:

  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x5126f1 (6) | SubCmd::ExecuteCmd (sh3commands/InOutCmd/SubCmd.cpp, MATCH), case CMD_Set_speed | `call [edx+0xa4]` = m_sub->SetThrottle(p1 / maxSpeed, -1) | `jmp 0x639150; nop` |
  | 0x51272a (6) | SubCmd::ExecuteCmd, case CMD_Set_throttle | `call [edx+0xa4]` = m_sub->SetThrottle(p1, -1) | `jmp 0x639150; nop` |
- cave code: 0x639150-0x639168 (pad 0x639169-0x63916a); unreached duplicate 0x63916b-0x639183; pad
  0x639184-0x639185; marker 0x639186-0x639187.
- logic: `g_63f082 = 1; eax = m_sub->SetThrottle(...); g_63f082 = 0; goto 0x512730;`
  **Why 0x63916b-0x639188 is unreached:** it is the same block but returns to 0x5126f7, i.e. it was meant for the
  first hook (CMD_Set_speed). Both hooks jump to 0x639150, which returns to 0x512730 (the CMD_Set_throttle tail).
  This is harmless because the two tails are byte-identical: `test eax,eax; je 0x5136af; ShowMessage(0, 0x10ff
  "Cannot comply!", -1, 0, 0); pop edi/ebp/esi; xor eax,eax; pop ebx; add esp,0x14; ret 0x10`. Both arguments were
  already pushed and SetThrottle cleans them, so the stack is the same. Stiebler evidently pointed both hooks at
  one copy and left the second copy dead.
- exe/DLL interface: SH3Sim.act reads byte 0x63f082 at DLL VA 0x1004d51f (`cmp byte [0x63f082],1; je skip`).
- new state: 0x63f082 byte (guard, 0 outside the call, not saved).
- source home: SubCmd.cpp SubCmd::ExecuteCmd cases CMD_Set_speed / CMD_Set_throttle (MATCH). In C++, pass a "player
  order" flag to the speed code, or set a scoped global around the SetThrottle call.
- dependencies: SH3Sim.act patch; H.sie's wind copy 0x63e104.
- ini proposal: belongs with the DLL feature (`ShipSpeedWeather` bool); no separate key for the guard.
- test idea: covered by the DLL feature: the factor is not applied when the guard is set.
- open questions: the DLL agent should confirm what [esi+0x18] is and which units the DLL routine scales.

#### stiebler.silent_running
- status: **implemented** (WP8): `cp::hooks::StieblerSilentRunning` (per-second dispatcher entry, WP3), pure
  `SilentRunningStepOf` (tested); see WP8.md
- patch / author name: Stiebler 4C, Silent-Running fix.
- player effect: in silent running below 100 m, a slow boat slowly sinks: the ordered depth creeps deeper by
  0.0025 per game second at speed <= 1.8 (about 9 m per game hour) and 0.001 at <= 3.3 (about 3.6 m/h), up to
  300 m. At the slowest band the player cannot order a shallower depth than the crept value.
- switch: 0x63df03 "Silent-Running Fix", GWX **off**.
- hooks: none of its own. It runs from the per-second dispatcher 0x638df4 (stiebler.helper.per_second_dispatch).
- cave code: 0x638750-0x638810 (pad 0x638811-0x638814, marker 0x638815-0x638816).
- logic:
  ```
  float keep = 0;                                              // ebp
  if (flag[0x63df03] == 0xff
      && g_pGame->m_sim->m_gameInfo->m_1fea5c == 1             // +0xd8, +0x83c, +0x1fea5c: silent running on
                                                               // (MenuCmd_decls.h m_silentRunning; SubCmd_decls.h names it differently)
      && g_pGuiDials->m_values[0] > 100.0f) {                  // depth dial (m)
      float v = g_pOwnContact->m_speed;                        // sUnitContact +0x68 (see MisCmd_decls.h)
      int b = 0; while (v > speedBand[b]) b++;                 // 0x63d0a5: 1.8, 3.3, 999.0
      float* ordered = (float*)(g_pSim->m_gameInfo->m_281830 + 0x418);   // the player unit_Submarine's ordered depth
                                                               // (SH3Sim Submarine.cpp SUB_F(0x418), DepthCtl/vf43)
      if (b == 0 && *ordered <= g_63f02f) *ordered = g_63f02f; // no shallower order at the slowest band
      *ordered += GetTimeCompr(0x12) /* current TC */ * rate[b];   // 0x63d099: 0.0025, 0.001, 0.0
      if (*ordered >= 300.0f) *ordered = 300.0f;               // 0x63d0b1
      keep = *ordered;
  }
  g_63f02f = keep;
  ```
  Since the dispatcher runs about once per real second, rate * TC per call gives a constant rate per game second.
  Speed > 999 would read the next table word (1.8) as the rate; this cannot happen in practice.
- new state: 0x63f02f float (crept ordered depth; 0 when the condition is false; not saved).
- source home: per-mission update, e.g. CGameSim::Action after the sub-steps (game/scene.cpp, MATCH) or the player
  submarine's depth keeping in SH3Sim. Use game dt directly: `ordered += dtGame * rate`.
- dependencies: none (exe only).
- ini proposal: `SilentRunningSink` bool default false (GWX), vanilla false; `SilentRunningMinDepth` 100;
  `SilentRunningSpeedBands` "1.8,3.3"; `SilentRunningSinkRates` "0.0025,0.001"; `SilentRunningMaxDepth` 300.
- test idea: pure `SinkStep(ordered, saved, speed, dtGame)` -> (ordered', saved'). Check the clamp at 300, the lock
  at the slowest band, and no change at speed 5.
- open questions: the unit of the contact speed +0x68. If m/s, the bands are about 3.5 kn and 6.4 kn; if knots,
  1.8/3.3 kn. Also, the depth unit of SUB_F(0x418) is "m" per our Submarine.cpp; the readme's wording ("depth
  gauge pulled down by speed") was not compared.

#### stiebler.helper.per_second_dispatch
- status: **implemented** (WP3): the first two calls of the dispatcher (`StieblerSilentRunning` WP8,
  `StieblerPatrolGridReply` WP7)
- patch / author name: Stiebler 4C, the routine Stiebler hangs on H.sie's once-per-second hook.
- player effect: none by itself.
- switch: none.
- hooks: H.sie's per-second routine 0x635049 (called from H.sie's CGameSim::Action cave 0x635000 when the
  accumulated *real* frame dt reaches 1.0 s and g_pGuiDials and g_pOwnContact exist). In H.sie's image, 0x63504b
  holds 5 NOPs; Stiebler put `call 0x638df4` there (bytes e8 a4 3d 00 00; 0x635050-51 stay nop).
- cave code: 0x638df4-0x638e0e (pad 0x638e0f-0x638e12); 0x638dca-0x638def (pad 0x638df0-0x638df3); 0x638d2b-0x638d6c
  (pad 0x638d6d-0x638d6e).
- logic:
  ```
  void PerSecond() {           // 0x638df4, pushal/pushfd
      if (g_pGuiDials) { SilentRunning();  /* 0x638750 */  PatrolGridReplyTimer(); /* 0x638dca */ }
  }
  void PatrolGridReplyTimer() {                    // 0x638dca + 0x638d2b, part of stiebler.change_patrol_grid
      if (g_63f049 != 1) return;                   // a delayed BdU reply is pending
      g_63f040 = hour_key();
      if ((int)(g_63f040 - 2) > (int)g_63f04e) return;   // 0x638dca: skip if more than 2 h late
      if ((int)(g_63f040 - 2) <  (int)g_63f04e) return;  // 0x638d2b: skip if less than 2 h
      g_63f049 = 0;                                // fires only when now == request + 2 h exactly
      ShowPatrolGridRadio(g_63f04a);               // 0x638d6f (other group): radio message of string id g_63f04a
                                                   // (0xb68..0xb6c = 2920..2924; for 0xb6b the 4 chars of 0x63f052
                                                   // replace "XXXX"), title string 0x1061, posted via ShowRadioMessage
      g_pExitPrompt_r3->ShowOK((char*)0x63f052 /* grid name, "XXXX" in the image */, GetMenuStringA(g_63f04a));
  }
  ```
  Quirk: the test is equality, not ">= 2 h". If the hour key skips the exact value (more than one game hour per
  real second at very high TC, or a month boundary), the reply is never shown and 0x63f049 stays 1.
- new state (owned by stiebler.change_patrol_grid, written at 0x638b3c-0x638d19 by the other group's 0x638b12):
  0x63f049 byte pending, 0x63f04a dword string id, 0x63f04e dword request hour key, 0x63f052 char[4] grid name.
- source home: one per-second (or per-frame with game time) hook in CGameSim::Action (game/scene.cpp, MATCH),
  shared with H.sie's per-second features.
- ini proposal: none for the dispatcher. Use `>=` for the patrol-grid timer and document it as a deliberate fix.
- test idea: timer state machine with keys t0+1, t0+2 (fires), t0+3 (no second fire); skip case t0+1 -> t0+3.
- open questions: none.

---

### Stiebler data attribution (assignment list)

| range | contents (GWX image) | feature |
|---|---|---|
| 0x63d000-0x63d00c | "Ship spotted" | stiebler.smoke_on_horizon |
| 0x63d00d-0x63d03b | "Smoke on horizon, sir! Bearing %03d! %s range!" | stiebler.smoke_on_horizon |
| 0x63d03c-0x63d04d | "Abandoning U-boat" | stiebler.surrender (other group: 0x6383e7, 0x6384c3) |
| 0x63d04e-0x63d05f | "U-boat destroyed " | stiebler.surrender (other: 0x638337, 0x6384a1) |
| 0x63d060-0x63d063 | dword 0x11 (17 = compare length) | stiebler.surrender (other: 0x6384a7) |
| 0x63d064-0x63d073 / 0x63d074-0x63d083 | "Saved by Allies" / "Saved by U-boat" | stiebler.surrender (other: 0x638516/0x63853b) |
| 0x63d084-0x63d093 | "Mission Summary" | stiebler.surrender (other: 0x638363) |
| 0x63d094-0x63d096 | bytes 0a 00 01 | stiebler.surrender helper 0x638591 (other: 0x6385bc, 0x63860a, 0x63863d, 0x638668) |
| 0x63d097-0x63d098 | 00 00 | filler |
| 0x63d099-0x63d0a4 | floats 0.0025, 0.001, 0.0 | stiebler.silent_running (sink rates) |
| 0x63d0a5-0x63d0b0 | floats 1.8, 3.3, 999 | stiebler.silent_running (speed bands) |
| 0x63d0b1 / 0x63d0b5 | 300.0 / 100.0 | stiebler.silent_running (max ordered depth / min depth) |
| 0x63d0b9-0x63d0c8 | -150, -100, -50, 100 (sentinel) | stiebler.shallow_water_asdic (depth bands) |
| 0x63d0c9-0x63d0d8 | 100, 150, 200, 300 | stiebler.shallow_water_asdic (MinSurface) |
| 0x63d0d9 | 10.0 | stiebler.change_patrol_grid (other: 0x638b1e) |
| 0x63d0dd-0x63d355 | grid-name / patrol tables | stiebler-a (patrol grid; 0x638ca7, 0x638fe9 0x63d1ef, 0x63903a 0x63d34f) |
| 0x63d355-0x63d358 | 0 | filler |
| 0x63d359-0x63d370 | 1, 4, 10, 25, 50, 20 | stiebler.weather_meter |
| 0x63d371-0x63d383 | "Incoming Torpedo!!" | stiebler.air_torpedo_fido (other group: 0x639270) |
| 0x63d384-0x63d388 | "NULL" | no reference anywhere (exe or GWX DLLs): filler/marker |
| 0x63def8 | float 128.0 (slider 1) | stiebler.minimum_tc (other: 0x6389de, 0x6389ea) |
| 0x63defc | float 1.0 (slider 2) | **unused**: no absolute reference in GWX sh3.exe or any GWX .act/.dll |
| 0x63df00-0x63df0c | switches | see features. Flags 6, 7, 8 (0x63df06-08: Change Patrol Grid, Minimum TC, BdU message) are read by no code in the exe or the DLLs; Minimum TC is gated by flag 5 |
| 0x63e002-0x63e003 | 18 02 (dword 0x63e000 = 0x02180000) | not Stiebler code: H.sie state pointer read at 0x6336a5 (`mov ecx,[0x63e000]; test; mov ecx,[ecx+0x45998]`, H.sie group). The image value looks like a captured runtime pointer (H.sie image: 0). SH3Sim.act contains 5 references to 0x63e000 (the DLL agent should check whether it writes it) |
| 0x63f000-0x63f001 | bytes | stiebler.cam_ship |
| 0x63f002-0x63f00e | state | stiebler.smoke_on_horizon |
| 0x63f00f-0x63f010 | cc cc | padding after the 0x63f00d word (smoke) |
| 0x63f011-0x63f016.. 0x63f019 | state | stiebler.surrender (other group; 0x63f015 is set by my 0x6386da) |
| 0x63f01a-0x63f01c | cc cc cc | padding after the 0x63f016 float (surrender) |
| 0x63f023 | dword | stiebler.surrender (other: 0x6384f4) |
| 0x63f027 | dword | stiebler.surrender trigger (mine) |
| 0x63f02b-0x63f02e | cc x4 | padding between 0x63f027 and 0x63f02f |
| 0x63f02f | float | stiebler.silent_running |
| 0x63f037 / 0x63f03b / 0x63f03f | float / float / byte | stiebler.shallow_water_asdic |
| 0x63f040 / 0x63f044 | dwords | helper hour key / reduce_ship_sighted |
| 0x63f048-0x63f04e | state | stiebler.change_patrol_grid (other) |
| 0x63f052-0x63f055 | "XXXX" | stiebler.change_patrol_grid: new grid name, shown in string 2923 and as the ShowOK title (other). GWX sh3.dll also contains the dword 0x0063f052 once, almost certainly by coincidence |
| 0x63f056 | 00 | filler |
| 0x63f057 | byte | stiebler.minimum_tc toggle (Shift+N, other: 0x638abd) |
| 0x63f059-0x63f079 | "Very longest base I can think of" | no reference to any address in 0x63f058-0x63f079 in the exe or GWX DLLs. Probably a 32-byte name buffer placeholder (base name) of the patrol-grid / BdU group; currently unused |
| 0x63f07a-0x63f07e | state | stiebler.null_grid / patrol grid (other: 0x638f37, 0x639040) |
| 0x63f082 | byte | stiebler.ship_speed guard (mine; read by SH3Sim.act) |
| 0x63f08b-0x63f08e | "NULL" | stiebler.radar_on_turms saved pointer (initial value is the ASCII bytes, see the feature) |
| 0x63ff00 | byte | stiebler.cam_ship counter |
| 0x63ff01-0x63ff03 | 05 cc cc | no reader. CAM-area leftover (an earlier counter position?) |
| 0x63ff04 | dword | stiebler.cam_ship pointer |
| 0x63ff08 / 0x63ff0c | dwords | stiebler.surrender (other) |
| 0x63ff10-0x63ff13 | "Null" | no reference anywhere: filler/marker |

The "CD CE" byte pairs after several caves (0x638711, 0x638815, 0x638a6f, 0x639186, and others' 0x6382f0,
0x638a00, 0x639095, 0x6393de) look like Stiebler's end-of-block markers. They are never executed.

### Coverage (my assignment)

| range | feature |
|---|---|
| 0x638000-0x638029, 0x63802c-0x638050, 0x638053-0x638074, 0x638077-0x6380c7 (pads 0x63802a-b, 0x638051-2, 0x638075-6, 0x6380c8-9) | stiebler.cam_ship |
| 0x638100-0x6381fe, 0x638201-0x63829c (pads 0x6381ff-0x638200, 0x63829d-0x6382a0) | stiebler.smoke_on_horizon |
| 0x6386da-0x6386f6, 0x6386fa-0x63870d (pads, marker 0x638711-2) | stiebler.surrender_option (trigger) |
| 0x638750-0x638810 (pad, marker 0x638815-6) | stiebler.silent_running |
| 0x638850-0x638898 | stiebler.shallow_water_asdic |
| 0x638901-0x638959 | stiebler.reduce_ship_sighted |
| 0x638a31-0x638a6c (marker 0x638a6f-0x638a70) | stiebler.helper.game_hour_key |
| 0x638d2b-0x638d6c, 0x638dca-0x638def | stiebler.change_patrol_grid (reply timer; documented here, owned with the patrol-grid group) |
| 0x638df4-0x638e0e; the `call` at 0x63504b in H.sie's 0x635049 | stiebler.helper.per_second_dispatch |
| 0x6390c0-0x639139 | stiebler.weather_meter |
| 0x639150-0x639168, dead 0x63916b-0x639183, marker 0x639186-0x639187 | stiebler.ship_speed (exe guard) |
| 0x639400-0x639461 | stiebler.radar_on_turms |

Unattributed bytes: none in my ranges. The only data without a reader are 0x63defc (slider 2), 0x63d384 "NULL",
0x63f059-0x63f079, 0x63ff01-0x63ff03 and 0x63ff10 "Null"; they are listed as unused above.

### Noticed changes belonging to other groups
- 0x6382a1 (CGame::ClearSlots 0x403a84): reset routine for smoke (0x63f009, 0x63f002), surrender (0x63f011, 0x63f012,
  0x63f015) and CAM (0x63ff00 = 5, *(byte*)0x63ff04 = 1). It has no switch checks. Whoever owns it should
  cross-reference the smoke and CAM entries above.
- 0x6389c1 (CGameSim::Action 0x4d7611): Minimum-TC enforcement, gated by flag 5 (Reduce 'Ship Sighted') plus the
  toggle byte 0x63f057. It sets TC manager m_fCompr, m_fMax and m_fPrevMax (+8, +0x10, +0xc) to slider 0x63def8
  when m_fCompr < it. The bytes 0x6389ff-0x638a0a (`cd ce; fstp [ebx+0xc]; popal; ret; cc cc; cd ce`) look like
  remnants of an older version.
- Air Torpedo (Fido): 0x639200-0x6393dd via CheckHullReports / UpdateMonitoring (flag 0x63df0b read at 0x63921a).
- H.sie 0x63303e writes the weather copies 0x63e118 (Fog) and 0x63e104 (wind, rounded int of sim +0x3d0), which
  Weather Meter and the SH3Sim.act speed code depend on.


---

# DLL: hsie.act and the patched plugins

Scope: the GWX copies of hsie.act and hsie.ini, CameraBehavior.act, SH3Collisions.act, EnvSim.act, SH3Sim.act,
SH3Sound.act and FileManager.dll, compared with the Steam originals (vanilla\steam) and with the H.sie V16B1
supplement (vanilla\hsie_V16B1_supplement\Supplement to V16B1 (JSGME)). Method: pefile mapped-image diffs and
capstone disassembly. Nothing was executed.

### 0. File identity (md5 checked)

| file | Steam -> H.sie supplement | supplement -> GWX | owner of the GWX change |
|---|---|---|---|
| hsie.act | (new file) | identical | H.sie V16B1 |
| hsie.ini | (new file) | Val20 5->10, Val21 10->15, nothing else | H.sie, GWX values |
| CameraBehavior.act | 1 hook + 25-byte cave, .text made RWX | identical | H.sie |
| SH3Collisions.act | 1 hook + 75-byte cave | identical | H.sie |
| EnvSim.act | 4 hooks, new section `.patch` | 2 H.sie hooks **reverted to the Steam bytes**, 2 new hooks + cave in .text slack, .text made RWX | H.sie, then Stiebler 4C |
| SH3Sim.act | 6 hooks, new `.patch`, 3 .reloc entries removed | 2 new hooks, code in .text slack and in `.patch`, .text made RWX | H.sie, then Stiebler 4C |
| SH3Sound.act | - | 1 hook + cave and data in .text slack, .text made RWX (Steam -> GWX) | Stiebler 4C |
| FileManager.dll | - | 14 code bytes + 3 string bytes (Steam -> GWX) | GWX (origin unknown) |
| MissionEngine.dll, SimData.dll, StateMachine.dll, Utils.dll in the supplement | identical to Steam (verified) | - | - |

Also seen but outside the assignment: GWX ships a `d3d9.dll` that Steam lacks (a Direct3DCreate9 proxy from
2010: shader / water / screenshot keys, reads an ini, `Data\Shaders\SD_Shaders\`). It is not part of the three
patches and was not analysed.

Header changes (needed only to reproduce the files, not the features): EnvSim and SH3Sim get
NumberOfSections 4->5, SizeOfImage +0x1000, the section VirtualSizes rounded to 0x1000, and a `.patch` section
(EnvSim VA 0x10024000, SH3Sim VA 0x1004d000, 0x1000 bytes, characteristics 0xE0000020 RWX). CameraBehavior
(H.sie), SH3Sound, EnvSim and SH3Sim (Stiebler/GWX) have `.text` characteristics 0x60000020 -> 0xE0000020.
That matters for SH3Sound and EnvSim, whose Stiebler caves write state into `.text`.

### 1. The exe<->DLL interface (every sh3.exe address the DLL code touches)

The patched DLLs hard-code sh3.exe virtual addresses with no relocation. Run against an exe without
H.sie's sections (vanilla, or our rebuild as it is now), they would fault: SH3Sim already at load (its
entry hook writes 0x63e000), CameraBehavior on the first CameraEffects frame, EnvSim on the first fog
update. So the GWX DLLs can only be used with an exe that provides this memory. Implementers have two
options: our exe maps a compatible block at 0x63c000-0x63ffff, or we use our rebuilt DLLs.

> **Status (2026-11-27):** on SH3-Premodernization only the second option is left. The GWX-compatible build
> (GwxCompat.h/.cpp placing this block at 0x63c000, the kept call site 0x4d741c, check_cp_compat.py, Kernel's
> collision layout device) was removed from the code; it is on tag v1.3 / branch
> SH3-Premodernization-Precrashfix. What remains is the `.pdata` half as our own interface: `CPLiveState`
> (CPInterface.h, the same offsets as the 0x63e000 rows below, at no fixed address), which the exe uses as
> `CP_SHARED` (CPShared.h) and our plugins reach through `CP_GetInterface()`; the `.pconst` constants and
> switches became `CPPluginOptions` and literals in our plugins. The dword at 0x000 (SH3Sim's base) is unused
> now: our SH3Sim publishes `CPLiveState::sh3simTorpedoes` instead of the `+ 0x45998` arithmetic below. The
> table documents the patches' interface as found.

| sh3.exe VA | type | written by | read by (DLL) | meaning |
|---|---|---|---|---|
| 0x40003c, 0x400000+e_lfanew+6 | dword, word | - | hsie.act | PE header: NumberOfSections must be 7 |
| 0x63cc02..0x63cc07 | char[6] | (.pconst) | hsie.act | version "1.6B1\0" (the string at 0x63cc00 is "v 1.6B1") |
| 0x63c000, 0x63c084-0x63c098, 0x63c0a4-0x63c0e8 (24 floats) | float | hsie.act (from hsie.ini) | exe; SH3Collisions (0x63c0c4); EnvSim (0x63c0d8, 0x63c0dc, 0x63c0e8); SH3Sim (0x63c0e4) | ini parameters (see hsie.act_ini_loader) |
| 0x63c0e0 | float 1.9 | (.pconst) | EnvSim (H.sie bad weather) | upper bound of the forced cloud roll |
| 0x63c0ec / 0x63c0f0 | float 0.0 / -0.2588 | (.pconst) | EnvSim (night vision) | sun-height band (sin 0 deg / sin -15 deg) |
| 0x63c400 | float -1.0 | (.pconst) | SH3Sim | comparison constant |
| 0x63c40c | float 0.25 | (.pconst) | SH3Sim | external reload: remaining fraction threshold |
| 0x63c424 | float 1.0000001 (0x3f800001) | (.pconst) | SH3Sim | "transfer held by weather" marker |
| 0x63c458 / 0x63c45c / 0x63c460 | float 1000 / 6000 / 10000 | (.pconst) | SH3Sim | wolfpack sensor ranges / "certain" value |
| 0x63cf08, 0x63cf09 | byte flag | (selector) | SH3Sim | H.sie External / Internal Torpedo Reload (GWX on) |
| 0x63cf14, 0x63cf15 | byte flag | (selector) | EnvSim only (the exe never reads them) | H.sie Night Vision Fix (GWX off) / Bad Weather Fix (GWX on, but no effect in GWX, see hsie.bad_weather) |
| 0x63e000 | dword | SH3Sim entry hook | SH3Sim caves; **exe** cave 0x6335a1 reads `[0x63e000]+0x45998` | runtime image base of SH3Sim.act (GWX's file holds 0x02180000, a memory-dump leftover) |
| 0x63e104 | int | exe H.sie cave in CGameSim::IsInRange (0x63309d, `fist`) | SH3Sim (Stiebler ship speed) | sea wind speed m/s, rounded |
| 0x63e110 | dword 0/1 | exe IsInRange cave | SH3Sim (external reload) | 1 = IsInRange returned true (wind > obj+0xb0 or rain > obj+0xb4: weather blocks the reload) |
| 0x63e114 | dword 0/1 | exe IsInRange cave | SH3Sim (internal reload) | 1 = blocked by the wind test |
| 0x63e118 | int 0..3 | exe IsInRange cave (mission +0x275c = m_nFog) | SH3Sim (wolfpack) | mission fog level |
| 0x63e138 | dword 0/1 | exe periscope cave 0x6356a6/0x6356e6 | CameraBehavior | periscope vibration on |
| 0x63e140 | dword state | exe external-reload state machine | SH3Sim | 2 = the current transfer is aborted |
| 0x63e144 | dword | SH3Sim (1 / 3), exe clears it to 0 | exe | transfer state reported to the exe: 1 in progress, 3 held by weather |
| 0x63e158 | dword | SH3Sim (1 / 2) | exe (copies it to 0x63e150 and shows messages 0x12db / 0x12da on changes) | internal reload 1 running / 2 paused |
| 0x63e174, 0x63e178 | dword (unit ptr) | SH3Sim only | SH3Sim | wolfpack: the first two targets seen |
| 0x63f002 | byte | exe (Stiebler smoke cave 0x638284 sets 1; 0x6382ab / 0x638204 clear) | SH3Sound (reads, clears) | "smoke on horizon" report pending |
| 0x63f03b | dword (unaligned) float | exe (Stiebler cave in CTerrainTiles::GetHeight, only when flag 0x63df04 is on) | SH3Sim (obj_Sensor copy ctor) | MinSurface for the current sea depth (100/150/200/300 m^2), 0 = feature off |
| 0x63f082 | byte | exe (Stiebler cave around SubCmd's vf41 call, 0x639150 / 0x63915d) | SH3Sim (ship speed) | 1 = engine order comes from the player's command |
| 0x63f08a | byte | exe (Stiebler Fido cave 0x63927c sets 1; 0x6392fa, 0x63932d clear) | SH3Sound (reads, clears) | "incoming torpedo" report pending |
| 0x541cf0 | float | exe/engine (g_sunDirection[1], game_Terrain) | EnvSim (night vision) | sun direction y (height) |
| 0x554a88 | ptr | exe (g_pSim) | SH3Collisions, EnvSim (Stiebler), SH3Sim (H.sie) | CGameSim; +0x82c SYSTEMTIME of game time (wYear +0x82c, wMonth +0x82e, wDay +0x832, wHour +0x834, wMinute +0x836); +0xc4 m_loader -> +0x2240 |
| 0x5543dc | ptr | exe (g_pGuiDials) | SH3Sim | +0x10 = own depth (m) |
| 0x4d741f | code address | - | SH3Collisions (compared with a stack slot) | return address of CGameSim::Action's call `m_818->Action(dt)` (0x4d741c) |

Exe -> DLL in the other direction: the H.sie exe cave 0x6335a1 (hook in CPageFinal::Message) reads
`*(SH3Sim base + 0x45998)` = SH3Sim's `g_apSimTorpedoes[0]` (Torpedo.cpp; sh3sim.md). That ties the exe to
SH3Sim's .bss layout. This belongs to the exe agents but limits rebuilding SH3Sim: RVA 0x45998 must keep its
meaning.

---

### 2. Features

#### hsie.act_ini_loader
- status: **implemented** (WP1): replaced by our loader (CommunityPatches.cpp reads communitypatches.ini;
  our plugins get the values through `CPPluginOptions`; up to v1.3 `GwxCompat::Fill` also wrote them into
  the 0x63c000 block for GWX's plugins, removed 2026-11-27); hsie.act itself is skipped (`[General] SkipActs`)
- patch / author: H.sie V16B1, `hsie.act` (MinGW gcc 4.4.1 TDM SJLJ, built 2012-02-12, image base
  0x6c700000, export `DllMain@12`, internal name hsie_act.dll, version string "1.6B1" in .data).
- player effect: the values in GWX\hsie.ini, not the defaults compiled into .pconst, become the effective
  parameters of the H.sie fixes. The defaults differ in several places (table below).
- how it is loaded: sh3.exe's `CActLoader::CActLoader` (0x401000, SH3/input.cpp) runs at the start of
  WinMain (MATCH per the progress JSON; TU_MAP.md still calls it DIFF). With the cwd set to the exe directory, it calls `LoadLibraryA` on every `*.act` found by
  `_findfirst/_findnext`, first in the game directory, then in "../". There is no list; the order is the file
  system's (alphabetical on NTFS). Modules are never freed, and a NULL handle (DllMain returned FALSE) is kept
  silently. So hsie.act is a plain DLL that the scan loads because of its extension. It registers no runtime
  class.
- imports: KERNEL32 (GetPrivateProfileStringA, VirtualProtect, VirtualQuery, plus the MinGW CRT/EH needs:
  atoms, TLS, critical sections, semaphores), msvcrt (sprintf, strtol, strtod via the libgcc wrapper,
  tolower, strcpy, strlen, memcpy, fopen/fread/fseek/ftell/fclose, malloc/free, ...), USER32 MessageBoxA.
  No threads (CreateThread is not imported), no hooks, no window or message handling, no save-game handling.
- logic:
  ```
  BOOL DllMain(h, reason, r) { if (reason != DLL_PROCESS_ATTACH) return TRUE; return Attach(); }   // 0x6c701850
  BOOL Attach() {                                                                                   // 0x6c701820
      if (!VersionOk()) { MessageBoxA(0, "Incompatible sh3.exe version found.\nhsie2.act not started.\nPatches not applied.",
                                      "Error loading hsie2.act", MB_ICONINFORMATION); return FALSE; }   // the DLL then fails to load
      LoadIni(); return TRUE; }
  bool VersionOk() {                                                                                // 0x6c701470
      PIMAGE_NT_HEADERS nt = 0x400000 + *(DWORD*)0x40003c;
      return nt->FileHeader.NumberOfSections == 7 && memcmp((char*)0x63cc02, "1.6B1", 6) == 0; }
  void LoadIni() {                                                                                  // 0x6c7014b0
      path = "./hsie.ini" (relative to the cwd = game dir); section = "sh3_exe_patches";
      int n = ReadInt("nParam", 0);
      for (i = 1; i <= n; i++) {
          addr = ReadInt("Adr%d", 0);                         // no check: a missing Adr writes to address 0 -> crash
          typ = tolower(ReadString("Typ%d", ""));
          if (typ == "switch") { b = ReadSwitch("Val%d"); if (b == 0xCC) Error(i); else Poke(addr, &b, 1); }
          else if (typ == "int") { v = ReadInt("Val%d", 0xB669FD2E); if (v == 0xB669FD2E) Error(i); else Poke(addr, &v, 4); }
          else if (typ == "float") { f = ReadFloat("Val%d", -1234567936.0f); if (f == -1234567936.0f) Error(i); else Poke(addr, &f, 4); }
          else Error(i);
      } }
  Poke(a, p, n): VirtualProtect(a, n, PAGE_EXECUTE_READWRITE, &old); copy; VirtualProtect(a, n, old, &old);   // return values ignored
  ReadInt(key, def):    GetPrivateProfileStringA(section, key, sprintf("%d", def), buf, 255, path);
                        v = strtol(buf, &end, 0);  // base 0: "0x.." hex, a leading 0 = octal
                        return (end == buf || *end) ? 0xB669FD2E : v;
  ReadFloat(key, def):  default string sprintf("%f", def); v = strtod(buf, &end); return (end == buf || *end) ? -1234567936.0f : (float)v;
  ReadSwitch(key):      default "204"; lowercase; "on" -> 0xFF, "off" -> 0x00, anything else -> 0xCC (error)
  ReadString(key, def): new char[255] zeroed (never freed), GetPrivateProfileStringA(..., 255, path)
  Error(i):             MessageBoxA(0, sprintf("Error reading parameter %d", i), "Parameter read error", MB_ICONINFORMATION)   // one modal box per bad entry, at load time
  ```
  Dead code: a loader for "%x.bin" files (0x6c7012b0 checks that the file exists, 0x6c7012f0 copies the whole
  file to the address given by its hex name, with VirtualProtect around the copy), plus the message
  "Missing .bin patches..." (0x6c701250). Nothing calls them; the byte patterns of their addresses do not
  occur in the file. They are leftovers of a "hsie2.act" design that applied binary patches at run time. A
  boolean reader ("True"/"False", 0x6c701910) is also unused.
- hsie.ini format: one section `[sh3_exe_patches]`; `nParam=N`; for i = 1..N: `Adr<i>=0x...` (address),
  `Typ<i>=float|int|switch`, `Val<i>=value`. Comments start with ';'. GWX uses only floats, N = 24.
- sh3.exe addresses touched: reads 0x40003c, 0x400000+e_lfanew+6 and 0x63cc02-0x63cc07; writes 4 bytes at each
  of the 24 addresses:

  | Val | Adr | meaning | .pconst default in GWX sh3.exe | GWX hsie.ini (effective) | read by |
  |---|---|---|---|---|---|
  | 1 | 0x63C000 | repair time factor | 60 | 60 | exe |
  | 2 | 0x63C0E8 | night-vision factor | 0.4 | 0.5 | EnvSim |
  | 3-5 | 0x63C084/88/8C | torpedo failure, impact pistol, 3 periods | 0.15 / 0.05 / 0.02 | 0.25 / 0.10 / 0.03 | exe |
  | 6-8 | 0x63C090/94/98 | magnetic pistol, 3 periods | 0.25 / 0.10 / 0.02 | 0.15 / 0.10 / 0.02 | exe |
  | 9-16 | 0x63C0A4..0x63C0C0 | diesel damage model | 2e-4, 1e-6, 1, 4, 8, 200, 20, 10 | same | exe |
  | 17 | 0x63C0C4 | collision damage factor | 8 | 8 | SH3Collisions |
  | 18 / 19 | 0x63C0C8 / CC | periscope blur / auto-down speed (kn) | 4.5 / 7 | 4.5 / 7 | exe |
  | 20 / 21 | 0x63C0D0 / D4 | snorkel slow / stop wind (m/s) | 5 / 10 | 10 / 15 | exe |
  | 22 / 23 | 0x63C0D8 / DC | max fog / storm weather periods | 2 / 3 | 3 / 5 | EnvSim (H.sie code unreachable in GWX) |
  | 24 | 0x63C0E4 | internal reload min depth (m) | 40 | 16 | SH3Sim |

  Not written by the ini: 0x63c09c (0.98), 0x63c0a0 (0), 0x63c0e0 (1.9), 0x63c0ec (0), 0x63c0f0 (-0.2588).
  The values arrive before any game code runs (plugins load first in WinMain), so they are effective from the
  first frame. They are not saved; they are re-read on every start.
- switch / ini: always active while hsie.act is present.
- new state: none of its own (it only writes .pconst).
- source home: no game source. In our exe: a `CommunityPatches::Load()` called at the start of WinMain, or from
  CActLoader, that reads communitypatches.ini and fills our parameter globals. Our exe has 4 sections, so a
  hsie.act left in the folder would fail its version check: a message box, then a load failure. Harmless, but
  CActLoader could skip "hsie.act" by name when our own ini is active (optional key).
- dependencies: none. All H.sie parameter consumers depend on it in GWX.
- ini proposal: one key per parameter, e.g. `[hsie] RepairTimeFactor=60.0 NightVisionFactor=0.5
  TorpFailImpact1=0.25 ... CollisionDamageFactor=8.0 PeriBlurSpeedKn=4.5 PeriDownSpeedKn=7.0
  SnorkelSlowWind=10.0 SnorkelStopWind=15.0 MaxFogPeriods=3.0 MaxStormPeriods=5.0 InternalReloadMinDepth=16.0`
  (defaults = GWX ini; the ranges are those in the hsie.ini comments). Optional `[compat] SkipHsieAct=1`.
- test idea: a pure parser function (string -> value | error) with the hsie.act rules (strtol base 0, strtod
  full-match, on/off), unit-tested on the GWX ini text: 24 values equal to the table.
- open questions: none for the loader.

#### hsie.periscope_vibration (CameraBehavior part of the H.sie "Periscopes Fix")
- status: exe form, scene part **implemented** (WP3: DrawMuseum -> `cp::hooks::ScenePostEffect` sets the drops effect
  (m_900 = 1, m_postEffect = 1.0) above the water when WP5's `PeriscopeVibrationActive()` says so); the condition
  **implemented** (WP5: `PeriscopesFix` and the dispatcher's vibration flag, CPHsieSensors.cpp; WP5.md)
- patch / author: H.sie V16B1 (CameraBehavior.act identical to the supplement).
- player effect: at periscope depth and own speed >= Val18 (4.5 kn), the water-drop/blur camera effect stays
  on at full strength, which simulates periscope vibration. (The exe part lowers the periscopes at >= Val19.)
- switch: none in the DLL. It reads the exe flag dword 0x63e138, which the exe sets only when H.sie flag
  0x63cf04 "Periscopes Fix" is on (GWX: off). In GWX the dword stays 0, so the DLL code is inert. Parameters
  Val18/Val19 are used by the exe only.
- hooks:
  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x10002683 | CCameraEffects::Action (camera/CameraBehavior/CameraEffects.cpp, MATCH) | `fld [esi+0x58]; fnstsw ax` (5 bytes) | `jmp 0x1000bfd0` |
- cave code: 0x1000bfd0-0x1000bfe8 (in .text slack).
- logic: at this point st0 = d (the camera height above the sea this frame), already compared with 0; the
  original then loads m_fDepth (+0x58, the previous height) for the "came out of / went under the water"
  tests.
  ```
  prev = (*(int*)0x63e138 == 1) ? -1.0f : m_fDepth;    // only this one comparison sees the fake value
  // original continues: if (d > 0) { if (prev < 0) { m_fTime = m_fDropsDuration; m_nEffect = 1; } else ... }
  //                     else { if (prev > 0) start blur, else radius branch (which re-reads the real m_fDepth) }
  ```
  So while the flag is 1 and the camera is above water, every frame restarts effect 1 (the "drops" effect,
  DropsDuration): intensity m_fTime/m_fDropsDuration = 1 - dt/DropsDuration, written into the game camera
  (+0x900 = 1, +0x904 = intensity) when m_bEnabled. Under water the effect is almost unchanged: the
  "just submerged" blur takes the radius branch instead of the full start.
- new state: none in the DLL. The exe sets 0x63e138 (cleared by the exe's per-frame cave and on LoadScene).
- source home: DLL: CCameraEffects::Action, the `if (m_fDepth < 0.0f)` test of the `d > 0` branch (MATCH;
  CameraBehavior relinks as a byte-identical hybrid, so a modified MATCH function can be spliced; a from-source
  link also exists). Exe-only alternative (preferred): the effect is drawn by sh3.exe. game/scene.cpp (CGameSim
  render code, status not checked, around `if (m_postEffect > 0.0f && m_900)`) reads `m_900` (+0x900, effect type) and
  `m_postEffect` (+0x904) that the controller wrote during the Action phase. When the vibration condition holds
  and the camera is not under water (`g_bUnderwater`), set m_900 = 1 and m_postEffect = 1.0 just before that
  test. Possible in the exe alone, runtime-switchable.
- dependencies: the exe part of the Periscopes Fix (condition, Val18/19). No data files.
- ini proposal: part of `[hsie] PeriscopesFix=0/1` (GWX 0); `PeriBlurSpeedKn` float 1..20 (4.5).
- test idea: a pure function `PeriVibration(depthOk, |speed| kn, threshold) -> bool`, plus checking that the
  post-effect fields equal (1, 1.0) when it is true.
- open questions: H.sie's flag does not check the view. Any camera whose CameraEffects controller is enabled
  shows the drops while the flag is set. Which views have CameraEffects enabled was not determined. An
  exe-only version should limit itself to the periscope views, or reproduce exactly by setting the fields only
  when the camera's CameraEffects is enabled.

#### hsie.collision_damage (SH3Collisions "Collision Damages Fix")
- status: with GWX's SH3Collisions: the return address 0x4d741f is kept (WP3: CGameSim::Action calls
  m_818->Action through `cp::gwx::SceneActionCall` and build_cp.py's KEPT_SITES; check_cp_compat.py passes).
  Since 2026-11-21 (TEMPORARY, GWX-DLL compatibility) the call also runs at the original's stack depth
  (CPGwxSceneAction.cpp, KEPT_SITES `jmp back`), and our Kernel.dll keeps sObject::Action at ....e7e0
  (build_kernel.py filler). Both tested slots then hold what they hold in GWX.
  The static walk asked for below is done (docs/dll-rebuild/KERNEL_ASSESSMENT.md section 12). The path is
  SH3ColManager::Action (frame 0xc4 at the listener call) -> SH3CollisionEffects::OnCollision (0xc0) ->
  ColisionableObject::HitDamage (0x38) -> GetDamage, and 0xc4 + 0xc0 + 0x38 = 0x1bc = the cave's 0x1c0 - 4.
  [esp+0x1ac] is NOT a Kernel frame. It is a stale local of SH3ColManager::Action 0x14 below its entry,
  holding the return address that the scene loop's last sObject::Action (entered at the same esp) left
  there when it called a child. So only ship-ship collisions (OnCollision) to the hull hit points are
  scaled: grounding (OnImpact, frame 0xc4 -> 0x1cc) and the zone damage (ZoneDamage) are not. And only
  when the last top-level scene object had children and did not take its RemoveChild / DeleteMe path.
- patch / author: H.sie V16B1 (SH3Collisions.act identical to the supplement).
- player effect: damage to the player's U-boat from a collision with a ship is multiplied by Val17 (8).
- switch: always on (no flag check in the DLL; not one of the 22 H.sie flags). Parameter Val17 float
  0x63c0c4: GWX 8.0, range 1..16; vanilla = 1.0.
- hooks:
  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x10001460 | sAmmoDamageInfo::GetDamage(float distance, float armor, int mode) (SH3Collisions/AmmoDamageInfo.cpp, MATCH; the function's first instructions) | `push ecx; fld [ecx+0x2c]; fld [esp+8]` (8 bytes) | `jmp 0x10018050; nop x3` |
- cave code: 0x10018050-0x1001809d (in .text slack).
- logic (after the cave's own `push ecx`, esp = entry esp - 4):
  ```
  ef = this->m_fEF;                                         // +0x2c, the rolled "effective force"
  if (*(DWORD*)(esp+0x1c0) == 0x004d741f                    // the call chain passes through CGameSim::Action (return address after m_818->Action)
      && (*(DWORD*)(esp+0x1ac) & 0xffff) == 0xe8a0          // and through Kernel's sObject::Action child loop (return 0x1000e8a0 in Kernel.dll, low 16 bits so the DLL base does not matter)
      && edi == *(DWORD*)(*(DWORD*)(*(DWORD*)(*(DWORD*)(g_pSim + 0xc4) + 0x2240) + 0x24) + 0x4c))
      ef *= *(float*)0x63c0c4;                              // Val17
  then the original GetDamage: falloff by distance, armor test by mode
  ```
  edi is the caller's register. In ColisionableObject::HitDamage (0x10003600, DIFF) edi = `this`, the damaged
  object's ColisionableObject. The pointer chain g_pSim->m_loader(+0xc4)->[+0x2240] (scene.h calls it World();
  EnvSim uses the same chain for the player/camera position)->controllers(+0x24, first controller)->+0x4c is
  therefore presumably the player boat's ColisionableObject. The two stack tests pick out one call path (the
  scene update of CGameSim::Action), so the same function used for shells, torpedoes and depth charges stays
  unchanged. Only the returned damage is scaled; m_fEF itself is untouched.
- new state: none.
- source home: DLL only. ColisionableObject::HitDamage (SH3Collisions/ColisionableObject.cpp, DIFF): in the
  `type == 1 || type == 3` block, when `type == 3` (collision) and `this` is the player's ColisionableObject,
  scale hit->m_fDamage by the factor. This is cleaner than the stack fingerprint. Alternatively
  sAmmoDamageInfo::GetDamage (MATCH, spliceable into the hybrid) with a flag set by the caller. SH3Collisions
  relinks as a hybrid (MATCH functions spliced); a DIFF function cannot be spliced byte-exactly. Exe-only: not
  possible (the collision damage is computed and applied in the DLL, ColisionableObject's m_fMaxHitPoints and
  zones).
- runtime switch: yes, the DLL reads the factor at the time of the hit (H.sie reads the exe address). Ours
  could read communitypatches.ini at plugin init, or query a value the exe exports.
- dependencies: hsie.act for the ini value (else the .pconst default 8). H.sie exe sections must exist (else
  the read at 0x63c0c4 faults, but only when the stack test matches).
- ini proposal: `[hsie] CollisionDamageFactor` float 1..16, default 8.0, off = 1.0.
- test idea: a pure `CollisionDamage(base, isPlayer, isCollision, factor)`; or run HitDamage with a fake
  ammo object and type 3.
- open questions: the exact meaning of `[+0x2240]->controllers->+0x4c` was not proved statically, and neither
  was the claim that the frame layout (0x1ac/0x1c0) belongs to the collision path (no static stack walk was
  done). The H.sie description and the type of the multiplied value make it very likely.

#### hsie.night_vision (EnvSim part of the H.sie "Night Vision Fix")
- status: scene consumer **implemented** (WP3: DrawMuseum's above-water fog far value times
  `cp::hooks::NightFogFactor()`; the pure factor `cp::core::NightFactorOf` is tested). Exe form **implemented**
  (WP5: `NightFogFactor` by g_sunDirection[1], and the sensor consumer CSensorsCtl::Action's g_fSensorMoon via
  `CP_SENSORS_NIGHT_FOG`), active only with `NightVisionFix=1` and `NightVisionInExe=1` (otherwise GWX's EnvSim
  applies it through switch 20; GwxCompat::Fill sets that switch only when NightVisionInExe=0). WP5.md
- patch / author: H.sie V16B1 (the code is identical in the supplement and GWX).
- player effect: at night the fog far distance, and with it visual detection range and render visibility, is
  reduced to Val2 x normal. Linear over the dusk band.
- switch: byte 0x63cf14 (H.sie flag 20, GWX off: the hook is present but does nothing). Parameter Val2 float
  0x63c0e8 (GWX ini 0.5, .pconst 0.4, range 0.2..1.0); .pconst 0x63c0ec = 0.0, 0x63c0f0 = -0.2588.
- hooks:
  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x10003c06 | FogTable::GetRange(float *a, float *b) (EnvSim/Fog.cpp, MATCH): the store of *b | `fstp [ecx]; fstp st0; ret 8` | `jmp 0x10024152; nop; nop` |
- cave code: 0x10024152-0x100241c0 (.patch); helper 0x1002416d-0x100241c0.
- logic:
  ```
  float far = Lerp(...) * m_fScale;                      // the original *b
  if (*(BYTE*)0x63cf14 == 0xFF) far *= NightFactor(*(float*)0x541cf0);   // g_sunDirection[1]
  *b = far; return;
  float NightFactor(float y) {        // V = *(float*)0x63c0e8, lo = *(float*)0x63c0f0 (-0.2588), hi = *(float*)0x63c0ec (0.0)
      if (hi < y) return 1.0f;        // sun above the horizon
      if (lo > y) return V;           // sun more than 15 deg below
      return (y - hi) * (1.0f - V) / (hi - lo) + 1.0f; }   // linear from 1 at hi to V at lo
  ```
  GetRange's *b is the m_pRoot (CGameSim) field +0x7ac = m_fogAbove.end, written by SEnvMgr in two places
  (SEnvMgr.cpp 2148, 2391). sh3.exe reads it in CSensorsCtl::Action (0x519b55: `fmul [eax+0x7ac]`, the
  visual sensors' fog term; Sensors.cpp calls the field m_fMoonLight) and in the scene's fog setup
  (scene.cpp). So the fix lowers visual detection and render fog at night.
- new state: none.
- source home: exe-only is possible and preferable: multiply the fog far value by NightFactor(g_sunDirection[1])
  where sh3.exe consumes it, in CSensorsCtl::Action (Sensors/Sensors.cpp, MATCH; the
  g_fSensorMoon computation) and in CGameSim's fog setup (game/scene.cpp, `fog = *p` / `fog.end` lines). Do not
  multiply +0x7ac in place more than once per EnvSim write. DLL alternative: FogTable::GetRange (MATCH,
  spliceable into the EnvSim hybrid). Runtime-switchable either way.
- dependencies: hsie.act for Val2 (.pconst default 0.4 otherwise). g_sunDirection must be up to date (it is an
  exe global).
- ini proposal: `[hsie] NightVisionFix` bool (GWX 0); `NightVisionFactor` float 0.2..1.0 (0.5).
- test idea: unit-test NightFactor(y) at y = 0.1, 0, -0.1294, -0.2588, -0.5 with V = 0.5 -> 1, 1, 0.75, 0.5, 0.5.
- open questions: whether the render fog (not only the sensors) was intended; in H.sie both are affected
  because both read +0x7ac.

#### hsie.bad_weather (EnvSim part of the H.sie "Bad Weather Fix"; inactive in GWX)
- status: **DLL-side, not available** (EnvSim.act SEnvMgr::Animate, DIFF): GWX's EnvSim does not have it, so
  `BadWeatherFix` / `BadWeatherMaxFogPeriods` / `BadWeatherMaxStormPeriods` take effect only with a native
  EnvSim (PLAN.md section 3, WP9)
- patch / author: H.sie V16B1. **GWX's EnvSim (Stiebler 4C's copy) restored the Steam bytes at both hook sites.**
  The code is still in `.patch` but unreachable. Since the exe never reads flag 0x63cf15, the "Bad Weather Fix"
  switch (GWX: on) has no effect in GWX at all. Stiebler's weather logic (stiebler.envsim_weather) replaces it.
- player effect (H.sie V16B1): fog lasting more than a random 1..Val22 weather periods is ended by forcing the
  cloud type down; storms (wind target > 14.5 m/s) lasting a random 1..Val23 periods are ended by forcing the
  wind to drop.
- switch: byte 0x63cf15 (flag 21). Parameters Val22 0x63c0d8 (fog periods, GWX 3, range 1..10), Val23 0x63c0dc
  (storm periods, GWX 5, range 1..15), .pconst 0x63c0e0 = 1.9.
- hooks (supplement only; GWX = Steam bytes):
  | hook VA | our function | original | patch (H.sie) |
  |---|---|---|---|
  | 0x1000dd4d | SEnvMgr::Animate (EnvSim/SEnvMgr.cpp, DIFF): the arguments of `RandomRange(-1, 1)` for the wind change `d` | `push 0x3f800000; push 0xbf800000` | `jmp 0x1002405a; nop x5` |
  | 0x1000dec5 | SEnvMgr::Animate: `m_nCloudsType = m_pClouds->m_nChangeToWeather` | `mov ecx,[eax+0x68]; mov [esi+0x3c0],ecx` | `jmp 0x10024108; nop x4` |
- cave code: 0x10024000-0x10024018 (base helper), 0x1002405a-0x10024103, 0x10024108-0x1002414b, data
  0x10024fa0-0x10024faf.
- logic (master only, once per weather period WeatherHours; D = module base + 0x24fa0, found with the
  call/pop helper at 0x10024000):
  ```
  // before the wind change
  if (*(BYTE*)0x63cf15 == 0xFF) {
      if (m_fog.m_nTarget /*+0x2bc*/ < 3) { D.fogCount = -1; D.fogMax = round(RandomRange(0, Val22)); if (D.fogMax < 1) D.fogMax = 1; }
      D.fogCount++;
      if (!(m_fEndWindSpeed /*+0x3d4*/ > 14.5f)) { D.stormCount = -1; D.stormMax = round(RandomRange(1.0f, Val23)); }
      D.stormCount++;
      d = (D.stormCount >= D.stormMax) ? RandomRange(-1.0f, -0.3f) : RandomRange(-1.0f, 1.0f);
  } else d = RandomRange(-1.0f, 1.0f);
  // ... original: d *= MaxWind * var, gusts, clamps, clouds roll
  // at the clouds store
  if (*(BYTE*)0x63cf15 == 0xFF && (unsigned)D.fogCount >= (unsigned)D.fogMax && (unsigned)m_pClouds->m_nChangeToWeather >= 2)
      m_pClouds->m_nChangeToWeather = round(RandomRange(0, 1.9f));     // rounds to 0, 1 or 2 (2 for rolls >= 1.5)
  m_nCloudsType = m_pClouds->m_nChangeToWeather;
  ```
  RandomRange is EnvSim's (0x10003290, Random32-based). round = fistp, round-to-nearest. Fog type 3 is the
  rain fog that Animate sets while it rains.
- new state: D (module data, initial fogCount 0, fogMax 1, stormCount 0, stormMax 2): process lifetime, not
  saved, not reset per mission.
- source home: DLL only: SEnvMgr::Animate (DIFF; EnvSim relinks as a hybrid, plus a from-source link that is
  not byte-identical). An exe-only version is not feasible: the weather targets (m_fog, m_pClouds, wind) live in
  EnvSim.
- runtime switch: the DLL reads the flag at each weather change, so yes (via a shared value or the DLL's own ini
  read).
- dependencies: hsie.act (Val22/23).
- ini proposal: `[hsie] BadWeatherFix` bool, default 0 = GWX's effective behaviour (H.sie's own default was on);
  `MaxFogPeriods` 1..10 (3), `MaxStormPeriods` 1..15 (5). Exclusive with stiebler.envsim_weather (same code
  point).
- test idea: factor the period step into a pure function (state D, fog target, wind target, rng) -> (d range,
  forced cloud) and test with a deterministic rng.
- open questions: none about the code; whether to offer it at all, since GWX dropped it.

#### hsie.weather_timer_random (EnvSim, unswitched H.sie change; active in GWX)
- status: **DLL-side** (EnvSim.act SEnvMgr::Animate, DIFF): always on with GWX's EnvSim, absent with the Steam
  one; `RandomFirstWeatherPeriod` takes effect only with a native EnvSim (WP9)
- patch / author: H.sie V16B1 (kept by Stiebler/GWX). Probably part of the Bad Weather fix family; the readme
  name is unknown here.
- player effect: when the weather timer is exactly 0 (a new mission or a loaded save: the timer is not saved),
  the first weather change comes after a random 0..95% of the weather period instead of a full period. Frequent
  save/load therefore no longer freezes the weather.
- switch: always on. No parameters (0.95 is an immediate).
- hooks:
  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x1000dc9e | SEnvMgr::Animate (DIFF): master branch `m_fWeatherTimer += dt` | `fld [ebp+8]; fadd [esi+0x3b8]; fst [esi+0x3b8]` (15 bytes) | `jmp 0x1002401d; nop x10` |
- cave code: 0x1002401d-0x10024055.
- logic:
  ```
  if (*(int*)&m_fWeatherTimer /*+0x3b8*/ == 0)              // bit test: +0.0 only
      t = RandomRange(0.0f, 0.95f) * period;                // period = m_nWeatherHours*3600 (int local [esp+0x30])
  else t = dt + m_fWeatherTimer;
  m_fWeatherTimer = t;                                      // original continues: if (t > period) {...}
  ```
  Side effect: the original sets the timer to `t - period` after a change, which can be exactly 0 only by
  chance. Then the next period is randomised again.
- new state: none (it uses m_fWeatherTimer).
- source home: DLL only: SEnvMgr::Animate (DIFF), the `float t = dt + m_fWeatherTimer;` line of the master
  branch. Exe-only: not feasible (SEnvMgr internal).
- runtime switch: possible in a rebuilt EnvSim (ini read).
- dependencies: none.
- ini proposal: `[hsie] RandomFirstWeatherPeriod` bool, default 1 (GWX), off 0.
- test idea: pure function (timer, dt, period, rnd) -> timer.
- open questions: which readme item it belongs to.

#### stiebler.envsim_weather (EnvSim "foggy storms" / NYGM weather: Stiebler 4C)
- status: **DLL-side** (EnvSim.act SEnvMgr::Animate, DIFF): always on with GWX's EnvSim, absent with the Steam
  one; `FoggyStormsWeather` takes effect only with a native EnvSim (WP9)
- patch / author: Stiebler 4C (GWX's EnvSim = the kit copy). The readme name was not visible to this agent.
- player effect: the minimum wind is 3 m/s. A storm cannot sit at maximum wind for long. When the new wind
  target would exceed the maximum: if there was no rain fog (fog 3) within the last 72 game hours, the wind
  drops to 3 m/s and heavy (rain) fog is cleared; otherwise the wind "wraps" to the excess over the maximum, at
  most twice in a row. After that, a forced reset to 3 m/s follows.
- switch: always on (no flag). Constants are immediates: 3.0 m/s, 72 h, 2 wraps. The dword at 0x10014c04
  (value 2) is not referenced.
- hooks:
  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x1000dc16 | SEnvMgr::Animate (DIFF), right after the call 0x100099e0 at 0x1000dc11, before the `m_bUseControllersWeatherData` test (the line before `period = WeatherHours*3600`) | `mov al,[esi+0x60]; xor cl,cl` | `jmp 0x10014ac2` |
  | 0x1000ddbe | SEnvMgr::Animate: after the clamp `m_fEndWindSpeed >= m_fMinWindSpeed`, before the max clamp | `fld [esi+0x3d4]` + 1 byte | `jmp 0x10014a1b; nop` |
- cave code: 0x10014a00-0x10014a16 (base helper: eax = module base + 0x14c00), 0x10014a1b-0x10014abf,
  0x10014ac2-0x10014ad5, 0x10014ada-0x10014b1e (time helper), data 0x10014c00-0x10014c14.
- logic:
  ```
  // every Animate call (hook 0x1000dc16):
  m_fMinWindSpeed /*+0x3dc*/ = 3.0f;                        // then the original `al = m_bUseControllersWeatherData; cl = 0`
  // each weather period, master (hook 0x1000ddbe); D = base+0x14c00: D.count (dword, tested as byte), D.now (+8), D.rainStart (+0xc), D.prevFog (+0x10 byte)
  if ((BYTE)D.count >= 2) goto reset;
  if (m_fEndWindSpeed > m_fMaxWindSpeed /*+0x3e0*/) {
      D.now = GameHourStamp();
      if (D.now - 72 > D.rainStart) goto reset;             // signed
      D.count++; v = m_fEndWindSpeed - m_fMaxWindSpeed; goto store;
  }
  goto tail;
  reset: D.count = 0; v = 3.0f;
         if ((BYTE)m_fog.m_nTarget /*+0x2bc*/ == 3) { (BYTE)m_fog.m_nTarget = 1; D.rainStart = 0x99999999; }   // "no rain" (very negative)
  store: m_fEndWindSpeed = v; if (v < m_fMinWindSpeed) m_fEndWindSpeed = m_fMinWindSpeed;
  tail:  if ((BYTE)m_fog.m_nTarget == 3 && D.prevFog != 3) D.rainStart = D.now;   // rain fog began (D.now may be stale)
         D.prevFog = (BYTE)m_fog.m_nTarget;
         continue at 0x1000dddd (the heading change; the original max clamp is skipped)
  int GameHourStamp() {   // g_pSim (0x554a88) game time SYSTEMTIME at +0x82c
      return (((wYear - 1938) << 8 | (BYTE)wMonth) << 16) + (BYTE)wDay * 24 + wHour; }
  ```
  Fog type 3 is the rain fog. m_fog.m_nTarget here is the previous period's (the new fog roll comes later in
  Animate).
- new state: D in EnvSim `.text` (initial all 0, D+4 = 2): process lifetime, not saved, not reset per mission.
  GameHourStamp jumps at month boundaries: any rain before the month change counts as old.
- source home: DLL only: SEnvMgr::Animate (DIFF): after the min clamp `if (m_fEndWindSpeed < m_fMinWindSpeed)`,
  and at the head of the weather block (min wind). Exe-only: not feasible (internal to SEnvMgr, and
  m_fMinWindSpeed is reset per frame inside the DLL).
- runtime switch: possible in a rebuilt EnvSim.
- dependencies: none on the exe's patch state (it reads g_pSim game time only).
- ini proposal: `[stiebler] FoggyStormsWeather` bool, default 1 (GWX); `MinWindSpeed` float (3.0); optionally
  `StormRainWindowHours` (72), `MaxStormWraps` (2). Exclusive with hsie.bad_weather.
- as built (2026-11-28): the constants are keys, `FoggyStormsMinWind` (3.0; 0 = not forced), `FoggyStormsRainFogHours`
  (72), `FoggyStormsResetWind` (3.0); the two wraps stay fixed. OneAlex Extended 1.5.2's EnvSim.act is this patch
  reworked (no forced minimum wind, an 18-game-hour cycle in place of the weather timer test, rain fog cleared
  with a calm wind, a wind above the maximum re-rolled, 5.0 instead of 7.5 at 0x10009c17): the same
  implementation runs it with `FoggyStormsVariant=1`, `FoggyStormsChangeHours=18`, `FoggyStormsMinWind=0`,
  `FoggyStormsPolarMinWind=5.0` (+ `FoggyStormsRainFogChanges`, `FoggyStormsCalmWindMax`,
  `FoggyStormsRerollWindMax`). Addresses, logic and the evidence: N3.md "Weather variants".
- test idea: pure state machine function (D, windTarget, min, max, fogTarget, stamp) -> (D', wind, fog), tested
  over the branches above.
- open questions: Stiebler's intent (the 72 h rain test reads backwards at first sight); the readme was not
  available to this agent.

#### hsie.helper.sh3sim_base (SH3Sim entry hook)
- status: **DLL-side**, TEMPORARY (GWX-DLL compatibility): GWX's SH3Sim writes its base into
  `CP_SHARED.sh3simBase`; the exe's u_tanker torpedo part (WP4) uses it; 0 (Steam SH3Sim) = that part off
- patch / author: H.sie V16B1.
- effect: publishes SH3Sim.act's load address to sh3.exe, so that the exe's H.sie code and SH3Sim's own caves
  can address SH3Sim data relocation-free.
- hooks:
  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x10031953 | `_DllMainCRTStartup` (CRT entry 0x1003194c, no game source): `call __SEH_prolog` | `call 0x10031aec` | `jmp 0x1004d016` |
- cave code: 0x1004d000-0x1004d011 (helper: eax = runtime address of 0x1004d000 - 0x4d000 = image base),
  0x1004d016-0x1004d02c.
- logic: `*(DWORD*)0x63e000 = SH3Sim image base; call __SEH_prolog; jmp back` (runs on every DllMain call).
- new state: exe .pdata 0x63e000 (dword). GWX's file holds 0x02180000 (a dump artefact), overwritten at load.
  Not cleared by the exe's LoadScene clear, which covers 0x63e100..0x63feff.
- source home: in a rebuild, either DllMain of SH3Sim writes the base into an exe-exported variable, or the
  exe gets it with GetModuleHandle("SH3Sim.act").
- dependencies: needed by every SH3Sim H.sie cave (they read their constant 0.0 at base + 0x396cc) and by
  the exe's 0x6335a1 cave.
- ini proposal: none (infrastructure).

#### hsie.internal_reload (SH3Sim part of the H.sie "Internal Torpedo Reload" fix)
- status: **DLL-side** (SH3Sim.act Reload, DIFF), TEMPORARY through GWX's SH3Sim: block switch 9 and the reload
  depth come from `GwxCompat::Fill`, the DLL reports `CP_SHARED.intReloadState` for the exe's messages (WP5);
  0 with the Steam SH3Sim (no pause, no messages). Native: WP9
- patch / author: H.sie V16B1.
- player effect: in a storm (wind over the reload limit), reloading the internal tubes pauses while the boat is
  shallower than Val24 (16 m in GWX). The exe shows "paused" / "resumed" messages (menu ids 0x12db / 0x12da)
  from the state the DLL reports.
- switch: byte 0x63cf09 (flag 9, GWX on). Parameter Val24 0x63c0e4 (GWX ini 16, .pconst 40, range 1..50 m).
- hooks:
  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x100134e8 | wpn_SubTorpedoSys::Reload (SH3Sim/SubTorpedoSys.cpp, DIFF): tube branch, `TUBE_F(t, 0x28) -= k * ...` store | `fst [esi+0x28]; fcomp [0x100396cc]` (9 bytes; its .reloc entry for 0x100134ed removed) | `jmp 0x1004d102; nop x4` |
- cave code: 0x1004d102-0x1004d155.
- logic (st0 = the new remaining load fraction of tube t = esi):
  ```
  if (*(BYTE*)0x63cf09 == 0xFF && *(int*)0x63e114 != 0 && !(g_pGuiDials->depth /*+0x10*/ >= Val24))
      *(int*)0x63e158 = 2;                     // paused: the new value is NOT stored
  else { t->remaining /*+0x28*/ = st0; *(int*)0x63e158 = 1; }
  compare st0 with 0.0 (from SH3Sim base + 0x396cc); pop;  // original continues: if <= 0 the load completes
  ```
  Edge case: if one step would take the remaining time to <= 0 while paused, the load still completes.
  0x63e114 = 1 when the exe's CGameSim::IsInRange cave found the wind test true (sea wind > the limit object's
  +0xb0).
- new state: exe 0x63e158 (dword; cleared at LoadScene with 0x63e100..0x63feff).
- source home: DLL: wpn_SubTorpedoSys::Reload (DIFF; not spliceable byte-exactly, from-source link only). A
  possible exe-side lever (not verified): Reload skips a bank while `*m_Banks[side].m_p14 > 0.6`, and m_p14
  points to a value of the game's gauge value source (kinds 0x24/0x25, SubTorpedoSys Init). If that value is
  exe-driven, the exe could pause the reload without changing the DLL. Who writes those values was not
  established.
- runtime switch: yes (the flag is read every frame).
- dependencies: the exe half (IsInRange cave state 0x63e114, the message logic). hsie.act for Val24.
  hsie.helper.sh3sim_base.
- ini proposal: `[hsie] InternalTorpedoReload` bool (GWX 1); `InternalReloadMinDepth` float 1..50 (16).
- test idea: pure function (flag, windBlocked, depth, minDepth, newValue, old) -> (stored value, state).
- open questions: the exe-side lever above.

#### hsie.external_reload (SH3Sim part of the H.sie "External Torpedo Reload" fix)
- status: **DLL-side** (SH3Sim.act wpn_SubTorpedoSys::Reload, DIFF), TEMPORARY through GWX's SH3Sim: it reads
  block switch 8 and the exe's abort state (`CP_SHARED.extReloadAbort`) and reports `extTransferState`, which
  the exe part (WP5) uses; with the Steam SH3Sim the state stays 0 (no messages). Native: WP9
- patch / author: H.sie V16B1.
- player effect: when weather blocks the reload (exe IsInRange true), a running transfer from external storage
  with more than 25% left is reset and held until the weather allows it; one with 25% or less left completes
  at once. When the exe aborts the transfer (state 2), it is cancelled. The DLL reports in progress / held to
  the exe for its messages.
- switch: byte 0x63cf08 (flag 8, GWX on) gates hook C; hook B is unswitched but only acts on the held marker
  that hook C creates.
- hooks:
  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x10013572 | wpn_SubTorpedoSys::Reload (DIFF): the external transfer selection loop over `m_Pairs[side].m_p8[j]` | `fld [0x100396cc]` (.reloc 0x10013574 removed) | `jmp 0x1004d031; nop` |
  | 0x1001360d | wpn_SubTorpedoSys::Reload: `*f -= k * ...` store of the chosen transfer | `fsubr [ecx]; fst [ecx]; fcomp [0x100396cc]` (.reloc 0x10013613 removed) | `jmp 0x1004d096; nop x5` |
- cave code: 0x1004d031-0x1004d091, 0x1004d096-0x1004d0fd.
- logic (HELD = bit pattern 0x3f800001 (1.0000001, .pconst 0x63c424); compares are integer compares of bit
  patterns):
  ```
  // B, per slot j (f = &m_Pairs[side].m_p8[j]):
  if (*(int*)0x63e110 == 0 && *f == HELD) *f = 1.0f;          // weather fine again: restart from full
  if (*f == HELD) *(int*)0x63e144 = 3;
  else if (*f != 0 && *f != 1.0f) *(int*)0x63e144 = 1;         // a transfer is in progress
  (original: if (f[j] != 0 && (best < 0 || f[j] < f[best])) best = j;  HELD > 1.0, so a held slot is chosen last)
  // C, the chosen slot, st0 = decrement:
  if (*(BYTE*)0x63cf08 == 0xFF && *(int*)0x63e140 == 2) { *f = 0; /* compared with -1.0 -> the completion branch is skipped: transfer cancelled, torpedo stays in storage */ }
  else if (*(BYTE*)0x63cf08 == 0xFF && *(int*)0x63e110 == 1) { *f = (*f > 0.25f) ? HELD : 0.0f; /* 0 -> completes now */ }
  else { *f = *f - st0; }                                        // original
  then the original `if (*f <= 0) { move the torpedo }` test
  ```
- new state: exe 0x63e144 (written by the DLL, read and cleared by the exe), 0x63e110/0x63e140 (exe-owned);
  the held marker lives in SH3Sim's per-boat transfer array (it would be saved only if the sub's net/save state
  serialises m_p8; not checked).
- source home: DLL: wpn_SubTorpedoSys::Reload (DIFF), the `else` (external) branch: the best-slot loop and the
  `*f -= k * ...` line. Exe-only: not feasible with the same semantics (the transfer timers are SH3Sim data).
- runtime switch: yes.
- dependencies: the exe state machine (0x63e140, 0x63e14c, messages 0x12d3-0x12d8), the IsInRange cave
  (0x63e110), hsie.helper.sh3sim_base.
- ini proposal: `[hsie] ExternalTorpedoReload` bool (GWX 1).
- test idea: pure function over (flag, state140, blocked110, f, dec) -> (f', complete?).
- open questions: whether HELD survives a save/load.

#### hsie.wolfpack_sensor (SH3Sim, unswitched H.sie change for the "Wolfpack Mod")
- status: **DLL-side** (SH3Sim.act cmdr_AIFight::Detect, DIFF): always on with GWX's SH3Sim (and its data);
  absent with the Steam SH3Sim (the wolfpack boats then use the normal sensor model). Native: WP9
- patch / author: H.sie V16B1. Attributed to the Wolfpack Mod because the only sensor it matches in GWX's data
  is `WP_Visual` in data\Library\AI_Sensors_WP.dat (H.sie-made, Type 0 = visual, MaxRange 29999, MaxHeight
  25000).
- player effect: AI units with that sensor (the wolfpack boats) detect targets by a fixed rule instead of the
  normal visual model: always inside 1 km, never beyond 6 km or in heavy fog. In between, the first two
  targets met are never detected; the others only for about half the units (pointer bit) and only in game
  minutes whose low nibble is 2, 4 or 8.
- switch: always on in the DLL (the exe flag 0x63cf10 "Wolfpack Mod" is not checked here; without the WP data
  no sensor matches).
- hooks:
  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x10017012 | cmdr_AIFight::Detect (SH3Sim/AIFight.cpp, DIFF): store of `pr = 1 / ((1/sens - 1) f^2 + 1)` | `fstp [esp+0x14]; fstp st0` | `jmp 0x1004d15a; nop` |
- cave code: 0x1004d15a-0x1004d209.
- logic (esi = the obj_Sensor, ebx = the target unit `o` (u->m_Link.m_pTarget), dist = the range in m):
  ```
  if (*(DWORD*)&s->m_fMaxRange /*+0xb4*/ == 0x46ea5e00 /*29999.0f*/) {
      if (dist > 6000) pr = 0;                                  // .pconst 0x63c45c
      else if (*(int*)0x63e118 >= 3) pr = 0;                    // mission fog level (heavy fog)
      else if (dist < 1000) pr = 10000;                         // .pconst 0x63c458 / 0x63c460: certain detection after the later min(pr, 1)
      else if (o == *(void**)0x63e174 || o == *(void**)0x63e178) pr = 0;
      else if (*(void**)0x63e174 == 0) { *(void**)0x63e174 = o; pr = 0; }
      else if (*(void**)0x63e178 == 0) { *(void**)0x63e178 = o; pr = 0; }
      else if (!((DWORD)o & 0x100)) pr = 0;
      else { m = g_pSim->wMinute /*+0x836, low byte*/ & 0xf; pr = (m == 2 || m == 4 || m == 8) ? 10000 : 0; }
  }
  local pr = pr; (original continues with the factor chain)
  ```
- new state: exe 0x63e174/0x63e178 (target pointers, cleared by the exe at every LoadScene; not saved).
- source home: DLL: cmdr_AIFight::Detect (DIFF), right after `float pr = 1.0f / (...)`. Exe-only: not
  feasible (AI detection runs in SH3Sim).
- runtime switch: possible in a rebuilt SH3Sim (tie it to the Wolfpack Mod key).
- dependencies: the WP data (AI_Sensors_WP.dat), the exe's Wolfpack Mod for the contact reports, the exe
  IsInRange cave (0x63e118).
- ini proposal: part of `[hsie] WolfpackMod` (GWX 1), or a separate `WolfpackSensorRule` bool (1).
- test idea: pure function (maxRange, dist, fog, o, slots, minute) -> (pr, slots').
- open questions: the intent of the "first two targets never" rule and of the minute pattern. The match on the
  data value 29999 is certain.

#### hsie.battery_min_drain (SH3Sim, unswitched H.sie change)
- status: **DLL-side** (SH3Sim.act unit_Submarine::vf42, DIFF): always on with GWX's SH3Sim, absent with the
  Steam one; `BatteryFullDrain` / `BatteryMinDrainW` take effect only with a native SH3Sim (WP9)
- patch / author: H.sie V16B1. The readme name is unknown here (no switch; maybe part of the snorkel/battery
  realism).
- player effect: whenever the electric motors draw at least 1 W, the battery drain is at least 22 kW. Creeping
  submerged costs more battery.
- switch: always on. Constant 22000.0 (immediate 0x46abe000).
- hooks:
  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x1000a508 | unit_Submarine::vf42 (SH3Sim/Submarine.cpp, DIFF): `SUB_F(0x3A8) += (chg / (...) + 1.0f) * chg;` (electric-motor record) | `fstp [esi+0x3a8]` + 1 byte | `jmp 0x1004d20e; nop` |
- cave code: 0x1004d20e-0x1004d22f.
- logic: `v = SUB_F(0x3A8) + contribution; if (!(1.0f > v)) v = max(v, 22000.0f); SUB_F(0x3A8) = v;` (per
  propeller record of the electric engine; charging gives negative values, which stay unchanged).
- new state: none.
- source home: DLL: unit_Submarine::vf42 (DIFF), Submarine.cpp line with `SUB_F(0x3A8) += ...`. Exe-only:
  not feasible (the battery model is in SH3Sim).
- runtime switch: possible in a rebuilt SH3Sim.
- dependencies: none.
- ini proposal: `[hsie] BatteryMinDrainW` float, default 22000 (GWX), 0 = off.
- test idea: pure function (drain) -> drain'.
- open questions: the readme name; whether it also hits AI U-boats (it does: unit_Submarine is shared).

#### stiebler.ship_speed_wind (SH3Sim "Ship-Speed" mod)
- status: **DLL-side** (SH3Sim.act unit_Ship::vf41): always on with GWX's SH3Sim, absent with the Steam one;
  the exe guard (`CP_SHARED.playerSpeedOrder`) is implemented (WP8); `ShipSpeedWind` takes effect only with a
  native SH3Sim (WP9)
- patch / author: Stiebler 4C (the kit says SH3Sim.act only).
- player effect: AI ships (and the player's boat, except through its own engine orders) sail slower in strong
  wind: ordered speed x0.85 from 10 m/s wind, x0.70 from 14 m/s.
- switch: always on (no flag). Thresholds and factors are immediates (10, 14, 0.85, 0.70, speed band 1.5..40
  m/s).
- hooks:
  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x10007cd2 | unit_Ship::vf41(float order, int prop) (SH3Sim/Ship.cpp, MATCH): `*(float*)&rec->m_n0 = o; v = o * e->m_f18` | `fst [edi]; fmul [esi+0x18]` | `jmp 0x1004d519` |
- cave code: 0x1004d500-0x1004d516 (helper: eax = base + 0x4d580), 0x1004d519-0x1004d57a, data
  0x1004d580-0x1004d583 (float scratch).
- logic:
  ```
  rec->m_n0 = o; v = o * e->m_f18;                        // m_f18 = max speed in m/s (SShip300::Init: knots * 0.515)
  if (*(BYTE*)0x63f082 != 1 && v >= 1.5f && v <= 40.0f) { // not the player's own order, ahead only
      F = 1.0f; if (*(int*)0x63e104 >= 10) F = 0.85f; if (*(int*)0x63e104 >= 14) F = 0.70f;
      v *= F; }                                           // F kept in the scratch float
  original continues: the propeller rpm from v
  ```
- new state: SH3Sim .patch scratch (no meaning across calls).
- source home: DLL: unit_Ship::vf41 (MATCH, spliceable into the SH3Sim hybrid), after
  `float v = o * e->m_f18;`. Exe-only: not feasible (the AI commanders call vf41 inside SH3Sim). The wind
  could be read in the DLL without the exe: CGameSim (m_pGame) +0x3d0 = m_water.m_sea.m_windSpeed, the same
  value the exe cave rounds into 0x63e104.
- runtime switch: yes.
- dependencies: the H.sie exe cave in CGameSim::IsInRange (writes 0x63e104, only on the non-career branch and
  only when IsInRange is called), the Stiebler exe cave in SubCmd::ExecuteCmd (0x63f082).
- ini proposal: `[stiebler] ShipSpeedWind` bool (GWX 1); `ShipSpeedWind1`=10 / `Factor1`=0.85,
  `ShipSpeedWind2`=14 / `Factor2`=0.70.
- test idea: pure function (v, wind, isPlayer) -> v'.
- open questions: how often IsInRange runs (how stale 0x63e104 can be).

#### stiebler.shallow_water_asdic (SH3Sim part of the "Shallow-water Asdic" mod)
- status: **DLL-side**, TEMPORARY through GWX's SH3Sim: the exe part (WP8) writes `CP_SHARED.asdicMinSurface`,
  GWX's SH3Sim applies it; with the Steam SH3Sim nothing changes. Native: WP9
- patch / author: Stiebler 4C.
- player effect: escorts' asdic (sensors with MinSurface 100 m^2) need a larger target area in shallow water:
  100/150/200/300 m^2 by sea-depth band (exe part).
- switch: the exe computes 0x63f03b only when Stiebler flag 0x63df04 is on (GWX off: 0x63f03b stays 0 and the
  DLL code does nothing).
- hooks:
  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x1002ff1f | obj_Sensor copy constructor (Sim/Sensor.h, inline in the class, MATCH, the `return this`) | `mov eax, esi; ret` + int3 | `jmp 0x10032a70; nop` |
- cave code: 0x10032a70-0x10032a91 (.text slack).
- logic: `if (other.m_fMinSurface /*+0xd0*/ == 100.0f && *(int*)0x63f03b != 0) this->m_fMinSurface = *(float*)0x63f03b; return this;`
- new state: none. The value is taken at the moment a sensor is cloned (a unit is created from its library
  template), using the sea depth that the exe last computed in CTerrainTiles::GetHeight. It does not change
  while the unit lives.
- source home: DLL: the obj_Sensor copy ctor (MATCH; Sim/Sensor.h). Exe-only alternative: the exe could patch
  the sensors' m_fMinSurface itself (it can reach units' obj_Sensor objects through the scene), but it would
  need a hook at unit creation. Keeping it in the DLL is simpler.
- runtime switch: yes (0 = off).
- dependencies: the exe part (depth bands; .pconst tables 0x63d0b9 / 0x63d0c9).
- ini proposal: `[stiebler] ShallowWaterAsdic` bool (GWX 0).
- test idea: pure function (minSurface, value) -> minSurface'.
- open questions: none.

#### stiebler.smoke_on_horizon_speech (SH3Sound part of "Smoke on Horizon")
- status: **DLL-side**, TEMPORARY through GWX's SH3Sound: the exe (WP8) sets `CP_SHARED.smokeSpeechPending`;
  with the Steam SH3Sound the normal "Ship spotted" speech plays. Native: WP9
- patch / author: Stiebler 4C.
- player effect: when the exe's Smoke-on-Horizon logic has flagged the new contact, the watch officer's "Ship
  spotted" line is replaced by WaO_K_SmokeHorizon.ogg. The next spoken line (the "Bearing" part of the same
  message) is replaced by "WaO_K_Repeat", a file that GWX does not ship, so in effect it is silent.
- switch: none in the DLL. The exe sets byte 0x63f002 only with Stiebler flag 0x63df02 (GWX on).
- hooks:
  | hook VA | our function | original | patch |
  |---|---|---|---|
  | 0x100063da | SdSpeechCtl::Speak(char *file) (SH3Sound/SdSpeechCtl.cpp, MATCH): load of `file` for `strcat(path, file)` | `mov eax, [esp+0x210]` (7 bytes) | `jmp 0x1000a218; nop; nop` |
- cave code: 0x1000a1fb-0x1000a213 (helper: ebp = base + 0xa300), 0x1000a218-0x1000a2a4, data
  0x1000a300-0x1000a366. 0x1000a2a7-0x1000a2d3 is an unreferenced duplicate of part of the strings.
- logic (shared with stiebler.fido_incoming_torpedo_speech); R = byte at 0x1000a322 (initially 0):
  ```
  name = file;                                   // e.g. "4\WaO_K_Ship_spotted": "<voice>\" + 6-char role prefix + phrase
  if (R) { name = "WaO_K_Repeat"; R = 0; }
  else if (*(BYTE*)0x63f002 == 1) {
      if (file[2] == 'W' && strcmp(file + 8, "Ship_spotted") == 0) { name = "WaO_K_SmokeHorizon"; *(BYTE*)0x63f002 = 0; R++; } }
  else if (*(BYTE*)0x63f08a == 1) {
      if (file[2] == 'S' && strcmp(file + 8, "Depth_charges_in_the_water_sir") == 0) { name = "SoM_K_IncomingTorpedo"; *(BYTE*)0x63f08a = 0; R++; } }
  path = BaseFolder + name + ".ogg"              // the substitutes have no voice sub-folder: GWX has data\Sound\Speech\WaO_K_SmokeHorizon.ogg and SoM_K_IncomingTorpedo.ogg (and Speech_En)
  ```
  Only the audio path changes: LipsSync::Play (LipsSync.act) has already chosen the mouth animation from the
  original phrase. The role letter (K/P/S variant) is not checked, so WaO_P_/WaO_S_ phrases match too. While
  0x63f002 stays 1 (the flagged report was not spoken), the torpedo substitution is blocked.
- new state: R in SH3Sound `.text` (needs the RWX .text), process lifetime.
- source home: DLL: SdSpeechCtl::Speak (MATCH; SH3Sound is rebuilt fully from source), before
  `strcat(path, file)`. Exe-only alternative: the phrase is built by sh3.exe's PlayExtMsg (Menu/SoundSM.cpp,
  0x4945c0: prefix + `rec->m_ogg[i][val]`, then `ctl->Play`). But LipsSync::Play speaks nothing for a phrase
  missing from Library\<lang>\Phrases_Voice_N.dat, and the new phrases are not there. The exe would have to call
  the unit's SdSpeechCtl ("Speech" controller) Speak directly for the substitute (sound without lip sync), or
  data entries would have to be added. Then it would also skip the next parameter instead of using "Repeat".
- runtime switch: yes (an exe flag).
- dependencies: the exe Smoke-on-Horizon code (0x63f002), the .ogg files, Message_WA.cfg (Ship_spotted,
  Bearing, number).
- ini proposal: covered by `[stiebler] SmokeOnHorizon` (GWX 1).
- test idea: pure function (file, flags, R) -> (name, flags', R').
- open questions: is the dropped follow-up line ("Repeat") deliberate? The Stiebler kit may ship a
  WaO_K_Repeat.ogg that GWX lacks; not checked (kit not read).

#### stiebler.fido_incoming_torpedo_speech (SH3Sound part of "Air Torpedo (Fido)")
- status: **DLL-side**, TEMPORARY through GWX's SH3Sound: the exe (WP8) sets `CP_SHARED.fidoSpeechPending`;
  with the Steam SH3Sound the normal speech plays. Native: WP9 (SH3Sound links from source)
- patch / author: Stiebler 4C.
- player effect: when the exe's Fido code detects an air-dropped torpedo, the sonar man's "Depth charges in the
  water" line is replaced by SoM_K_IncomingTorpedo.ogg, and the next line is muted (as above).
- switch: the exe sets 0x63f08a only with Stiebler flag 0x63df0b "Air Torpedo (Fido)" (GWX off -> inert).
- hooks / cave / logic / state / source home: shared with stiebler.smoke_on_horizon_speech (the
  `else if (0x63f08a)` branch).
- dependencies: the exe Fido logic (CGameInfo::CheckHullReports cave, "Incoming Torpedo!!" text), the Fido data
  (Library\AiRTorp&Fido_v2.*), the .ogg.
- ini proposal: covered by `[stiebler] AirTorpedoFido` (GWX 0).
- test idea: as above.

#### gwx.filemanager_userfolder
- status: **DLL-side, not in the exe** (FileManager.dll SetUserPath, MATCH): GWX's patched FileManager.dll has
  "KC" built in; `[GWX] UserFolderName` (now `[Misc]`) has no effect until our FileManager.dll is built from source (PLAN.md
  section 3, WP9)
- patch / author: GWX (the user says MultiSH3.exe writes this per-mod folder name; STATUS.md records it
  as verified against MultiSH3's patch routine).
- player effect: settings, careers and saves go to "My Documents\KC" instead of "My Documents\SH3".
- switch: always (a 3-byte string; MultiSH3 rewrites it, up to 3 characters).
- hooks: none; data change at .rdata 0x10009678: "SH3\0" -> "KC\0\0", used by SetUserPath (0x100079b6
  `push 0x10009678`; FileManager/UserPath.cpp, MATCH: `wsprintf(szUserDirBuff, "%s\\%s", path, "SH3")`).
- source home: FileManager/UserPath.cpp SetUserPath. FileManager.dll is rebuilt whole from source (functionally
  complete; 617 bytes of register-allocation residue in three other functions).
- exe-only: no (the folder is built in FileManager), but the DLL could take the name from the ini.
  SetUserPath runs before most of the game, so read the key when SetUserPath is called (it is called by the
  exe).
- ini proposal: `[gwx] UserFolderName` (now `[Misc]`) string, default "KC" (GWX), vanilla "SH3". No runtime switching after
  start.
- test idea: SetUserPath with a fake SHGetFolderPath result: the buffer ends in "\KC".

#### gwx.filemanager_newsection_fix
- status: **DLL-side, not in the exe** (FileManager.dll CIniFile::NewSection, MATCH): built into GWX's
  FileManager.dll; `[GWX] IniNewSectionFix` had no effect until our FileManager.dll was built from source (WP9). Since 2026-11-29 our FileManager.dll zeroes the hash always, without any switch (GW-NewSection, ../stability/STABILITY_FIXES.md); `[Stability] IniParserFix` switches only the whitespace fixes
- patch / author: unknown (GWX copy only; not in any kit, not MultiSH3's).
- player effect: none visible. It removes uninitialised data: a section header line with only a comment
  (`NewSection(line, secStart, -1, commentPos)`) used to leave `strSection::hash` (+8) uninitialised, and
  that value was used as the map key.
- hooks:
  | site | our function | original (14 bytes at 0x10005c72) | GWX |
  |---|---|---|---|
  | 0x10005c72 | CIniFile::NewSection (FileManager/IniFile.cpp, MATCH) | `cmp ebx,-1; mov [esi+0xc],edi; mov [esi+0x10],edi; mov [esi],edi; mov [esi+4],edi` (edi = 0) | `mov edi,esi; mov ecx,5; xor eax,eax; rep stosd; cmp ebx,-1` |
- logic: zero all five dwords of the new strSection (name, comment, hash, entries, next) instead of four. The
  changed edi is not used afterwards on the `end == -1` path, and it is reloaded on the other path.
- source home: IniFile.cpp NewSection: add `s->hash = 0;` (or zero the struct). Rebuildable from source.
- ini proposal: none needed (always on; a pure bug fix). Optionally `[gwx] IniNewSectionFix` (1). (2026-11-29: always on, no key; the old key's name lives on only as the fallback of `[Stability] IniParserFix`, the whitespace fixes.)
- test idea: parse an ini text with a comment-only section line; the section's hash is 0.

---

### 3. Can it be done in sh3.exe alone? (summary)

| feature | exe alone? | how / DLL function to change | DLL rebuild status of that function | runtime switch from an exe-read ini |
|---|---|---|---|---|
| hsie.act_ini_loader | yes | exe reads the ini itself | - | yes |
| hsie.periscope_vibration | yes | scene.cpp render: force m_900 = 1, m_postEffect = 1 (or DLL CCameraEffects::Action) | MATCH (hybrid splice) | yes |
| hsie.collision_damage | no | ColisionableObject::HitDamage (type 3, player) or GetDamage | DIFF / MATCH | yes (DLL reads the value) |
| hsie.night_vision | yes | exe consumers of CGameSim+0x7ac (CSensorsCtl::Action, scene fog) | (GetRange MATCH) | yes |
| hsie.bad_weather | no | SEnvMgr::Animate | DIFF | yes, if the DLL reads a shared value / the ini |
| hsie.weather_timer_random | no | SEnvMgr::Animate | DIFF | yes (DLL ini) |
| stiebler.envsim_weather | no | SEnvMgr::Animate | DIFF | yes (DLL ini) |
| hsie.helper.sh3sim_base | n/a | SH3Sim DllMain or GetModuleHandle | - | - |
| hsie.internal_reload | probably not (lever via m_p14 unverified) | wpn_SubTorpedoSys::Reload | DIFF | yes |
| hsie.external_reload | no | wpn_SubTorpedoSys::Reload | DIFF | yes |
| hsie.wolfpack_sensor | no | cmdr_AIFight::Detect | DIFF | yes |
| hsie.battery_min_drain | no | unit_Submarine::vf42 | DIFF | yes |
| stiebler.ship_speed_wind | no | unit_Ship::vf41 | MATCH | yes |
| stiebler.shallow_water_asdic | DLL simpler | obj_Sensor copy ctor | MATCH | yes (exe value 0 = off) |
| stiebler.smoke_on_horizon_speech / fido | possible but awkward (lip-sync data) | SdSpeechCtl::Speak | MATCH (SH3Sound whole from source) | yes |
| gwx.filemanager_userfolder | no | SetUserPath | MATCH (whole DLL from source) | at start only |
| gwx.filemanager_newsection_fix | no | CIniFile::NewSection | MATCH | not needed |

Rebuild notes: SH3Sound.act and FileManager.dll link entirely from source. CameraBehavior, SH3Collisions,
EnvSim and SH3Sim are byte-identical only as hybrids (original bytes plus spliced MATCH functions). A change in
a MATCH function can be compiled and spliced; a change in a DIFF function (SEnvMgr::Animate, Reload, Detect,
vf42, HitDamage) needs the from-source link of that DLL, or the H.sie method (a hook plus a cave) applied to
the Steam DLL by our build tooling. Recommended interface for rebuilt DLLs: no fixed exe addresses. Each DLL
either reads communitypatches.ini in its plugin init, or gets a pointer to a shared struct that sh3.exe exports
(GetProcAddress(GetModuleHandle(NULL), ...)), holding the switches, the parameters and the live exe state
(wind, fog, reload states, periscope flag, speech flags). For compatibility with the unmodified GWX DLLs, our
exe would have to provide the 0x63c000-0x63ffff block with H.sie's layout, keep g_pSim at 0x554a88,
g_sunDirection at 0x541cec, g_pGuiDials at 0x5543dc, the return address 0x4d741f and CGameSim::Action's frame
layout (true for a byte-identical build).

### 4. Coverage

| range | feature |
|---|---|
| hsie.act .text 0x6c701200-0x6c701b22 (user code), CRT/libgcc rest | hsie.act_ini_loader (0x6c7012b0-0x6c70144b, 0x6c701250, 0x6c701910: dead code) |
| CameraBehavior 0x10002683-0x10002687 hook, 0x1000bfd0-0x1000bfe8 cave, header 0x100001ff | hsie.periscope_vibration |
| SH3Collisions 0x10001460-0x10001467 hook, 0x10018050-0x1001809d cave | hsie.collision_damage |
| EnvSim 0x10003c06-0x10003c0c, 0x10024152-0x100241c0 | hsie.night_vision |
| EnvSim 0x10024000-0x10024018 | hsie bad-weather base helper (used by bad_weather) |
| EnvSim 0x1000dc9e-0x1000dcac, 0x1002401d-0x10024055 | hsie.weather_timer_random |
| EnvSim (supplement) 0x1000dd4d-0x1000dd56, 0x1000dec5-0x1000decd; .patch 0x1002405a-0x1002414b, data 0x10024fa0-0x10024faf | hsie.bad_weather (unreachable in GWX) |
| EnvSim 0x1000dc16-0x1000dc1a, 0x1000ddbe-0x1000ddc3, 0x10014a00-0x10014b1e, data 0x10014c00-0x10014c14 | stiebler.envsim_weather |
| EnvSim/SH3Sim headers, section tables, `.patch` section headers | infrastructure |
| SH3Sim 0x10031953-0x10031956, 0x1004d000-0x1004d02c | hsie.helper.sh3sim_base |
| SH3Sim 0x100134e8-0x100134f0, 0x1004d102-0x1004d155 | hsie.internal_reload |
| SH3Sim 0x10013572-0x10013577, 0x1001360d-0x10013616, 0x1004d031-0x1004d0fd | hsie.external_reload |
| SH3Sim .reloc entries 0x10047310, 0x10047312, 0x1004731c (relocs of 0x100134ed, 0x10013574, 0x10013613 removed) | internal/external reload hooks |
| SH3Sim 0x10017012-0x10017017, 0x1004d15a-0x1004d209 | hsie.wolfpack_sensor |
| SH3Sim 0x1000a508-0x1000a50d, 0x1004d20e-0x1004d22f | hsie.battery_min_drain |
| SH3Sim 0x10007cd2-0x10007cd6, 0x1004d500-0x1004d57a, data 0x1004d580-0x1004d585 | stiebler.ship_speed_wind |
| SH3Sim 0x1002ff1f-0x1002ff24, 0x10032a70-0x10032a91 | stiebler.shallow_water_asdic |
| SH3Sim header 0x100001ff (.text RWX) | Stiebler/GWX |
| SH3Sound 0x100063da-0x100063e0, 0x1000a1fb-0x1000a2a4, data 0x1000a300-0x1000a366, header 0x1000020f | stiebler.smoke_on_horizon_speech + stiebler.fido_incoming_torpedo_speech |
| SH3Sound 0x1000a2a7-0x1000a2d3 | unreferenced string fragments (dead) |
| FileManager 0x10009678-0x1000967a | gwx.filemanager_userfolder |
| FileManager 0x10005c72-0x10005c7f | gwx.filemanager_newsection_fix |

Unattributed bytes: none. Unreferenced: EnvSim D+4 (0x10014c04 = 2), the SH3Sound duplicate strings, hsie.act's
dead .bin loader.

Belongs to other groups (seen here, not analysed): the exe halves of these features (IsInRange cave 0x63303e,
periscope/snorkel cave 0x635696+, reload state machine 0x63541e+, smoke contact search 0x638201, Fido
CheckHullReports cave 0x639214, shallow-water GetHeight cave 0x638850, SubCmd cave 0x639150), the exe cave
0x6335a1 that reads SH3Sim's g_apSimTorpedoes through 0x63e000, and GWX's d3d9.dll proxy.


---

# Tycho v3 and GWX
### Tycho v3 (TychoSh3Patch v3, by Tycho)

Tycho's patch is a binpatch map of constant edits (colours, sizes, digit counts, floats). No code is added.
Each option is a set of immediate operands inside one of our functions; all of those functions are MATCH.
Implementation: replace the literal with a read of the option. Colours are the dword the code uses,
0xRRGGBBAA (Tycho's map lists the bytes in file order, A B G R); the values below are given as that dword,
which is also the ini form (communitypatches.ini.md, "Colour convention").
Tycho's map ships some groups commented out with `@@@` (disabled by default); GWX applied a selection.
"Tycho default" = the value his map applies when the group is enabled.

| id | Tycho group | site (va: instruction) | our function (file) | vanilla | Tycho default | GWX | ini type |
|---|---|---|---|---|---|---|---|
| tycho.map_border_color | Map border lines colour | 4a5dc5 push imm32 | CMapView::AddBitmap (Menu/NavMap.cpp) | 0x222222f0 | 0x111111ff | vanilla | colour |
| tycho.map_scale_lines_color (4 values) | Scale lines: vertical outward / horizontal outward / vertical inward / horizontal inward | 4a46d5, 4a47b5, 4a46de, 4a47be mov eax, imm32 | CMapView::DrawGrid (Menu/NavMap.cpp) | 0x11111177, 0x11111177, 0x11111133, 0x11111133 | 0xffffff00 (alpha 0 = hidden) x4 | vanilla | colour x4 |
| tycho.map_scale_text_color (4 values) | Scale numbers: metres, "M", kilometres, "KM" | 4a6044, 4a608f, 4a60fd, 4a614e push imm32 | CMapView::DrawRuler (Menu/NavMap.cpp) | 0x222222ff x4 | 0x080808ff x4 | vanilla | colour x4 |
| tycho.map_equator_color | Equator line | 4a67b6 push imm32 | CMapView::DrawTerrain (Menu/NavMap.cpp) | 0xa0111177 | 0xbf1c1cff | **Tycho** | colour |
| tycho.map_greenwich_color | Greenwich line | 4a67df push imm32 | CMapView::DrawTerrain | 0x1111a077 | 0x1c1cbfff | **Tycho** | colour |
| tycho.map_grid_colors (4 values) | Kriegsmarine grid lines: outward, inward 3x3, inward, "??" | .data 53cffc, 53d000, 53d004, 53d008 (initialised table) | g_MapGrid + 0x14..0x20 (Menu/MapGrid.cpp) | 0x286c50ff, 0x32805a8c, 0x3c8a6450, 0x32805a8c | 0x706b67ff, 0x7d7872f0, 0x99938ce0, 0x7d7872f0 | vanilla | colour x4 |
| tycho.map_grid_label_colors (3 values) | Grid letters / numbers / letters+numbers | 497630 (DrawGridLabel), 497680 (DrawGridLabel2), 49773c (DrawSquareLabel) push imm32 | Menu/MapGrid.cpp | 0x111111ff, 0x333333aa, 0x333333aa | 0x010108ff, 0x286c50e0, 0x286c50e0 | vanilla | colour x3 |
| tycho.map_tool_draw_colors (6 values) | Tool colour while drawing/pointing: marker, ruler, compass, protractor, course flag+distance, course line | 4aa705 (CMapMark::Draw mov ebp), 4ab8cf (CMapRuler::Draw mov esi), 4abd9d (CMapRange::Draw mov edi), 4ac15a (CMapAngle::Draw mov edi), 4ad260 (CMapWaypoint::Draw mov ebp), 4ad361 (CMapWaypoint::Draw push) | Menu/MapTools.cpp | 0x881111fe x5, 0x33333322 | 0x2a2d30ff x4, 0x2a1cb1ff, 0x00397cff | vanilla | colour x6 |
| tycho.map_tool_drawn_colors (4 values) | Tool colour once drawn: marker, ruler+compass, protractor, course | 4aa532 (CMapTool::Deactivate), 4aa8e2 (CMapRuler::Deactivate), 4aaa02 (CMapAngle::Deactivate), 4aaae9 (CMapWaypoint::Deactivate): mov [obj+0x3c], imm32 | Menu/MapTools.cpp | 0x55555588 x4 | 0x616b75ff, 0x316b75ff, 0x616b75ff, 0x4c7099ff | vanilla | colour x4 |
| tycho.map_tool_highlight_color | Highlight colour, all tools (two sites that must agree) | 4aa522 (CMapTool::Highlight mov [ecx+0x3c]), 4ad340 (CMapWaypoint::Draw cmp [esi+0x3c]) | Menu/MapTools.cpp | 0x333333dd | 0xc6201fff | vanilla | colour (one key, both sites) |
| tycho.map_course_highlight_color | Course line to the 1st waypoint | 4ad0bc mov [esp+0x18], imm32 | CMapWaypoint::Draw | 0x114411fe | 0x1e9930ff | vanilla | colour |
| tycho.map_paper_opacity (2 values) | StrTactMap.tga overlay alpha, nav map / attack map | 4a8910 push -0x80 (byte 0x80), 4a872b (same) | CNavMapView ctor (Menu/NavMap.cpp) and the attack-map view ctor | 0x80 | 0xa0 | vanilla | int 0x80..0xff |
| tycho.map_long_label_color | Longitude degree digits colour | 4a6a61 push imm32 | CMapView::DrawTerrain | 0x000000ee | 0x1c1cbfff | **Tycho** | colour |
| tycho.map_long_label_pos | Longitude digits coordinate (float) | 4a6a6d push imm32 | CMapView::DrawTerrain | 12.0 | 30.0 | **Tycho** | float |
| tycho.map_lat_label_color | Latitude digits colour | 4a6b9c push imm32 | CMapView::DrawTerrain | 0x000000ee | 0xbf1c1cff | **Tycho** | colour |
| tycho.map_lat_label_setup | "Lat, setting up" (push 6 -> 9: a text-format/alignment argument of the draw call) | 4a6ba1 push imm8 | CMapView::DrawTerrain | 6 | 9 | **Tycho** | int |
| tycho.map_lat_label_pos | Latitude digits coordinate (float) | 4a6bad push imm32 | CMapView::DrawTerrain | 20.0 | 63.0 | **Tycho** | float |
| tycho.map_tool_decimals (5 values) | Decimal digits: ruler start, ruler scale-rhomb distances, ruler final distance, compass distance, protractor degrees | 4ab9ed, 4aba93, 4abaf4 (CMapRuler::Draw), 4abe4a (CMapRange::Draw), 4ac2cf (CMapAngle::Draw) push imm8 | Menu/MapTools.cpp | 1, 1, 1, 1, 0 | 1, 2, 3, 3, 1 | vanilla (start digits 1 = vanilla) | int 0..3 x5 |
| tycho.map_ruler_no_rhombs | Ruler scale rhombs removed: the rhomb spacing factor `fld [1.0]` is redirected to a constant 100000.0 (0x529180), pushing the rhombs out of range | 4ab958 fld m32 | CMapRuler::Draw | factor 1.0 | 100000.0 | vanilla | bool |
| tycho.map_tool_mark_sizes (6 values) | Marker mark, ruler marks, compass mark+arrow, protractor arrows, course flag, course flag pole (pixels, float) | 4aa5eb (CMapMark ctor), 4aa77c (CMapRuler ctor), 4aa7cc (CMapRange ctor), 4aa92c (CMapAngle ctor), 4acec8 / 4acecf (CMapWaypoint ctor, members +0x34/+0x38) | Menu/MapTools.cpp | 8, 5, 5, 12, 8, 12 | 8, 6, 6, 10, 12, 16 | vanilla (marker 8 = vanilla) | float x6 |
| tycho.map_render_limit_2048 | Nav/attack map render target limit 1024 -> 2048 (disabled by default; for HD GUIs) | 4a8e74 push 0x400, 4a8e79 push 0x400 (CreateMapViews, Menu/NavMap.cpp); 509002 / 509007 push 0x400 (CTerrain ctor, game/Terrain.cpp) | as listed | 1024 x4 | 2048 x4 | **Tycho (2048)** | int (1024/2048) |
| tycho.map_needless_element | "Needless graphic element" in the same disabled group: push 4 -> push 0 | 4739e3 push imm8 | CPageNavigationMap::Draw (SH3/Pages/PageNavigationMap.cpp) | 4 | 0 | **Tycho (0)** | bool (tie to render_limit_2048 or separate) |
| tycho.scope_reticle (7 values) | Default periscope/UZO reticle line thickness: vertical centre line, left vertical line, horizontal centre line, top horizontal line, stadimeter line, 5/10-degree marks, 1-degree marks (0 = line not drawn; disabled by default) | 4b1cb3, 4b1cf5, 4b1d44, 4b1d86, 4b1dd9 push imm32; 4b1e61, 4b1e6b mov [esp+0x10], imm32 | CPeriscopeView::DrawScale (Menu/PeriscopeView.cpp) | 1,1,1,1,1,2,1 | 0 x7 | **left vertical, top horizontal, 5/10-deg marks, 1-deg marks = 0; the other three 1 (vanilla)** | float x7 |
| tycho.sea_foam_min_wind | Wind speed from which sea foam is shown (Tycho: alternatives 0..8 m/s, map default 0) | 505117 mov [ebp+0x24], imm32 | CSeaFoam ctor (game/SeaFoam.cpp), member +0x24 | 9.0 | 0.0 | **5.0** (one of Tycho's readme alternatives) | float 0..9 |
| tycho.upgrade_none_string_id | Upgrade page: the "none" equipment option uses menu string 2800 instead of 4100 (needs en_menu.txt edit "2800=") | 45e32f push 0x1004 | CPageUboat::FillEquipGroup (SH3/Pages/PageUboat.cpp) | 4100 | 2800 | vanilla | int (string id) |
| tycho.mouse_sensitivity | a.g. mouse sensitivity patch: the per-frame mouse scale 1/600 divided by N (N = 2..9; disabled by default, choose one) | .rdata 51daa4 float (used by `float scale = (1.0f / 600.0f) / dt` in CGameInput::Update, SH3/input.cpp) | CGameInput::Update | 1/600 | 1/(600 N) | **2x slower (1/1200)** | float factor 1..9 (or int N) |

Byte-level notes: the 2048 group in GWX consists of the four `push 0x400` operands (only their second byte
differs) plus 4739e4; GWX's reticle edit changes only the high bytes of four floats (0x3f800000 / 0x40000000 ->
0); GWX's mouse edit is one byte at 0x51daa6. Tycho's map also lists "ruler start digits 01 -> 01" and
"marker mark size" with identical bytes (no-ops). Tycho's readme says the sea-foam float is at 0x10511a;
the immediate is at 0x50511a-0x50511d (file 0x10511a), GWX changed one byte at 0x50511c.

- status: **implemented** (WP2) for every row except tycho.mouse_sensitivity (CGameInput::Update, SH3/input.cpp:
  WP7's file). Each literal is `CP_TYCHO(<option>, <vanilla literal>)` (CommunityPatches/CPTycho.h) in the
  function named in the table; special forms: map_paper_opacity `CP_TYCHO_PAPER` (0xffffff00 | alpha),
  map_ruler_no_rhombs `CP_TYCHO_RHOMB` (the step factor 1.0 / 100000.0 on `dx / d` and `dy / d`),
  map_needless_element `CP_TYCHO_NEEDLESS`, the marker size `CP_TYCHO_MARK_SIZE` in CMapMark's constructor body
  (sh3.exe: the inlined CMapTool constructor's 8.0), map_grid_colors `CP_TYCHO_GRID_COLORS` at the entry of
  CMapGrid::Draw (the static g_MapGrid table cannot read an option; nothing else writes it). Checked:
  test_cp_tycho.cpp (vanilla option values = the replaced literals; shipped file = Layer 2b/2c values), every
  site disassembled in sh3.exe (WP2.md).

### GWX beyond the three patches (GWX team; origin of each not documented)

#### gwx.screenshot_folder
- player effect: F-key screenshots are written to a "Screenshots\" subfolder instead of the game folder.
- site: 401a4d `push 0x51daec` ("SH3Img@%u-%u-%u_%u.%u.%u_%u.bmp") -> `push 0x53a100`, a new string
  "Screenshots\SH3Img@%u-%u-%u_%u.%u.%u_%u.bmp" in .rdata slack (0x53a100, 43 bytes; the H.sie output already
  maps .rdata to 0x1e000 bytes).
- source home: MainWndProc (SH3/Main.cpp, MATCH): the sprintf of the screenshot name before SaveScreenshot.
  Note: the folder must exist (the game does not create it; SaveScreenshot's file open fails silently
  otherwise). Implementation should CreateDirectory it.
- ini: `[Misc] ScreenshotFolder` (was `[GWX]`) string, default "Screenshots\\", vanilla "" (game folder).
- status: **implemented** (WP2): SH3/Main.cpp MainWndProc `sprintf(name, CP_GWX_SCREENSHOT_FORMAT(...))` ->
  `cp::tycho::ScreenshotFormat` (folder + format, `%` doubled, the folder created with `_mkdir`; a folder that
  would overflow the 128-byte name buffer falls back to the game folder). Tested (test_cp_tycho.cpp).

#### gwx.loading_map_path_y
- player effect: the animated route on the loading-screen map (the "loading bar") moves from y 690 to 999,
  unless a mission's media.cfg gives its own [Loading] Path. CLoadingPage::Draw flips y with the real screen
  height, which GWX's d3d9.dll wrapper makes 1080: 999 is 81 pixels above the bottom, the place of the stock
  690 on 768 (correction of 2026-11-20: this entry first read "drawn off-screen"; see
  docs/modernization/RESOLUTION_DESIGN.md, loading screens).
- sites: .rdata 52677b/526784/52678d: the default string "59,690, 250,690, 550,690" -> "59,999, 250,999,
  550,999".
- source home: CLoadingPage::Start (Menu/PageLoading.cpp, MATCH), default argument of
  `ini.GetPrivateProfileString("Loading", "Path", ...)`.
- ini: `[Misc] LoadingPathDefault` (was `[GWX]`) string, default "59,999, 250,999, 550,999", vanilla "59,690, 250,690, 550,690".
- status: **implemented** (WP2): Menu/PageLoading.cpp CLoadingPage::Start `CP_GWX_LOADING_PATH(...)` ->
  `cp::tycho::LoadingPathDefault` (the six ints of the option as "x,y, x,y, x,y"). Tested (test_cp_tycho.cpp).

#### gwx.stopwatch_activation
- status: **implemented** (WP7): `cp::hooks::StatBmpArrayReleased` (CPStieblerCmd.cpp; called in
  menubase/menucontrols.cpp MenuStatBmpArray::Action before the release message), key StopwatchActivationId
- player effect: GWX's periscope GUI has a draggable "Dial" (menu item 0x3FF00000, gwx_per_parts.tga) with an
  "Activation" area, menu item 0x3F310005 (Type 1031, a MenuStatBmpArray; GWX's menu_1024_768.ini comments say
  the id must be exactly this). Clicking it toggles the gui dials (stopwatch) and stops following a torpedo,
  as the periscope page's stopwatch buttons 0x20001-0x20005 do (CPeriscopePage::OnButton).
- hook: 4cf44a in MenuStatBmpArray::Action (menubase/menucontrols.cpp, MATCH): `mov eax,[esi+0xc]; mov
  ecx,[esi+0x54]` (item id, ...) -> jmp 0x51cf8c (.text slack, 52 + 4 bytes 0x51cf8a-0x51cfc6; 0x51cf8a/b are
  cc padding).
- logic: `if (this->m_id == 0x3f310005) { if (g_pGuiDials) { g_pGuiDials->Toggle(); CGameInfoTorpedo::s_current = 0; } }`
  then the replaced two loads, back to 4cf450. CGuiDials::Toggle = 0x4a1080 (Menu/Gui/Dials.cpp),
  g_pGuiDials 0x5543dc, CGameInfoTorpedo::s_current 0x5fefc8 (game/GameInfoSensor.h).
- source home: MenuStatBmpArray::Action at the end of the click handling (menubase/menucontrols.cpp).
  Cleaner: a list of "activation ids" in the ini.
- dependencies: GWX's menu_1024_768.ini (the item exists only in GWX's GUI).
- ini: `[Misc] StopwatchActivationId` (was `[GWX]`) int (hex), default 0x3F310005, 0 = off (vanilla).

#### gwx.sea_foam (see tycho.sea_foam_min_wind: GWX uses 5.0 m/s, a value from Tycho's readme list)
- status: **implemented** (WP2) as tycho.sea_foam_min_wind (game/SeaFoam.cpp CSeaFoam ctor, `[Tycho] SeaFoamMinWind`).

#### Not features
- IAT (.rdata 0x51d000-0x51da74, ~2,900 bytes in 20 runs, part of the Stiebler bsdiff): GWX's/Stiebler's
  base exe was a memory dump, so the IAT holds the bound addresses of the DLL functions on the dumping
  machine. The loader overwrites the IAT at load time; a link-produced IAT (INT copy) is correct. Nothing to
  implement.
- Headers (H.sie layer): NumberOfSections 4 -> 7 (0x10e), Characteristics +0x20 LARGE_ADDRESS_AWARE (0x11e,
  H.sie's selector "4GB patch"), SizeOfImage 0x233000 -> 0x240000 (0x158), section virtual sizes rounded up to
  the section alignment (.text 0x11bf8a -> 0x11c000 so the .text slack is mapped, .rdata 0x1d0fe -> 0x1e000,
  .data 0xf6128 -> 0xf7000, .rsrc 0xc98 -> 0x1000), three new section headers .pcode (RX, 0x9000),
  .pconst (R, 0x2000), .pdata (RW, 0x2000). Only the LAA flag is a feature (gwx/hsie: a linker switch
  /LARGEADDRESSAWARE, build-time, not runtime-switchable).
- H.sie's version string "v 1.6B1" (0x63cc00) replaces the "v 1.4" shown in the main menu corner (hsie-a).


---

# Coverage: every changed byte run -> feature id

Generated from the layer files (runs of differing bytes, gaps of up to 4 equal bytes merged). Regions as in mkpatchlayers_sh3exe.py; layer 2a also contains GWX's option-switch settings and the IAT artefact.

## Layer 1: H.sie V16B1 (vanilla -> H.sie output)

| va | len | region | feature |
|---|---|---|---|
| 0040010e | 1 | headers | header: NumberOfSections 4 -> 7 |
| 0040011e | 1 | headers | gwx/hsie.large_address_aware (Characteristics +0x20) |
| 00400159 | 2 | headers | header: SizeOfImage 0x233000 -> 0x240000 |
| 00400208 | 2 | headers | header: .text VirtualSize rounded (maps .text slack) |
| 00400230 | 2 | headers | header: .rdata VirtualSize rounded (maps .rdata slack) |
| 00400258 | 2 | headers | header: .data VirtualSize rounded |
| 00400280 | 2 | headers | header: .rsrc VirtualSize rounded |
| 004002a0 | 23 | headers | header: new section .pcode |
| 004002c4 | 27 | headers | header: new section .pconst |
| 004002ec | 22 | headers | header: new section .pdata |
| 00400306 | 1 | headers | header: new section .pdata |
| 00400314 | 4 | headers | header: new section .pdata |
| 0041dbe4 | 7 | .text | hsie.realistic_repair |
| 0041dc45 | 6 | .text | hsie.realistic_repair |
| 0041dfb6 | 10 | .text | hsie.realistic_repair + hsie.oxygen_supply |
| 004371a6 | 137 | .text | hsie.oxygen_supply |
| 0043731d | 28 | .text | hsie.oxygen_supply |
| 00440184 | 5 | .text | hsie.u_tanker |
| 0044b655 | 8 | .text | hsie.version_string |
| 00455cb4 | 4 | .text | hsie.u_tanker |
| 00491b0a | 4 | .text | hsie.wolfpack |
| 00491ba7 | 6 | .text | hsie.bdu_messages |
| 00492a8d | 8 | .text | hsie.wolfpack |
| 00492b3c | 2 | .text | hsie.wolfpack |
| 00492b4a | 2 | .text | hsie.wolfpack |
| 00492b7e | 6 | .text | hsie.wolfpack |
| 00492cf4 | 5 | .text | hsie.wolfpack |
| 004b76e7 | 6 | .text | hsie.wp_range_inaccuracy |
| 004b9c36 | 6 | .text | hsie.helper.marker_units (wolfpack) |
| 004bc060 | 5 | .text | hsie.hydrophone_fix |
| 004c1127 | 5 | .text | hsie.radar_fix |
| 004c119d | 6 | .text | hsie.radar_fix |
| 004c3e80 | 8 | .text | hsie.hydrophone_fix |
| 004c910c | 5 | .text | hsie.war_news |
| 004d7190 | 4 | .text | hsie.helper.per_second_gate (dispatcher) |
| 004d7670 | 86 | .text | hsie.helper.weather_snapshot |
| 004d7fe0 | 6 | .text | hsie.helper.state_init |
| 0050f01c | 6 | .text | hsie.external_torpedo_reload |
| 00510a90 | 5 | .text | hsie.torpedo_failure |
| 00512e68 | 4 | .text | hsie.pistol_switch_all_tubes |
| 00513ca3 | 17 | .text | hsie.wo_range_inaccuracy |
| 0051829b | 8 | .text | hsie.hydrophone_fix |
| 00633000 | 198 | .pcode | hsie.version_string / H.sie cave code (version_string tail / padding) / hsie.helper.weather_snapshot |
| 006330ca | 5 | .pcode | hsie.helper.weather_snapshot |
| 006330d4 | 5 | .pcode | hsie.helper.weather_snapshot |
| 006330de | 51 | .pcode | hsie.helper.weather_snapshot |
| 00633116 | 425 | .pcode | hsie.helper.weather_snapshot / hsie.oxygen_supply (activity) / hsie.realistic_repair / hsie.wo_range_inaccuracy / hsie.wp_range_inaccuracy / hsie.helper.range_round / hsie.war_news / hsie.radar_fix |
| 006332c3 | 117 | .pcode | hsie.radar_fix / hsie.oxygen_supply |
| 0063333d | 24 | .pcode | hsie.oxygen_supply |
| 0063335a | 200 | .pcode | hsie.oxygen_supply |
| 00633427 | 18 | .pcode | hsie.oxygen_supply |
| 0063343e | 18 | .pcode | hsie.oxygen_supply |
| 00633455 | 45 | .pcode | hsie.oxygen_supply |
| 00633487 | 104 | .pcode | hsie.oxygen_supply / hsie.external_torpedo_reload (command lockout) |
| 006334f3 | 151 | .pcode | hsie.external_torpedo_reload (command lockout) / hsie.hydrophone_fix |
| 0063358e | 416 | .pcode | hsie.hydrophone_fix / hsie.u_tanker |
| 00633733 | 23 | .pcode | hsie.u_tanker |
| 0063374f | 88 | .pcode | hsie.u_tanker / H.sie padding / unused |
| 00633a1a | 537 | .pcode | H.sie padding / unused / hsie.wolfpack |
| 00633c38 | 47 | .pcode | hsie.wolfpack |
| 00633c6b | 281 | .pcode | hsie.wolfpack |
| 00633d88 | 71 | .pcode | hsie.wolfpack / hsie.helper.marker_units |
| 00633dd4 | 200 | .pcode | hsie.helper.marker_units / hsie.wolfpack |
| 00633ea0 | 90 | .pcode | hsie.wolfpack |
| 00633efe | 76 | .pcode | hsie.wolfpack / hsie.wolfpack (report interval) / hsie.wolfpack (pending BdU answer) |
| 00633f4f | 72 | .pcode | hsie.wolfpack (pending BdU answer) / hsie.wolfpack (TDC course/speed) / hsie.helper.state_init (Stiebler-modified; 0x633fb1-0x633fcb dead) |
| 00633f9c | 16 | .pcode | hsie.helper.state_init (Stiebler-modified; 0x633fb1-0x633fcb dead) |
| 00633fb1 | 717 | .pcode | hsie.helper.state_init (Stiebler-modified; 0x633fb1-0x633fcb dead) / hsie.pistol_switch_all_tubes / hsie.torpedo_failure / padding / hsie.bdu_messages (+ stiebler.bdu_message_improvement rewrite) |
| 00634282 | 184 | .pcode | hsie.bdu_messages (+ stiebler.bdu_message_improvement rewrite) |
| 0063433e | 111 | .pcode | hsie.bdu_messages (+ stiebler.bdu_message_improvement rewrite) |
| 006343b1 | 22 | .pcode | hsie.bdu_messages (+ stiebler.bdu_message_improvement rewrite) |
| 006343cb | 28 | .pcode | hsie.bdu_messages (+ stiebler.bdu_message_improvement rewrite) |
| 00635000 | 29 | .pcode | hsie.helper.per_second_gate |
| 00635022 | 139 | .pcode | hsie.helper.per_second_gate / hsie.helper.dispatcher (+ Stiebler call 0x638df4 at 0x63504b) / hsie.diesel_damage |
| 006350b1 | 171 | .pcode | hsie.diesel_damage |
| 00635160 | 278 | .pcode | hsie.diesel_damage / hsie.hydrophone_fix (deaf condition) |
| 0063527b | 196 | .pcode | hsie.hydrophone_fix (deaf condition) / hsie.move_1wo_to_bridge |
| 00635344 | 47 | .pcode | hsie.move_1wo_to_bridge |
| 00635378 | 82 | .pcode | hsie.move_1wo_to_bridge / hsie.internal_torpedo_reload |
| 006353cf | 264 | .pcode | hsie.internal_torpedo_reload / hsie.external_torpedo_reload |
| 006354dc | 24 | .pcode | hsie.external_torpedo_reload |
| 006354f9 | 137 | .pcode | hsie.external_torpedo_reload |
| 00635587 | 5 | .pcode | hsie.external_torpedo_reload |
| 00635591 | 41 | .pcode | hsie.external_torpedo_reload |
| 006355bf | 33 | .pcode | hsie.external_torpedo_reload |
| 006355e5 | 43 | .pcode | hsie.crashdive_blues |
| 00635615 | 150 | .pcode | hsie.crashdive_blues / hsie.fog_warning / hsie.periscopes |
| 006356b0 | 96 | .pcode | hsie.periscopes |
| 00635717 | 14 | .pcode | hsie.periscopes |
| 0063572c | 67 | .pcode | hsie.snorkelling |
| 00635774 | 134 | .pcode | hsie.snorkelling / hsie.oxygen_supply (activity feed) / hsie.diesel_damage (helpers) |
| 006357fe | 70 | .pcode | hsie.diesel_damage (helpers) |
| 00637000 | 199 | .pcode | hsie.helper.report / hsie.helper.day_number / hsie.helper.in_rect / player_unit (wolfpack) |
| 006370cb | 326 | .pcode | hsie.helper.in_rect / player_unit (wolfpack) / hsie.helper.random / hsie.helper.chance (wolfpack) / dead code (old telegraph cap) / hsie.diesel_damage (pow helper) / hsie.helper.report / hsie.helper.random_chance (torpedo failure, diesel) |
| 00637215 | 110 | .pcode | hsie.helper.random_chance (torpedo failure, diesel) / hsie.helper.telegraph_cap (external reload, snorkel) |
| 0063c002 | 42 | .pconst | hsie ini Val1 (realistic_repair factor) / H.sie table by boat class (fog warning / radar fix / periscopes depth) / hsie.hydrophone_fix depth table / hsie.snorkelling telegraph caps |
| 0063c032 | 110 | .pconst | hsie.external_torpedo_reload speed cap / hsie.oxygen_supply tables / hsie.oxygen_supply sliders (selector; GWX 2.0 / 2.5) / hsie.torpedo_failure wind multipliers / hsie.torpedo_failure rates Val3-Val8 (exe defaults; ini overrides) / hsie.torpedo_failure constants (0.98, message switch 0) |
| 0063c0a4 | 72 | .pconst | hsie.diesel_damage Val9-Val16 / hsie.collision_damage Val17 (read by SH3Collisions.act) / hsie.periscopes Val18/19 / hsie.snorkelling Val20/21 / hsie.bad_weather Val22/23 + 1.9 (EnvSim.act) / hsie.internal_torpedo_reload Val24 (SH3Sim.act) / hsie.night_vision Val2 + sun band (EnvSim.act) |
| 0063c0f0 | 4 | .pconst | hsie.night_vision Val2 + sun band (EnvSim.act) |
| 0063c402 | 98 | .pconst | H.sie misc constants (u_tanker, move_1wo, fog, wolfpack, SH3Sim reload/sensor) |
| 0063c804 | 4 | .pconst | hsie.helper.marker_units coordinates (doubles 7e6, -1e7) |
| 0063c80c | 4 | .pconst | hsie.helper.marker_units coordinates (doubles 7e6, -1e7) |
| 0063ca00 | 2 | .pconst | hsie.bdu_messages tonnage step 20000 |
| 0063cc00 | 38 | .pconst | hsie.version_string (also hsie.act signature) / hsie.u_tanker dock-text prefixes |
| 0063cf00 | 22 | .pconst | H.sie option switches (22 flags) |

105 runs, 7895 bytes, unattributed 0 bytes.

## Layer 2a: Stiebler 4C (H.sie output -> Stiebler, incl. GWX option settings)

| va | len | region | feature |
|---|---|---|---|
| 0040162b | 7 | .text | stiebler.change_patrol_grid + stiebler.minimum_tc (keys) |
| 00403a84 | 6 | .text | stiebler.helper.mission_reset |
| 00441433 | 6 | .text | stiebler.null_grid_fix |
| 0047cf47 | 6 | .text | stiebler.weather_meter |
| 00491271 | 9 | .text | stiebler.surrender |
| 004920e4 | 6 | .text | stiebler.smoke_on_horizon |
| 004b5738 | 3 | .text | stiebler.null_grid_fix |
| 004b9536 | 5 | .text | stiebler.radar_on_turms |
| 004bf05a | 4 | .text | stiebler.cam_ship |
| 004bf4c0 | 5 | .text | stiebler.cam_ship |
| 004bfe45 | 6 | .text | stiebler.cam_ship |
| 004bfeea | 5 | .text | stiebler.cam_ship |
| 004cf5d3 | 5 | .text | stiebler.surrender |
| 004d03c6 | 6 | .text | stiebler.change_patrol_grid |
| 004d7611 | 5 | .text | stiebler.minimum_tc |
| 004e71ae | 7 | .text | stiebler.null_grid_fix |
| 004e7316 | 7 | .text | stiebler.null_grid_fix |
| 004fa31b | 6 | .text | stiebler.air_torpedo_fido |
| 004fa5e9 | 5 | .text | stiebler.air_torpedo_fido |
| 004fa6ae | 5 | .text | stiebler.air_torpedo_fido |
| 00507fd8 | 7 | .text | stiebler.shallow_water_asdic |
| 005126f1 | 6 | .text | stiebler.ship_speed (exe guard) |
| 0051272a | 6 | .text | stiebler.ship_speed (exe guard) |
| 00513a19 | 9 | .text | stiebler.reduce_ship_sighted |
| 00513ac2 | 9 | .text | stiebler.surrender (trigger) |
| 00513cea | 4 | .text | stiebler.surrender (trigger) |
| 0051d000 | 4 | .rdata IAT | IAT artefact (not a feature) |
| 0051d008 | 127 | .rdata IAT | IAT artefact (not a feature) |
| 0051d08c | 235 | .rdata IAT | IAT artefact (not a feature) |
| 0051d17c | 3 | .rdata IAT | IAT artefact (not a feature) |
| 0051d184 | 224 | .rdata IAT | IAT artefact (not a feature) |
| 0051d268 | 916 | .rdata IAT | IAT artefact (not a feature) |
| 0051d600 | 28 | .rdata IAT | IAT artefact (not a feature) |
| 0051d620 | 296 | .rdata IAT | IAT artefact (not a feature) |
| 0051d74d | 186 | .rdata IAT | IAT artefact (not a feature) |
| 0051d80c | 15 | .rdata IAT | IAT artefact (not a feature) |
| 0051d820 | 4 | .rdata IAT | IAT artefact (not a feature) |
| 0051d828 | 271 | .rdata IAT | IAT artefact (not a feature) |
| 0051d93c | 43 | .rdata IAT | IAT artefact (not a feature) |
| 0051d96c | 120 | .rdata IAT | IAT artefact (not a feature) |
| 0051d9e8 | 99 | .rdata IAT | IAT artefact (not a feature) |
| 0051da50 | 12 | .rdata IAT | IAT artefact (not a feature) |
| 0051da60 | 8 | .rdata IAT | IAT artefact (not a feature) |
| 0051da6c | 3 | .rdata IAT | IAT artefact (not a feature) |
| 00633fa1 | 1 | .pcode | hsie.helper.state_init (Stiebler-modified; 0x633fb1-0x633fcb dead) |
| 00633fa6 | 15 | .pcode | hsie.helper.state_init (Stiebler-modified; 0x633fb1-0x633fcb dead) |
| 0063419b | 1 | .pcode | hsie.bdu_messages (+ stiebler.bdu_message_improvement rewrite) |
| 006341ae | 1 | .pcode | hsie.bdu_messages (+ stiebler.bdu_message_improvement rewrite) |
| 006341b5 | 1 | .pcode | hsie.bdu_messages (+ stiebler.bdu_message_improvement rewrite) |
| 006341c6 | 1 | .pcode | hsie.bdu_messages (+ stiebler.bdu_message_improvement rewrite) |
| 006341d2 | 2 | .pcode | hsie.bdu_messages (+ stiebler.bdu_message_improvement rewrite) |
| 006341d8 | 541 | .pcode | hsie.bdu_messages (+ stiebler.bdu_message_improvement rewrite) |
| 006343f9 | 26 | .pcode | hsie.bdu_messages (+ stiebler.bdu_message_improvement rewrite) |
| 0063504b | 5 | .pcode | hsie.helper.dispatcher (+ Stiebler call 0x638df4 at 0x63504b) |
| 00638000 | 133 | .pcode | stiebler.cam_ship |
| 0063808a | 53 | .pcode | stiebler.cam_ship |
| 006380c4 | 6 | .pcode | stiebler.cam_ship |
| 00638100 | 167 | .pcode | stiebler.smoke_on_horizon |
| 006381ac | 250 | .pcode | stiebler.smoke_on_horizon / stiebler.helper.mission_reset |
| 006382ab | 40 | .pcode | stiebler.helper.mission_reset |
| 006382d8 | 26 | .pcode | stiebler.helper.mission_reset |
| 00638300 | 71 | .pcode | stiebler.surrender |
| 0063834c | 130 | .pcode | stiebler.surrender |
| 006383d2 | 402 | .pcode | stiebler.surrender |
| 00638569 | 10 | .pcode | stiebler.surrender |
| 00638577 | 38 | .pcode | stiebler.surrender |
| 006385a1 | 7 | .pcode | stiebler.surrender |
| 006385ac | 7 | .pcode | stiebler.surrender |
| 006385b7 | 348 | .pcode | stiebler.surrender / stiebler.surrender (trigger) |
| 00638750 | 199 | .pcode | stiebler.silent_running |
| 00638850 | 75 | .pcode | stiebler.shallow_water_asdic |
| 00638901 | 93 | .pcode | stiebler.reduce_ship_sighted |
| 006389c1 | 73 | .pcode | stiebler.minimum_tc (enforcement; 0x6389fd-0x638a0a dead) |
| 00638a31 | 64 | .pcode | stiebler.helper.game_hour_key |
| 00638a91 | 12 | .pcode | stiebler.change_patrol_grid (+ minimum_tc key 0x638abd-0x638af1) |
| 00638aa2 | 360 | .pcode | stiebler.change_patrol_grid (+ minimum_tc key 0x638abd-0x638af1) |
| 00638c0e | 135 | .pcode | stiebler.change_patrol_grid (+ minimum_tc key 0x638abd-0x638af1) |
| 00638c99 | 30 | .pcode | stiebler.change_patrol_grid (+ minimum_tc key 0x638abd-0x638af1) |
| 00638cbb | 35 | .pcode | stiebler.change_patrol_grid (+ minimum_tc key 0x638abd-0x638af1) |
| 00638ce2 | 34 | .pcode | stiebler.change_patrol_grid (+ minimum_tc key 0x638abd-0x638af1) |
| 00638d08 | 3 | .pcode | stiebler.change_patrol_grid (+ minimum_tc key 0x638abd-0x638af1) |
| 00638d0f | 135 | .pcode | stiebler.change_patrol_grid (+ minimum_tc key 0x638abd-0x638af1) / stiebler.change_patrol_grid (reply timer) / stiebler.helper.bdu_radio_message |
| 00638d9a | 97 | .pcode | stiebler.helper.bdu_radio_message / stiebler.change_patrol_grid (reply timer) / stiebler.helper.per_second_dispatch |
| 00638e00 | 19 | .pcode | stiebler.helper.per_second_dispatch |
| 00638f00 | 136 | .pcode | stiebler.null_grid_fix |
| 00638f8c | 267 | .pcode | stiebler.null_grid_fix / Stiebler block marker |
| 006390c0 | 126 | .pcode | stiebler.weather_meter |
| 00639150 | 56 | .pcode | stiebler.ship_speed (exe guard; 0x63916b-0x639183 dead) |
| 00639200 | 51 | .pcode | stiebler.air_torpedo_fido |
| 00639238 | 310 | .pcode | stiebler.air_torpedo_fido |
| 00639372 | 6 | .pcode | stiebler.air_torpedo_fido |
| 0063937c | 63 | .pcode | stiebler.air_torpedo_fido |
| 006393bf | 15 | .pcode | stiebler.air_torpedo_fido |
| 006393d5 | 11 | .pcode | stiebler.air_torpedo_fido |
| 00639400 | 64 | .pcode | stiebler.radar_on_turms |
| 00639444 | 18 | .pcode | stiebler.radar_on_turms |
| 0063945b | 13 | .pcode | stiebler.radar_on_turms |
| 0063c076 | 6 | .pconst | hsie.oxygen_supply sliders (selector; GWX 2.0 / 2.5) |
| 0063c084 | 15 | .pconst | hsie.torpedo_failure rates Val3-Val8 (exe defaults; ini overrides) |
| 0063c0da | 5 | .pconst | hsie.bad_weather Val22/23 + 1.9 (EnvSim.act) |
| 0063c0e6 | 6 | .pconst | hsie.internal_torpedo_reload Val24 (SH3Sim.act) / hsie.night_vision Val2 + sun band (EnvSim.act) |
| 0063cf00 | 1 | .pconst | H.sie option switches (22 flags) |
| 0063cf11 | 3 | .pconst | H.sie option switches (22 flags) |
| 0063d000 | 161 | .pconst | stiebler.smoke_on_horizon / stiebler.surrender / stiebler.silent_running |
| 0063d0a5 | 688 | .pconst | stiebler.silent_running / stiebler.shallow_water_asdic / stiebler.change_patrol_grid / stiebler.null_grid_fix |
| 0063d35b | 45 | .pconst | stiebler.weather_meter / stiebler.air_torpedo_fido / unreferenced "NULL" |
| 0063defb | 18 | .pconst | stiebler.minimum_tc value (slider 1 = 128) / unreferenced Stiebler slider 2 / Stiebler option switches (13 flags; 6, 7, 8 unread) |
| 0063e002 | 2 | .pdata | SH3Sim.act base pointer slot (hsie.helper.sh3sim_base; GWX value is a dump artefact) |
| 0063f00f | 2 | .pdata | Stiebler .pdata state (cc padding / "XXXX" / unreferenced placeholder text) |
| 0063f01a | 3 | .pdata | Stiebler .pdata state (cc padding / "XXXX" / unreferenced placeholder text) |
| 0063f02b | 4 | .pdata | Stiebler .pdata state (cc padding / "XXXX" / unreferenced placeholder text) |
| 0063f052 | 39 | .pdata | Stiebler .pdata state (cc padding / "XXXX" / unreferenced placeholder text) |
| 0063f08b | 4 | .pdata | Stiebler .pdata state ("NULL" = radar_on_turms pointer initial) |
| 0063ff01 | 3 | .pdata | Stiebler persistent state (cam_ship counter, unreferenced 05 cc cc, "Null") |
| 0063ff10 | 4 | .pdata | Stiebler persistent state (cam_ship counter, unreferenced 05 cc cc, "Null") |

115 runs, 8540 bytes, unattributed 0 bytes.

## Layer 2b: Tycho v3 selection applied in GWX

| va | len | region | feature |
|---|---|---|---|
| 004739e4 | 1 | .text | tycho.map_needless_element |
| 004a67b7 | 4 | .text | tycho.map_equator_color |
| 004a67e0 | 4 | .text | tycho.map_greenwich_color |
| 004a6a62 | 4 | .text | tycho.map_long_label_color |
| 004a6a70 | 1 | .text | tycho.map_long_label_pos |
| 004a6b9d | 6 | .text | tycho.map_lat_label_color + tycho.map_lat_label_setup |
| 004a6bb0 | 2 | .text | tycho.map_lat_label_pos |
| 004a8e76 | 1 | .text | tycho.map_render_limit_2048 |
| 004a8e7b | 1 | .text | tycho.map_render_limit_2048 |
| 004b1cf8 | 2 | .text | tycho.scope_reticle (left vertical line) |
| 004b1d89 | 2 | .text | tycho.scope_reticle (top horizontal line) |
| 004b1e68 | 1 | .text | tycho.scope_reticle (5/10-degree marks) |
| 004b1e71 | 2 | .text | tycho.scope_reticle (1-degree marks) |
| 00509004 | 1 | .text | tycho.map_render_limit_2048 |
| 00509009 | 1 | .text | tycho.map_render_limit_2048 |
| 0051daa6 | 1 | .rdata | tycho.mouse_sensitivity (GWX: 2x slower) |

16 runs, 34 bytes, unattributed 0 bytes.

## Layer 2c: GWX beyond the three patches

| va | len | region | feature |
|---|---|---|---|
| 00401a4e | 3 | .text | gwx.screenshot_folder |
| 004cf44a | 6 | .text | gwx.stopwatch_activation |
| 0050511c | 2 | .text | tycho.sea_foam_min_wind (GWX value 5.0) |
| 0051cf8a | 52 | .text slack | gwx.stopwatch_activation (.text slack cave 0x51cf8c-0x51cfc6) |
| 0051cfc3 | 4 | .text slack | gwx.stopwatch_activation (.text slack cave 0x51cf8c-0x51cfc6) |
| 0052677b | 3 | .rdata | gwx.loading_map_path_y |
| 00526784 | 3 | .rdata | gwx.loading_map_path_y |
| 0052678d | 3 | .rdata | gwx.loading_map_path_y |
| 0053a100 | 43 | .rdata slack | gwx.screenshot_folder (new string) |

9 runs, 119 bytes, unattributed 0 bytes.
