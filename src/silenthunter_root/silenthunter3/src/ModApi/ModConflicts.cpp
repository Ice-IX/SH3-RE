// ModConflicts.cpp -- when mods hook the same thing (docs/modernization/MOD_API_STEP1_WORKPLAN.md WP6, design section
// 10): the filters with their combine rules, the override claims with scopes and delegation, the declarations of
// SH3ModInfo (conflicts, after, requiresOff) and the startup conflict report in SH3Mods.log.  Host side only.
//
// Step 1 has the machinery and the tables (the hook table of filters and roles); the game hooks come with the
// moon-mod filters (step 2) and the weather provider (step 3).  A hook that exists marks itself present
// (SetHookPresent); until then registering for it answers SH3MOD_E_UNSUPPORTED.
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3ModOverrideMatch (5A)
#include "../Stability/IniValue.h"         // StabSwitchValue: the ini's switch rules (no CRT, no other include)
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>
#include <map>
#include <string>
#include <vector>

namespace sh3mod
{
bool g_inMissionStart = false;
unsigned char g_roleOwned[SH3OV_COUNT_];    // (ModFilterHooks.h's SH3MOD_OWNED; UpdateRoleOwned)

namespace
{
struct FilterDef {
    int id;
    const char *name;
    int rule;
    bool presentation;
    const char *value;                      // the hook's value type ("float", "double", "int", a struct), or 0: this
    const char *context;                    // build has no game hook yet; the context struct ("-": none)
};
// The hook table's filters (design 5.2 and 10.2).
const FilterDef kFilters[] = {
    { SH3F_AMBIENT_LIGHT, "AMBIENT_LIGHT", SH3FR_MULTIPLY, false, "float", 0 },                     // SH3Sim _SimMan::Update
    { SH3F_LIGHT_COLOR, "LIGHT_COLOR", SH3FR_CHAIN, false, "SH3LightColor", "SH3CtxLight" },        // EnvSim SEnvMgr::Update
    { SH3F_MOON_PHASE, "MOON_PHASE", SH3FR_REPLACE, false, "float", "SH3CtxMoon" },                 // EnvSim SEnvMgr (sky update)
    { SH3F_ENV_COLOR, "ENV_COLOR", SH3FR_CHAIN, false, "sh3u32", "SH3CtxEnvColor" },               // EnvSim EnvColors::GetColor
    { SH3F_CREW_FOG_DISTANCE_OBJECT, "CREW_FOG_DISTANCE_OBJECT", SH3FR_MULTIPLY, false, "float", "SH3CtxFog" },   // EnvSim SEnvMgr::Update
    { SH3F_CREW_FOG_DISTANCE_SEA, "CREW_FOG_DISTANCE_SEA", SH3FR_MULTIPLY, false, "float", "SH3CtxFog" },         // EnvSim SEnvMgr::Update
    { SH3F_SENSOR_RANGE, "SENSOR_RANGE", SH3FR_MULTIPLY, false, "float", "SH3CtxSensor" },   // sh3.exe CSensorsCtl::Detect, SH3Sim cmdr_AIFight::Detect
    { SH3F_CRASH_DIVE_DEPTH, "CRASH_DIVE_DEPTH", SH3FR_MIN, false, "float", "SH3CtxCrashDive" },   // sh3.exe SubCmd::ExecuteCmd
    { SH3F_GROUP_SPACING, "GROUP_SPACING", SH3FR_MULTIPLY, false, "float", "SH3CtxGroup" },      // SimData CUnitGroup::ArrangeGroupUnits
    { SH3F_GROUP_SLOT, "GROUP_SLOT", SH3FR_CHAIN, false, "SH3GroupSlot", "SH3CtxGroupSlot" },  // SimData CUnitGroup::ArrangeGroupUnits
    { SH3F_WEATHER_TRANSITION, "WEATHER_TRANSITION", SH3FR_CHAIN, false, "SH3Weather", "SH3CtxWeather" },   // EnvSim SEnvMgr::Animate
    { SH3F_LIGHTNING, "LIGHTNING", SH3FR_CHAIN, false, "sh3i32", "SH3CtxLightning" },             // EnvSim SEnvMgr::Update
    { SH3F_CLOUD_TEXTURE, "CLOUD_TEXTURE", SH3FR_CHAIN, true, "char[128]", "SH3CtxCloudTexture" }, // EnvSim Clouds::Action
    { SH3F_ENV_PROFILE, "ENV_PROFILE", SH3FR_REPLACE, false, "sh3i32", "SH3CtxEnvProfile" },   // sh3.exe CGameSim::LoadScene / LoadMuseumScene
    { SH3F_PRECIP_RENDER, "PRECIP_RENDER", SH3FR_CHAIN, true, "SH3PrecipRender", "SH3CtxPrecipRender" },   // EnvSim Rain::BeforeRender (step 3)
    { SH3F_REPORT_TEXT, "REPORT_TEXT", SH3FR_CHAIN, true, "char[4096]", "SH3CtxReport" },   // sh3.exe CRadioReports::Report, SendPatrolReport, FormatContactReport (step 3)
    { SH3F_AMBIENT_VOLUME, "AMBIENT_VOLUME", SH3FR_MULTIPLY, true, "float", "SH3CtxAmbientVolume" },   // SH3Sound SdAmbient::SetVolume, Action
    { SH3F_TEXTURE_LOAD, "TEXTURE_LOAD", SH3FR_CHAIN, true, "sh3u32", "SH3CtxTextureLoad" },   // Kernel sTexture::Load (0.13)
    { SH3F_FILE_OPEN, "FILE_OPEN", SH3FR_CHAIN, true, 0, 0 },
    { SH3F_WAVE_PARAMS, "WAVE_PARAMS", SH3FR_CHAIN, false, "SH3WaveParams", "SH3CtxWaveParams" },   // EnvSim SEnvMgr::UpdateWaves (5B)
    { SH3F_GAME_LENS_EFFECT, "GAME_LENS_EFFECT", SH3FR_CHAIN, true, "SH3LensEffect", "SH3CtxLensEffect" },   // sh3.exe CGameSim::DrawMuseum (5B)
    { SH3F_STARS, "STARS", SH3FR_CHAIN, true, "float", "SH3CtxStars" },                             // EnvSim EnvSim::BeforeRender (5B)
    { SH3F_CLOUD_LIGHT, "CLOUD_LIGHT", SH3FR_CHAIN, true, "SH3CloudLight", "SH3CtxCloudLight" },    // EnvSim Clouds::BeforeRender (5B)
    { SH3F_SUN_VISIBILITY, "SUN_VISIBILITY", SH3FR_CHAIN, true, "SH3SunVisibility", "SH3CtxSunVisibility" },   // sh3.exe CGameSim::DrawMuseum (5B)
    { SH3F_LIGHTNING_STRIKE, "LIGHTNING_STRIKE", SH3FR_CHAIN, true, "SH3LightningStrike", "SH3CtxLightningStrike" },   // EnvSim Flash::Action (5B)
    { SH3F_SENSOR_AVAILABLE, "SENSOR_AVAILABLE", SH3FR_CHAIN, false, "sh3i32", "SH3CtxSensorAvailable" },
    { SH3F_SONAR_PING, "SONAR_PING", SH3FR_CHAIN, true, "SH3SonarPing", "SH3CtxSonarPing" },   // SH3Sound SdDetect::Action (5D D1)
    { SH3F_CONTACT_REPORT, "CONTACT_REPORT", SH3FR_CHAIN, false, "SH3ContactReport", "SH3CtxContactReport" },
    { SH3F_TORPEDO_FAILURE, "TORPEDO_FAILURE", SH3FR_CHAIN, false, "SH3TorpedoPistol", "SH3CtxTorpedoFailure" },   // SH3Sim amun_Torpedo::Init (5D D2)
    { SH3F_RELOAD_TIME, "RELOAD_TIME", SH3FR_CHAIN, false, "float", "SH3CtxReloadTime" },
    { SH3F_AIRSTRIKE_ODDS, "AIRSTRIKE_ODDS", SH3FR_CHAIN, false, "float", "SH3CtxAirStrikeOdds" },   // sh3.exe MisFight.cpp (5D D3)
    { SH3F_AI_ORDER, "AI_ORDER", SH3FR_CHAIN, false, "SH3AIOrderEntry", "SH3CtxAIOrder" },   // SH3Sim cmdr_AIShip::Navigate (5E E2)
    { SH3F_UNIT_MAX_SPEED, "UNIT_MAX_SPEED", SH3FR_MIN, false, "float", "SH3CtxUnitMaxSpeed" },   // SH3Sim cmdr_AIShip::Navigate (5E E2)
    { SH3F_DAMAGE, "DAMAGE", SH3FR_MULTIPLY, false, "float", "SH3CtxDamage" },   // SH3Collisions HitDamage, CrashDamage (5E E3)
    { SH3F_COLLISION_DAMAGE, "COLLISION_DAMAGE", SH3FR_MULTIPLY, false, "float", "SH3CtxCollision" },   // SH3Collisions OnCollision, OnImpact (5E E3)
    { SH3F_SPAWN, "SPAWN", SH3FR_CHAIN, false, "sh3i32", "SH3CtxSpawn" },   // sh3.exe SpawnUnits, UpdateUnits (5F F2)
    { SH3F_CREW_FATIGUE, "CREW_FATIGUE", SH3FR_MULTIPLY, false, "float", "SH3CtxCrewFatigue" },   // sh3.exe CPageBarracks::AddFatigue2, ShowWatchCrew (5G G1)
    { SH3F_CREW_MORALE, "CREW_MORALE", SH3FR_MULTIPLY, false, "float", "SH3CtxCrewMorale" },   // sh3.exe CPageBarracks::Train (5G G1)
    { SH3F_CREW_EFFICIENCY, "CREW_EFFICIENCY", SH3FR_MULTIPLY, false, "float", "SH3CtxCrewEfficiency" },   // sh3.exe CPageBarracks::GetSkill (5G G1)
    { SH3F_REPAIR_TIME, "REPAIR_TIME", SH3FR_MULTIPLY, false, "float", "SH3CtxRepairTime" },   // sh3.exe CPageBarracks repairs and the damage view (5G G1)
    { SH3F_RENOWN, "RENOWN", SH3FR_MULTIPLY, false, "float", "SH3CtxRenown" },   // sh3.exe CGameInfo::UpdateRenownInPatrol (5G G2)
    { SH3F_PROMOTION, "PROMOTION", SH3FR_CHAIN, false, "sh3i32", "SH3CtxPromotion" },   // sh3.exe StartNewPatrol (5G G2)
    { SH3F_MEDAL, "MEDAL", SH3FR_CHAIN, false, "sh3i32", "SH3CtxCrewMedal" },   // sh3.exe StartNewPatrol (5G G2)
    { SH3F_PATROL_ORDERS, "PATROL_ORDERS", SH3FR_CHAIN, false, "sh3i32", "SH3PatrolOrders" },   // sh3.exe UpdateCareerRank (5G G2)
    { SH3F_REFIT_TIME, "REFIT_TIME", SH3FR_MULTIPLY, false, "float", "SH3CtxRefit" },   // sh3.exe UpdatePortDate (5G G2)
    { SH3F_RADIO_MESSAGE, "RADIO_MESSAGE", SH3FR_CHAIN, false, "char[4096]", "SH3CtxRadioMessage" },   // sh3.exe CRadioReports::ShowRadioMessage (5H H1)
    { SH3F_PLAYER_REPORT, "PLAYER_REPORT", SH3FR_CHAIN, false, "sh3i32", "SH3CtxPlayerReport" },   // sh3.exe CRadioReports::SendPatrolReport (5H H1)
    { SH3F_TC_CAUSE, "TC_CAUSE", SH3FR_MIN, false, "float", "SH3CtxTcCause" },   // sh3.exe ModTcCause (Game.cpp), every SetTimeCompr cause (5H H2)
    { SH3F_CAMERA, "CAMERA", SH3FR_CHAIN, true, "SH3CameraParams", "SH3CtxCamera" },   // CameraBehavior CCameraParams::Apply (5I I2)
    { SH3F_SEA_TILE_SCALE, "SEA_TILE_SCALE", SH3FR_CHAIN, true, "SH3SeaTileScale", "SH3CtxSeaTileScale" },   // sh3.exe CWaterObject::RenderReflection (0.13)
    { SH3F_SCENE_LIGHT, "SCENE_LIGHT", SH3FR_CHAIN, true, "SH3SceneLight", "SH3CtxSceneLight" },   // Kernel ActivateLight (0.13)
    { SH3F_PARTICLE_OPACITY, "PARTICLE_OPACITY", SH3FR_CHAIN, true, "float", "SH3CtxParticleOpacity" },   // Particles ParticleGenerator::Action (0.13)
    { SH3F_DETECTION_PARAMS, "DETECTION_PARAMS", SH3FR_CHAIN, false, "SH3DetectionParams", "SH3CtxSensor" },   // SH3Sim cmdr_AIFight::Detect (0.13)
    { SH3F_CREW_SENSOR_PARAMS, "CREW_SENSOR_PARAMS", SH3FR_CHAIN, false, "SH3CrewSensorParams", "SH3CtxSensor" },   // sh3.exe CSensorsCtl::Detect (0.13)
    { SH3F_UNIT_STEP, "UNIT_STEP", SH3FR_CHAIN, false, "SH3UnitStep", "SH3CtxUnitStep" },   // SH3Sim CSimUnitBase::Update (0.13)
    { SH3F_CRUSH_DEPTH, "CRUSH_DEPTH", SH3FR_CHAIN, false, "float", "SH3CtxCrushDepth" },   // SH3Collisions ColisionableObject::CrashDamage (0.13)
    { SH3F_RAIN_FALL_SPEED, "RAIN_FALL_SPEED", SH3FR_CHAIN, true, "float", "SH3CtxRainFallSpeed" },   // EnvSim Rain::Action (0.13)
    { SH3F_WEATHER_DUE, "WEATHER_DUE", SH3FR_CHAIN, false, "sh3i32", "SH3CtxWeatherDue" },   // EnvSim SEnvMgr::Animate (0.13)
    { SH3F_WEATHER_START, "WEATHER_START", SH3FR_CHAIN, false, "SH3Weather", "SH3CtxWeather" },   // EnvSim SEnvMgr::Animate (0.13)
    { SH3F_WIND_TARGET, "WIND_TARGET", SH3FR_CHAIN, false, "float", "SH3CtxWindTarget" },   // EnvSim SEnvMgr::Animate (0.13)
    { SH3F_AIRSTRIKE_SIZE, "AIRSTRIKE_SIZE", SH3FR_CHAIN, false, "sh3i32", "SH3AirPair" },   // SH3Sim SubTorpedoSys::Reload, Cannon, KGun, Hedgehog (5D D2)   // sh3.exe AddContact, ReportContact, CTDC::Observe (5D D1)   // sh3.exe CSensorsCtl::UpdateSensorStates, SH3Sim cmdr_AIFight::Detect (5D D1)
};
const char *const kRuleNames[] = { "", "multiply", "min", "max", "chain", "replace" };

struct RoleDef {
    int id;
    const char *name;
    sh3u32 scopes;                          // the SH3SCOPE_* fields a claim may use
    bool presentation;
    const char *callbacks;                  // the callbacks struct of the game's hook, or 0: no hook in this build
    sh3u32 callbacksMin;                    // the smallest callbacks size a claim may pass
};
// The hook table's override roles (design 5.3).
const RoleDef kRoles[] = {
    { SH3OV_WEATHER, "WEATHER", 0, false, "SH3WeatherProvider", (sh3u32)offsetof(SH3WeatherProvider, Release) },   // EnvSim SEnvMgr::Animate (step 3)
    { SH3OV_CAMPAIGN, "CAMPAIGN", 0, false, "SH3CampaignProvider", (sh3u32)offsetof(SH3CampaignProvider, Release) },   // sh3.exe CGameInfo::LoadMission, CMisUnitsConfig; MissionEngine (5F F1)
    { SH3OV_UNIT_AI, "UNIT_AI", SH3SCOPE_SIDE | SH3SCOPE_CLASS | SH3SCOPE_UNITS, false, "SH3UnitAIProvider", (sh3u32)offsetof(SH3UnitAIProvider, Release) },   // SH3Sim cmdr_AIShip (5E E1)
    { SH3OV_WEAPON_GUIDANCE, "WEAPON_GUIDANCE", SH3SCOPE_WEAPON | SH3SCOPE_SIDE | SH3SCOPE_UNITS, false, "SH3GuidanceProvider", (sh3u32)offsetof(SH3GuidanceProvider, Release) },   // SH3Sim amun_Torpedo, amun_DepthCharge, amun_Shell (5D D2)
    { SH3OV_SENSOR, "SENSOR", SH3SCOPE_SENSOR | SH3SCOPE_SIDE | SH3SCOPE_CLASS, false, "SH3SensorProvider", (sh3u32)offsetof(SH3SensorProvider, Release) },   // SH3Sim cmdr_AIFight::Detect, sh3.exe CSensorsCtl::Detect (5D D1)
    { SH3OV_DAMAGE, "DAMAGE", SH3SCOPE_SIDE | SH3SCOPE_CLASS, false, "SH3DamageProvider", (sh3u32)offsetof(SH3DamageProvider, Release) },   // SH3Collisions HitDamage, Action, DamageEffects::Flood (5E E3)
    { SH3OV_CREW, "CREW", 0, false, "SH3CrewProvider", (sh3u32)offsetof(SH3CrewProvider, Release) },   // sh3.exe CPageBarracks (5G G1)
    { SH3OV_CAREER, "CAREER", 0, false, "SH3CareerProvider", (sh3u32)offsetof(SH3CareerProvider, Release) },   // sh3.exe StartNewPatrol, CPageFinal::Message, UpdateCareerRank, CPageTransfer::CanTransfer (5G G2)
    { SH3OV_RADIO, "RADIO", 0, false, "SH3RadioProvider", (sh3u32)offsetof(SH3RadioProvider, Release) },   // sh3.exe CRadioReports, CRadioMessageList::Update, CMisUnitsConfig::UpdateRadioReports (5H H1)
    { SH3OV_AIRSTRIKE, "AIRSTRIKE", 0, false, "SH3AirStrikeProvider", (sh3u32)offsetof(SH3AirStrikeProvider, Release) },   // sh3.exe CMisUnitsConfig::UpdateAirStrikes (5D D3)
    { SH3OV_TC_POLICY, "TC_POLICY", 0, false, "SH3TcPolicyProvider", (sh3u32)offsetof(SH3TcPolicyProvider, Release) },   // sh3.exe ModTcCause, CGame::Action (5H H2)
    { SH3OV_MUSIC, "MUSIC", 0, true, "SH3MusicProvider", (sh3u32)offsetof(SH3MusicProvider, Release) },   // SH3Sound SdMusic::Action, StartLoad (5I I1)
    { SH3OV_CAMERA_DIRECTOR, "CAMERA_DIRECTOR", 0, true, "SH3CameraDirector", (sh3u32)offsetof(SH3CameraDirector, Release) },   // EventCamera CEventCamera::StartEvent, Action (5I I2)
};

bool s_filterPresent[SH3F_COUNT_];
bool s_rolePresent[SH3OV_COUNT_];

struct FilterHandler {
    ModRecord *mod;
    SH3FilterFn fn;
    void *user;
};
std::vector<FilterHandler> s_filters[SH3F_COUNT_];

void CountFilters()
{
    for (int f = 0; f < SH3F_COUNT_; f++)
        g_filterCount[f] = (unsigned char)(s_filters[f].size() < 255 ? s_filters[f].size() : 255);
}

std::vector<OverrideClaim> s_claims;
int s_nextClaim = 1;
unsigned s_claimGeneration = 1;             // changes with every claim and release: the owner cache's key (5A)

// OwnerFor's cache: per role, unit, weapon and sensor, the owning claim's id (0: none) of a claim generation.
struct OwnerKey {
    int role;
    SH3Unit unit;
    int weapon, sensor;
    bool operator<(const OwnerKey &o) const
    {
        if (role != o.role) return role < o.role;
        if (unit != o.unit) return unit < o.unit;
        if (weapon != o.weapon) return weapon < o.weapon;
        return sensor < o.sensor;
    }
};
std::map<OwnerKey, int> s_ownerCache;
unsigned s_ownerCacheGeneration = 0;
const size_t kOwnerCacheMax = 65536;        // (a long mission's units come and go: start again past this)

void ClaimsChanged() { s_claimGeneration++; }

std::vector<std::string> s_notes;           // for the conflict report
std::vector<std::string> s_warnings;        // for the startup message (also notes)
bool s_reportWritten = false;               // later notes go only to the log lines that come with them

const FilterDef *FindFilter(int id)
{
    for (size_t i = 0; i < sizeof(kFilters) / sizeof(kFilters[0]); i++)
        if (kFilters[i].id == id)
            return &kFilters[i];
    return 0;
}

const RoleDef *FindRole(int id)
{
    for (size_t i = 0; i < sizeof(kRoles) / sizeof(kRoles[0]); i++)
        if (kRoles[i].id == id)
            return &kRoles[i];
    return 0;
}

void VNote(std::vector<std::string> &list, const char *fmt, va_list ap)
{
    char line[512];
    _vsnprintf(line, sizeof(line) - 1, fmt, ap);
    line[sizeof(line) - 1] = 0;
    list.push_back(line);
}

// Do two claims of one role overlap?  Only where a field both restrict has different values do they not.
bool Overlap(const OverrideClaim &a, const OverrideClaim &b)
{
    sh3u32 both = a.mask & b.mask;
    if ((both & SH3SCOPE_SIDE) && a.side != b.side)
        return false;
    if ((both & SH3SCOPE_CLASS) && _stricmp(a.unitClass.c_str(), b.unitClass.c_str()) != 0)
        return false;
    if ((both & SH3SCOPE_WEAPON) && a.weapon != b.weapon)
        return false;
    if ((both & SH3SCOPE_SENSOR) && a.sensor != b.sensor)
        return false;
    if (both & SH3SCOPE_UNITS) {
        for (size_t i = 0; i < a.units.size(); i++)
            for (size_t k = 0; k < b.units.size(); k++)
                if (a.units[i] == b.units[k])
                    return true;
        return false;
    }
    return true;
}

std::string ScopeText(const OverrideClaim &c)
{
    if (!c.mask)
        return "everything";
    std::string t;
    char buf[64];
    if (c.mask & SH3SCOPE_SIDE) {
        sprintf(buf, "side %d", c.side);
        t += buf;
    }
    if (c.mask & SH3SCOPE_CLASS)
        t += (t.empty() ? "" : ", ") + std::string("class ") + c.unitClass;
    if (c.mask & SH3SCOPE_UNITS) {
        sprintf(buf, "%u unit(s)", (unsigned)c.units.size());
        t += (t.empty() ? "" : ", ") + std::string(buf);
    }
    if (c.mask & SH3SCOPE_WEAPON) {
        sprintf(buf, "weapon %d", c.weapon);
        t += (t.empty() ? "" : ", ") + std::string(buf);
    }
    if (c.mask & SH3SCOPE_SENSOR) {
        sprintf(buf, "sensor %d", c.sensor);
        t += (t.empty() ? "" : ", ") + std::string(buf);
    }
    return t;
}

bool InList(const char *const *list, const char *id)
{
    if (!list)
        return false;
    for (int i = 0; list[i] && i < 64; i++)
        if (!_stricmp(list[i], id))
            return true;
    return false;
}

template <class T> bool Finite(T v) { return v == v && v - v == v - v; }   // not NaN, not infinite

// The numeric filters (MULTIPLY, MIN, MAX; CHAIN and REPLACE work on numbers too).
template <class T> T RunNumeric(int id, const void *context, T original)
{
    const FilterDef *def = FindFilter(id);
    std::vector<FilterHandler> &list = s_filters[id];
    if (!def || list.empty() || (g_multiplayer && !def->presentation))   // (the game's own logic in multiplayer)
        return original;
    T result = original, product = 1;
    bool proposed = false;
    for (size_t i = 0; i < list.size(); i++) {
        FilterHandler h = list[i];          // (a copy: a handler may not change the list, but stay safe)
        T current = def->rule == SH3FR_MULTIPLY ? (T)(original * product) : result;
        T value = def->rule == SH3FR_MULTIPLY ? (T)1 : current;
        SH3FilterArgs args = { sizeof(SH3FilterArgs), id, context, &original, &current, &value };
        int r;
        {
            CurrentScope scope(h.mod);
            r = h.fn(h.user, &args);
        }
        if (r != SH3MOD_OK)
            continue;
        if (!Finite(value) || (def->rule == SH3FR_MULTIPLY && value < 0)) {
            ApiError(h.mod, def->name, SH3MOD_E_INVALID);   // (bounded per mod)
            continue;
        }
        switch (def->rule) {
        case SH3FR_MULTIPLY: product = (T)(product * value); break;
        case SH3FR_MIN: result = proposed && result < value ? result : value; proposed = true; break;
        case SH3FR_MAX: result = proposed && result > value ? result : value; proposed = true; break;
        default: result = value; break;
        }
    }
    // (a product of exactly 1 returns the game's value itself: a pass-through leaves even a signalling NaN's bits)
    if (def->rule != SH3FR_MULTIPLY)
        return result;
    if (product == (T)1)
        return original;
    T multiplied = (T)(original * product);
    return Finite(multiplied) ? multiplied : original;     // (factors each finite, their product too large)
}
} // namespace

// ------------------------------------------------------------------------------------------- notes, warnings
void ReportNote(const char *fmt, ...)
{
    if (s_reportWritten)
        return;
    va_list ap;
    va_start(ap, fmt);
    VNote(s_notes, fmt, ap);
    va_end(ap);
}

void StartupWarning(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    VNote(s_warnings, fmt, ap);
    va_end(ap);
    s_notes.push_back(s_warnings.back());
}

// (bug 11 of the 5I audit) not while a save's history is replayed (the run it replays could not either), nor while a
// multiplayer mission loads (g_multiplayer is set from its load on)
bool SimChangeAllowed()
{
    if (g_multiplayer || g_replaying)
        return false;
    return !g_inMission || g_inMissionStart;
}

// A role's callback runs (the host holds a reference to the claim): ClaimOverride and ReleaseOverride answer E_STATE.
int g_roleCalling = 0;
struct RoleCallScope {
    RoleCallScope() { g_roleCalling++; }
    ~RoleCallScope() { g_roleCalling--; }
};

// g_roleOwned: a role with a claim; a simulation role not in a multiplayer mission (the game's logic runs there), nor
// while one loads (g_multiplayer is set from the mission's load, MissionLoading, to its end).  After every claim and
// release, at each mission's load (5F), start and end (EvMission).
void UpdateRoleOwned()
{
    memset(g_roleOwned, 0, sizeof(g_roleOwned));
    for (size_t i = 0; i < s_claims.size(); i++) {
        const RoleDef *def = FindRole(s_claims[i].role);
        if (def && (def->presentation || !g_multiplayer))
            g_roleOwned[s_claims[i].role] = 1;
    }
}

void SetHookPresent(bool filter, int id)
{
    if (filter && id > 0 && id < SH3F_COUNT_)
        s_filterPresent[id] = true;
    else if (!filter && id > 0 && id < SH3OV_COUNT_)
        s_rolePresent[id] = true;
}

// ------------------------------------------------------------------------------------------- the API
int SH3MOD_CALL Api_OnFilter(sh3i32 filter, SH3FilterFn fn, void *user)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    const FilterDef *def = filter > 0 && filter < SH3F_COUNT_ ? FindFilter(filter) : 0;
    if (!def || !fn)
        return ApiError(mod, "OnFilter", SH3MOD_E_INVALID);
    if (!s_filterPresent[filter])
        return SH3MOD_E_UNSUPPORTED;
    if (!def->presentation && !(mod->info.flags & SH3MOD_AFFECTS_SIM))
        return ApiError(mod, "OnFilter", SH3MOD_E_PRESENTATION);
    if (!def->presentation && !SimChangeAllowed())
        return SH3MOD_E_STATE;
    std::vector<FilterHandler> &list = s_filters[filter];
    if (def->rule == SH3FR_REPLACE && !list.empty()) {
        HostLog("filter %s (replace): '%s' has it; '%s' refused", def->name, list[0].mod->id, mod->id);
        ReportNote("filter %s (replace): '%s' refused, '%s' has it", def->name, mod->id, list[0].mod->id);
        return SH3MOD_E_REFUSED;
    }
    size_t at = list.size();                // load order: after every handler of an earlier or the same mod
    while (at > 0 && list[at - 1].mod->index > mod->index)
        at--;
    FilterHandler h = { mod, fn, user };
    list.insert(list.begin() + at, h);
    CountFilters();
    return SH3MOD_OK;
}

sh3i32 SH3MOD_CALL Api_ClaimOverride(sh3i32 role, const SH3Scope *scope, const void *callbacks, sh3u32 callbacksSize)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    const RoleDef *def = role > 0 && role < SH3OV_COUNT_ ? FindRole(role) : 0;
    if (!def || !callbacks || !callbacksSize || (scope && scope->size < sizeof(SH3Scope)))
        return ApiError(mod, "ClaimOverride", SH3MOD_E_INVALID);
    if (g_roleCalling)                      // (from inside a role's callback)
        return SH3MOD_E_STATE;
    OverrideClaim c;
    c.mask = scope ? scope->mask : 0;
    if (c.mask & ~def->scopes)
        return ApiError(mod, "ClaimOverride", SH3MOD_E_INVALID);
    if (c.mask & SH3SCOPE_SIDE)
        c.side = scope->side;
    if (c.mask & SH3SCOPE_CLASS) {
        if (!scope->unitClass || !scope->unitClass[0] || strlen(scope->unitClass) > 63)
            return ApiError(mod, "ClaimOverride", SH3MOD_E_INVALID);
        c.unitClass = scope->unitClass;
    }
    if (c.mask & SH3SCOPE_UNITS) {
        if (!scope->units || !scope->unitCount || scope->unitCount > 4096)
            return ApiError(mod, "ClaimOverride", SH3MOD_E_INVALID);
        c.units.assign(scope->units, scope->units + scope->unitCount);
    }
    if (c.mask & SH3SCOPE_WEAPON)
        c.weapon = scope->weapon;
    if (c.mask & SH3SCOPE_SENSOR)
        c.sensor = scope->sensor;
    if (!s_rolePresent[role])
        return SH3MOD_E_UNSUPPORTED;
    if (callbacksSize < def->callbacksMin || *(const sh3u32 *)callbacks < def->callbacksMin)
        return ApiError(mod, "ClaimOverride", SH3MOD_E_INVALID);    // (every callbacks struct starts with its size)
    if (!def->presentation && !(mod->info.flags & SH3MOD_AFFECTS_SIM))
        return ApiError(mod, "ClaimOverride", SH3MOD_E_PRESENTATION);
    if (!def->presentation && !SimChangeAllowed())
        return SH3MOD_E_STATE;
    for (size_t i = 0; i < s_claims.size(); i++) {
        const OverrideClaim &o = s_claims[i];
        if (o.role == role && Overlap(o, c)) {
            std::string mine = ScopeText(c), theirs = ScopeText(o);
            HostLog("override %s: '%s' has it (%s); '%s' refused (%s)", def->name, o.mod->id, theirs.c_str(), mod->id,
                    mine.c_str());
            ReportNote("override %s: '%s' refused (%s), '%s' has it (%s); the first in [Mods] Order owns a role",
                       def->name, mod->id, mine.c_str(), o.mod->id, theirs.c_str());
            return SH3MOD_E_REFUSED;
        }
    }
    c.id = s_nextClaim++;
    c.mod = mod;
    c.role = role;
    c.callbacks = callbacks;
    c.callbacksSize = callbacksSize;
    s_claims.push_back(c);
    ClaimsChanged();
    UpdateRoleOwned();
    std::string text = ScopeText(c);
    HostLog("override %s: '%s' (%s)", def->name, mod->id, text.c_str());
    return c.id;
}

int SH3MOD_CALL Api_ReleaseOverride(sh3i32 claim)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (g_roleCalling)
        return SH3MOD_E_STATE;
    for (size_t i = 0; i < s_claims.size(); i++) {
        if (s_claims[i].id != claim || s_claims[i].mod != mod)
            continue;
        const RoleDef *def = FindRole(s_claims[i].role);
        if (!def->presentation && !SimChangeAllowed())
            return SH3MOD_E_STATE;
        HostLog("override %s: '%s' released it", def->name, mod->id);
        OverrideClaim ended = s_claims[i];
        s_claims.erase(s_claims.begin() + i);
        ClaimsChanged();
        UpdateRoleOwned();
        ClaimEnded(ended);
        return SH3MOD_OK;
    }
    return SH3MOD_E_NOTFOUND;
}

// ------------------------------------------------------------------------------------------- for the game hooks
float FilterF32(int filter, const void *context, float value) { return RunNumeric<float>(filter, context, value); }
double FilterF64(int filter, const void *context, double value) { return RunNumeric<double>(filter, context, value); }
sh3i32 FilterI32(int filter, const void *context, sh3i32 value) { return RunNumeric<sh3i32>(filter, context, value); }

void MarkHookSites()
{
    for (size_t i = 0; i < sizeof(kFilters) / sizeof(kFilters[0]); i++)
        if (kFilters[i].value)
            s_filterPresent[kFilters[i].id] = true;
    for (size_t i = 0; i < sizeof(kRoles) / sizeof(kRoles[0]); i++)
        if (kRoles[i].callbacks)
            s_rolePresent[kRoles[i].id] = true;
}

namespace
{
// The role's own code for a call of its owner (ModWeather.cpp, ...): one entry per role with a game hook.
int RoleCall(const OverrideClaim &owner, int call, const void *context, void *out)
{
    switch (owner.role) {
    case SH3OV_WEATHER: return WeatherCall(owner, call, context, out);
    case SH3OV_SENSOR: return SensorCall(owner, call, context, out);
    case SH3OV_WEAPON_GUIDANCE: return GuidanceCall(owner, call, context, out);
    case SH3OV_AIRSTRIKE: return AirStrikeCall(owner, call, context, out);
    case SH3OV_UNIT_AI: return UnitAICall(owner, call, context, out);
    case SH3OV_DAMAGE: return DamageCall(owner, call, context, out);
    case SH3OV_CAMPAIGN: return CampaignCall(owner, call, context, out);
    case SH3OV_CREW: return CrewCall(owner, call, context, out);
    case SH3OV_CAREER: return CareerCall(owner, call, context, out);
    case SH3OV_RADIO: return RadioCall(owner, call, context, out);
    case SH3OV_TC_POLICY: return TcPolicyCall(owner, call, context, out);
    case SH3OV_MUSIC: return MusicCall(owner, call, context, out);
    case SH3OV_CAMERA_DIRECTOR: return CameraCall(owner, call, context, out);
    default: return SH3MOD_DEFAULT;
    }
}
}

// The owner's callback for the game's hook (SH3MOD_OVERRIDE): a role without a scope.
int OverrideCall(int role, int call, const void *context, void *out)
{
    if (role <= 0 || role >= SH3OV_COUNT_ || !g_roleOwned[role])
        return SH3MOD_DEFAULT;
    OverrideMatch any;
    memset(&any, 0, sizeof(any));
    const OverrideClaim *c = FindOverride(role, any);
    if (!c)
        return SH3MOD_DEFAULT;
    RoleCallScope calling;
    return RoleCall(*c, call, context, out);
}

// A scoped role's call (SH3MOD_OVERRIDE_AT, 5A).
int OverrideCallAt(int role, const SH3ModOverrideMatch *match, int call, const void *context, void *out)
{
    if (role <= 0 || role >= SH3OV_COUNT_ || !g_roleOwned[role] || !match)
        return SH3MOD_DEFAULT;
    OverrideMatch m;
    m.have = match->have;
    m.side = match->side;
    m.unitClass = match->unitClass;
    m.unit = match->unit;
    m.weapon = match->weapon;
    m.sensor = match->sensor;
    const OverrideClaim *c = OwnerFor(role, m);
    if (!c)
        return SH3MOD_DEFAULT;
    RoleCallScope calling;
    return RoleCall(*c, call, context, out);
}

// FindOverride, remembered per role, unit, weapon and sensor while no claim changes (a site asks for every unit at
// every step: no class compare each time).  Without a unit in the match it asks FindOverride each time.
const OverrideClaim *OwnerFor(int role, const OverrideMatch &match)
{
    if (!(match.have & SH3SCOPE_UNITS) || !match.unit)
        return FindOverride(role, match);
    if (s_ownerCacheGeneration != s_claimGeneration || s_ownerCache.size() >= kOwnerCacheMax) {
        s_ownerCache.clear();
        s_ownerCacheGeneration = s_claimGeneration;
    }
    OwnerKey k = { role, match.unit, (match.have & SH3SCOPE_WEAPON) ? match.weapon : 0,
                   (match.have & SH3SCOPE_SENSOR) ? match.sensor : 0 };
    std::map<OwnerKey, int>::const_iterator it = s_ownerCache.find(k);
    if (it != s_ownerCache.end()) {
        for (size_t i = 0; it->second && i < s_claims.size(); i++)
            if (s_claims[i].id == it->second)
                return &s_claims[i];
        return 0;
    }
    const OverrideClaim *c = FindOverride(role, match);
    s_ownerCache[k] = c ? c->id : 0;
    return c;
}

// A claim that ended (released, or the mod refused or shut down): the role's Release callback.
void ClaimEnded(const OverrideClaim &claim)
{
    switch (claim.role) {
    case SH3OV_WEATHER: WeatherClaimEnded(claim); break;
    case SH3OV_SENSOR: SensorClaimEnded(claim); break;
    case SH3OV_WEAPON_GUIDANCE: GuidanceClaimEnded(claim); break;
    case SH3OV_AIRSTRIKE: AirStrikeClaimEnded(claim); break;
    case SH3OV_UNIT_AI: UnitAIClaimEnded(claim); break;
    case SH3OV_DAMAGE: DamageClaimEnded(claim); break;
    case SH3OV_CAMPAIGN: CampaignClaimEnded(claim); break;
    case SH3OV_CREW: CrewClaimEnded(claim); break;
    case SH3OV_CAREER: CareerClaimEnded(claim); break;
    case SH3OV_RADIO: RadioClaimEnded(claim); break;
    case SH3OV_TC_POLICY: TcClaimEnded(claim); break;
    case SH3OV_MUSIC: MusicClaimEnded(claim); break;
    case SH3OV_CAMERA_DIRECTOR: CameraClaimEnded(claim); break;
    default: break;
    }
}

const OverrideClaim *OwnerOf(int role)
{
    if (role <= 0 || role >= SH3OV_COUNT_ || !g_roleOwned[role])
        return 0;
    OverrideMatch any;
    memset(&any, 0, sizeof(any));
    return FindOverride(role, any);
}

void FilterValue(int filter, const void *context, void *value, size_t size)
{
    const FilterDef *def = filter > 0 && filter < SH3F_COUNT_ ? FindFilter(filter) : 0;
    if (!def || s_filters[filter].empty() || !size || (def->rule != SH3FR_CHAIN && def->rule != SH3FR_REPLACE))
        return;                             // (numbers to multiply or compare go through FilterF32 / FilterF64)
    if (g_multiplayer && !def->presentation)
        return;                             // (a simulation filter: the game's own logic in multiplayer)
    std::vector<unsigned char> original((unsigned char *)value, (unsigned char *)value + size), current(original),
        work(size);
    std::vector<FilterHandler> list = s_filters[filter];
    for (size_t i = 0; i < list.size(); i++) {
        memcpy(&work[0], &current[0], size);
        SH3FilterArgs args = { sizeof(SH3FilterArgs), filter, context, &original[0], &current[0], &work[0] };
        int r;
        {
            CurrentScope scope(list[i].mod);
            r = list[i].fn(list[i].user, &args);
        }
        if (r == SH3MOD_OK)
            current = work;
    }
    memcpy(value, &current[0], size);
}

bool FilterUsed(int filter) { return filter > 0 && filter < SH3F_COUNT_ && !s_filters[filter].empty(); }

const OverrideClaim *FindOverride(int role, const OverrideMatch &m)
{
    for (size_t i = 0; i < s_claims.size(); i++) {
        const OverrideClaim &c = s_claims[i];
        if (c.role != role)
            continue;
        if ((c.mask & SH3SCOPE_SIDE) && (!(m.have & SH3SCOPE_SIDE) || m.side != c.side))
            continue;
        if ((c.mask & SH3SCOPE_CLASS) && (!(m.have & SH3SCOPE_CLASS) || !m.unitClass ||
                                          _stricmp(m.unitClass, c.unitClass.c_str()) != 0))
            continue;
        if ((c.mask & SH3SCOPE_WEAPON) && (!(m.have & SH3SCOPE_WEAPON) || m.weapon != c.weapon))
            continue;
        if ((c.mask & SH3SCOPE_SENSOR) && (!(m.have & SH3SCOPE_SENSOR) || m.sensor != c.sensor))
            continue;
        if (c.mask & SH3SCOPE_UNITS) {
            bool found = false;
            for (size_t k = 0; k < c.units.size() && !found && (m.have & SH3SCOPE_UNITS); k++)
                found = c.units[k] == m.unit;
            if (!found)
                continue;
        }
        return &c;
    }
    return 0;
}

// The hook table's filters and roles, one line each (for the generated MOD_API_HOOKS.md, WP7):
//   filter <id> <name> <rule> <simulation|presentation>
//   role <id> <name> <scope fields or -> <simulation|presentation> <callbacks struct or ->
void DumpHookTable(FILE *f)
{
    for (size_t i = 0; i < sizeof(kFilters) / sizeof(kFilters[0]); i++)
        fprintf(f, "filter %d %s %s %s %s %s\n", kFilters[i].id, kFilters[i].name, kRuleNames[kFilters[i].rule],
                kFilters[i].presentation ? "presentation" : "simulation", kFilters[i].value ? kFilters[i].value : "-",
                kFilters[i].value && kFilters[i].context ? kFilters[i].context : "-");
    static const char *const kScopeNames[] = { "side", "class", "units", "weapon", "sensor" };
    for (size_t i = 0; i < sizeof(kRoles) / sizeof(kRoles[0]); i++) {
        std::string scopes;
        for (int b = 0; b < 5; b++)
            if (kRoles[i].scopes & (1u << b))
                scopes += (scopes.empty() ? "" : ",") + std::string(kScopeNames[b]);
        fprintf(f, "role %d %s %s %s %s\n", kRoles[i].id, kRoles[i].name, scopes.empty() ? "-" : scopes.c_str(),
                kRoles[i].presentation ? "presentation" : "simulation", kRoles[i].callbacks ? kRoles[i].callbacks : "-");
    }
}

// ------------------------------------------------------------------------------------------- declarations
const char *DeclaredConflict(ModRecord *m, bool *declaredByNew)
{
    for (int i = 0; i < g_modCount; i++) {
        ModRecord &o = g_mods[i];
        if (&o == m || !o.active)
            continue;
        if (InList(m->info.conflicts, o.id)) {
            *declaredByNew = true;
            return o.id;
        }
        if (InList(o.info.conflicts, m->id)) {
            *declaredByNew = false;
            return o.id;
        }
    }
    return 0;
}

void CheckDeclarations(const char *ini)
{
    for (int i = 0; i < g_modCount; i++) {
        ModRecord &m = g_mods[i];
        if (!m.active)
            continue;
        for (int k = 0; m.info.after && m.info.after[k] && k < 64; k++)
            for (int j = i + 1; j < g_modCount; j++)
                if (g_mods[j].active && !_stricmp(g_mods[j].id, m.info.after[k]))
                    StartupWarning("'%s' must run after '%s': put '%s' before '%s' in [Mods] Order", m.id,
                                   g_mods[j].id, g_mods[j].id, m.id);
        for (int k = 0; m.info.requiresOff && m.info.requiresOff[k] && k < 64; k++) {
            const char *e = m.info.requiresOff[k];
            char section[64], key[64], value[64];
            if (sscanf(e, " [%63[^]]] %63s", section, key) != 2) {
                HostLog("'%s': requiresOff entry '%s' is not \"[Section] Key\"", m.id, e);
                continue;
            }
            GetPrivateProfileStringA(section, key, "", value, sizeof(value), ini);
            // a switch of the community patches' table is turned off for the session (the player is told; the
            // file stays as it is); the [Stability] switches are read by each image itself, so those only warn.
            // (The message does not say whether the file or the default had it on: a [Misc] key may stand under
            // the old section name, and a value the loader could not read falls back to the default.)
            int r = Game().ForceSwitchOff(section, key);
            if (r == 1)
                StartupWarning("'%s' turned [%s] %s off for this session (communitypatches.ini is not changed)",
                               m.id, section, key);
            else if (r == -4)
                StartupWarning("'%s' needs [%s] %s off, but that switch only chooses where another one runs: not "
                               "changed", m.id, section, key);
            else if (r == -1 && _stricmp(section, "Stability"))
                StartupWarning("'%s' needs [%s] %s off, but there is no such switch (the mod's mistake): ignored",
                               m.id, section, key);
            else if (r == -2)
                StartupWarning("'%s' needs [%s] %s off, but it is not an on/off switch: not changed", m.id, section,
                               key);
            else if (r == -3)
                StartupWarning("'%s' needs [%s] %s off, but a mod may not change it: not changed", m.id, section,
                               key);
            else if (r != 0 && !value[0])
                ReportNote("'%s' needs [%s] %s off: not set in communitypatches.ini (its default applies; a mod "
                           "cannot turn this one off)", m.id, section, key);
            else if (r != 0 && StabSwitchValue(value, 0))
                StartupWarning("'%s' needs [%s] %s off, but it is on in communitypatches.ini (a mod cannot turn this "
                               "one off: set it to 0)", m.id, section, key);
        }
    }
}

void WriteReport()
{
    HostLog("---- [Mods] conflict report");
    for (int i = 0; i < g_modCount; i++)
        if (g_mods[i].active)
            HostLog("  %d. '%s' version %u, %s", i + 1, g_mods[i].id, (unsigned)g_mods[i].info.version,
                    (g_mods[i].info.flags & SH3MOD_AFFECTS_SIM) ? "simulation" : "presentation");
    for (int f = 1; f < SH3F_COUNT_; f++) {
        std::string who;                    // the hooks used by more than one mod (a mod may have several handlers)
        int mods = 0;
        for (size_t i = 0; i < s_filters[f].size(); i++)
            if (who.find(std::string("'") + s_filters[f][i].mod->id + "'") == std::string::npos) {
                who += (who.empty() ? "'" : ", '") + std::string(s_filters[f][i].mod->id) + "'";
                mods++;
            }
        if (mods < 2)
            continue;
        const FilterDef *def = FindFilter(f);
        HostLog("  filter %s (%s): %s", def->name, kRuleNames[def->rule], who.c_str());
    }
    for (size_t i = 0; i < s_claims.size(); i++) {
        std::string text = ScopeText(s_claims[i]);
        HostLog("  override %s: '%s' (%s)", FindRole(s_claims[i].role)->name, s_claims[i].mod->id, text.c_str());
    }
    ReportTunables();
    for (size_t i = 0; i < s_notes.size(); i++)
        HostLog("  %s", s_notes[i].c_str());
    HostLog("---- end of the conflict report");
    s_reportWritten = true;
}

void ShowStartupWarnings()
{
    if (s_warnings.empty())
        return;
    std::string text = "Silent Hunter III mods:\n";
    for (size_t i = 0; i < s_warnings.size() && i < 12; i++)
        text += "\n- " + s_warnings[i];
    if (s_warnings.size() > 12)
        text += "\n...";
    text += "\n\nSH3Mods.log in the game folder has the details.";
    Game().StartupMessage(text.c_str());
}

void ReleaseConflictsOf(ModRecord *mod)
{
    for (int f = 0; f < SH3F_COUNT_; f++)
        for (size_t i = s_filters[f].size(); i-- > 0;)
            if (s_filters[f][i].mod == mod)
                s_filters[f].erase(s_filters[f].begin() + i);
    CountFilters();
    for (size_t i = s_claims.size(); i-- > 0;)
        if (s_claims[i].mod == mod)
            s_claims.erase(s_claims.begin() + i);
    ClaimsChanged();
    UpdateRoleOwned();
    ReleaseTunablesOf(mod);
}

// Shutdown, before the mods' SH3Mod_Shutdown: every claim ends (the owners' Release callbacks).
void EndClaims()
{
    std::vector<OverrideClaim> claims;
    claims.swap(s_claims);
    ClaimsChanged();
    UpdateRoleOwned();
    for (size_t i = 0; i < claims.size(); i++)
        ClaimEnded(claims[i]);
}

void ShutdownConflicts()
{
    for (int f = 0; f < SH3F_COUNT_; f++)
        s_filters[f].clear();
    CountFilters();
    s_claims.clear();
    ClaimsChanged();
    s_ownerCache.clear();
    UpdateRoleOwned();
    s_notes.clear();
    s_warnings.clear();
    s_reportWritten = false;
    ShutdownTunables();
}
}
