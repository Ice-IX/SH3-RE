// CPHooks.h -- the hook entry points of the community patches (branch SH3-Community-Patches,
// docs/community-patches/PLAN.md section 2; owned by WP3).
//
// Include it only under `#ifdef CP_ENABLED`: processing an #include, even of a file that expands to
// nothing, takes one of cl's internal label numbers ($L) and changes the object (found in WP3: scene.cpp).
//
// Two parts:
//  1. The community-patch form of the CP_SCENE_* macros game/scene.cpp uses (WP3's hooks in CGameSim).
//     scene.cpp's `#else` branch defines the vanilla form (exactly the vanilla tokens, or nothing).
//  2. The cross-package entry points: a feature whose hook sits in another package's
//     file is called through one of these.  The host package inserts the call; the feature package owns
//     the definition, which WP3 created as a stub that keeps the vanilla behaviour (the stub TU named at
//     each group).  Arguments are plain types or void* (the host's own class views differ from TU to TU,
//     and a class key mismatch would change the mangled names).
//
// Rules for the callers: call the entry point unconditionally (each implementation tests its own g_cp
// option and returns the vanilla value when it is off); do not cache results.
#ifndef CPHOOKS_H
#define CPHOOKS_H

// ---------------------------------------------------------------------------------------------- scene.cpp
#ifdef CP_ENABLED
#define CP_SCENE_LOAD()                         cp::hooks::SceneLoad();
#define CP_SCENE_ACTION_BEGIN(dt)               cp::hooks::SceneActionBegin(dt);
#define CP_SCENE_ACTION_RETURN                  return cp::hooks::SceneActionEnd()
#define CP_SCENE_ACTION_END(gameDt)             cp::hooks::SceneFrame(gameDt); cp::hooks::SceneActionEnd();
#define CP_SCENE_ISINRANGE(vanilla, obj, career, range, rain, seaWind) \
    cp::hooks::SceneIsInRange(obj, career, range, rain, seaWind)
#define CP_SCENE_NIGHT_FOG(fogEnd, above)       (fogEnd * cp::hooks::SceneNightFogFactor(above))
#define CP_SCENE_POST_EFFECT(effect, strength, underwater) cp::hooks::ScenePostEffect(effect, strength, underwater);
#ifdef CP_GWX_COMPAT
// TEMPORARY (GWX-DLL compatibility): SH3Collisions.act recognises the collision path by the return address
// 0x4d741f of CGameSim::Action's `m_818->Action(dt)`; the call goes through the instruction build_cp.py
// keeps at 0x4d741c (KEPT_SITES).  Remove when our own SH3Collisions implements hsie.collision_damage; see
// docs/community-patches/PLAN.md.
#define CP_SCENE_COLMGR_ACTION(mgr, dt)         cp::gwx::SceneActionCall(mgr, dt)
#else
#define CP_SCENE_COLMGR_ACTION(mgr, dt)         mgr->Action(dt)
#endif

namespace cp
{
namespace hooks
{
// ================================================================ WP3 (CPHsieCore.cpp): called by scene.cpp
void  SceneLoad();                          // CGameSim::LoadScene entry: hsie.helper.state_init + OnSceneLoad hooks
void  SceneActionBegin(float dt);           // CGameSim::Action entry: hsie.helper.per_second_gate (-> dispatcher)
void  SceneActionEnd();                     // every exit of CGameSim::Action: stiebler.minimum_tc enforcement
void  SceneFrame(float gameSeconds);        // end of a full CGameSim::Action (game seconds simulated this frame)
bool  SceneIsInRange(const void* obj, bool career, float range, float rain, float seaWind);
                                            // CGameSim::IsInRange's result + hsie.helper.weather_snapshot
float SceneNightFogFactor(bool aboveWater); // DrawMuseum's fog far value factor (hsie.night_vision)
void  ScenePostEffect(int* effect, float* strength, bool underwater);   // hsie.periscope_vibration
// WP3, called by WP5 from Mission/MisUnits.cpp (hsie.helper.marker_units): CMisUnitsConfig::UpdateUnits'
// unit loop (index i, the CUnit*, its m_dX / m_dZ), or DistanceToPlayer when called from that loop.
void  MarkerUnitCandidate(int index, void* unit, double x, double z);

// ================================================================ the per-second dispatcher (called by WP3)
// hsie.helper.dispatcher order: Stiebler's routine, the telegraph sampler (WP3), then these.  Each runs
// about once per real second while g_pGuiDials and g_pOwnContact exist; each tests its own option.
void  StieblerSilentRunning();              // WP8, CPStieblerSim.cpp   stiebler.silent_running
void  StieblerPatrolGridReply();            // WP7, CPPatrolGrid.cpp    stiebler.change_patrol_grid reply timer
void  HsieDieselDamage();                   // WP5, CPHsieSensors.cpp   hsie.diesel_damage
void  HsieHydrophone();                     // WP5, CPHsieSensors.cpp   hsie.hydrophone_fix
void  HsieMove1WOToBridge();                // WP4, CPHsieCrew.cpp      hsie.move_1wo_to_bridge
void  HsieInternalReloadMessages();         // WP5, CPHsieReload.cpp    hsie.internal_torpedo_reload
void  HsieExternalReload();                 // WP5, CPHsieReload.cpp    hsie.external_torpedo_reload
void  HsieCrashDiveBlues();                 // WP5, CPHsieSensors.cpp   hsie.crashdive_blues
void  HsieFogWarning();                     // WP5, CPHsieSensors.cpp   hsie.fog_warning
void  HsiePeriscopes();                     // WP5, CPHsieSensors.cpp   hsie.periscopes
void  HsieSnorkelling();                    // WP5, CPHsieSensors.cpp   hsie.snorkelling
void  HsieOxygenFeed();                     // WP4, CPHsieCrew.cpp      hsie.oxygen_supply (activity feed, no switch in H.sie)

// ================================================================ other scene.cpp calls (WP3 calls them)
void  MinimumTCEnforce();                   // WP7, CPStieblerCmd.cpp   stiebler.minimum_tc (every Action exit, last)
void  StieblerCmdSceneFrame(float gameSeconds);  // WP7, CPStieblerCmd.cpp (e.g. the surrender 10-minute timer)
void  StieblerSimSceneFrame(float gameSeconds);  // WP8, CPStieblerSim.cpp
float NightFogFactor();                     // WP5, CPHsieSensors.cpp   hsie.night_vision: 1.0 = vanilla
bool  PeriscopeVibrationActive();           // WP5, CPHsieSensors.cpp   hsie.periscope_vibration: show it this frame

// Per-package resets, called by SceneLoad after g_cps.hsie / g_cps.stiebler and CP_SHARED were zeroed (the
// package's own TU state; what H.sie / GWX zeroed at LoadScene).
void  CrewOnSceneLoad();                    // WP4, CPHsieCrew.cpp
void  SensorsOnSceneLoad();                 // WP5, CPHsieSensors.cpp
void  RadioOnSceneLoad();                   // WP6, CPHsieRadio.cpp
void  StieblerCmdOnSceneLoad();             // WP7, CPStieblerCmd.cpp
void  StieblerSimOnSceneLoad();             // WP8, CPStieblerSim.cpp

// ================================================================ hooks in WP4's files
// SH3/Pages/CareerUtils.cpp UpdateCareerStatus, at strcpy(m_baseName, "NULL") (the patrol-start base
// differs from the current base): true = a grid was written into baseName (then skip the "NULL" copy).
bool  NullGridName(char* baseName);         // WP7, CPPatrolGrid.cpp    stiebler.null_grid_fix
// SH3/Pages/PageFinal.cpp: the final page's texts and crew counts (stiebler.surrender's final page).
// Returns the text to show for menu string stringId (560-563 title, 584 heading), or `text` (vanilla).
const char* SurrenderFinalText(int stringId, const char* text);   // WP7, CPStieblerCmd.cpp
// Before the crew line (string 513) is formatted: may change the end-crew counts.
void  SurrenderFinalCrew(int* healthy, int* wounded, int* dead);  // WP7, CPStieblerCmd.cpp

// ================================================================ hooks in WP5's files
// sh3commands/InOutCmd/MisCmd.cpp ExecuteCmd, case CMD_Report_nearest_radio_contact (the GWX "Abandon").
void  SurrenderArm();                       // WP7, CPStieblerCmd.cpp   stiebler.surrender (trigger)
// MisCmd::CheckClosestContacts: the mode of SetTimeCompr(mode, 1.0f) for a new closest contact of category
// `category` (0 ships, 1 subs, 2 land, 3 aircraft, 4 bases); vanilla 1, 0x80 = no TC drop.
int   ReduceShipSightedMode(int category);  // WP8, CPStieblerSim.cpp   stiebler.reduce_ship_sighted
// sh3commands/InOutCmd/SubCmd.cpp ExecuteCmd, around m_sub->SetThrottle in CMD_Set_speed / CMD_Set_throttle:
// true before the call, false after it.
void  PlayerSpeedOrder(bool active);        // WP8, CPStieblerSim.cpp   stiebler.ship_speed guard

// ================================================================ hooks in WP6's files
// Menu/RadioReports.cpp CRadioReports::AddContact: the format of the first visual report (menu string
// stringId = 0x32a "Ship spotted! Bearing %03d! %s range!"); returns the format to use, or fmt (vanilla).
const char* SmokeOnHorizonFormat(const char* fmt, int stringId);  // WP8, CPStieblerSim.cpp
// CRadioReports::SendPatrolReport, before strcat(text, line) of the torpedo line (string 0x104c): may
// replace `line` (a buffer of at least 64 chars) and start the abandon sequence.
void  SurrenderPatrolReport(char* line);    // WP7, CPStieblerCmd.cpp   stiebler.surrender

// ================================================================ hooks in WP7's files
// SH3/Game.cpp, where CGame::ClearSlots runs (stiebler.helper.mission_reset): WP7 resets its own part and
// calls this for WP8's (smoke timer, CAM counter).
void  StieblerSimOnEnterGame();             // WP8, CPStieblerSim.cpp
// game/gameinfo.cpp (stiebler.air_torpedo_fido)
const char* FidoHullReportText(const char* text);  // CheckHullReports, after text = SIMSTR(0x25b); returns the text
void  FidoDamageReportKind(int kind);       // UpdateMonitoring, before CheckDamageReports(kind, ...)
void  FidoAfterContactsInRange();           // UpdateMonitoring, after CheckContactsInRange
} // namespace hooks

namespace gwx
{
// TEMPORARY (GWX-DLL compatibility): m_818->Action(dt) through the call kept at 0x4d741c (build_cp.py
// KEPT_SITES), so that SH3Collisions.act sees the return address 0x4d741f.  Remove when our own
// SH3Collisions implements hsie.collision_damage; see docs/community-patches/PLAN.md.
void  SceneActionCall(void* mgr, float dt);
} // namespace gwx
} // namespace cp
#endif

#endif
