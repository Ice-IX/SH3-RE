// CPWolfpack.cpp -- H.sie V16B1 wolfpack features (work package WP6, docs/community-patches/PLAN.md
// section 2): hsie.wolfpack and hsie.wolfpack_less_reports, the hooks Menu/RadioReports.cpp calls in
// CRadioReports::Update / SendContactReport and the game data they read.  The state machine is
// cp::wolfpack::StepOf (CPWolfpackCalc.cpp).  The marker units (the parked pack boats) are collected by WP3
// (cp::hooks::MarkerUnitCandidate, g_cps.hsie.markers).
//
// Credits: H.sie (V16B1 "Wolfpack Mod" and "Wolfpk less contact reports"; the wolfpack idea credited to
// LGN1).  Re-implemented from the documented logic (docs/community-patches/INVENTORY.md "H.sie B"); no
// patch code is copied.  The SH3Sim half (hsie.wolfpack_sensor) is in GWX's SH3Sim.act (PLAN.md section 3).
#ifdef CP_ENABLED
#include <windows.h>
#include "../Kernel/Kernel.h"               // Random32
#include "../Menu/Gui/GuiDials.h"
#include "CommunityPatches.h"
#include "GwxCompat.h"
#include "CPHooks.h"
#include "CPHsieCore.h"
#include "CPHsieRadio.h"

class CGameSim;
extern CGameSim* g_pSim;                    // 0x554a88 (Mission/MisUnitsConfig.h)
int IsPeriscopeRaised();                    // 0x473850 (SH3/Pages/PeriscopeState.cpp): the sun object's height >= 0

namespace
{
// CUnit / CEarthCoords (SimData/SimData.h): m_dX +0x08, m_dZ +0x10.
struct CpUnitPosView { char _pad[8]; double m_dX; double m_dZ; };
// CGameSim (game/scene.h) +0x7ec CMisUnitsConfig, whose +0x88 is m_pPlayerUnit (Mission/MisUnitsConfig.h).
struct CpUnitsView { char _pad[0x88]; CpUnitPosView* m_pPlayerUnit; };
struct CpWolfSimView { char _pad[0x7ec]; CpUnitsView* m_units; };

// CGameSim +0x7e4 CMission, whose +0x27ac is TVector<CUnit*> m_units (SimData/SimData.h; TVector: m_grow, m_data,
// m_size, m_capacity).
struct CpUnitListView { long m_grow; void** m_data; long m_size; long m_capacity; };
struct CpMissionUnitsView { char _pad[0x27ac]; CpUnitListView m_units; };
struct CpMissionSimView { char _pad[0x7e4]; CpMissionUnitsView* m_mission; };

// KRN-60: a marker is a raw CUnit* kept from the first unit pass of the scene; the unit may have been removed
// from the mission since.  Only a unit still in the mission's unit list is moved (always the case in H.sie's
// design, so the outcome is unchanged; H.sie wrote through the stale pointer).
bool IsMissionUnit(void* u)
{
    CpMissionSimView* sim = (CpMissionSimView*)g_pSim;
    if (!u || !sim || !sim->m_mission)
        return false;
    CpUnitListView* l = &sim->m_mission->m_units;
    for (long i = 0; i < l->m_size; i++)
        if (l->m_data[i] == u)
            return true;
    return false;
}

const double kParkX = -10000000.0;          // the pack units' parking position (Campaign_SCR.mis Wolf1..12)
const double kParkZ = 7000000.0;
const float  kPackDistance = 25000.0f;      // metres ahead of the player
const float  kMaxConvoySpeed = 13.0f;       // knots

unsigned RawRandom(void*) { return Random32(); }
unsigned BelowRandom(void*, int n) { return cp::core::Random(n); }

// TDC dials (CGuiDials m_values): 24 = the course the player entered for the target, 28 = its speed.
float TdcCourse() { return g_pGuiDials ? g_pGuiDials->m_values[24] : 0.0f; }
float TdcSpeed()  { return g_pGuiDials ? g_pGuiDials->m_values[28] : 0.0f; }

// H.sie V16B1: PlaceOne (0x633cef): the most recently registered pack unit, if still parked, is moved
// kPackDistance metres from the player along the bearing.  Heading and speed are left as they are.
int PlaceOne(float bearing, CpUnitPosView* player)
{
    if (g_cps.hsie.markerPhase < 2 || g_cps.hsie.markerCount <= 0)
        return 0;
    CpUnitPosView* u = (CpUnitPosView*)g_cps.hsie.markers[g_cps.hsie.markerCount - 1];
    if (!u || !IsMissionUnit(u) || u->m_dX != kParkX || u->m_dZ != kParkZ)
        return 0;
    cp::wolfpack::PlaceOneOf(bearing, kPackDistance, player->m_dX, player->m_dZ, &u->m_dX, &u->m_dZ);
    --g_cps.hsie.markerCount;
    return 1;
}

// H.sie V16B1: PlacePack (0x633c4b)
int PlacePack(void* ctx)
{
    CpUnitPosView* player = (CpUnitPosView*)ctx;
    if (!player)
        return 0;
    float b[4];
    cp::wolfpack::PackBearingsOf(TdcCourse(), b);
    int n = 0;
    for (int i = 0; i < 4; i++)
        n += PlaceOne(b[i], player);
    return n;
}
}

namespace cp
{
namespace hooks
{

// H.sie V16B1: the pending BdU answer to a contact report (hook 0x491b0a).  In H.sie it is not gated by
// the switch; here it runs with WolfpackMod (off = vanilla).
int WolfpackContactReply(int id)
{
    if (!g_cp.hsie.wolfpackMod)
        return id;
    HsieSaved* s = core::Saved();
    if (!s->bduPendingReply)
        return id;
    int pending = s->bduPendingReply;
    s->bduPendingReply = 0;
    // a menu file without H.sie's strings: GetString(pending) would be 0 (ShowRadioMessage dereferences it)
    return radio::MenuStringExists(pending) ? pending : id;
}

// H.sie V16B1: the report interval (hook 0x492a8d): hourly (55 min) instead of every 12 h; the gap is
// remembered for the abort chance.
bool WolfpackReportTooSoon(long minutes)
{
    if (!g_cp.hsie.wolfpackMod)
        return minutes < 720;
    g_cps.hsie.wolfpackReportGap = (int)minutes;
    return minutes < 55;
}

// H.sie V16B1: the contact filter (0x492b3c / 0x492b4a): every known enemy ship is reported, not only those
// seen in the last 5 minutes.  Unconditional in the patch; tied to WolfpackMod here.
bool WolfpackKeepAllContacts()
{
    return g_cp.hsie.wolfpackMod;
}

// H.sie V16B1: WolfpackStep (hook 0x492b7e), before the report text of a non-empty report.
void WolfpackStep(void* sim)
{
    if (!g_cp.hsie.wolfpackMod)
        return;
    CpWolfSimView* s = (CpWolfSimView*)sim;
    CpUnitPosView* player = s && s->m_units ? s->m_units->m_pPlayerUnit : 0;
    wolfpack::StepInput in;
    in.launchNow = g_cps.hsie.wolfpackLaunchNow != 0;
    in.convoySpeed = TdcSpeed();
    in.maxConvoySpeed = kMaxConvoySpeed;
    in.day = core::DayNumber();
    in.gap = g_cps.hsie.wolfpackReportGap;
    // TEMPORARY (GWX-DLL compatibility): the wind and fog are read from CP_SHARED, where WP3's weather snapshot
    // keeps them for GWX's SH3Sim; remove when our own SH3Sim implements hsie.wolfpack_sensor; see
    // docs/community-patches/PLAN.md
    in.wind = CP_SHARED.windSpeed;
    in.fog = CP_SHARED.missionFog;
    in.sunUp = IsPeriscopeRaised() != 0;
    in.packUnits = g_cps.hsie.markerCount;
    in.playerX = player ? core::RoundNearestEven(player->m_dX) : 0;
    in.playerZ = player ? core::RoundNearestEven(player->m_dZ) : 0;
    in.lessReports = g_cp.hsie.wolfpackLessReports;
    in.fixForcedLaunch = g_cp.hsie.fixWolfpackForcedLaunch;
    in.fixFirstReportAbort = g_cp.hsie.fixWolfpackFirstReportAbort;
    in.placePack = PlacePack;
    in.placeCtx = player;
    RadioRng rng = { RawRandom, BelowRandom, 0 };
    HsieSaved* saved = core::Saved();
    saved->bduPendingReply = wolfpack::StepOf(&saved->wolfpackEpisode, &saved->wolfpackLastEpisodeDay, in, rng);
}

// H.sie V16B1: the convoy line's speed / course from the TDC dials (hook 0x492cf4; rounded as fistp does).
int WolfpackConvoySpeed(int speed)
{
    return g_cp.hsie.wolfpackMod && g_pGuiDials ? core::RoundNearestEven(TdcSpeed()) : speed;
}

int WolfpackConvoyCourse(int course)
{
    return g_cp.hsie.wolfpackMod && g_pGuiDials ? core::RoundNearestEven(TdcCourse()) : course;
}

} // namespace hooks
} // namespace cp
#endif
