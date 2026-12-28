// ModCampaign.cpp -- the campaign's traffic, the override role SH3OV_CAMPAIGN (docs/modernization/
// MOD_API_STEP5_WORKPLAN.md F1).  Host side: the owner's Load, Init, Evolve, RandomSpawn or Materialize for one call.
// The game's side asks through SH3MOD_OVERRIDE(SH3OV_CAMPAIGN, call, &context, &out) with its own answer in *out:
// sh3.exe CGameInfo::LoadMission (Load) and CMisUnitsConfig (Materialize), MissionEngine CMissionEngine (Init, Evolve,
// RandomSpawn).  Also the multiplayer state of a mission that is loading (MissionLoading): the simulation roles are
// not owned while a multiplayer mission loads.  And (F2) SpawnGroup, RemoveGroup, SetRoute, queued to the logic step
// (CampaignRun), and GetRandomGroup.  Compiled only with SH3MOD_ENABLED.
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3MOD_CAMPAIGN_*
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

namespace sh3mod
{
namespace
{
// Whether the provider (as the mod gave it: callbacksSize, size) has the field at offset off.
bool Has(const OverrideClaim &c, size_t off, size_t n = sizeof(void *))
{
    const SH3CampaignProvider *p = (const SH3CampaignProvider *)c.callbacks;
    return c.callbacksSize >= off + n && p->size >= off + n;
}

// Load's extra layer: a .mis file under data\ of the game folder (relative, no "..", no drive or stream), present.
bool LayerOk(const char *s)
{
    size_t n = 0;
    while (n < 128 && s[n])
        n++;
    if (n == 128 || n < 10)                 // (unterminated, or shorter than "data\x.mis")
        return false;
    if (_strnicmp(s, "data", 4) != 0 || (s[4] != '\\' && s[4] != '/') || _stricmp(s + n - 4, ".mis") != 0)
        return false;
    if (strstr(s, "..") || strchr(s, ':'))
        return false;
    DWORD a = GetFileAttributesA(s);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
}

void MissionLoading(bool multiplayer)
{
    g_multiplayer = multiplayer;            // (EvMission sets it again at the mission's start, and clears it at its end)
    UpdateRoleOwned();
}

int CampaignCall(const OverrideClaim &owner, int call, const void *context, void *out)
{
    const SH3CampaignProvider *p = (const SH3CampaignProvider *)owner.callbacks;
    if (!context)
        return SH3MOD_DEFAULT;
    int r = SH3MOD_DEFAULT;
    switch (call) {
    case SH3MOD_CAMPAIGN_LOAD: {
        if (!out || !Has(owner, offsetof(SH3CampaignProvider, Load)) || !p->Load)
            return SH3MOD_DEFAULT;
        SH3CampaignLayers work = *(SH3CampaignLayers *)out;
        {
            CurrentScope scope(owner.mod);
            r = p->Load(p->user, (const SH3CampaignLoad *)context, &work);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        if (work.daysBefore < 0 || work.daysBefore > 3650 || work.daysAfter < 0 || work.daysAfter > 3650
            || (work.layer[0] && !LayerOk(work.layer))) {
            work.layer[sizeof(work.layer) - 1] = 0;
            HostLog("campaign: '%s' answered a window of %d / %d days and the layer '%s': not taken (the window is "
                    "0..3650 days, the layer a .mis file under data\\)", owner.mod->id, work.daysBefore,
                    work.daysAfter, work.layer);
            return SH3MOD_DEFAULT;
        }
        *(SH3CampaignLayers *)out = work;
        return SH3MOD_OK; }
    case SH3MOD_CAMPAIGN_INIT:
        if (Has(owner, offsetof(SH3CampaignProvider, Init)) && p->Init) {
            CurrentScope scope(owner.mod);
            p->Init(p->user, (const SH3CampaignInit *)context);
        }
        return SH3MOD_DEFAULT;
    case SH3MOD_CAMPAIGN_EVOLVE:
        if (Has(owner, offsetof(SH3CampaignProvider, Evolve)) && p->Evolve) {
            CurrentScope scope(owner.mod);
            p->Evolve(p->user, (const SH3CampaignStep *)context);
        }
        return SH3MOD_DEFAULT;
    case SH3MOD_CAMPAIGN_SPAWN:
    case SH3MOD_CAMPAIGN_MATERIALIZE: {
        bool spawn = call == SH3MOD_CAMPAIGN_SPAWN;
        if (!out || (spawn ? !Has(owner, offsetof(SH3CampaignProvider, RandomSpawn)) || !p->RandomSpawn
                           : !Has(owner, offsetof(SH3CampaignProvider, Materialize)) || !p->Materialize))
            return SH3MOD_DEFAULT;
        sh3i32 work = *(sh3i32 *)out;
        {
            CurrentScope scope(owner.mod);
            r = spawn ? p->RandomSpawn(p->user, (const SH3CampaignSpawn *)context, &work)
                      : p->Materialize(p->user, (const SH3CampaignMaterialize *)context, &work);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        *(sh3i32 *)out = work != 0;
        return SH3MOD_OK; }
    default:
        return SH3MOD_DEFAULT;
    }
}

void CampaignClaimEnded(const OverrideClaim &claim)
{
    const SH3CampaignProvider *p = (const SH3CampaignProvider *)claim.callbacks;
    if (Has(claim, offsetof(SH3CampaignProvider, Release)) && p->Release) {
        CurrentScope scope(claim.mod);
        p->Release(p->user);
    }
}
// ------------------------------------------------------------------- the campaign's units (5F F2)
int g_campaignQueued;                       // changes waiting for the next logic step (the game's site reads it)

namespace
{
struct Action {
    int kind;                               // SH3CA_*
    sh3u32 ticket;
    ModRecord *mod;
    SH3Unit unit;                           // REMOVE, ROUTE
    sh3u32 flags;                           // ROUTE: SH3RouteFlags; SPAWN: SH3SpawnFlags
    // SPAWN: the definition, copied (its strings and arrays belong to the mod)
    SH3SpawnGroup group;
    std::string name, country;
    std::vector<std::string> classes;       // ("" for no class)
    std::vector<SH3SpawnUnit> units;
    std::vector<SH3RoutePoint> points;      // SPAWN, ROUTE
};
std::vector<Action> s_actions;
sh3u32 s_ticket;
const size_t kActionsMax = 64;

bool FiniteD(double v) { return v == v && v - v == v - v; }
bool FiniteF(float v) { return v == v && v - v == v - v; }

// The checks of the API side (the prologue of ChangePrologue in ModDamage.cpp, without a unit)
int Prologue(const char *fn, ModRecord **mod)
{
    int err;
    *mod = Caller(&err);
    if (!*mod)
        return err;
    if (!g_inMission || g_replaying || g_multiplayer)
        return SH3MOD_E_STATE;
    if (!((*mod)->info.flags & SH3MOD_AFFECTS_SIM))
        return ApiError(*mod, fn, SH3MOD_E_PRESENTATION);
    if (s_actions.size() >= kActionsMax)
        return ApiError(*mod, fn, SH3MOD_E_REFUSED);
    return SH3MOD_OK;
}

bool PointsOk(const SH3RoutePoint *p, int n)
{
    for (int i = 0; i < n; i++)
        if (!FiniteD(p[i].x) || !FiniteD(p[i].z) || !FiniteF(p[i].speed) || p[i].speed < 0.0f || p[i].speed > 60.0f
            || !FiniteF(p[i].radius) || p[i].radius < 0.0f || p[i].radius > 100000.0f)
            return false;
    return true;
}

// The definition's own fields (the game checks the country, the classes and the name)
const char *DefinitionError(const SH3SpawnGroup *g)
{
    if (g->size < sizeof(SH3SpawnGroup))
        return "size";
    if (g->name && (!g->name[0] || strlen(g->name) > 63))
        return "name";
    if (!g->country || !g->country[0])
        return "country";
    if (g->side < 0 || g->side > 3)
        return "side";
    if (g->formation != SH3FM_NONE && g->formation != SH3FM_CONVOY && g->formation != SH3FM_COLUMNS)
        return "formation";
    if (g->columns < 0 || g->columns > 16 || (g->spacing && (g->spacing < 20 || g->spacing > 5000)) || g->spacing < 0)
        return "columns or spacing";
    if (!FiniteD(g->x) || !FiniteD(g->z) || !FiniteF(g->heading) || !FiniteF(g->speed) || g->speed < 0.0f
        || g->speed > 60.0f)
        return "position, heading or speed";
    if (g->unitCount < 1 || g->unitCount > SH3_SPAWN_UNITS_MAX || !g->units)
        return "units";
    if (g->pointCount < 0 || g->pointCount > SH3_ROUTE_POINTS_MAX || (g->pointCount && !g->route)
        || !PointsOk(g->route, g->pointCount))
        return "route";
    if (g->flags & ~(sh3u32)SH3SG_KEEP_AT_END)
        return "flags";
    for (int i = 0; i < g->unitCount; i++) {
        const SH3SpawnUnit &u = g->units[i];
        if (u.size < sizeof(SH3SpawnUnit) || (!u.className && u.type < 0) || u.crew < -1 || u.crew > 4
            || !FiniteF(u.dx) || !FiniteF(u.dz))
            return "a unit";
    }
    return 0;
}

// A queued spawn's definition, pointing into the action's own copies
SH3SpawnGroup Definition(Action &a)
{
    SH3SpawnGroup g = a.group;
    g.name = a.name.c_str();
    g.country = a.country.c_str();
    for (size_t i = 0; i < a.units.size(); i++)
        a.units[i].className = a.classes[i].empty() ? 0 : a.classes[i].c_str();
    g.units = a.units.empty() ? 0 : &a.units[0];
    g.route = a.points.empty() ? 0 : &a.points[0];
    return g;
}

bool NameQueued(const char *name)
{
    for (size_t i = 0; i < s_actions.size(); i++)
        if (s_actions[i].kind == SH3CA_SPAWN && _stricmp(s_actions[i].name.c_str(), name) == 0)
            return true;
    return false;
}
}

int SH3MOD_CALL Api_SpawnGroup(const SH3SpawnGroup *group, sh3u32 *ticket)
{
    ModRecord *mod;
    int r = Prologue("SpawnGroup", &mod);
    if (r != SH3MOD_OK)
        return r;
    if (!group || !ticket)
        return ApiError(mod, "SpawnGroup", SH3MOD_E_INVALID);
    if (const char *bad = DefinitionError(group)) {
        HostLog("mod '%s': SpawnGroup: the definition's %s is not valid", mod->id, bad);
        return ApiError(mod, "SpawnGroup", SH3MOD_E_INVALID);
    }
    Action a;
    a.kind = SH3CA_SPAWN;
    a.ticket = ++s_ticket ? s_ticket : ++s_ticket;
    a.mod = mod;
    a.unit = SH3_NO_UNIT;
    a.flags = group->flags;
    a.group = *group;
    if (group->name)
        a.name = group->name;
    else {
        char name[32];
        sprintf(name, "ModGroup%u", a.ticket);
        a.name = name;
    }
    a.country = group->country;
    for (int i = 0; i < group->unitCount; i++) {
        a.units.push_back(group->units[i]);
        a.classes.push_back(group->units[i].className ? group->units[i].className : "");
    }
    if (group->pointCount)
        a.points.assign(group->route, group->route + group->pointCount);
    SH3SpawnGroup g = Definition(a);
    int units = 0;
    SH3Unit leader = SH3_NO_UNIT;
    r = NameQueued(g.name) ? SH3MOD_E_INVALID : Game().SpawnGroup(&g, false, &leader, &units);
    if (r == SH3MOD_E_INVALID)
        return ApiError(mod, "SpawnGroup", r);
    if (r != SH3MOD_OK)
        return r;
    s_actions.push_back(a);
    g_campaignQueued = (int)s_actions.size();
    *ticket = a.ticket;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_RemoveGroup(SH3Unit unit, sh3u32 *ticket)
{
    ModRecord *mod;
    int r = Prologue("RemoveGroup", &mod);
    if (r != SH3MOD_OK)
        return r;
    if (unit == SH3_NO_UNIT || !ticket)
        return ApiError(mod, "RemoveGroup", SH3MOD_E_INVALID);
    int units = 0;
    r = Game().RemoveGroup(unit, false, &units);
    if (r == SH3MOD_E_INVALID)
        return ApiError(mod, "RemoveGroup", r);
    if (r != SH3MOD_OK)
        return r;
    Action a;
    a.kind = SH3CA_REMOVE;
    a.ticket = ++s_ticket ? s_ticket : ++s_ticket;
    a.mod = mod;
    a.unit = unit;
    a.flags = 0;
    memset(&a.group, 0, sizeof(a.group));
    s_actions.push_back(a);
    g_campaignQueued = (int)s_actions.size();
    *ticket = a.ticket;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_SetRoute(SH3Unit unit, const SH3RoutePoint *points, sh3i32 count, sh3u32 flags, sh3u32 *ticket)
{
    ModRecord *mod;
    int r = Prologue("SetRoute", &mod);
    if (r != SH3MOD_OK)
        return r;
    if (unit == SH3_NO_UNIT || !ticket || count < 0 || count > SH3_ROUTE_POINTS_MAX || (count && !points)
        || !PointsOk(points, count) || (flags & ~(sh3u32)(SH3RT_KEEP_AT_END | SH3RT_DELETE_AT_END))
        || flags == (sh3u32)(SH3RT_KEEP_AT_END | SH3RT_DELETE_AT_END))
        return ApiError(mod, "SetRoute", SH3MOD_E_INVALID);
    int units = 0;
    r = Game().SetRoute(unit, points, count, flags, false, &units);
    if (r == SH3MOD_E_INVALID)
        return ApiError(mod, "SetRoute", r);
    if (r != SH3MOD_OK)
        return r;
    Action a;
    a.kind = SH3CA_ROUTE;
    a.ticket = ++s_ticket ? s_ticket : ++s_ticket;
    a.mod = mod;
    a.unit = unit;
    a.flags = flags;
    memset(&a.group, 0, sizeof(a.group));
    if (count)
        a.points.assign(points, points + count);
    s_actions.push_back(a);
    g_campaignQueued = (int)s_actions.size();
    *ticket = a.ticket;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetRandomGroup(sh3i32 index, SH3RandomGroupInfo *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!out || out->size < sizeof(SH3RandomGroupInfo) || index < 0)
        return ApiError(mod, "GetRandomGroup", SH3MOD_E_INVALID);
    if (!g_inMission)
        return SH3MOD_E_STATE;
    return Game().RandomGroup(index, out);
}

// The game's site (CMisUnitsConfig::ApplyLogicUpdate, the server, before UpdateUnits): the queued changes in order,
// each checked again (a unit may have gone, a class's names run out), each reported.
void CampaignRun()
{
    std::vector<Action> q;
    q.swap(s_actions);
    g_campaignQueued = 0;
    for (size_t i = 0; i < q.size(); i++) {
        Action &a = q[i];
        SH3EvCampaignAction ev = { sizeof(ev), a.ticket, a.kind, SH3MOD_OK, SH3_NO_UNIT, 0 };
        int units = 0;
        if (a.kind == SH3CA_SPAWN) {
            SH3SpawnGroup g = Definition(a);
            ev.result = Game().SpawnGroup(&g, true, &ev.unit, &units);
            if (ev.result == SH3MOD_OK)
                HostLog("group '%s' (%d units, leader %08x): spawned by '%s' (SpawnGroup)", g.name, units, ev.unit,
                        a.mod->id);
        } else if (a.kind == SH3CA_REMOVE) {
            ev.result = Game().RemoveGroup(a.unit, true, &units);
            if (ev.result == SH3MOD_OK) {
                ev.unit = a.unit;
                HostLog("unit %08x (%d units): removed by '%s' (RemoveGroup)", a.unit, units, a.mod->id);
            }
        } else {
            ev.result = Game().SetRoute(a.unit, a.points.empty() ? 0 : &a.points[0], (int)a.points.size(), a.flags,
                                        true, &units);
            if (ev.result == SH3MOD_OK)
                ev.unit = a.unit;
        }
        ev.units = ev.result == SH3MOD_OK ? units : 0;
        if (g_eventHandlers[SH3EV_CAMPAIGN_ACTION])
            Raise(SH3EV_CAMPAIGN_ACTION, &ev);
    }
}

// EvMission: the queue goes with the mission (a change asked for in the ending mission is reported as E_STATE)
void CampaignActionsMission()
{
    std::vector<Action> q;
    q.swap(s_actions);
    g_campaignQueued = 0;
    for (size_t i = 0; i < q.size() && g_eventHandlers[SH3EV_CAMPAIGN_ACTION]; i++) {
        SH3EvCampaignAction ev = { sizeof(ev), q[i].ticket, q[i].kind, SH3MOD_E_STATE, SH3_NO_UNIT, 0 };
        Raise(SH3EV_CAMPAIGN_ACTION, &ev);
    }
}
}
