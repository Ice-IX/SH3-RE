// CPHsieCore.cpp -- H.sie V16B1 infrastructure in the scene (work package WP3, docs/community-patches/PLAN.md):
// the weather snapshot of CGameSim::IsInRange, the state reset at CGameSim::LoadScene, the once-per-second
// gate and dispatcher of CGameSim::Action (with Stiebler 4C's routine on it), the minimum-TC call at the end
// of Action, the night-vision render fog and periscope-vibration post effect of the scene, the marker-unit
// collection, the shared game accessors (CPHsieCore.h) and the state g_cps (CommunityPatchState.h).
//
// Credits: H.sie (V16B1 hardcode fixes, with LGN1, Stiebler, Makman94, Rubini and the others he credits)
// and Stiebler (4C add-on).  Re-implemented from the documented logic (docs/community-patches/INVENTORY.md
// "H.sie A" helpers, "H.sie C", "Stiebler A/B" helpers); no patch code is copied.
#ifdef CP_ENABLED
#include <windows.h>
#include <string.h>
#include <stddef.h>
#include "../Kernel/Kernel.h"               // Random32
#include "../Utils/Utils.h"                 // GetTimeComprManager
#include "../Menu/Gui/GuiDials.h"
#include "CommunityPatches.h"
#include "GwxCompat.h"
#include "CPHooks.h"
#include "CPHsieCore.h"

// ---- game objects the helpers read (their declarations as in the game's own headers) ----
// (game/scene.h and SimData/SimData.h need the game library's include path, which the CommunityPatches
// project does not have; the members used here are views at the offsets those headers assert.)
class CGameSim;
extern CGameSim* g_pSim;                    // 0x554a88 (Mission/MisUnitsConfig.h)
namespace
{
struct CpMissionView { char _pad[0x275c]; long m_nWeather275c; };   // CMission +0x275c fog (SimData.h)
struct CpSimView                            // CGameSim (game/scene.h)
{
    char _pad000[0x7e4];
    CpMissionView* m_mission;               // +0x7e4
    char _pad7e8[0x82c - 0x7e8];
    SYSTEMTIME m_time;                      // +0x82c game time
};
typedef char CpSimViewTime[offsetof(CpSimView, m_time) == 0x82c ? 1 : -1];
inline CpSimView* Sim() { return (CpSimView*)g_pSim; }
}
struct sUnitContact;
extern sUnitContact* g_pOwnContact;         // 0x554698 (Mission/MisContacts.h)
struct SCrewRec;
extern SCrewRec g_crew[];                   // 0x5f6238 (SH3/GameShared.h; 0xe4 bytes each)
extern int g_CampaignMode;                  // 0x5f603c (game/gameinfo_decls.h)
float RandomFloat(float lo, float hi);      // 0x417ee0 (SH3/Pages/PageBarracks.cpp)
class OrdersQueue                           // sh3commands/InOutCmd/AI_SM_Actions.h (only the member used here)
{
public:
    static void Report(int station, int msg, int type, float value);   // 0x516b20
};
class CMenuStrings { public: virtual char* GetString(int i); };   // menubase/menuruntime.h
extern CMenuStrings g_MenuStrings;          // 0x566058 (menubase.cpp)

namespace
{
// The player boat as sh3commands/InOutCmd/SubCmd_decls.h declares it (Submarine; slot 41 SetThrottle,
// +0x320 the telegraph), reduced to the members used here.
struct CpSubTelegraph { float m_fSpeed; };  // SubTelegraph +0x00
#define CP_VSLOT(n) virtual void _vslot##n()
class CpSubmarine
{
public:
    CP_VSLOT(0); CP_VSLOT(1); CP_VSLOT(2); CP_VSLOT(3); CP_VSLOT(4); CP_VSLOT(5); CP_VSLOT(6); CP_VSLOT(7);
    CP_VSLOT(8); CP_VSLOT(9); CP_VSLOT(10); CP_VSLOT(11); CP_VSLOT(12); CP_VSLOT(13); CP_VSLOT(14);
    CP_VSLOT(15); CP_VSLOT(16); CP_VSLOT(17); CP_VSLOT(18); CP_VSLOT(19); CP_VSLOT(20); CP_VSLOT(21);
    CP_VSLOT(22); CP_VSLOT(23); CP_VSLOT(24); CP_VSLOT(25); CP_VSLOT(26); CP_VSLOT(27); CP_VSLOT(28);
    CP_VSLOT(29); CP_VSLOT(30); CP_VSLOT(31); CP_VSLOT(32); CP_VSLOT(33); CP_VSLOT(34); CP_VSLOT(35);
    CP_VSLOT(36); CP_VSLOT(37); CP_VSLOT(38); CP_VSLOT(39); CP_VSLOT(40);
    virtual int SetThrottle(float speed, int b);        // slot 41 (vtable +0xa4)
    char _pad_004[0x320 - 0x004];
    CpSubTelegraph* m_telegraph;            // +0x320
};
#undef CP_VSLOT
typedef char CpSubmarineTelegraph[offsetof(CpSubmarine, m_telegraph) == 0x320 ? 1 : -1];
}

// The state (POD, zero-initialised: no dynamic initializer).
CommunityPatchState g_cps;

namespace cp
{
namespace core
{

int DayNumber()
{
    return g_pSim ? DayNumberOf(Sim()->m_time.wYear, Sim()->m_time.wMonth, Sim()->m_time.wDay) : 0;
}

// H.sie V16B1: hsie.helper.random (Kernel Random32, rotated by the game clock's milliseconds)
unsigned Random(int n)
{
    unsigned r = Random32();
    return RandomOf(r, g_pSim ? Sim()->m_time.wMilliseconds : 0, n);
}

// H.sie V16B1: Chance (0x637133, signed compare)
bool Chance(int percent)
{
    return (int)Random(100) < percent;
}

// H.sie V16B1: RandomChance (0x6371fd)
bool RandomChance(float p)
{
    if (p == 0.0f)
        return false;
    return ::RandomFloat(0.0f, 1.0f) <= p;
}

float RandomFloat(float lo, float hi)
{
    return ::RandomFloat(lo, hi);
}

// Stiebler 4C: stiebler.helper.game_hour_key (writes the shared copy 0x63f040 as the patch does)
unsigned GameHourKey()
{
    if (!g_pSim)
        return g_cps.stiebler.hourKey;
    const SYSTEMTIME& t = Sim()->m_time;
    g_cps.stiebler.hourKey = HourKeyOf(t.wYear, t.wMonth, t.wDay, t.wHour);
    return g_cps.stiebler.hourKey;
}

unsigned MinuteOfDay()
{
    return g_pSim ? MinuteOfDayOf(Sim()->m_time.wHour, Sim()->m_time.wMinute) : 0;
}

// H.sie V16B1: hsie.helper.report (0x637000 / 0x6371d4)
// The patches' messages (48xx) are GWX menu strings: a menu file without the id (GetString 0 past its last
// string) would make OrdersQueue::Report's sprintf take a NULL format, so such a report is dropped.
void Report(int station, int msgId, float value)
{
    if (!g_MenuStrings.GetString(msgId))
        return;
    OrdersQueue::Report(station, msgId, -1, value);
}

void* PlayerSub()
{
    return g_pGuiDials ? (void*)g_pGuiDials->m_4 : 0;
}

float Telegraph()
{
    CpSubmarine* s = (CpSubmarine*)PlayerSub();
    return s && s->m_telegraph ? s->m_telegraph->m_fSpeed : 0.0f;
}

// H.sie V16B1: hsie.helper.telegraph_cap (0x637231).  The patch takes the boat from the second command
// handler (SubCmd::m_sub); that is the same object as g_pGuiDials->m_4 (INVENTORY "H.sie C" conventions).
void CapTelegraph(float limit)
{
    CpSubmarine* s = (CpSubmarine*)PlayerSub();
    float v;
    if (s && s->m_telegraph && TelegraphCapOf(s->m_telegraph->m_fSpeed, limit, &v))
        s->SetThrottle(v, -1);
}

float Depth()
{
    return g_pGuiDials ? g_pGuiDials->m_values[0] : 0.0f;
}

int BoatClass()
{
    return g_CampaignMode;
}

HsieSaved* Saved()
{
    return (HsieSaved*)((char*)g_crew + 1 * sizeof(HsieSaved));
}

TimeComprState* TimeCompr()
{
    return (TimeComprState*)((char*)GetTimeComprManager() + 4);
}

} // namespace core

namespace hooks
{

// H.sie V16B1: hsie.helper.state_init (CGameSim::LoadScene cave 0x633f91, GWX/Stiebler 4C form): every
// per-scene state is zeroed when a 3D scene is loaded; Stiebler's persistent words (0x63ff00..) and the
// SH3Sim base (0x63e000..0x63e0ff) are kept.
void SceneLoad()
{
    // TEMPORARY (GWX-DLL compatibility): the live state shared with GWX's plugins (CP_SHARED) is part of the
    // zeroed range 0x63e100-0x63feff; remove when our own DLLs implement the DLL-side features; see
    // docs/community-patches/PLAN.md
    core::ResetSceneState(&g_cps, &CP_SHARED);
    CrewOnSceneLoad();
    SensorsOnSceneLoad();
    RadioOnSceneLoad();
    StieblerCmdOnSceneLoad();
    StieblerSimOnSceneLoad();
}

// The once-per-second dispatcher (hsie.helper.dispatcher 0x635049, in H.sie's order).
static void PerSecond()
{
    // Stiebler 4C: stiebler.helper.per_second_dispatch (0x638df4; g_pGuiDials exists here)
    StieblerSilentRunning();
    StieblerPatrolGridReply();
    // H.sie V16B1: the telegraph sampler (no switch; used by the diesel and hydrophone fixes)
    g_cps.hsie.prevTel = g_cps.hsie.curTel;
    g_cps.hsie.curTel = core::Telegraph();
    HsieDieselDamage();
    HsieHydrophone();
    HsieMove1WOToBridge();
    HsieInternalReloadMessages();
    HsieExternalReload();
    HsieCrashDiveBlues();
    HsieFogWarning();
    HsiePeriscopes();
    HsieSnorkelling();
    HsieOxygenFeed();
}

// H.sie V16B1: hsie.helper.per_second_gate (CGameSim::Action entry, cave 0x635000).  It runs before
// vanilla's early return, i.e. also while the game is paused, on the real frame time.  The patch adds the
// caller's frame dt from the stack ([esp+8]); in the normal call path that is Action's own argument.
void SceneActionBegin(float dt)
{
    if (!g_cp.general.enabled)
        return;
    if (core::PerSecondStep(&g_cps.hsie.perSecondAcc, dt) && g_pGuiDials && g_pOwnContact)
        PerSecond();
}

// Stiebler 4C: stiebler.minimum_tc enforcement (cave 0x6389c1 at Action's `ret 4`, which both the early
// return and the normal path reach).
void SceneActionEnd()
{
    if (!g_cp.general.enabled)
        return;
    MinimumTCEnforce();
}

void SceneFrame(float gameSeconds)
{
    if (!g_cp.general.enabled)
        return;
    StieblerCmdSceneFrame(gameSeconds);
    StieblerSimSceneFrame(gameSeconds);
}

// H.sie V16B1: hsie.helper.weather_snapshot (CGameSim::IsInRange rewritten, cave 0x63303e).  The result is
// vanilla's; the visual (non-career) call also records the weather for the other features.
bool SceneIsInRange(const void* obj, bool career, float range, float rain, float seaWind)
{
    const float* o = (const float*)obj;
    if (!g_cp.general.enabled)
        return range > o[0xb0 / 4] || rain > o[0xb4 / 4];
    // the patch reads the fog through g_pSim, not `this`
    int fog = !career && g_pSim && Sim()->m_mission ? (int)Sim()->m_mission->m_nWeather275c : 0;
    core::WeatherSnapshot s;
    bool r = core::InRangeOf(career, range, rain, seaWind, o[0xb0 / 4], o[0xb4 / 4], fog, &s);
    if (s.weather)
    {
        // TEMPORARY (GWX-DLL compatibility): the wind (int) and fog go through CP_SHARED because GWX's SH3Sim
        // reads them; remove when our own SH3Sim implements its features; see docs/community-patches/PLAN.md
        CP_SHARED.missionFog = s.fog;
        CP_SHARED.windSpeed = s.windInt;
        g_cps.hsie.precipitation = s.rain;
        g_cps.hsie.precipitationX2 = s.rainX2;
        g_cps.hsie.windSpeed = s.wind;
    }
    // TEMPORARY (GWX-DLL compatibility): GWX's SH3Sim reads the two flags (reload blocked by the weather);
    // remove when our own SH3Sim implements the reload halves; see docs/community-patches/PLAN.md
    CP_SHARED.extReloadWeatherBlocked = s.badWeather;
    CP_SHARED.intReloadWeatherBlocked = s.badWeatherWind;
    return r;
}

// H.sie V16B1: hsie.night_vision in the scene's fog setup (DrawMuseum): the fog far value above the water
// (CGameSim +0x7ac, which H.sie's EnvSim part scaled) times WP5's night factor.
float SceneNightFogFactor(bool aboveWater)
{
    if (!g_cp.general.enabled || !aboveWater)
        return 1.0f;
    return NightFogFactor();
}

// H.sie V16B1: hsie.periscope_vibration, the exe form of CameraBehavior.act's part: while the vibration is
// on (WP5 decides: CP_SHARED.periscopeVibration and the view) and the camera is above the water, the drops
// post effect (type 1) is drawn at full strength, as the DLL restarts it every frame.
void ScenePostEffect(int* effect, float* strength, bool underwater)
{
    if (!g_cp.general.enabled || underwater || !PeriscopeVibrationActive())
        return;
    *effect = 1;
    *strength = 1.0f;
}

// H.sie V16B1: hsie.helper.marker_units (DistanceToPlayer cave 0x633d9a).  The only consumer is the wolfpack
// mod, so the collection runs with it.
void MarkerUnitCandidate(int index, void* unit, double x, double z)
{
    if (!g_cp.hsie.wolfpackMod)
        return;
    core::MarkerStep(&g_cps.hsie.markerPhase, &g_cps.hsie.markerCount, g_cps.hsie.markers, index, unit, x, z,
                     g_cp.hsie.fixWolfpackDuplicateMarkers);
}

} // namespace hooks

#ifdef CP_GWX_COMPAT
// TEMPORARY (GWX-DLL compatibility): the instruction build_cp.py keeps at 0x4d741c in CGameSim::Action's
// filler (`call [eax+0x24]`, then `ret`).  Remove when our own SH3Collisions implements
// hsie.collision_damage; see docs/community-patches/PLAN.md.
extern "C" void cp_gwx_SceneActionCall();

namespace gwx
{
// TEMPORARY (GWX-DLL compatibility): mgr->Action(dt) (virtual slot 9, thiscall) made from the kept call, so
// that the return address SH3Collisions.act compares is 0x4d741f.  Registers as at the original site:
// ecx = mgr, eax = its vtable, dt pushed.  Remove with KEPT_SITES; see docs/community-patches/PLAN.md.
// The kept code is `call [eax+24h]` (Action is thiscall: the callee pops dt) followed by `ret`.  So we JUMP to
// it with our own return address pushed BELOW dt: the callee then pops dt, and the kept `ret` returns to
// `done`.  (Calling it instead put a second return address between dt and the callee's, so the callee
// popped that one and the kept `ret` returned to dt's bits: a crash at address 0 on the first game frame.)
void SceneActionCall(void* mgr, float dt)
{
    __asm {
        mov ecx, mgr
        mov eax, [ecx]
        lea edx, done
        push edx
        push dt
        jmp cp_gwx_SceneActionCall
    done:
    }
}
} // namespace gwx
#endif

} // namespace cp
#endif
