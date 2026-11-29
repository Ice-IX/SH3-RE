// CPHsieSensors.h -- H.sie V16B1 sensors / weapons / dive features (work package WP5,
// docs/community-patches/PLAN.md section 2; docs/community-patches/WP5.md).  Compiled only into the
// community-patch build.
//
// Two parts:
//  1. The community-patch form of the hook macros of WP5's own host files (Mission/MisTDC.cpp,
//     Mission/MisUnits.cpp, Mission/CrewAI.cpp, Mission/CampaignRadioMessages.cpp,
//     sh3commands/SH3Commands.cpp, sh3commands/InOutCmd/SubCmd.cpp, sh3commands/InOutCmd/MisCmd.cpp,
//     Sensors/Sensors.cpp) and their entry points.  Each host includes this header only under
//     `#ifdef CP_ENABLED` and defines the vanilla form (exactly the vanilla tokens, or nothing) in its
//     `#else` branch: any #include takes one of cl's $L numbers and would change the byte-identical object
//     (WP3.md "The #include trap").  The hosted hooks of other packages (WP3's marker units, WP7's surrender
//     trigger, WP8's reduce-ship-sighted and ship-speed guard) are declared in CPHooks.h.
//     The dispatcher entries and the scene hooks WP5 fills in are declared in CPHooks.h as well.
//  2. The pure computations (CPHsieSensorsCalc.cpp; no game data, unit-tested in
//     src/tests/CommunityPatches/test_cp_hsie_sensors.cpp).
// Credit: H.sie (V16B1 hardcode fixes, with the people he credits).  Re-implemented from the documented
// logic (docs/community-patches/INVENTORY.md "H.sie A", "H.sie C", DLL "hsie.night_vision" /
// "hsie.periscope_vibration"); no patch code is copied.
#ifndef CPHSIESENSORS_H
#define CPHSIESENSORS_H

#ifdef CP_ENABLED
#include "CPHooks.h"

// ---------------------------------------------------------------- host macros (community-patch form)
// Mission/MisTDC.cpp CTDC::Observe (hsie.wp_range_inaccuracy): the observed range fed to the TDC
#define CP_TDC_OBS_RANGE(range)                 cp::hooks::TdcObservedRange(range)
// sh3commands/InOutCmd/MisCmd.cpp
//   ReportContact's short form (hsie.wo_range_inaccuracy): the printed range
#define CP_MISCMD_REPORT_RANGE(vanilla, hundreds, inKm) cp::hooks::WatchOfficerRange(hundreds, inKm)
//   ExecuteCmd, case CMD_Report_nearest_radio_contact (stiebler.surrender trigger, WP7)
#define CP_MISCMD_SURRENDER_ARM()               cp::hooks::SurrenderArm();
//   CheckClosestContacts (stiebler.reduce_ship_sighted, WP8): the mode of SetTimeCompr(mode, 1.0f)
#define CP_MISCMD_TC_MODE(category)             cp::hooks::ReduceShipSightedMode(category)
// Mission/CrewAI.cpp
//   CWeaponStations::Aim (hsie.radar_fix): the station's manned flag as Aim tests it; the off path's value
#define CP_CREWAI_MANNED(w)                     cp::hooks::RadarStationManned(&w->m_bManned)
#define CP_CREWAI_UNMAN(w)                      w->m_bManned = cp::hooks::RadarStationOff(w->m_bManned)
//   CSpeedTask::Update (hsie.hydrophone_fix): follow orders are cancelled while the hydrophone is deaf
#define CP_CREWAI_SPEEDTASK(order)              order = cp::hooks::HydrophoneFollowOrder(order);
// Mission/MisUnits.cpp
//   CGunTargeting::IsGunManned (hsie.hydrophone_fix): the station's sensor index
#define CP_MISUNITS_HYDRO_SENSOR(sensor)        cp::hooks::HydrophoneStation(sensor);
//   CMisUnitsConfig::UpdateUnits' unit loop (hsie.helper.marker_units, WP3)
#define CP_MISUNITS_MARKER(i, unit)             cp::hooks::MarkerUnitCandidate(i, unit, unit->m_dX, unit->m_dZ);
// Sensors/Sensors.cpp
//   CSensorsCtl::UpdateSensorStates (hsie.hydrophone_fix): the state a sensor starts from
#define CP_SENSORS_ACTIVE(i)                    cp::hooks::HydrophoneSensorActive(i)
//   CSensorsCtl::Action (hsie.night_vision): the fog far value of the visual sensors' fog term
#define CP_SENSORS_NIGHT_FOG(fogEnd)            cp::hooks::SensorNightFog(fogEnd)
// Mission/CampaignRadioMessages.cpp CRadioMessageList::Update (hsie.war_news): the TC stop after a message
#define CP_WARNEWS_TC_STOP()                    if (!cp::hooks::WarNewsKeepTC()) GetTimeComprManager()->SetTimeCompr(1, 1.0f)
// sh3commands/SH3Commands.cpp SH3Commands::Action (hsie.external_torpedo_reload): the handler list that
// executes queued command i (none while a dive command is locked out)
#define CP_RELOAD_LOCKOUT(list, cmds, i)        (cp::hooks::DiveCommandBlocked(cmds, i) ? 0 : list)
// sh3commands/SH3Commands.cpp SH3Commands::GetCommandID ([GWX] IniParserFix): the command name read from an ini value
// without its leading / trailing spaces and tabs ("Name=Rise_UZO\t;..." finds Rise_UZO); CommunityPatches.cpp
#define CP_INI_NAME_TRIM(buf)                   CommunityPatches::TrimIniName(buf);
namespace CommunityPatches { char* TrimIniName(char* s); }
// sh3commands/InOutCmd/SubCmd.cpp
//   AimGun (hsie.torpedo_failure): the torpedo's depth setting (float bits) at the launch
#define CP_SUBCMD_AIMGUN(depthBits, tube)       depthBits = cp::hooks::TorpedoLaunchDepth(depthBits, tube);
//   ExecuteCmd, case CMD_Set_torpedo_pistol (hsie.pistol_switch_all_tubes)
#define CP_SUBCMD_SET_PISTOL(tdc, v)            tdc->SetTorpedoFlag(cp::hooks::PistolAllSelectedTubes(tdc, v))
//   ExecuteCmd, CMD_Set_speed / CMD_Set_throttle (stiebler.ship_speed guard, WP8): around SetThrottle
#define CP_SUBCMD_SPEED_ORDER(call)             cp::hooks::PlayerSpeedOrderEnd((cp::hooks::PlayerSpeedOrder(true), call))

namespace cp
{
namespace hooks
{
// hsie.wp_range_inaccuracy: range = vanilla's observed range (m); returns the one to store
float TdcObservedRange(float range);
// hsie.wo_range_inaccuracy: hundreds = (int)(distance / 100 m); returns the value to print
float WatchOfficerRange(float hundreds, bool inKm);
// hsie.radar_fix: once per scene the station starts switched off; returns the (possibly cleared) flag
bool  RadarStationManned(bool* manned);
// hsie.radar_fix: the off path's m_bManned (vanilla false; kept while the boat is shallow)
bool  RadarStationOff(bool manned);
// hsie.hydrophone_fix
int   HydrophoneFollowOrder(int order);     // CSpeedTask's order (0 = cancelled)
void  HydrophoneStation(int sensor);        // the hydrophone station's sensor index (IsGunManned's m_nGun)
bool  HydrophoneSensorActive(int i);        // the initial m_bSensorActive[i] (vanilla true)
// hsie.night_vision: the visual sensors' fog far value (CGameSim +0x7ac)
float SensorNightFog(float fogEnd);
// hsie.war_news: true = no TC drop after a campaign radio message
bool  WarNewsKeepTC();
// hsie.external_torpedo_reload: cmds = the executing command queue, i = the command about to run
bool  DiveCommandBlocked(const int* cmds, int i);
// hsie.torpedo_failure: depthBits = the depth setting's float bits, tube = AimGun's index
int   TorpedoLaunchDepth(int depthBits, int tube);
// hsie.pistol_switch_all_tubes: sets the pistol of every selected tube's torpedo (tdc = the CTDC);
// returns v for vanilla's SetTorpedoFlag call that follows (the first selected tube again)
int   PistolAllSelectedTubes(void* tdc, int v);
// stiebler.ship_speed guard: the end of CP_SUBCMD_SPEED_ORDER (WP8's PlayerSpeedOrder(false))
inline int PlayerSpeedOrderEnd(int result) { PlayerSpeedOrder(false); return result; }
} // namespace hooks

// ---------------------------------------------------------------- pure computations (CPHsieSensorsCalc.cpp)
namespace hsie
{
// Boat-class tables of the patch (g_CampaignMode 0 II, 1 VII, 2 IX, 3 XXI; other values are clamped).
int   ClassIndexOf(int boatClass);
float PeriscopeDepthOf(int boatClass);      // .pconst 0x63c004 {12, 13, 13.6, 16} m (radar, fog, periscopes)
float HydrophoneDepthOf(int boatClass);     // .pconst 0x63c014 {7.7, 9, 9.5, 8.5} m

// hsie.wo_range_inaccuracy (MisCmd::ReportContact, cave 0x6331a2).  fixKm (FixWOKmRounding): a km value is
// rounded in metres and converted after; off: H.sie's rounding of the km number with the metre steps.
float WatchOfficerRangeOf(float hundreds, bool inKm, bool fixKm);
// hsie.radar_fix (CWeaponStations::Aim, cave 0x63326b): the off path clears the manned flag at or below
// the class depth (depth >= table); shallower it is kept.
bool  RadarClearMannedOf(float depth, int boatClass);
// hsie.hydrophone_fix, the per-second step (dispatcher 0x635212): count / deaf are g_cps.hsie.hydCount /
// hydDeaf.  Noisy = at or above the class depth, or the diesels in use (g_547080) and |tel| > 0.01.
void  HydrophoneStepOf(float depth, int boatClass, bool diesels, float tel, int* count, int* deaf);
// hsie.diesel_damage (dispatcher 0x635073)
struct DieselParams { float pdso, threshold, factor[3], exponent[3]; };
void   DieselCountOf(float e0, float e1, int* damaged, int* destroyed);   // 0 intact, 1 destroyed (bit compares)
double DieselProbabilityOf(float tel, int damaged, const DieselParams& p);   // per game second
double DieselPerRealSecondOf(double p, float tc);  // 1 - (1 - p)^tc (p as float), p when tc == 1
bool   DieselTieOf(float e0, float e1, int destroyed);   // the 50/50 roll is needed
int    DieselEngineOf(float e0, float e1, int destroyed, bool coin);   // 0 / 1: the engine that is hit
float  DieselDamageOf(float damage, float add);   // min(damage + add, 1)
// hsie.crashdive_blues (dispatcher 0x6355e5): Submarine +0x440 went from 1 to 0
bool  CrashDiveEndOf(unsigned char now, unsigned char prev);
// hsie.fog_warning (dispatcher 0x63561c): the message (4818 fog sighted, 4814 cleared) or 0
int   FogWarningOf(int fogNow, int fogPrev, float depth, int boatClass);
// TC cap of the fog warning: true and *capped = maxTC when tc is above it
bool  TCCapOf(float tc, float maxTC, float* capped);
// hsie.periscopes (dispatcher 0x635696): vibration from blurKn, both periscopes lowered from lowerKn, at
// periscope depth (depth + 4 >= table)
void  PeriscopesOf(float depth, int boatClass, float speedKn, float blurKn, float lowerKn, bool* vibration,
                   bool* lower);
// hsie.snorkelling (dispatcher 0x63572c): one second; true = cap the telegraph to SnorkelCapOf now
bool  SnorkelStepOf(bool diesels, float depth, unsigned* count, unsigned delaySeconds);
float SnorkelCapOf(float wind, float slowWind, float stopWind);   // 0.45 / 0.25 / 0.0
// hsie.torpedo_failure (SubCmd::AimGun, cave 0x63404a): the dud probability by the depth setting, the
// sea wind (m/s), the pistol (1 magnetic), the day number and the rates (pre-6/40, pre-6/42, later)
float DudProbabilityOf(float depth, float wind, int magnetic, int day, const float* impact, const float* magneticRates);
// hsie.internal_torpedo_reload (dispatcher 0x6353ad): the message of a state change (4827 paused, 4826
// resumed) or 0
int   InternalReloadMessageOf(int now, int prev);
// hsie.external_torpedo_reload, the per-second state machine (dispatcher 0x63541b).  state S (0 idle,
// 1 reloading, 2 dive alarm wait, 3 held by weather), event E (from SH3Sim: 1 in progress, 3 held),
// dive request D, wait W (game seconds), tc = the TC in effect.  rng is called once when the alarm starts.
struct ExtReloadOut { bool cap; int msg; float value; };
ExtReloadOut ExtReloadStepOf(int* state, int event, int* diveRequest, int* wait, float tc, unsigned (*rng)());
// hsie.external_torpedo_reload, the command lockout (SH3Commands::Action cave 0x633492): cmd = the command's
// id word; true = not executed.  *diveRequest is set for a crash dive while reloading, *report for the wait.
bool  DiveLockoutOf(int state, int cmd, int* diveRequest, bool* report);
// The wait message's value (minutes + 1, as H.sie prints it)
float DiveWaitMinutesOf(int wait);
// hsie.pistol_switch_all_tubes: the pistol of every selected tube (0..5) of the CTDC `tdc` (+0x2c tube
// system, +0x30 selection mask; tubes +0xac, 0x38 bytes each, torpedo +0x00 -> +0xe8 -> byte +0x24)
void  PistolAllSelectedTubesOf(void* tdc, int v);
} // namespace hsie
} // namespace cp
#endif

#endif
