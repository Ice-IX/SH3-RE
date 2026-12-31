// ModHost.cpp -- the mod API host: registry, event dispatch, the current-mod record, the log, the crash note and the
// API table of sh3mod.h (docs/modernization/MOD_API_STEP1_WORKPLAN.md WP1; the queries WP3, the actions in
// ModActions.cpp WP4, the save data in ModSave.cpp WP5, filters / overrides / tunables in ModConflicts.cpp and
// ModTunables.cpp WP6).  Compiled only with SH3MOD_ENABLED.
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3ModHostLink, the export SH3Mod_GetHost
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#include <utility>
#include <vector>

// The binary layout of every structure that crosses the boundary, on x86 and x64 (MOD_API_STEP1_WORKPLAN.md
// section 1, WP7).  A mod built against another sh3mod.h sees these sizes: a change that is not an append at the end
// breaks mods.  After an append, update the numbers (and SH3MOD_API_VERSION_MINOR).
#define SH3MOD_LAYOUT(T, x86, x64)     static_assert(sizeof(T) == (sizeof(void *) == 4 ? (x86) : (x64)), #T ": the mod API's binary layout changed");
SH3MOD_LAYOUT(SH3ModInfo, 36, 64)
SH3MOD_LAYOUT(SH3EvHeader, 4, 4)
SH3MOD_LAYOUT(SH3EvFrame, 20, 20)
SH3MOD_LAYOUT(SH3EvSimStep, 8, 8)
SH3MOD_LAYOUT(SH3EvLogicStep, 20, 20)
SH3MOD_LAYOUT(SH3EvRender, 28, 28)      // 0.2: underwater; 0.7: reflection, skyRadius
SH3MOD_LAYOUT(SH3EvMission, 12, 12)
SH3MOD_LAYOUT(SH3EvSave, 16, 32)
SH3MOD_LAYOUT(SH3EvCommand, 24, 40)
SH3MOD_LAYOUT(SH3Time, 56, 56)
SH3MOD_LAYOUT(SH3UnitInfo, 184, 184)
SH3MOD_LAYOUT(SH3Contact, 72, 72)
SH3MOD_LAYOUT(SH3CameraState, 88, 88)
SH3MOD_LAYOUT(SH3EvKey, 20, 24)
SH3MOD_LAYOUT(SH3FilterArgs, 24, 40)
SH3MOD_LAYOUT(SH3Scope, 32, 48)
SH3MOD_LAYOUT(SH3Weather, 20, 20)
SH3MOD_LAYOUT(SH3Environment, 168, 168)   // 0.5: the azimuths and directions; 0.13: the positions, the sun light's height, the cloud change
SH3MOD_LAYOUT(SH3EvWeatherChanged, 48, 48)
SH3MOD_LAYOUT(SH3CtxWeather, 40, 40)
SH3MOD_LAYOUT(SH3CtxLightning, 12, 12)
SH3MOD_LAYOUT(SH3CtxCloudTexture, 16, 24)
SH3MOD_LAYOUT(SH3CtxEnvProfile, 40, 40)
SH3MOD_LAYOUT(SH3CtxAmbientVolume, 28, 28)
SH3MOD_LAYOUT(SH3EvEnvInit, 56, 56)         // 0.2 (step 3)
SH3MOD_LAYOUT(SH3WaveSet, 60, 60)
SH3MOD_LAYOUT(SH3WeatherState, 304, 304)      // 0.5: precipIntensity
SH3MOD_LAYOUT(SH3WeatherCtx, 88, 88)          // 0.5: gamePrecipIntensity (+4 padding to 8)
SH3MOD_LAYOUT(SH3WeatherProvider, 20, 40)
SH3MOD_LAYOUT(SH3Vertex3D, 24, 24)
SH3MOD_LAYOUT(SH3PrecipRender, 20, 20)        // 0.5: kind
SH3MOD_LAYOUT(SH3CtxPrecipRender, 24, 24)
SH3MOD_LAYOUT(SH3CtxReport, 52, 52)
SH3MOD_LAYOUT(SH3Sprite3D, 20, 20)
SH3MOD_LAYOUT(SH3LightColor, 16, 16)
SH3MOD_LAYOUT(SH3CtxLight, 16, 16)
SH3MOD_LAYOUT(SH3CtxMoon, 28, 28)
SH3MOD_LAYOUT(SH3CtxEnvColor, 16, 16)
SH3MOD_LAYOUT(SH3CtxFog, 16, 16)
SH3MOD_LAYOUT(SH3CtxSensor, 24, 24)
SH3MOD_LAYOUT(SH3EvWeaponFired, 48, 48)
SH3MOD_LAYOUT(SH3EvExplosion, 40, 40)
SH3MOD_LAYOUT(SH3GroupMember, 24, 24)
SH3MOD_LAYOUT(SH3EvGroupArranged, 28, 32)
SH3MOD_LAYOUT(SH3CtxCrashDive, 16, 16)
SH3MOD_LAYOUT(SH3CtxGroup, 24, 24)
SH3MOD_LAYOUT(SH3GroupSlot, 16, 16)
SH3MOD_LAYOUT(SH3CtxGroupSlot, 60, 64)
SH3MOD_LAYOUT(SH3UnitControl, 120, 120)     // 0.3 (step 7); 0.8 gunTarget, orderAltitude (a 0.3 caller: 112)
SH3MOD_LAYOUT(SH3EvUnitControlEnded, 16, 16)
SH3MOD_LAYOUT(SH3EvShellImpact, 56, 56)
SH3MOD_LAYOUT(SH3UnitDetails, 48, 48)
SH3MOD_LAYOUT(SH3EvUi, 16, 16)
// the DLLs' link (append-only): src/tests/ModApi/run_passthrough.py builds an x86 copy of this size (a smaller one
// is refused by the DLLs, and the pass-through check would test nothing); change both together
SH3MOD_LAYOUT(SH3ModHostLink, 92, 176)
SH3MOD_LAYOUT(SH3ModUnitCommand, 48, 48)
SH3MOD_LAYOUT(SH3ModUnitControl, 48, 48)
SH3MOD_LAYOUT(SH3AIOrderEntry, 32, 32)
SH3MOD_LAYOUT(SH3CtxAIOrder, 12, 12)
SH3MOD_LAYOUT(SH3CtxUnitMaxSpeed, 20, 20)
SH3MOD_LAYOUT(SH3EvAIState, 28, 28)
SH3MOD_LAYOUT(SH3CtxDamage, 20, 20)       // (5E E3)
SH3MOD_LAYOUT(SH3CtxCollision, 20, 20)
SH3MOD_LAYOUT(SH3EvDamage, 24, 24)
SH3MOD_LAYOUT(SH3DamageHit, 32, 32)
SH3MOD_LAYOUT(SH3DamageOutcome, 8, 8)
SH3MOD_LAYOUT(SH3DamageSink, 12, 12)
SH3MOD_LAYOUT(SH3ZoneFlood, 40, 40)
SH3MOD_LAYOUT(SH3DamageProvider, 28, 56)
SH3MOD_LAYOUT(SH3ZoneInfo, 120, 120)
SH3MOD_LAYOUT(SH3CampaignLoad, 12, 12)   // (5F F1)
SH3MOD_LAYOUT(SH3CampaignLayers, 136, 136)
SH3MOD_LAYOUT(SH3CampaignInit, 24, 24)
SH3MOD_LAYOUT(SH3CampaignStep, 20, 20)
SH3MOD_LAYOUT(SH3CampaignSpawn, 56, 64)
SH3MOD_LAYOUT(SH3CampaignMaterialize, 24, 32)
SH3MOD_LAYOUT(SH3CampaignProvider, 36, 72)
SH3MOD_LAYOUT(SH3SpawnUnit, 24, 32)     // (5F F2)
SH3MOD_LAYOUT(SH3RoutePoint, 24, 24)
SH3MOD_LAYOUT(SH3SpawnGroup, 80, 104)
SH3MOD_LAYOUT(SH3EvCampaignAction, 24, 24)
SH3MOD_LAYOUT(SH3CrewTick, 124, 124)   // (5G G1)
SH3MOD_LAYOUT(SH3CrewEfficiency, 24, 24)
SH3MOD_LAYOUT(SH3CrewSkill, 8, 8)
SH3MOD_LAYOUT(SH3CrewCasualties, 216, 216)
SH3MOD_LAYOUT(SH3CrewRepair, 20, 20)
SH3MOD_LAYOUT(SH3CrewHeal, 20, 20)
SH3MOD_LAYOUT(SH3CrewProvider, 36, 72)
SH3MOD_LAYOUT(SH3EvCrewCasualty, 20, 20)
SH3MOD_LAYOUT(SH3EvRepaired, 16, 16)
SH3MOD_LAYOUT(SH3CrewMemberInfo, 132, 132)
SH3MOD_LAYOUT(SH3CrewCompartmentInfo, 40, 40)
SH3MOD_LAYOUT(SH3CrewItemInfo, 52, 52)
SH3MOD_LAYOUT(SH3CtxCrewFatigue, 16, 16)   // (5G G1 part 3)
SH3MOD_LAYOUT(SH3CtxCrewMorale, 24, 24)
SH3MOD_LAYOUT(SH3CtxCrewEfficiency, 12, 12)
SH3MOD_LAYOUT(SH3CtxRepairTime, 28, 28)
SH3MOD_LAYOUT(SH3CareerPatrol, 152, 152)   // (5G G2)
SH3MOD_LAYOUT(SH3CareerAwards, 36, 36)
SH3MOD_LAYOUT(SH3CareerEnd, 20, 20)
SH3MOD_LAYOUT(SH3CaptainAwards, 8, 8)
SH3MOD_LAYOUT(SH3CareerCaptain, 16, 16)
SH3MOD_LAYOUT(SH3PatrolOrders, 80, 80)
SH3MOD_LAYOUT(SH3PatrolArea, 12, 12)
SH3MOD_LAYOUT(SH3CareerTransfer, 16, 16)
SH3MOD_LAYOUT(SH3CareerProvider, 36, 72)
SH3MOD_LAYOUT(SH3EvPatrolStart, 20, 20)
SH3MOD_LAYOUT(SH3EvCareerSaved, 8, 8)
SH3MOD_LAYOUT(SH3SunkShip, 72, 72)
SH3MOD_LAYOUT(SH3DestroyedUnit, 88, 88)
SH3MOD_LAYOUT(SH3CtxRenown, 28, 40)
SH3MOD_LAYOUT(SH3CtxPromotion, 12, 12)
SH3MOD_LAYOUT(SH3CtxCrewMedal, 20, 20)
SH3MOD_LAYOUT(SH3CtxRefit, 12, 12)
SH3MOD_LAYOUT(SH3RadioIncoming, 28, 40)
SH3MOD_LAYOUT(SH3RadioDelivery, 12, 12)
SH3MOD_LAYOUT(SH3RadioReception, 16, 16)
SH3MOD_LAYOUT(SH3RadioStep, 20, 20)
SH3MOD_LAYOUT(SH3RadioContact, 28, 28)
SH3MOD_LAYOUT(SH3RadioProvider, 32, 64)
SH3MOD_LAYOUT(SH3CtxRadioMessage, 20, 32)
SH3MOD_LAYOUT(SH3CtxPlayerReport, 16, 16)
SH3MOD_LAYOUT(SH3RadioState, 36, 36)
SH3MOD_LAYOUT(SH3RadioLogEntry, 1100, 1100)
SH3MOD_LAYOUT(SH3CtxTcCause, 28, 28)
SH3MOD_LAYOUT(SH3TcFrame, 20, 20)
SH3MOD_LAYOUT(SH3TcPolicyProvider, 24, 48)
SH3MOD_LAYOUT(SH3TimeCompression, 80, 80)
SH3MOD_LAYOUT(SH3EvTcChanged, 24, 24)
SH3MOD_LAYOUT(SH3MusicSituation, 24, 24)  // 0.12 (5I I1)
SH3MOD_LAYOUT(SH3MusicPick, 76, 76)
SH3MOD_LAYOUT(SH3MusicTrack, 264, 264)
SH3MOD_LAYOUT(SH3MusicProvider, 24, 48)
SH3MOD_LAYOUT(SH3EvMusicChanged, 336, 336)
SH3MOD_LAYOUT(SH3Situation, 340, 340)
SH3MOD_LAYOUT(SH3CameraPose, 64, 64)       // 0.12 (5I I2)
SH3MOD_LAYOUT(SH3CameraEvent, 96, 96)
SH3MOD_LAYOUT(SH3CameraFrame, 128, 128)
SH3MOD_LAYOUT(SH3CameraDirector, 24, 48)
SH3MOD_LAYOUT(SH3EvCameraEvent, 48, 48)
SH3MOD_LAYOUT(SH3EventView, 128, 128)
SH3MOD_LAYOUT(SH3CameraParams, 12, 12)
SH3MOD_LAYOUT(SH3CtxCamera, 76, 76)
SH3MOD_LAYOUT(SH3SeaTileScale, 8, 8)          // 0.13
SH3MOD_LAYOUT(SH3CtxSeaTileScale, 12, 12)
SH3MOD_LAYOUT(SH3SceneLight, 28, 28)
SH3MOD_LAYOUT(SH3CtxSceneLight, 60, 60)
SH3MOD_LAYOUT(SH3CtxParticleOpacity, 52, 52)
SH3MOD_LAYOUT(SH3DetectionParams, 44, 44)
SH3MOD_LAYOUT(SH3CrewSensorParams, 44, 44)
SH3MOD_LAYOUT(SH3UnitStep, 12, 12)
SH3MOD_LAYOUT(SH3CtxUnitStep, 40, 40)
SH3MOD_LAYOUT(SH3CtxCrushDepth, 8, 8)
SH3MOD_LAYOUT(SH3BoatState, 40, 40)
SH3MOD_LAYOUT(SH3CtxTextureLoad, 24, 32)
SH3MOD_LAYOUT(SH3CtxRainFallSpeed, 8, 8)
SH3MOD_LAYOUT(SH3CtxWeatherDue, 16, 16)
SH3MOD_LAYOUT(SH3CtxWindTarget, 16, 16)
SH3MOD_LAYOUT(SH3EnvColorSet, 72, 72)
SH3MOD_LAYOUT(SH3RandomGroupInfo, 144, 144)
SH3MOD_LAYOUT(SH3CtxSpawn, 20, 24)
SH3MOD_LAYOUT(SH3ModOverrideMatch, 24, 32)
SH3MOD_LAYOUT(SH3EvRoundLaunched, 40, 40)
SH3MOD_LAYOUT(SH3RoundInfo, 16, 16)
SH3MOD_LAYOUT(SH3CareerInfo, 516, 516)
SH3MOD_LAYOUT(SH3AIContact, 72, 72)
SH3MOD_LAYOUT(SH3AIState, 76, 76)
SH3MOD_LAYOUT(SH3SeaPatch, 16936, 16936)   // 0.5 (5B)
SH3MOD_LAYOUT(SH3Optics, 52, 52)
SH3MOD_LAYOUT(SH3SceneTexture, 32, 32)  // 0.7 (5C C2)
SH3MOD_LAYOUT(SH3ShadedDraw, 64, 64)    // (5C C3)
SH3MOD_LAYOUT(SH3EvViewChanged, 20, 20)
SH3MOD_LAYOUT(SH3EvMastMoved, 20, 20)
SH3MOD_LAYOUT(SH3LensEffect, 8, 8)
SH3MOD_LAYOUT(SH3CtxLensEffect, 12, 12)
SH3MOD_LAYOUT(SH3CtxStars, 16, 16)
SH3MOD_LAYOUT(SH3CloudLight, 40, 40)
SH3MOD_LAYOUT(SH3CtxCloudLight, 12, 12)
SH3MOD_LAYOUT(SH3SunVisibility, 8, 8)
SH3MOD_LAYOUT(SH3CtxSunVisibility, 16, 16)
SH3MOD_LAYOUT(SH3LightningStrike, 20, 20)
SH3MOD_LAYOUT(SH3CtxLightningStrike, 16, 16)
SH3MOD_LAYOUT(SH3EvLightning, 24, 24)
SH3MOD_LAYOUT(SH3SensorCheck, 56, 56)    // 0.6 (5D D1): the sensor model
SH3MOD_LAYOUT(SH3SensorInfo, 92, 92)     // 0.7 (5D D1): GetSensor, SH3F_SENSOR_AVAILABLE
SH3MOD_LAYOUT(SH3CtxSensorAvailable, 28, 28)
SH3MOD_LAYOUT(SH3SonarPing, 12, 12)
SH3MOD_LAYOUT(SH3CtxSonarPing, 24, 24)
SH3MOD_LAYOUT(SH3ContactReport, 16, 16)
SH3MOD_LAYOUT(SH3CtxContactReport, 20, 20)
SH3MOD_LAYOUT(SH3EvTorpedoHit, 56, 56)   // 0.7 (5D D2 part 1)
SH3MOD_LAYOUT(SH3TorpedoPistol, 44, 44)
SH3MOD_LAYOUT(SH3CtxTorpedoFailure, 20, 20)
SH3MOD_LAYOUT(SH3CtxReloadTime, 24, 24)
SH3MOD_LAYOUT(SH3GuidanceOrder, 20, 20)  // 0.7 (5D D2 part 2)
SH3MOD_LAYOUT(SH3GuidanceState, 72, 72)
SH3MOD_LAYOUT(SH3GuidanceFuse, 56, 56)
SH3MOD_LAYOUT(SH3GuidanceProvider, 28, 56)
SH3MOD_LAYOUT(SH3CtxAirStrikeOdds, 28, 28)  // 0.7 (5D D3)
SH3MOD_LAYOUT(SH3AirPair, 56, 56)
SH3MOD_LAYOUT(SH3AirDecision, 12, 12)
SH3MOD_LAYOUT(SH3AirSession, 32, 32)
SH3MOD_LAYOUT(SH3EvAirStrike, 32, 32)
SH3MOD_LAYOUT(SH3AirStrikeProvider, 24, 48)
SH3MOD_LAYOUT(SH3AIThink, 20, 20)       // 0.8 (5E E1)
SH3MOD_LAYOUT(SH3AIDecide, 36, 36)
SH3MOD_LAYOUT(SH3AIChoice, 8, 8)
SH3MOD_LAYOUT(SH3UnitAIProvider, 24, 48)
SH3MOD_LAYOUT(SH3SensorResult, 8, 8)
SH3MOD_LAYOUT(SH3SensorProvider, 20, 40)
SH3MOD_LAYOUT(SH3WaveParams, 48, 48)
SH3MOD_LAYOUT(SH3CtxWaveParams, 20, 20)
SH3MOD_LAYOUT(SH3ModApi, 508, 1008)      // 0.1: 41 functions after size and version (step 2: GetEnvironment); 0.2: SetWeather, the 3D drawing; 0.3: 15 (step 7); 0.4: GetRandom, the rounds, the career, the AI queries (5A); 0.5: the sea, the optics (5B); 0.7: the scene's picture, the shaders, the sky's visibility (5C), GetSensor, SpawnAirStrike (5D); 0.8: the AI actions and orders, the damage zones (5E); 0.9: the campaign's units (5F); 0.10: the crew, the career (5G); 0.11: the radio, time compression (5H); 0.12: the situation, the event view (5I); 0.13: the boat's state, the menu strings, the crew orders, the textures, the colour tables (step 8)

namespace sh3mod
{
int g_eventHandlers[SH3EV_COUNT_];
unsigned char g_filterCount[SH3F_COUNT_];
bool g_inMission = false;
bool g_multiplayer = false;
bool g_replaying = false;
ModRecord g_mods[kMaxMods];
int g_modCount = 0;
char g_exeDir[MAX_PATH];
DWORD g_mainThread = 0;

namespace
{
struct Handler {
    ModRecord *mod;
    SH3EventFn fn;
    void *user;
};
std::vector<Handler> s_handlers[SH3EV_COUNT_];
// A handler registered while events are raised (OnEvent from a handler) joins its list once the outermost raise
// ends: the lists do not change under a raise, so each raise calls exactly the handlers it started with.
int s_raising = 0;
std::vector<std::pair<int, Handler> > s_lateHandlers;

void InsertHandler(int eventId, const Handler &h)
{
    std::vector<Handler> &list = s_handlers[eventId];
    size_t at = list.size();                    // keep load order: after every handler of an earlier mod
    while (at > 0 && list[at - 1].mod->index > h.mod->index)
        at--;
    list.insert(list.begin() + at, h);
    g_eventHandlers[eventId] = (int)list.size();
}

struct RaiseScope {
    RaiseScope() { s_raising++; }
    ~RaiseScope()
    {
        if (--s_raising || s_lateHandlers.empty())
            return;
        std::vector<std::pair<int, Handler> > late;
        late.swap(s_lateHandlers);
        for (size_t i = 0; i < late.size(); i++)
            if (late[i].second.mod->active)
                InsertHandler(late[i].first, late[i].second);
    }
};
ModRecord *s_current = 0;
FILE *s_log = 0;
LPTOP_LEVEL_EXCEPTION_FILTER s_prevFilter = 0;
bool s_filterInstalled = false;

const char *const kEventNames[] = {
    "", "FRAME", "SIM_STEP", "LOGIC_STEP", "RENDER", "DEVICE_LOST", "DEVICE_RESET", "MISSION_START",
    "MISSION_END", "SAVE_LOADED", "SAVE_WRITTEN", "COMMAND", "KEY", "SHUTDOWN", "SAVE_BEGIN", "WEAPON_FIRED",
    "EXPLOSION", "GROUP_ARRANGED", "WEATHER_CHANGED", "ENV_INIT", "SHELL_IMPACT", "UI", "UNIT_CONTROL_ENDED",
    "ROUND_LAUNCHED", "VIEW_CHANGED", "MAST_MOVED", "LIGHTNING", "TORPEDO_HIT", "AIRSTRIKE",
    "AI_STATE", "DAMAGE", "CAMPAIGN_ACTION", "CREW_TICK", "CREW_CASUALTY", "REPAIRED",
    "PATROL_START", "PATROL_END", "CAREER_SAVED", "RADIO_MESSAGE", "TC_CHANGED",
    "MUSIC_CHANGED", "CAMERA_EVENT"
};
const int kKnownEvents = (int)(sizeof(kEventNames) / sizeof(kEventNames[0]));

// ------------------------------------------------------------------------------------------- the API, 0.1
int SH3MOD_CALL Api_OnEvent(int eventId, SH3EventFn fn, void *user)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (eventId <= 0 || eventId >= kKnownEvents || !fn)
        return ApiError(mod, "OnEvent", SH3MOD_E_INVALID);
    Handler h = { mod, fn, user };
    if (s_raising)
        s_lateHandlers.push_back(std::make_pair(eventId, h));   // (from the next raise on)
    else
        InsertHandler(eventId, h);
    char line[80];
    sprintf(line, "listens to SH3EV_%s", kEventNames[eventId]);
    ModLog(mod, line);
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_Log(const char *text)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!text)
        return ApiError(mod, "Log", SH3MOD_E_INVALID);
    ModLog(mod, text);
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetModFolder(char *buffer, sh3u32 size)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    char path[MAX_PATH + kIdLen + 2];
    _snprintf(path, sizeof(path) - 1, "%s%s\\", g_exeDir, mod->id);
    path[sizeof(path) - 1] = 0;
    int r = CopyString(buffer, size, path);
    return r == SH3MOD_OK ? r : ApiError(mod, "GetModFolder", r);
}

int SH3MOD_CALL Api_GetGameFolder(char *buffer, sh3u32 size)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    int r = CopyString(buffer, size, g_exeDir);
    return r == SH3MOD_OK ? r : ApiError(mod, "GetGameFolder", r);
}

int SH3MOD_CALL Api_IsMainThread(void)
{
    return GetCurrentThreadId() == g_mainThread ? 1 : 0;
}

// ------------------------------------------------------------------------------------------- queries (WP3)
// A struct from a mod: its size field says how much of it the mod knows.  The host fills a full copy and gives the
// mod as much as it asked for; a size below the API 0.1 struct is refused (no 0.1 field may be missing).
// minSize: the struct's size in the first API version that had it (a mod built then passes that size and gets the
// fields it knows; 0: sizeof(T))
template <class T> int FillOut(ModRecord *mod, const char *fn, T *out, int (*get)(T *), sh3u32 minSize = 0,
                               void (*extra)(T *) = 0)
{
    if (!minSize)
        minSize = sizeof(T);
    if (!out || out->size < minSize)
        return ApiError(mod, fn, SH3MOD_E_INVALID);
    T full;
    memset(&full, 0, sizeof(full));
    full.size = sizeof(T);
    int r = get(&full);
    if (r != SH3MOD_OK)
        return r;           // E_STATE / E_NOTFOUND are answers, not errors of the mod: not logged
    if (extra)
        extra(&full);
    sh3u32 size = out->size;
    memcpy(out, &full, size < sizeof(T) ? size : sizeof(T));
    out->size = size;       // (a later, larger struct: its extra fields stay as the mod set them)
    return SH3MOD_OK;
}

#define QUERY_PROLOGUE(needMission)                 \
    int err;                                        \
    ModRecord *mod = Caller(&err);                  \
    if (!mod)                                       \
        return err;                                 \
    if ((needMission) && !g_inMission)              \
        return SH3MOD_E_STATE;

int SH3MOD_CALL Api_GetTime(SH3Time *out)
{
    QUERY_PROLOGUE(true)
    return FillOut(mod, "GetTime", out, Game().GetTime);
}

SH3Unit SH3MOD_CALL Api_GetPlayerUnit(void)
{
    int err;
    if (!Caller(&err) || !g_inMission)
        return SH3_NO_UNIT;
    return Game().PlayerUnit();
}

SH3Unit SH3MOD_CALL Api_UnitFirst(void)
{
    int err;
    if (!Caller(&err) || !g_inMission)
        return SH3_NO_UNIT;
    return Game().UnitFirst();
}

SH3Unit SH3MOD_CALL Api_UnitNext(SH3Unit unit)
{
    int err;
    if (!Caller(&err) || !g_inMission || unit == SH3_NO_UNIT)
        return SH3_NO_UNIT;
    return Game().UnitNext(unit);
}

int SH3MOD_CALL Api_GetUnit(SH3Unit unit, SH3UnitInfo *out)
{
    QUERY_PROLOGUE(true)
    if (!out || out->size < sizeof(SH3UnitInfo))
        return ApiError(mod, "GetUnit", SH3MOD_E_INVALID);
    SH3UnitInfo full;
    memset(&full, 0, sizeof(full));
    full.size = sizeof(full);
    int r = Game().GetUnit(unit, &full);
    if (r != SH3MOD_OK)
        return r;
    sh3u32 size = out->size;
    memcpy(out, &full, sizeof(full));
    out->size = size;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetContact(sh3i32 index, SH3Contact *out)
{
    QUERY_PROLOGUE(true)
    if (!out || out->size < sizeof(SH3Contact) || index < 0)
        return ApiError(mod, "GetContact", SH3MOD_E_INVALID);
    SH3Contact full;
    memset(&full, 0, sizeof(full));
    full.size = sizeof(full);
    int r = Game().GetContact(index, &full);
    if (r != SH3MOD_OK)
        return r;
    sh3u32 size = out->size;
    memcpy(out, &full, sizeof(full));
    out->size = size;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetCamera(SH3CameraState *out)
{
    QUERY_PROLOGUE(false)
    return FillOut(mod, "GetCamera", out, Game().GetCamera);
}

// The host's own fields of the environment query (0.2): the weather provider and its report values.
void EnvironmentHost(SH3Environment *e)
{
    e->weatherProvider = g_roleOwned[SH3OV_WEATHER] ? 1 : 0;
    if (WeatherReport(&e->airTemperature, &e->waterTemperature, &e->pressure))
        e->reportMask = SH3WS_REPORT;
}

int SH3MOD_CALL Api_GetEnvironment(SH3Environment *out)
{
    QUERY_PROLOGUE(true)
    return FillOut(mod, "GetEnvironment", out, Game().GetEnvironment, (sh3u32)offsetof(SH3Environment, nearLand),
                   EnvironmentHost);
}

int SH3MOD_CALL Api_GetGridName(double lon, double lat, char *buffer, sh3u32 size)
{
    QUERY_PROLOGUE(false)
    if (!buffer || !size)
        return ApiError(mod, "GetGridName", SH3MOD_E_INVALID);
    buffer[0] = 0;
    return Game().GridName(lon, lat, buffer, size);
}

int SH3MOD_CALL Api_GetUserFolder(char *buffer, sh3u32 size)
{
    QUERY_PROLOGUE(false)
    const char *p = Game().UserFolder();
    if (!p)
        return SH3MOD_E_STATE;
    int r = CopyString(buffer, size, p);
    return r == SH3MOD_OK ? r : ApiError(mod, "GetUserFolder", r);
}

int SH3MOD_CALL Api_GetProfileFolder(char *buffer, sh3u32 size)
{
    QUERY_PROLOGUE(false)
    const char *p = Game().ProfileFolder();
    if (!p)
        return SH3MOD_E_STATE;
    int r = CopyString(buffer, size, p);
    return r == SH3MOD_OK ? r : ApiError(mod, "GetProfileFolder", r);
}

int SH3MOD_CALL Api_ReadConfig(const char *path, const char *section, const char *key, const char *def, char *buffer,
                               sh3u32 size)
{
    QUERY_PROLOGUE(false)
    if (!SafeRelativePath(path) || !section || !key || !buffer || !size)
        return ApiError(mod, "ReadConfig", SH3MOD_E_INVALID);
    char full[MAX_PATH * 2];
    GamePath(full, sizeof(full), path);
    buffer[0] = 0;
    if (GetFileAttributesA(full) == INVALID_FILE_ATTRIBUTES) {
        if (def)
            return CopyString(buffer, size, def) == SH3MOD_OK ? SH3MOD_E_NOTFOUND : ApiError(mod, "ReadConfig", SH3MOD_E_INVALID);
        return SH3MOD_E_NOTFOUND;
    }
    GetPrivateProfileStringA(section, key, def ? def : "", buffer, size, full);
    return SH3MOD_OK;
}

// The crash note: names the mod whose code was running, then lets the crash go on (Windows Error Reporting still
// writes its dump).
LONG WINAPI CrashFilter(EXCEPTION_POINTERS *info)
{
    if (s_log) {
        if (s_current)
            fprintf(s_log, "CRASH (exception %08lX) while mod '%s' was running\r\n",
                    info && info->ExceptionRecord ? (unsigned long)info->ExceptionRecord->ExceptionCode : 0ul,
                    s_current->id);
        else
            fprintf(s_log, "CRASH (exception %08lX) in the game's own code (no mod code was running)\r\n",
                    info && info->ExceptionRecord ? (unsigned long)info->ExceptionRecord->ExceptionCode : 0ul);
        fflush(s_log);
    }
    return s_prevFilter ? s_prevFilter(info) : EXCEPTION_CONTINUE_SEARCH;
}
} // namespace

// ------------------------------------------------------------------------------------------- shared with the host's other files (ModInternal.h)
// The calling mod of an API function, or 0 with the reason in *err.
ModRecord *Caller(int *err)
{
    if (GetCurrentThreadId() != g_mainThread) {
        *err = SH3MOD_E_THREAD;
        return 0;
    }
    if (!s_current) {
        *err = SH3MOD_E_STATE;
        return 0;
    }
    *err = SH3MOD_OK;
    return s_current;
}

int ApiError(ModRecord *mod, const char *function, int err)
{
    if (mod && mod->errors < 50) {
        mod->errors++;
        char line[160];
        _snprintf(line, sizeof(line) - 1, "API error %d in %s", err, function);
        line[sizeof(line) - 1] = 0;
        ModLog(mod, line);
    }
    return err;
}

int CopyString(char *buffer, sh3u32 size, const char *text)
{
    if (!buffer || !size)
        return SH3MOD_E_INVALID;
    size_t n = strlen(text);
    if (n + 1 > size) {
        buffer[0] = 0;
        return SH3MOD_E_INVALID;
    }
    memcpy(buffer, text, n + 1);
    return SH3MOD_OK;
}

// A path inside the game folder: relative, no drive, no ".." component.
bool SafeRelativePath(const char *path)
{
    if (!path || !path[0] || path[0] == '\\' || path[0] == '/' || strchr(path, ':'))
        return false;
    const char *p = path;
    while (*p) {
        const char *end = p;
        while (*end && *end != '\\' && *end != '/')
            end++;
        if (end - p == 2 && p[0] == '.' && p[1] == '.')
            return false;
        p = *end ? end + 1 : end;
    }
    return strlen(path) < MAX_PATH;
}

void GamePath(char *out, size_t size, const char *relative)
{
    _snprintf(out, size - 1, "%s%s", g_exeDir, relative);
    out[size - 1] = 0;
    for (char *c = out; *c; c++)
        if (*c == '/')
            *c = '\\';
}

const SH3ModApi g_api = {
    sizeof(SH3ModApi),
    SH3MOD_API_VERSION,
    sizeof(void *) == 8 ? "SH3-RE x64" : "SH3-RE x86",
    Api_OnEvent,
    Api_Log,
    Api_GetModFolder,
    Api_GetGameFolder,
    Api_IsMainThread,
    Api_GetTime,
    Api_GetPlayerUnit,
    Api_UnitFirst,
    Api_UnitNext,
    Api_GetUnit,
    Api_GetContact,
    Api_GetCamera,
    Api_GetGridName,
    Api_GetUserFolder,
    Api_GetProfileFolder,
    Api_ReadConfig,
    Api_PostCommand,
    Api_GetCommandId,
    Api_CapTimeCompression,
    Api_RadioMessage,
    Api_CrewMessage,
    Api_DrawString,
    Api_DrawRect,
    Api_DrawLine,
    Api_LoadImageFile,
    Api_DrawImage,
    Api_BindKey,
    Api_PlaySoundFile,
    Api_SetGameOption,
    Api_GetGameOption,
    Api_LogFile,
    Api_GetLockedTarget,
    Api_PutSaveData,                        // WP5 (ModSave.cpp)
    Api_GetSaveData,
    Api_OnFilter,                           // WP6 (ModConflicts.cpp, ModTunables.cpp)
    Api_ClaimOverride,
    Api_ReleaseOverride,
    Api_SetTunable,
    Api_GetTunable,
    Api_GetEnvironment,                     // step 2
    Api_SetWeather,                         // 0.2, step 3 (ModWeather.cpp)
    Api_Draw3DLines,                        // 0.2, step 3 (ModActions.cpp)
    Api_Draw3DQuads,
    Api_Draw3DSprites,
    Api_UnitHold,                           // 0.3, step 7 (ModUnits.cpp)
    Api_UnitWeaponsHold,
    Api_UnitOrder,
    Api_UnitRelease,
    Api_GroupSetLeader,
    Api_GetUnitControl,
    Api_GetUnitDetails,
    Api_GroupMember,
    Api_RegisterUiControl,                  // 0.3, step 7 (ModPresent.cpp)
    Api_SetUiControl,
    Api_SpawnProp,
    Api_MoveProp,
    Api_RemoveProp,
    Api_SetUnitData,                        // 0.3, step 7 (ModUnits.cpp)
    Api_GetUnitData,
    Api_GetRandom,                          // 0.4, step 5A (ModRandom.cpp)
    Api_GetRound,                           // (ModRounds.cpp)
    Api_SetRoundData,
    Api_GetRoundData,
    Api_GetCareer,                          // (ModCareer.cpp)
    Api_PutCareerData,
    Api_GetCareerData,
    Api_GetAIContact,                       // (ModUnits.cpp)
    Api_GetAIState,
    Api_SeaHeight,                          // 0.5, step 5B (ModWeather.cpp)
    Api_GetSeaPatch,
    Api_GetOptics,                          // (ModActions.cpp, 5B)
    Api_RequestSceneTexture,                // 0.7, 5C (ModActions.cpp)
    Api_GetSceneTexture,
    Api_CreateShader,                       // (5C C3, ModActions.cpp)
    Api_DestroyShader,
    Api_SetShaderConstants,
    Api_DrawShaded,
    Api_QuerySkyVisibility,                 // (5C C4, ModActions.cpp)
    Api_GetSensor,                          // (5D D1, ModUnits.cpp)
    Api_SpawnAirStrike,                     // (5D D3, ModAirStrike.cpp)
    Api_UnitSetTarget,                      // (5E E2, ModUnits.cpp)
    Api_UnitDropCharges,
    Api_UnitThrowCharges,
    Api_UnitFireHedgehog,
    Api_UnitStarShell,
    Api_UnitLeaveFormation,
    Api_UnitReleaseBombs,
    Api_UnitOrders,
    Api_GroupTask,
    Api_UnitFireGuns,
    Api_UnitFlyTo,
    Api_GetZone,                            // (5E E3, ModDamage.cpp)
    Api_SetZoneState,
    Api_SinkUnit,
    Api_SpawnGroup,                         // (5F F2, ModCampaign.cpp)
    Api_RemoveGroup,
    Api_SetRoute,
    Api_GetRandomGroup,
    Api_GetCrewMember,                      // (5G G1, ModCrew.cpp)
    Api_GetCrewCompartment,
    Api_GetCrewItem,
    Api_SetCrewState,
    Api_SetCrewHealth,
    Api_SetOxygen,
    Api_MoveCrew, Api_GetCareerPatrol, Api_GetSunkShip, Api_GetDestroyedUnit, Api_SetRenown, Api_AwardMedal,
    Api_SetPatrolGrid, Api_SetFlotilla, Api_GetRadioState, Api_GetRadioLog, Api_ReportContact,
    Api_GetTimeCompression,
    Api_GetSituation,                       // (5I I1, ModMusic.cpp)
    Api_GetEventView,                       // (5I I2, ModCamera.cpp)
    Api_GetBoatState, Api_GetMenuString, Api_QueueCrewOrder,   // (step 8 WP6, ModActions.cpp)
    Api_UpdateTexture, Api_GetEnvColorTable, Api_SetEnvColorTable,   // (step 8 WP7, ModActions.cpp)
};

CurrentScope::CurrentScope(ModRecord *mod) : saved(s_current) { s_current = mod; }
CurrentScope::~CurrentScope() { s_current = saved; }

ModRecord *Current() { return s_current; }
const char *CurrentModId() { return s_current ? s_current->id : 0; }
int ModCount() { return g_modCount; }

void Raise(int eventId, const void *payload)
{
    if (eventId <= 0 || eventId >= SH3EV_COUNT_)
        return;
    RaiseScope raising;                         // (a handler registered meanwhile joins after the raise)
    std::vector<Handler> &list = s_handlers[eventId];
    size_t n = list.size();
    for (size_t i = 0; i < n && i < list.size(); i++) {
        Handler h = list[i];
        if (!h.mod->active)
            continue;
        CurrentScope scope(h.mod);
        h.fn(h.user, payload);
    }
}

void RaiseFromMinor(int eventId, const void *payload, unsigned minor)
{
    if (eventId <= 0 || eventId >= SH3EV_COUNT_)
        return;
    RaiseScope raising;
    std::vector<Handler> &list = s_handlers[eventId];
    size_t n = list.size();
    for (size_t i = 0; i < n && i < list.size(); i++) {
        Handler h = list[i];
        if (!h.mod->active || (h.mod->info.apiVersion >> 16) != SH3MOD_API_VERSION_MAJOR
            || (h.mod->info.apiVersion & 0xFFFF) < minor)
            continue;
        CurrentScope scope(h.mod);
        h.fn(h.user, payload);
    }
}

void RaiseTo(ModRecord *mod, int eventId, const void *payload)
{
    if (eventId <= 0 || eventId >= SH3EV_COUNT_ || !mod || !mod->active)
        return;
    RaiseScope raising;
    std::vector<Handler> &list = s_handlers[eventId];
    size_t n = list.size();
    for (size_t i = 0; i < n && i < list.size(); i++) {
        Handler h = list[i];
        if (h.mod != mod)
            continue;
        CurrentScope scope(h.mod);
        h.fn(h.user, payload);
    }
}

void RemoveHandlersOf(ModRecord *mod)
{
    for (int e = 0; e < SH3EV_COUNT_; e++) {
        std::vector<Handler> &list = s_handlers[e];
        for (size_t i = list.size(); i > 0; i--)
            if (list[i - 1].mod == mod)
                list.erase(list.begin() + (i - 1));
        g_eventHandlers[e] = (int)list.size();
    }
}

void OpenLog()
{
    if (s_log)
        return;
    char path[MAX_PATH + 16];
    _snprintf(path, sizeof(path) - 1, "%sSH3Mods.log", g_exeDir);
    path[sizeof(path) - 1] = 0;
    s_log = fopen(path, "wb");
    if (s_log) {
        char stamp[32] = "";
        time_t t = time(0);
        struct tm *lt = localtime(&t);
        if (lt)
            strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", lt);
        fprintf(s_log, "SH3-RE mods log, %s, API %d.%d, %s\r\n", stamp, SH3MOD_API_VERSION_MAJOR,
                SH3MOD_API_VERSION_MINOR, g_api.gameBuild);
        fflush(s_log);
    }
}

void HostLog(const char *fmt, ...)
{
    if (!s_log)
        return;
    char text[700];
    va_list a;
    va_start(a, fmt);
    _vsnprintf(text, sizeof(text) - 1, fmt, a);
    va_end(a);
    text[sizeof(text) - 1] = 0;
    fprintf(s_log, "[host] %s\r\n", text);
    fflush(s_log);
}

void ModLog(ModRecord *mod, const char *text)
{
    if (!s_log)
        return;
    // one line: strip line breaks the mod may have put in
    char line[700];
    size_t n = 0;
    for (const char *p = text; *p && n < sizeof(line) - 1; p++)
        line[n++] = (*p == '\r' || *p == '\n') ? ' ' : *p;
    line[n] = 0;
    fprintf(s_log, "[%s] %s\r\n", mod ? mod->id : "?", line);
    fflush(s_log);
}

void InstallCrashNote()
{
    if (s_filterInstalled)
        return;
    s_prevFilter = SetUnhandledExceptionFilter(CrashFilter);
    s_filterInstalled = true;
}

void RemoveCrashNote()
{
    if (!s_filterInstalled)
        return;
    SetUnhandledExceptionFilter(s_prevFilter);
    s_filterInstalled = false;
    if (s_log) {
        fclose(s_log);
        s_log = 0;
    }
}

const char *EventName(int id) { return id > 0 && id < kKnownEvents ? kEventNames[id] : 0; }
} // namespace sh3mod

// ---- the DLLs' route to the host (ModFilterHooks.h, MOD_API_STEP2_WORKPLAN.md WP1): a fixed block, never null, so
// a DLL looks it up once; with no mods its counts stay 0 and its hooks never call in.
namespace
{
float LinkF32(int f, const void *c, float v) { return sh3mod::FilterF32(f, c, v); }
double LinkF64(int f, const void *c, double v) { return sh3mod::FilterF64(f, c, v); }
sh3i32 LinkI32(int f, const void *c, sh3i32 v) { return sh3mod::FilterI32(f, c, v); }
void LinkValue(int f, const void *c, void *v, size_t n) { sh3mod::FilterValue(f, c, v, n); }
void LinkRaise(int id, const void *payload)
{
    if (id == SH3EV_AI_STATE)               // (5E E2: the sim reports the state each frame; raised on a change)
        sh3mod::AIStateReport((const SH3EvAIState *)payload);
    else if (id == SH3EV_MUSIC_CHANGED)     // (5I I1: SH3Sound tells each track's start; kept for GetSituation)
        sh3mod::MusicStarted((const SH3EvMusicChanged *)payload);
    else
        sh3mod::Raise(id, payload);
}
int LinkOverride(int role, int call, const void *c, void *out) { return sh3mod::OverrideCall(role, call, c, out); }
int LinkUnitControl(sh3u32 unit, SH3ModUnitControl *out) { return sh3mod::UnitControlOf(unit, out); }
void LinkUnitDone(sh3u32 unit, sh3u32 what) { sh3mod::UnitDone(unit, what); }
sh3u32 LinkRound(const void *ammo, int kind, sh3u32 owner) { return sh3mod::RoundOf(ammo, kind, owner); }
void LinkRoundGone(const void *ammo) { sh3mod::RoundGone(ammo); }
double LinkTunable(int index, double def) { return sh3mod::TunableValue(index, def); }
void LinkSkyLayer(void *camera, void *dome, const void *transform) { sh3mod::SkyLayer(camera, dome, transform); }
int LinkUnitCommand(sh3u32 unit, SH3ModUnitCommand *out) { return sh3mod::UnitCommandOf(unit, out); }
int LinkOverrideAt(int role, const SH3ModOverrideMatch *m, int call, const void *c, void *out)
{
    return sh3mod::OverrideCallAt(role, m, call, c, out);
}
const SH3ModHostLink s_hostLink = { sizeof(SH3ModHostLink), SH3MOD_HOST_LINK_VERSION, sh3mod::g_filterCount,
                                    sh3mod::g_eventHandlers, LinkF32, LinkF64, LinkI32, LinkValue, LinkRaise,
                                    sh3mod::g_roleOwned, LinkOverride,
                                    &sh3mod::g_unitControls, LinkUnitControl, LinkUnitDone, LinkOverrideAt,
                                    &sh3mod::g_rounds, LinkRound, LinkRoundGone, &sh3mod::g_tunablesSet, LinkTunable,
                                    LinkSkyLayer, &sh3mod::g_unitCommands, LinkUnitCommand };
}

extern "C" __declspec(dllexport) const SH3ModHostLink *__cdecl SH3Mod_GetHost()
{
    return &s_hostLink;
}
