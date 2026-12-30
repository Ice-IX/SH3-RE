// ModFilterHooks.h -- the mod API's filter and event hooks for the game's code in sh3.exe AND the DLLs
// (docs/modernization/MOD_API_DESIGN.md 4.5, MOD_API_STEP2_WORKPLAN.md WP1).
//
// Three builds:
//   SH3MOD_ENABLED  the VS2022 sh3.exe: the host is in the same image; a hook tests its handler count directly.
//   SH3MOD_DLL      the VS2022 DLLs (vs\Directory.Build.props): the host is found once through sh3.exe's export
//                   SH3Mod_GetHost (GetProcAddress(GetModuleHandle(NULL), ...), as CPFindInterface finds
//                   CP_GetInterface); no export (another exe) means no mods.
//   neither         VC7.1 and the tests that compile game sources alone: a hook is the plain value, the test false.
//
// A filter hook is two lines; the context struct (sh3mod.h) is built only when a mod has the filter, so with no
// handler the game runs exactly the code it ran before:
//
//   if (SH3MOD_FILTERING(SH3F_CREW_FOG_DISTANCE_SEA)) {
//       SH3CtxFog ctx = { sizeof(ctx), ... };
//       fogEnd = SH3MOD_FILTER_F32(SH3F_CREW_FOG_DISTANCE_SEA, &ctx, fogEnd);
//   }
//
//   SH3MOD_FILTER_F32 / _F64 / _I32(id, ctxPtr, value)   the combined value (every combine rule)
//   SH3MOD_FILTER_VALUE(id, ctxPtr, ptr, size)           CHAIN / REPLACE on a struct, in place (a colour)
//   SH3MOD_DLL_LISTENING(id), SH3MOD_DLL_RAISE(id, payloadPtr)   events raised from a DLL (from WP4)
//   SH3MOD_OWNED(role)                                   a mod owns the override role now (step 3)
//   SH3MOD_LINKED                                        the host is there (sh3.exe has the API; a DLL found the
//                                                        export): test it before a site reads its own state, so a
//                                                        run without the host reads nothing 1.4b doesn't (T7), and
//                                                        the site compiles out of VC7.1 (constant false there)
//   SH3MOD_OVERRIDE(role, call, ctxPtr, outPtr)          the owner's callback `call` (SH3MOD_OK: *out applies)
//   SH3MOD_OVERRIDE_AT(role, matchPtr, call, ctxPtr, outPtr)   the same for a scoped role (step 5A): the claim whose
//                                                        scope covers the case in *matchPtr (SH3ModOverrideMatch);
//                                                        SH3MOD_DEFAULT when none does.  Test SH3MOD_OWNED first
//
//   SH3MOD_UNIT_HANDLE(cunitPtr)                         a SimData CUnit's SH3Unit (as GetUnit's), 0 for none
//   SH3MOD_UNITS_CONTROLLED                              a mod controls an AI unit now (step 7; test it first)
//   SH3MOD_UNIT_CONTROL(handle, outPtr)                  that unit's controls (SH3ModUnitControl): SH3MOD_OK, or
//                                                        SH3MOD_E_NOTFOUND when no mod controls it
//   SH3MOD_ROUND(ammoPtr, kind, owner)                   a round's SH3Round (step 5A): the host gives the round (a
//                                                        CSimAmmo) a handle the first time, the same one after;
//                                                        0 without the host
//   SH3MOD_ROUNDS_KNOWN                                  the host holds a round handle now (test it first)
//   SH3MOD_ROUND_GONE(ammoPtr)                           the round is being destroyed: its handle and data go
//   SH3MOD_UNIT_DONE(handle, what)                       the simulation did what a control asked: SH3UC_ORDER the
//                                                        order reached its point (the host ends it; SH3UC_FLY the
//                                                        same for an aircraft's flight), SH3UC_LEADER
//                                                        the unit leads its group now (SH3MOD_UC_LEADER_NOW served)
//   SH3MOD_UNIT_COMMANDS                                 a mod queued an AI command (5E E2; test it first)
//   SH3MOD_UNIT_COMMAND(handle, outPtr)                  takes the unit's next command (SH3ModUnitCommand):
//                                                        SH3MOD_OK, or SH3MOD_E_NOTFOUND when it has none
//
// Each hooked filter is listed with its value and context type in ModConflicts.cpp's kFilters (the hook table);
// that entry is what makes the host accept registrations for it.
#ifndef MODFILTERHOOKS_H
#define MODFILTERHOOKS_H

#include "sh3mod.h"
#include <stddef.h>

// What SH3Mod_GetHost returns: a fixed block in sh3.exe, valid for the whole run (counts are 0 with no mods).
// Append only; a DLL refuses a block smaller than its own idea of it.
struct SH3ModUnitControl;
struct SH3ModUnitCommand;
struct SH3ModOverrideMatch;
struct SH3ModHostLink {
    sh3u32 size;
    sh3u32 version;                                     // SH3MOD_HOST_LINK_VERSION
    const unsigned char *filterCount;                   // [SH3F_COUNT_] handlers per filter
    const int *eventHandlers;                           // [SH3EV_COUNT_] handlers per event
    float (*FilterF32)(int filter, const void *context, float value);
    double (*FilterF64)(int filter, const void *context, double value);
    sh3i32 (*FilterI32)(int filter, const void *context, sh3i32 value);
    void (*FilterValue)(int filter, const void *context, void *value, size_t size);
    void (*Raise)(int eventId, const void *payload);
    // ---- step 3 (appended)
    const unsigned char *roleOwned;                     // [SH3OV_COUNT_] 1 while a mod owns the role (not in a
                                                        // multiplayer mission for a simulation role)
    int (*Override)(int role, int call, const void *context, void *out);   // SH3MOD_OK / SH3MOD_DEFAULT
    // ---- step 7 (appended)
    const int *unitControls;                            // units a mod controls now (0: the AI hooks ask nothing)
    int (*UnitControl)(sh3u32 unit, SH3ModUnitControl *out);   // SH3MOD_OK / SH3MOD_E_NOTFOUND
    void (*UnitDone)(sh3u32 unit, sh3u32 what);
    // ---- step 5A (appended)
    int (*OverrideAt)(int role, const SH3ModOverrideMatch *match, int call, const void *context, void *out);
    const int *rounds;                                  // round handles the host holds now (0: nothing to forget)
    sh3u32 (*Round)(const void *ammo, int kind, sh3u32 owner);   // SH3WeaponKind, SH3MOD_UNIT_HANDLE
    void (*RoundGone)(const void *ammo);
    // ---- step 5B (appended)
    const int *tunablesSet;                             // tunables the player or a mod set (0: the sites ask nothing)
    double (*Tunable)(int index, double def);           // ModTunableTable.h's index: the set value, else def
    // ---- step 5C (appended)
    void (*SkyLayer)(void *camera, void *dome, const void *transform);   // Sky::AfterRender: SH3RL_3D_SKY
    // ---- step 5E (appended)
    const int *unitCommands;                            // AI commands queued now (0: the AI hooks ask nothing)
    int (*UnitCommand)(sh3u32 unit, SH3ModUnitCommand *out);   // takes the unit's next: SH3MOD_OK / E_NOTFOUND
};

// What a scoped role's site knows about its case (SH3MOD_OVERRIDE_AT): the SH3SCOPE_* bits in `have` say which fields
// are filled in.  A claim scoped by a field the site does not fill in never covers the case.  With a unit, the host
// keeps the answer per unit (and weapon and sensor) until a claim changes, so the site fills side and class from the
// unit itself.
struct SH3ModOverrideMatch {
    sh3u32 have;                                        // SH3SCOPE_*
    sh3i32 side;                                        // as SH3UnitInfo.side
    const char *unitClass;                              // the unit's class or type name
    sh3u32 unit;                                        // SH3MOD_UNIT_HANDLE
    sh3i32 weapon, sensor;                              // the role's weapon / sensor kinds (sh3mod.h)
};

// SH3ModUnitControl.flags: besides sh3mod.h's SH3UC_*, a request to the simulation: make this unit its group's leader
// at its next step and re-form the group on it (as cmdr_AIShip::LeaveFormation hands a formation over), then report
// SH3MOD_UNIT_DONE(unit, SH3UC_LEADER).  (A unit that is not in the 3D scene: the host changed the mission's leader.)
#define SH3MOD_UC_LEADER_NOW 0x80000000u

// One unit's controls as the simulation applies them (sh3mod.h's SH3UnitControl without the owner).
struct SH3ModUnitControl {
    sh3u32 flags;                                       // SH3UC_*
    float throttle, rudder;                             // HOLD: -1..1
    float orderSpeed, orderRadius;                      // ORDER, FLY: knots, metres
    double orderX, orderZ;                              // ORDER, FLY: map metres
    sh3u32 gunTarget;                                   // GUNS (5E E2): SH3MOD_UNIT_HANDLE
    float orderAltitude;                                // FLY (5E E2): metres above the sea
};
// One AI command (5E E2: UnitSetTarget .. UnitReleaseBombs, UnitOrders, GroupTask), taken by the unit's commander at
// its next step.  UnitOrders is one ORDER command per order (all taken in the same step): count holds the order's
// kind (SH3AO_*, 0 for none) with SH3MOD_ORDER_REPLACE on the first of a call that replaces the ship's orders.
enum { SH3MOD_CMD_TARGET = 1, SH3MOD_CMD_DROP_CHARGES = 2, SH3MOD_CMD_THROW_CHARGES = 3, SH3MOD_CMD_HEDGEHOG = 4,
       SH3MOD_CMD_STAR_SHELL = 5, SH3MOD_CMD_LEAVE_FORMATION = 6, SH3MOD_CMD_RELEASE_BOMBS = 7, SH3MOD_CMD_ORDER = 8,
       SH3MOD_CMD_GROUP_TASK = 9 };
#define SH3MOD_ORDER_REPLACE 0x100
struct SH3ModUnitCommand {
    sh3i32 kind;                                        // SH3MOD_CMD_*
    sh3u32 target;                                      // TARGET, GROUP_TASK (the contact): SH3MOD_UNIT_HANDLE
    sh3i32 count;                                       // RELEASE_BOMBS: bombs, 0 all; ORDER: above; GROUP_TASK: SH3AT_*
    float depth, range;                                 // DROP_CHARGES, THROW_CHARGES: metres; ORDER: speed, value
    double x, z;                                        // STAR_SHELL, ORDER: map metres
    float side;                                         // ORDER: SH3AIOrderEntry.side
};
#define SH3MOD_HOST_LINK_VERSION 1

// SH3MOD_OVERRIDE's calls per role.  SH3OV_WEATHER (context SH3WeatherCtx, out SH3WeatherState):
enum { SH3MOD_WEATHER_INIT = 1, SH3MOD_WEATHER_UPDATE = 2,
       SH3MOD_WEATHER_PENDING = 3 };                    // SetWeather's state, once (context 0)
// SH3OV_SENSOR (5D D1; context SH3SensorCheck, out SH3SensorResult with the game's answer): one sensor check
enum { SH3MOD_SENSOR_CHECK = 1 };
// SH3OV_WEAPON_GUIDANCE (5D D2; context SH3GuidanceState / SH3GuidanceFuse, out SH3GuidanceOrder / sh3i32 with the
// game's answer)
enum { SH3MOD_GUIDANCE_LAUNCH = 1, SH3MOD_GUIDANCE_STEER = 2, SH3MOD_GUIDANCE_FUSE = 3 };
// SH3OV_AIRSTRIKE (5D D3; context SH3AirSession / SH3AirPair, out sh3i32 / SH3AirDecision with the game's answer)
enum { SH3MOD_AIR_SESSION = 1, SH3MOD_AIR_PAIR = 2 };
// SH3OV_UNIT_AI (5E E1; context SH3AIThink (out unused) / SH3AIDecide, out SH3AIChoice with the game's answer)
enum { SH3MOD_AI_THINK = 1, SH3MOD_AI_DECIDE = 2 };
// SH3OV_DAMAGE (5E E3; context SH3DamageHit / SH3DamageSink / SH3ZoneFlood, out SH3DamageOutcome / sh3i32 / float with
// the game's answer)
enum { SH3MOD_DAMAGE_HIT = 1, SH3MOD_DAMAGE_SINK = 2, SH3MOD_DAMAGE_FLOOD = 3 };
// SH3OV_CAMPAIGN's calls (5F F1)
enum { SH3MOD_CAMPAIGN_LOAD = 1, SH3MOD_CAMPAIGN_INIT = 2, SH3MOD_CAMPAIGN_EVOLVE = 3, SH3MOD_CAMPAIGN_SPAWN = 4,
       SH3MOD_CAMPAIGN_MATERIALIZE = 5 };
// SH3OV_CREW's calls (5G G1; context SH3CrewTick / SH3CrewEfficiency / SH3CrewCasualties / SH3CrewRepair /
// SH3CrewHeal, out - / SH3CrewSkill / sh3i32[count] / float / float with the game's answer)
enum { SH3MOD_CREW_TICK = 1, SH3MOD_CREW_EFFICIENCY = 2, SH3MOD_CREW_CASUALTIES = 3, SH3MOD_CREW_REPAIR = 4,
       SH3MOD_CREW_HEAL = 5 };
// SH3OV_CAREER's calls (5G G2; context SH3CareerPatrol / SH3CareerEnd / SH3CareerCaptain / SH3PatrolOrders /
// SH3CareerTransfer, out SH3CareerAwards / sh3i32 / SH3CaptainAwards / SH3PatrolArea / sh3i32 with the game's answer)
enum { SH3MOD_CAREER_PATROL_RESULT = 1, SH3MOD_CAREER_END = 2, SH3MOD_CAREER_AWARDS = 3, SH3MOD_CAREER_ORDERS = 4,
       SH3MOD_CAREER_TRANSFER = 5 };
// SH3OV_RADIO's calls (5H H1; context SH3RadioIncoming / SH3RadioReception / SH3RadioStep / SH3RadioContact, out
// SH3RadioDelivery / sh3i32 / sh3i32 / sh3i32 with the game's answer)
enum { SH3MOD_RADIO_MESSAGE = 1, SH3MOD_RADIO_CAN_RECEIVE = 2, SH3MOD_RADIO_STEP = 3, SH3MOD_RADIO_CONTACT = 4 };
// SH3OV_TC_POLICY (5H H2): Cause (SH3CtxTcCause, out sh3f32) and Frame (SH3TcFrame, out sh3f32)
enum { SH3MOD_TCP_CAUSE = 1, SH3MOD_TCP_FRAME = 2 };
// SH3OV_MUSIC (5I I1): State (SH3MusicSituation, out sh3i32) and Track (SH3MusicPick, out SH3MusicTrack)
enum { SH3MOD_MUSIC_STATE = 1, SH3MOD_MUSIC_TRACK = 2 };
// SH3OV_CAMERA_DIRECTOR (5I I2): Event (context SH3ModCameraScene, out sh3i32) and Frame (context and out the same
// SH3ModCameraScene: the view's transform in, the director's out).  The event camera's scene values; the host gives
// the owner map coordinates (SH3CameraEvent, SH3CameraFrame) and converts the answer back.
enum { SH3MOD_CAMDIR_EVENT = 1, SH3MOD_CAMDIR_FRAME = 2 };
struct SH3ModCameraScene {
    int event, priority;
    float lifeTime, timeLeft;
    const char *name;
    int hasSource, hasTarget;
    float source[3], target[3];                         // world positions, scene units
    float rotation[9], position[3];                     // Frame: the view's world transform (Transform3D m, t)
};

// SH3WS_WAVES's four sets as SEnvMgr::UpdateWaves and CSeaWaves::Init can take them: every field finite, the wind
// speeds strictly rising (UpdateWaves divides by the difference of two), the first set's height scale above 0 (the
// fog divides by it), the harmonics 0..32 (CSeaWaves' grid is -32..32).  (No code where it is not called.)
inline bool SH3ModWavesValid(const SH3WaveSet *w)
{
    for (int i = 0; i < 4; i++) {
        float k = w[i].windSpeed + w[i].scale[0] + w[i].scale[1] + w[i].scale[2] + w[i].scale[3] + w[i].bumpScale[0] +
                  w[i].bumpScale[1] + w[i].bumpScale[2] + w[i].fresnel + w[i].largeWavesCoef + w[i].seaSpeed +
                  w[i].reflIntensity + w[i].reflBias + w[i].windCoef;
        if (!(k - k == 0.0f) || w[i].largeWavesHarmonics < 0 || w[i].largeWavesHarmonics > 32)
            return false;
        if (i && !(w[i].windSpeed > w[i - 1].windSpeed))
            return false;
    }
    return w[0].scale[0] > 0.0f;
}

// A mission unit's handle: its id (SimData's id manager), machine + 1 in the high half so that 0 is never a handle.
#define SH3MOD_UNIT_HANDLE(u) ((u) ? ((sh3u32)((u)->m_ID.machine + 1) << 16) | (sh3u32)(u)->m_ID.id : (sh3u32)0)
#define SH3MOD_HOST_EXPORT "SH3Mod_GetHost"
typedef const SH3ModHostLink *(__cdecl *SH3ModGetHostFn)();

#if defined(SH3MOD_ENABLED)
#include "ModHost.h"
#define SH3MOD_FILTERING(id)                    (sh3mod::g_filterCount[id] != 0)
#define SH3MOD_FILTER_F32(id, ctx, v)           sh3mod::FilterF32(id, ctx, v)
#define SH3MOD_FILTER_F64(id, ctx, v)           sh3mod::FilterF64(id, ctx, v)
#define SH3MOD_FILTER_I32(id, ctx, v)           sh3mod::FilterI32(id, ctx, v)
#define SH3MOD_FILTER_VALUE(id, ctx, p, size)   sh3mod::FilterValue(id, ctx, p, size)
#define SH3MOD_DLL_LISTENING(id)                (sh3mod::g_eventHandlers[id] != 0)
#define SH3MOD_DLL_RAISE(id, payloadPtr)        if (sh3mod::g_eventHandlers[id]) sh3mod::Raise(id, payloadPtr);
#define SH3MOD_OWNED(role)                      (sh3mod::g_roleOwned[role] != 0)
#define SH3MOD_LINKED                           true
#define SH3MOD_OVERRIDE(role, call, ctx, out)   sh3mod::OverrideCall(role, call, ctx, out)
#define SH3MOD_OVERRIDE_AT(role, m, call, ctx, out) sh3mod::OverrideCallAt(role, m, call, ctx, out)
#define SH3MOD_UNITS_CONTROLLED                 (sh3mod::g_unitControls != 0)
// 5H H1: a radio message's source, for the next ShowRadioMessage (its text argument passes through), only when a mod
// asks about the radio; and whether the campaign's caller drops the time compression after it (the owner's answer,
// true otherwise: read once, it is true again).  Forced inline: each caller reads the counts itself (and so is a
// hooked function for the pass-through test)
__forceinline char *SH3ModRadioSource(int source, char *text)
{
    if (sh3mod::g_roleOwned[SH3OV_RADIO] || sh3mod::g_filterCount[SH3F_RADIO_MESSAGE]
        || sh3mod::g_eventHandlers[SH3EV_RADIO_MESSAGE])
        sh3mod::g_radioSource = source;
    return text;
}
#define SH3MOD_RADIO_SOURCE(source, text)       SH3ModRadioSource(source, text)
#define SH3MOD_RADIO_TC_DROP()                  (sh3mod::g_radioTcDrop ? true : (sh3mod::g_radioTcDrop = true, false))
#define SH3MOD_UNIT_CONTROL(h, out)             sh3mod::UnitControlOf(h, out)
#define SH3MOD_UNIT_DONE(h, what)               sh3mod::UnitDone(h, what)
#define SH3MOD_ROUND(p, kind, owner)            sh3mod::RoundOf(p, kind, owner)
#define SH3MOD_ROUNDS_KNOWN                     (sh3mod::g_rounds != 0)
#define SH3MOD_ROUND_GONE(p)                    sh3mod::RoundGone(p)
#define SH3MOD_TUNED(index, def)                (sh3mod::g_tunablesSet ? sh3mod::TunableValue(index, def) : (def))
#define SH3MOD_SKY_LAYER(drawn, cam, dome, tr)  if ((drawn) && sh3mod::g_eventHandlers[SH3EV_RENDER]) sh3mod::SkyLayer(cam, dome, tr);
#define SH3MOD_UNIT_COMMANDS                    (sh3mod::g_unitCommands != 0)
#define SH3MOD_UNIT_COMMAND(h, out)             sh3mod::UnitCommandOf(h, out)

#elif defined(SH3MOD_DLL)
// Without <windows.h>: several of the game's sources keep it out (its macros, GetObject, min, max, clash with the
// game's names; EnvSim/CPEnvSim.h).  The two kernel32 functions are declared as the SDK declares them (STRICT
// handles), so a source that includes <windows.h> as well, before or after, sees the same declarations.
#ifndef _WINDOWS_
struct HINSTANCE__;
extern "C" __declspec(dllimport) HINSTANCE__ *__stdcall GetModuleHandleA(const char *lpModuleName);
#ifdef _WIN64
extern "C" __declspec(dllimport) __int64 (__stdcall *__stdcall GetProcAddress(HINSTANCE__ *hModule, const char *lpProcName))();
#else
extern "C" __declspec(dllimport) int (__stdcall *__stdcall GetProcAddress(HINSTANCE__ *hModule, const char *lpProcName))();
#endif
#endif
namespace sh3mod_dll
{
// The exe's block, or 0.  Looked up once: the exe exports a fixed block (never null) when it has the API.
inline const SH3ModHostLink *Link()
{
    static const SH3ModHostLink *s_link = 0;
    static bool s_looked = false;
    if (!s_looked) {
        s_looked = true;
        SH3ModGetHostFn fn = (SH3ModGetHostFn)GetProcAddress(GetModuleHandleA(0), SH3MOD_HOST_EXPORT);
        const SH3ModHostLink *l = fn ? fn() : 0;
        if (l && l->version == SH3MOD_HOST_LINK_VERSION && l->size >= sizeof(SH3ModHostLink))
            s_link = l;
    }
    return s_link;
}
}
#define SH3MOD_FILTERING(id)                    (sh3mod_dll::Link() && sh3mod_dll::Link()->filterCount[id] != 0)
#define SH3MOD_FILTER_F32(id, ctx, v)           sh3mod_dll::Link()->FilterF32(id, ctx, v)
#define SH3MOD_FILTER_F64(id, ctx, v)           sh3mod_dll::Link()->FilterF64(id, ctx, v)
#define SH3MOD_FILTER_I32(id, ctx, v)           sh3mod_dll::Link()->FilterI32(id, ctx, v)
#define SH3MOD_FILTER_VALUE(id, ctx, p, size)   sh3mod_dll::Link()->FilterValue(id, ctx, p, size)
#define SH3MOD_DLL_LISTENING(id)                (sh3mod_dll::Link() && sh3mod_dll::Link()->eventHandlers[id] != 0)
#define SH3MOD_DLL_RAISE(id, payloadPtr)        if (SH3MOD_DLL_LISTENING(id)) sh3mod_dll::Link()->Raise(id, payloadPtr);
#define SH3MOD_OWNED(role)                      (sh3mod_dll::Link() && sh3mod_dll::Link()->roleOwned[role] != 0)
#define SH3MOD_LINKED                           (sh3mod_dll::Link() != 0)
#define SH3MOD_OVERRIDE(role, call, ctx, out)   sh3mod_dll::Link()->Override(role, call, ctx, out)
#define SH3MOD_OVERRIDE_AT(role, m, call, ctx, out) sh3mod_dll::Link()->OverrideAt(role, m, call, ctx, out)
#define SH3MOD_UNITS_CONTROLLED                 (sh3mod_dll::Link() && *sh3mod_dll::Link()->unitControls != 0)
#define SH3MOD_RADIO_SOURCE(source, text)       (text)
#define SH3MOD_RADIO_TC_DROP()                  1
#define SH3MOD_UNIT_CONTROL(h, out)             sh3mod_dll::Link()->UnitControl(h, out)
#define SH3MOD_UNIT_DONE(h, what)               sh3mod_dll::Link()->UnitDone(h, what)
#define SH3MOD_ROUND(p, kind, owner)            (sh3mod_dll::Link() ? sh3mod_dll::Link()->Round(p, kind, owner) : 0u)
#define SH3MOD_ROUNDS_KNOWN                     (sh3mod_dll::Link() && *sh3mod_dll::Link()->rounds != 0)
#define SH3MOD_ROUND_GONE(p)                    sh3mod_dll::Link()->RoundGone(p)
#define SH3MOD_TUNED(index, def)                (sh3mod_dll::Link() && *sh3mod_dll::Link()->tunablesSet ? \
                                                 sh3mod_dll::Link()->Tunable(index, def) : (def))
#define SH3MOD_SKY_LAYER(drawn, cam, dome, tr)  if ((drawn) && SH3MOD_DLL_LISTENING(SH3EV_RENDER)) sh3mod_dll::Link()->SkyLayer(cam, dome, tr);
#define SH3MOD_PARTICLE_OPACITY(g, obj)         if (SH3MOD_FILTERING(SH3F_PARTICLE_OPACITY)) SH3ModParticleOpacity(g, obj);   // (Particles.act, 0.13)
#define SH3MOD_TEXTURE_FORMAT(t, f, type)       if (SH3MOD_FILTERING(SH3F_TEXTURE_LOAD)) f = SH3ModTextureFormat(t, f, type);   // (Kernel.dll, 0.13)
#define SH3MOD_RAIN_FALL_BEGIN(i, s)            float sh3modFall_ = SH3MOD_FILTERING(SH3F_RAIN_FALL_SPEED) ? SH3ModRainFallSpeed(i, s) : (s);   // (EnvSim.act, 0.13)
#define SH3MOD_RAIN_FALL(s)                     sh3modFall_
#define SH3MOD_UNIT_COMMANDS                    (sh3mod_dll::Link() && *sh3mod_dll::Link()->unitCommands != 0)
#define SH3MOD_UNIT_COMMAND(h, out)             sh3mod_dll::Link()->UnitCommand(h, out)

#else
#define SH3MOD_FILTERING(id)                    false
#define SH3MOD_FILTER_F32(id, ctx, v)           (v)
#define SH3MOD_FILTER_F64(id, ctx, v)           (v)
#define SH3MOD_FILTER_I32(id, ctx, v)           (v)
#define SH3MOD_FILTER_VALUE(id, ctx, p, size)
#define SH3MOD_DLL_LISTENING(id)                false
#define SH3MOD_DLL_RAISE(id, payloadPtr)
#define SH3MOD_OWNED(role)                      false
#define SH3MOD_LINKED                           false
#define SH3MOD_OVERRIDE(role, call, ctx, out)   SH3MOD_DEFAULT
#define SH3MOD_OVERRIDE_AT(role, m, call, ctx, out) SH3MOD_DEFAULT
#define SH3MOD_UNITS_CONTROLLED                 false
#define SH3MOD_RADIO_SOURCE(source, text)       (text)
#define SH3MOD_RADIO_TC_DROP()                  1
#define SH3MOD_UNIT_CONTROL(h, out)             SH3MOD_E_NOTFOUND
#define SH3MOD_UNIT_DONE(h, what)
#define SH3MOD_ROUND(p, kind, owner)            0u
#define SH3MOD_ROUNDS_KNOWN                     false
#define SH3MOD_ROUND_GONE(p)
#define SH3MOD_TUNED(index, def)                (def)
#define SH3MOD_SKY_LAYER(drawn, cam, dome, tr)
#define SH3MOD_PARTICLE_OPACITY(g, obj)
#define SH3MOD_TEXTURE_FORMAT(t, f, type)
#define SH3MOD_RAIN_FALL_BEGIN(i, s)
#define SH3MOD_RAIN_FALL(s)                     (s)
#define SH3MOD_UNIT_COMMANDS                    false
#define SH3MOD_UNIT_COMMAND(h, out)             SH3MOD_E_NOTFOUND
#endif

#endif // MODFILTERHOOKS_H
