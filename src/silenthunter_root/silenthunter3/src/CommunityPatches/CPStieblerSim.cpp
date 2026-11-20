// CPStieblerSim.cpp -- Stiebler 4C sim / sensor features (work package WP8, docs/community-patches/PLAN.md
// section 2; docs/community-patches/WP8.md): stiebler.smoke_on_horizon, stiebler.reduce_ship_sighted,
// stiebler.cam_ship, stiebler.weather_meter, stiebler.radar_on_turms, stiebler.silent_running,
// stiebler.shallow_water_asdic (exe part), the ship-speed guard, stiebler.air_torpedo_fido.
//
// Credit: Stiebler (4C add-on; icons by SquareSteelBar).  Re-implemented from the documented logic
// (docs/community-patches/INVENTORY.md "Stiebler B", stiebler.air_torpedo_fido); no patch code is copied.
// The hook entry points are declared in CPHooks.h (hosts of other packages) and CPStieblerSim.h (WP8's own
// hosts); the pure parts are in CPStieblerSimCalc.cpp.  Every entry point tests its own option first, so
// with the option off it returns the vanilla value and changes nothing.
#ifdef CP_ENABLED
#include <windows.h>
#include <stddef.h>
#include "../Kernel/Kernel.h"               // Random32
#include "../Utils/Utils.h"                 // GetTimeCompr
#include "CommunityPatches.h"
#include "GwxCompat.h"
#include "CPHooks.h"
#include "CPHsieCore.h"
#include "CPStieblerSim.h"

// ---- game objects read here (views at the offsets the game's own headers give; see CPHsieCore.cpp) ----
class CGameSim;
extern CGameSim* g_pSim;                    // 0x554a88 (Mission/MisUnitsConfig.h)
class CGame;
extern CGame* g_pGame;                      // 0x5449b0 (SH3/Game.h)
struct sUnitContact;
extern sUnitContact* g_pContactList;        // 0x554694 (Mission/MisContacts.h)
extern sUnitContact* g_pOwnContact;         // 0x554698 (Mission/MisContacts.h)
int IsPeriscopeRaised();                    // 0x473850 (SH3/Pages/PeriscopeState.cpp): the sun is above the horizon

namespace
{
struct CpMissionView { char _pad[0x275c]; long m_nWeather275c; };   // CMission +0x275c fog 0..3 (SimData.h)
struct CpGameInfoView                       // CGameInfo (game/gameinfo.h)
{
    char _pad000[0x1fea5c];
    bool m_1fea5c;                          // +0x1fea5c silent running on (MenuCmd_decls.h m_silentRunning)
    char _pad1fea5d[0x281830 - 0x1fea5d];
    int  m_281830;                          // +0x281830 the player's damage controller
};
typedef char CpGameInfoViewA[offsetof(CpGameInfoView, m_281830) == 0x281830 ? 1 : -1];
struct CpSimView                            // CGameSim (game/scene.h)
{
    char _pad000[0xc4];
    char* m_loader;                         // +0xc4 CSceneLoader
    char _pad0c8[0x7e4 - 0xc8];
    CpMissionView* m_mission;               // +0x7e4
    char _pad7e8[0x82c - 0x7e8];
    SYSTEMTIME m_time;                      // +0x82c game time (16 bytes)
    CpGameInfoView* m_gameInfo;           // +0x83c
};
typedef char CpSimViewA[offsetof(CpSimView, m_gameInfo) == 0x83c ? 1 : -1];
struct CpGameView { char _pad[0xd8]; CpSimView* m_sim; };   // CGame +0xd8 (SH3/Game.h)
struct CpContact                            // sUnitContact (Mission/MisContacts.h)
{
    char _pad000[0x04];
    CpContact* next;                        // +0x04 (sAutoList)
    char _pad008[0x68 - 0x08];
    float speed;                            // +0x68 knots (SubCmd_decls.h)
    char _pad06c[0xfc - 0x6c];
    int  m_type;                            // +0xfc
    unsigned m_flags;                       // +0x100
    unsigned m_prevFlags;                   // +0x104
    int  m_side;                            // +0x108
    int  m_nSizeClass;                      // +0x10c
    bool m_bRemoved;                        // +0x110
    char _pad111[0x11c - 0x111];
    int  m_kind;                            // +0x11c EContactKind
};
typedef char CpContactA[offsetof(CpContact, m_kind) == 0x11c ? 1 : -1];
struct CpHullView { char _pad[0xb4]; float full; float remaining; };   // the player's hull hit points (+0xb4 / +0xb8)

inline CpSimView* Sim() { return (CpSimView*)g_pSim; }
inline CpContact* Own() { return (CpContact*)g_pOwnContact; }

// The player's hull, reached as the Fido cave does: sim +0xc4 (loader) +0x2240, +0x24, +0x4c.
CpHullView* PlayerHull()
{
    if (!g_pSim || !Sim()->m_loader)
        return 0;
    char* p = *(char**)(Sim()->m_loader + 0x2240);
    if (!p || !(p = *(char**)(p + 0x24)))
        return 0;
    return *(CpHullView**)(p + 0x4c);
}

// The ordered depth the silent-running cave creeps: [sim->m_gameInfo->m_281830] + 0x418.
float* OrderedDepth()
{
    if (!g_pSim || !Sim()->m_gameInfo || !Sim()->m_gameInfo->m_281830)
        return 0;
    return (float*)(Sim()->m_gameInfo->m_281830 + 0x418);
}

// stiebler.radar_on_turms with FixRadarOnTurmsPointer=0: the saved pointer still holds its image value
// (the bytes "NULL") until the first scene load or the first node-1 / node-2 query.
bool s_radarSavedIsImage = true;
} // namespace

namespace cp
{
namespace hooks
{

// ------------------------------------------------------------------ Stiebler 4C: stiebler.silent_running
// Per-second dispatcher entry (cave 0x638750): below 100 m in silent running a slow boat's ordered depth
// creeps deeper by TC * 0.0025 (speed <= 1.8) or TC * 0.001 (<= 3.3) per real second, up to 300 m; at the
// slowest band no shallower order than the crept value is kept.
void StieblerSilentRunning()
{
    float keep = 0.0f;
    if (g_cp.stiebler.silentRunningSink && g_pGame && ((CpGameView*)g_pGame)->m_sim
        && ((CpGameView*)g_pGame)->m_sim->m_gameInfo
        && *(unsigned char*)&((CpGameView*)g_pGame)->m_sim->m_gameInfo->m_1fea5c == 1
        && core::Depth() > 100.0f && g_pOwnContact) {
        float* ordered = OrderedDepth();
        if (ordered) {
            *ordered = stiebler::SilentRunningStepOf(*ordered, g_cps.stiebler.silentRunningDepth, Own()->speed,
                                                     GetTimeCompr((E_TimeCompr)0x12));
            keep = *ordered;
        }
    }
    g_cps.stiebler.silentRunningDepth = keep;
}

// Nothing of WP8 runs per frame: the patch's features run in the per-second dispatcher or at their hooks.
void StieblerSimSceneFrame(float)
{
}

// After SceneLoad zeroed g_cps.stiebler / CP_SHARED (GWX's LoadScene loop): the radar pointer's image value
// is gone from now on (WP3.md "Reset semantics").
void StieblerSimOnSceneLoad()
{
    s_radarSavedIsImage = false;
}

// CGame::ClearSlots (stiebler.helper.mission_reset, cave 0x6382a1; WP7 calls this): smoke timer and request,
// the CAM counter and one plane back for the CAM squadron.
void StieblerSimOnEnterGame()
{
    if (g_cp.stiebler.smokeOnHorizon) {
        g_cps.stiebler.smokeLastKey = 0;
        // TEMPORARY (GWX-DLL compatibility): the smoke speech request is read by GWX's SH3Sound.act; remove
        // when our own SH3Sound implements stiebler.smoke_on_horizon_speech; see docs/community-patches/PLAN.md
        CP_SHARED.smokeSpeechPending = 0;
    }
    if (g_cp.stiebler.camShip) {
        g_cps.stieblerKeep.camCounter = (unsigned char)g_cp.stiebler.camShipFreeStrikes;
        if (g_cps.stieblerKeep.camPlanes)
            *(unsigned char*)g_cps.stieblerKeep.camPlanes = 1;   // the patch writes the low byte only
    }
}

// ------------------------------------------------------------------ Stiebler 4C: stiebler.reduce_ship_sighted
// MisCmd::CheckClosestContacts (cave 0x638901): within ReduceShipSightedHours of the last real drop a new
// closest ship / sub / land / base contact no longer drops TC (mode 0x80: SetTimeCompr ignores it).
int ReduceShipSightedMode(int category)
{
    if (!g_cp.stiebler.reduceShipSighted)
        return 1;
    unsigned key = category != 3 ? core::GameHourKey() : g_cps.stiebler.hourKey;
    return stiebler::ReduceShipSightedModeOf(true, category, key, &g_cps.stiebler.shipSightedKey,
                                             g_cp.stiebler.reduceShipSightedHours);
}

// ------------------------------------------------------------------ Stiebler 4C: stiebler.ship_speed guard
// SubCmd::ExecuteCmd CMD_Set_speed / CMD_Set_throttle (cave 0x639150): set around the player's own engine
// order, so that GWX's SH3Sim does not reduce it for the wind.
void PlayerSpeedOrder(bool active)
{
    if (!g_cp.general.enabled)
        return;
    // TEMPORARY (GWX-DLL compatibility): the guard byte 0x63f082 is read by GWX's SH3Sim.act; remove when our
    // own SH3Sim implements stiebler.ship_speed_wind; see docs/community-patches/PLAN.md
    CP_SHARED.playerSpeedOrder = active ? 1 : 0;
}

// ------------------------------------------------------------------ Stiebler 4C: stiebler.smoke_on_horizon
// CRadioReports::AddContact, the first visual report (cave 0x638100): in daytime, without medium / heavy fog
// and at most once per SmokeOnHorizonIntervalHours, a "Ship spotted" report while an enemy convoy is among
// the contacts becomes "Smoke on horizon" and the requested TC drops to 1.
const char* SmokeOnHorizonFormat(const char* fmt, int stringId)
{
    if (!g_cp.stiebler.smokeOnHorizon || !g_pSim || !Sim()->m_mission)
        return fmt;
    // FixLanguageIndependentText: the report is recognised by its menu string id (810), not by the English text
    bool byId = g_cp.stiebler.fixLanguageIndependentText;
    if (byId ? stringId != 0x32a : !fmt || fmt[0] != 'S')
        return fmt;
    g_cps.stiebler.smokeFog = (unsigned short)Sim()->m_mission->m_nWeather275c;
    if ((signed char)g_cps.stiebler.smokeFog >= 2)
        return fmt;
    if (!IsPeriscopeRaised())
        return fmt;
    const SYSTEMTIME& t = Sim()->m_time;
    g_cps.stiebler.smokeNowKey = core::HourKeyOf(t.wYear, t.wMonth, t.wDay, t.wHour);   // the cave's inline copy
    if (!stiebler::SmokeIntervalOk(g_cps.stiebler.smokeNowKey, g_cps.stiebler.smokeLastKey,
                                   g_cp.stiebler.smokeOnHorizonIntervalHours))
        return fmt;
    g_cps.stiebler.smokeLastKey = 0;
    // ScanConvoy (0x638201).  TEMPORARY (GWX-DLL compatibility): the result byte 0x63f002 is also GWX's
    // SH3Sound.act speech request; remove when our own SH3Sound implements stiebler.smoke_on_horizon_speech;
    // see docs/community-patches/PLAN.md
    CP_SHARED.smokeSpeechPending = 0;
    g_cps.stiebler.smokeScanCount = 0xffff;
    int ownSide = g_pOwnContact ? Own()->m_side : 0;
    for (CpContact* c = (CpContact*)g_pContactList; c; c = c->next) {
        if (stiebler::SmokeConvoyContactOf(c->m_kind, c->m_bRemoved, c->m_type, c->m_side, c->m_nSizeClass, ownSide))
            CP_SHARED.smokeSpeechPending = 1;
        g_cps.stiebler.smokeScanCount++;
    }
    if (CP_SHARED.smokeSpeechPending != 1)
        return fmt;
    if (!byId && !stiebler::SmokeTextMatches(fmt))
        return fmt;
    core::TimeCompr()->compr = 1.0f;            // the requested TC (the limit is not touched)
    g_cps.stiebler.smokeLastKey = g_cps.stiebler.smokeNowKey;
    return stiebler::kSmokeFormat;
}

// ------------------------------------------------------------------ Stiebler 4C: stiebler.air_torpedo_fido
// CGameInfo::UpdateMonitoring, before CheckDamageReports (cave 0x639200): the kind of the damage report.
void FidoDamageReportKind(int kind)
{
    if (g_cp.stiebler.airTorpedoFido)
        g_cps.stiebler.fidoKind = kind;
}

// CGameInfo::CheckHullReports, the "Depth charges in the water!" report (cave 0x639214): from June 1943 an
// aircraft's attack becomes an air-dropped homing torpedo.
const char* FidoHullReportText(const char* text)
{
    if (!g_cp.stiebler.airTorpedoFido)
        return text;
    int kind = g_cps.stiebler.fidoKind;
    g_cps.stiebler.fidoKind = 0;
    if (!g_pSim || !stiebler::FidoArmedOf(kind, g_cps.stiebler.fidoActive == 1, Sim()->m_time.wYear,
                                          Sim()->m_time.wMonth))
        return text;
    g_cps.stiebler.fidoActive = 1;
    // TEMPORARY (GWX-DLL compatibility): GWX's SH3Sound.act reads and clears the speech request 0x63f08a;
    // remove when our own SH3Sound implements stiebler.fido_incoming_torpedo_speech; see
    // docs/community-patches/PLAN.md
    CP_SHARED.fidoSpeechPending = 1;
    core::TimeCompr()->compr = 1.0f;
    g_cps.stiebler.fidoStartMinute = (unsigned short)core::MinuteOfDay();
    return "Incoming Torpedo!!";
}

// CGameInfo::UpdateMonitoring, after CheckContactsInRange (cave 0x6392ba): while a torpedo is running, a
// 1/64 chance per check that it reaches the boat; it hits when (Random32() & 15) * speed (kn) >= 28 and then
// takes 75 % of the full hull hit points.  After 10 game minutes it has missed.
void FidoAfterContactsInRange()
{
    if (!g_cp.stiebler.airTorpedoFido || g_cps.stiebler.fidoActive != 1)
        return;
    // FixFidoMidnightWindow: the 10-minute window also works across midnight
    if (stiebler::FidoExpiredOf(core::MinuteOfDay(), g_cps.stiebler.fidoStartMinute,
                                g_cp.stiebler.fixFidoMidnightWindow)) {
        g_cps.stiebler.fidoActive = 0;
        CP_SHARED.fidoSpeechPending = 0;        // TEMPORARY (GWX-DLL compatibility), see above
        g_cps.stiebler.fidoStartMinute = 0;
        return;
    }
    Random32();                                 // the patch draws twice and uses the second number
    if (Random32() & 0x3f)
        return;
    g_cps.stiebler.fidoActive = 0;
    CP_SHARED.fidoSpeechPending = 0;            // TEMPORARY (GWX-DLL compatibility), see above
    g_cps.stiebler.fidoStartMinute = 0;
    Random32();
    unsigned r = Random32() & 0xf;
    if (!g_pOwnContact || !stiebler::FidoHitOf(r, Own()->speed))
        return;
    core::Report(0, 0x1383, 0.0f);              // 4995 "Torpedo has hit us! We have severe damage!!"
    CpHullView* hull = PlayerHull();
    if (hull)
        hull->remaining = stiebler::FidoHullAfterHitOf(hull->remaining, hull->full);
}

// ------------------------------------------------------------------ Stiebler 4C: stiebler.cam_ship
// CMisUnitsConfig::UpdateAirStrikes, strike size of a far target (cave 0x638000): the squadron whose aircraft
// range is the CAM marker (GWX: 232.55 km) is the CAM squadron.
void CamSquadron(float rangeKm)
{
    if (!g_cp.stiebler.camShip)
        return;
    g_cps.stiebler.camSquadronSeen = 0;
    g_cps.stiebler.camPlaneCreated = 0;
    if (rangeKm == g_cp.stiebler.camShipRangeMarkerKm)     // the patch compares the float's bits
        g_cps.stiebler.camSquadronSeen = 1;
}

// UpdateAirStrikes, before `if (planes >= sq->m_nPlanes)` (cave 0x63802c): remember the CAM squadron's count.
void CamClamp(int* planes)
{
    if (!g_cp.stiebler.camShip || g_cps.stiebler.camSquadronSeen != 1)
        return;
    g_cps.stiebler.camSquadronSeen = 0;
    g_cps.stieblerKeep.camPlanes = planes;      // SimData lives as long as the CGameSim (the whole process)
}

// CreateAirStrike, per plane (cave 0x638053): a plane named "CAM..." (e.g. CAMHurricane) was created.
void CamPlaneName(const char* name)
{
    if (g_cp.stiebler.camShip && name[0] == 'C' && name[1] == 'A' && name[2] == 'M')
        g_cps.stiebler.camPlaneCreated = 1;
}

// CreateAirStrike's shared epilogue (cave 0x638077): each CAM strike uses one of the free strikes; when none
// is left the squadron loses its plane (ClearSlots gives it back).
void CamStrikeEnd()
{
    if (!g_cp.stiebler.camShip || !g_cps.stieblerKeep.camPlanes || g_cps.stiebler.camPlaneCreated != 1)
        return;
    g_cps.stiebler.camPlaneCreated = 0;
    stiebler::CamStrikeStepOf(&g_cps.stieblerKeep.camCounter, g_cps.stieblerKeep.camPlanes,
                              g_cp.stiebler.camShipFreeStrikes);
}

// ------------------------------------------------------------------ Stiebler 4C: stiebler.radar_on_turms
// CMisUnitsConfig::GetUnitTexture, the player's configured equipment (cave 0x639400).
char* RadarOnTurms(const char* key, char* r)
{
    if (!g_cp.stiebler.radarOnTurms)
        return r;
    const char* saved = g_cps.stiebler.radarTurmsSaved;
    // FixRadarOnTurmsPointer=0: before the first scene load the patch's saved pointer is the bytes "NULL"
    // (0x4c4c554e, a wild pointer); a node-2 query then gets the equipment name "NULL" (none) instead.
    if (!g_cp.stiebler.fixRadarOnTurmsPointer && s_radarSavedIsImage && !saved)
        saved = "NULL";
    const char* before = saved;
    const char* out = stiebler::RadarTurmsOf(key, r, core::BoatClass(), &saved);
    if (saved != before)
        s_radarSavedIsImage = false;            // a node-1 store or a node-2 read replaced the image value
    g_cps.stiebler.radarTurmsSaved = s_radarSavedIsImage ? 0 : saved;   // (the image value stays implicit)
    return (char*)out;
}

// ------------------------------------------------------------------ Stiebler 4C: stiebler.weather_meter
// CPageLayout::Update47ce20 (cave 0x6390c0): the five marks show the visibility (H.sie's fog and wind copies,
// CP_SHARED.missionFog / windSpeed of hsie.helper.weather_snapshot) instead of the zoom.
float WeatherMeterZoom(float zoom)
{
    if (!g_cp.stiebler.weatherMeter)
        return zoom;
    // TEMPORARY (GWX-DLL compatibility): the fog and wind copies are in CP_SHARED because GWX's SH3Sim reads
    // them; remove when our own SH3Sim implements its features; see docs/community-patches/PLAN.md
    return stiebler::WeatherMeterZoomOf(core::Depth(), CP_SHARED.missionFog, CP_SHARED.windSpeed);
}

// ------------------------------------------------------------------ Stiebler 4C: stiebler.shallow_water_asdic
// CTerrainTiles::GetHeight (cave 0x638850): the asdic MinSurface for the depth of the last height sample.
void AsdicHeightSample(float h)
{
    if (!g_cp.stiebler.shallowWaterAsdic)
        return;
    int band;
    g_cps.stiebler.asdicLastHeight = h;
    float ms = stiebler::AsdicMinSurfaceOf(h, g_cp.stiebler.asdicDepthBands, g_cp.stiebler.asdicMinSurface, &band);
    g_cps.stiebler.asdicBand = (unsigned char)band;
    // TEMPORARY (GWX-DLL compatibility): GWX's SH3Sim.act copies 0x63f03b into new escorts' asdic; remove when
    // our own SH3Sim implements stiebler.shallow_water_asdic; see docs/community-patches/PLAN.md
    CP_SHARED.asdicMinSurface = ms;
}

} // namespace hooks
} // namespace cp
#endif
