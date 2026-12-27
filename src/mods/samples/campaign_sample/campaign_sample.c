/* campaign_sample.c -- the step 5F calls (API 0.9) of the Silent Hunter III mod API: a convoy on a schedule.
 *
 *   the schedule                 kept in the career data (GetCareerData / PutCareerData, key "schedule"): when the
 *                                next convoy is due (game minutes) and how many this career has had.  The first one
 *                                is due 6 hours after this mod first sees a career's logic step, then one every
 *                                IntervalHours (72 by default) of game time, patrol after patrol.
 *   a convoy                     when one is due, at a live logic step of a career patrol: SpawnGroup queues a convoy
 *                                (SH3FM_CONVOY) of Merchants merchants and Escorts escorts of Country (settings) 38 km
 *                                from the player's boat, on a route that passes 3 km from where the boat was and goes
 *                                on 38 km beyond (the game removes it at its last waypoint).  The bearing changes with
 *                                each convoy.  SH3EV_CAMPAIGN_ACTION reports it; then the schedule moves on.
 *                                The classes are any of a unit type in service (the game picks one per ship):
 *                                EscortType (4, destroyers) and MerchantType (102, cargo ships), the roster's unit
 *                                types.  A convoy the game refuses (no class of a type in service in Country on the
 *                                date: the mods log says which) is tried again an hour later.
 *   Ctrl+Shift+V                 logs the schedule and the mission's random groups (GetRandomGroup).
 *   Ctrl+Shift+B                 turns the last convoy towards the boat (SetRoute: to where the boat is, then 38 km on).
 *   Ctrl+Shift+N                 removes the last convoy (RemoveGroup).
 *
 * It is a simulation mod (SH3MOD_AFFECTS_SIM): it changes what happens.  It decides from the game's date only, and
 * only at live logic steps (SpawnGroup is refused while a save loads), never from the wall clock.  The career data is
 * not taken back by a load: a convoy that was sent stays counted, and a loaded save keeps the convoys it had.  In a
 * multiplayer game and outside a career it does nothing.
 *
 * Chosen in campaign_sample\settings.ini ([Convoy] Country=British, Side=1, Merchants=6, MerchantType=102, Escorts=2,
 * EscortType=4, IntervalHours=72).
 *
 * Build: cl /nologo /LD /O2 /W4 /I<path to ModApi> campaign_sample.c /Fecampaign_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
 */
#define _CRT_SECURE_NO_WARNINGS     /* (the plain C library calls, as on every compiler) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sh3mod.h"

#define FIRST_DELAY (6 * 60)        /* game minutes from the first logic step seen to the first convoy */
#define RETRY_DELAY 60              /* game minutes after a refused convoy */
#define START_RANGE 38000.0         /* metres from the boat: beyond the spawn range (34 km) */
#define PASS_OFFSET 3000.0          /* metres from the boat's position at which the route passes */
#define CONVOY_SPEED 7.0f           /* knots */
#define DEG (3.14159265358979 / 180.0)

static const SH3ModApi *g_api;
static sh3i32 g_keyLog, g_keyTurn, g_keyRemove;
static char g_country[32];
static int g_side, g_merchants, g_merchantType, g_escorts, g_escortType, g_interval;  /* settings (game minutes) */

static struct { sh3i32 due; sh3u32 sent; } g_sched;         /* the career data "schedule" */
static int g_career;                /* in a career patrol, single player */
static sh3u32 g_ticket;             /* the convoy queued, 0 for none */
static long g_now;                  /* game minutes at the last logic step */
static SH3Unit g_convoy;            /* the last convoy's leader */
static unsigned g_spawned, g_refused;                       /* this mission */

/* game minutes since 1 January 1939 */
static long Minutes(long date, long hhmm)
{
    long y = date / 10000, m = date / 100 % 100, d = date % 100, era, yoe, doy, doe;
    y -= m <= 2;                                        /* (days from the civil date, March-based years) */
    era = y / 400;
    yoe = y - era * 400;
    doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (era * 146097 + doe - 708145) * 1440 + hhmm / 100 * 60 + hhmm % 100;    /* (708145: 1939-01-01) */
}

static void Store(void)
{
    int r = g_api->PutCareerData("schedule", &g_sched, sizeof(g_sched));
    if (r != SH3MOD_OK) {
        char line[64];
        sprintf(line, "schedule: put %d", r);
        g_api->Log(line);
    }
}

static int BoatPosition(double *x, double *z)
{
    SH3UnitInfo u;
    memset(&u, 0, sizeof(u));
    u.size = sizeof(u);
    if (g_api->GetUnit(g_api->GetPlayerUnit(), &u) != SH3MOD_OK)
        return 0;
    *x = u.x;
    *z = u.z;
    return 1;
}

static void SendConvoy(void)
{
    SH3SpawnGroup g;
    SH3SpawnUnit units[SH3_SPAWN_UNITS_MAX];
    SH3RoutePoint route[2];
    char name[64], line[256];
    double bx, bz, b, sx, sz, ox, oz;
    int i, r;
    if (!BoatPosition(&bx, &bz))
        return;
    b = (double)((g_sched.sent * 97u + 45u) % 360u) * DEG;     /* where it comes from, seen from the boat */
    sx = bx + sin(b) * START_RANGE;
    sz = bz + cos(b) * START_RANGE;
    ox = sin(b + 90.0 * DEG) * PASS_OFFSET;
    oz = cos(b + 90.0 * DEG) * PASS_OFFSET;
    route[0].x = bx + ox;
    route[0].z = bz + oz;
    route[0].speed = CONVOY_SPEED;
    route[0].radius = 0.0f;
    route[1].x = bx - sin(b) * START_RANGE + ox;
    route[1].z = bz - cos(b) * START_RANGE + oz;
    route[1].speed = CONVOY_SPEED;
    route[1].radius = 0.0f;
    sprintf(name, "Sample convoy %u", (unsigned)g_sched.sent + 1u);
    memset(&g, 0, sizeof(g));
    g.size = sizeof(g);
    g.name = name;
    g.country = g_country;
    g.side = g_side;
    g.formation = SH3FM_CONVOY;
    g.x = sx;
    g.z = sz;
    g.heading = (float)(atan2(route[0].x - sx, route[0].z - sz) / DEG);
    if (g.heading < 0.0f)
        g.heading += 360.0f;
    g.speed = CONVOY_SPEED;
    g.pointCount = 2;
    g.route = route;
    for (i = 0; i < g_merchants + g_escorts; i++) {        /* the merchants (the first leads), then the escorts */
        memset(&units[i], 0, sizeof(units[i]));
        units[i].size = sizeof(units[i]);
        units[i].type = i < g_merchants ? g_merchantType : g_escortType;
        units[i].crew = -1;
    }
    g.unitCount = g_merchants + g_escorts;
    g.units = units;
    r = g_api->SpawnGroup(&g, &g_ticket);
    if (r != SH3MOD_OK) {
        g_ticket = 0;
        g_refused++;
        g_sched.due = (sh3i32)(g_now + RETRY_DELAY);
        sprintf(line, "convoy: refused (%d), tried again in %d minutes", r, RETRY_DELAY);
        g_api->Log(line);
        return;
    }
    sprintf(line, "convoy: '%s' queued (ticket %u): %d merchant(s) type %d, %d escort(s) type %d, from %03.0f "
            "degrees", name, (unsigned)g_ticket, g_merchants, g_merchantType, g_escorts, g_escortType, b / DEG);
    g_api->Log(line);
}

/* ---- events */
static void SH3MOD_CALL OnLogic(void *user, const void *payload)
{
    const SH3EvLogicStep *e = (const SH3EvLogicStep *)payload;
    (void)user;
    if (!g_career || e->replaying)
        return;
    g_now = Minutes(e->date, e->time);
    if (g_ticket)
        return;                             /* (one convoy at a time: wait for its report) */
    if (!g_sched.due) {
        g_sched.due = (sh3i32)(g_now + FIRST_DELAY);
        Store();
        return;
    }
    if (g_now >= g_sched.due)
        SendConvoy();
}

static void SH3MOD_CALL OnAction(void *user, const void *payload)
{
    const SH3EvCampaignAction *e = (const SH3EvCampaignAction *)payload;
    char line[160];
    (void)user;
    if (!e->ticket || e->ticket != g_ticket)
        return;                             /* (another call's) */
    g_ticket = 0;
    if (e->result != SH3MOD_OK) {
        g_refused++;
        g_sched.due = (sh3i32)(g_now + RETRY_DELAY);
        sprintf(line, "convoy: not spawned (%d)", e->result);
        g_api->Log(line);
        return;
    }
    g_convoy = e->unit;
    g_spawned++;
    g_sched.sent++;
    g_sched.due = (sh3i32)(g_now + g_interval);
    Store();
    sprintf(line, "convoy %u: spawned, %d unit(s), leader %08x; the next in %d hours", (unsigned)g_sched.sent,
            e->units, (unsigned)e->unit, g_interval / 60);
    g_api->Log(line);
}

static void LogState(void)
{
    SH3RandomGroupInfo rg;
    char line[256];
    int i, count;
    sprintf(line, "schedule: %s; %u convoy(s) in this career, the next due %s%ld minute(s)%s; this mission %u "
            "spawned, %u refused", g_career ? "on" : "off (no career patrol)", (unsigned)g_sched.sent,
            g_sched.due ? "in " : "", g_sched.due ? (long)g_sched.due - g_now : 0L,
            g_sched.due ? "" : " (not set)", g_spawned, g_refused);
    g_api->Log(line);
    memset(&rg, 0, sizeof(rg));
    rg.size = sizeof(rg);
    if (g_api->GetRandomGroup(0, &rg) != SH3MOD_OK) {
        g_api->Log("random groups: none");
        return;
    }
    count = rg.count;
    for (i = 0; i < count && i < 8 && g_api->GetRandomGroup(i, &rg) == SH3MOD_OK; i++) {
        sprintf(line, "random group %d/%d '%s': category %d, %d%% every %d min, %d on the move, %d unit(s), %d "
                "waypoint(s)", i, count, rg.name, rg.category, rg.spawnChance, rg.spawnInterval, rg.instances,
                rg.templates, rg.points);
        g_api->Log(line);
    }
}

static void TurnConvoy(void)
{
    SH3UnitInfo c;
    SH3RoutePoint route[2];
    char line[128];
    double bx, bz, dx, dz, d;
    sh3u32 ticket = 0;
    int r;
    memset(&c, 0, sizeof(c));
    c.size = sizeof(c);
    if (g_convoy == SH3_NO_UNIT || !BoatPosition(&bx, &bz) || g_api->GetUnit(g_convoy, &c) != SH3MOD_OK) {
        g_api->Log("turn: no convoy");
        return;
    }
    dx = bx - c.x;
    dz = bz - c.z;
    d = sqrt(dx * dx + dz * dz);
    if (d < 1.0)
        d = 1.0;
    route[0].x = bx;
    route[0].z = bz;
    route[0].speed = CONVOY_SPEED;
    route[0].radius = 0.0f;
    route[1].x = bx + dx / d * START_RANGE;
    route[1].z = bz + dz / d * START_RANGE;
    route[1].speed = CONVOY_SPEED;
    route[1].radius = 0.0f;
    r = g_api->SetRoute(g_convoy, route, 2, 0, &ticket);
    sprintf(line, "turn: %d (ticket %u), %.0f m to the boat", r, (unsigned)ticket, d);
    g_api->Log(line);
}

static void SH3MOD_CALL OnKey(void *user, const void *payload)
{
    const SH3EvKey *e = (const SH3EvKey *)payload;
    char line[96];
    sh3u32 ticket = 0;
    int r;
    (void)user;
    if (e->binding == g_keyLog) {
        LogState();
    } else if (e->binding == g_keyTurn) {
        TurnConvoy();
    } else if (e->binding == g_keyRemove) {
        r = g_convoy == SH3_NO_UNIT ? SH3MOD_E_NOTFOUND : g_api->RemoveGroup(g_convoy, &ticket);
        sprintf(line, "remove: %d (ticket %u)", r, (unsigned)ticket);
        g_api->Log(line);
        if (r == SH3MOD_OK)
            g_convoy = SH3_NO_UNIT;
    }
}

static void SH3MOD_CALL OnMission(void *user, const void *payload)
{
    const SH3EvMission *e = (const SH3EvMission *)payload;
    SH3Time t;
    sh3u32 n = 0;
    char line[160];
    g_ticket = 0;
    g_convoy = SH3_NO_UNIT;
    if (!user) {
        if (g_career) {
            sprintf(line, "mission end: %u convoy(s) spawned, %u refused; %u in this career", g_spawned, g_refused,
                    (unsigned)g_sched.sent);
            g_api->Log(line);
        }
        g_career = 0;
        return;
    }
    g_spawned = g_refused = 0;
    memset(&g_sched, 0, sizeof(g_sched));
    g_career = (e->gameMode == SH3GM_CAREER || e->gameMode == SH3GM_CAREER_SAVE) && !e->multiplayer;
    if (!g_career)
        return;
    if (g_api->GetCareerData("schedule", &g_sched, sizeof(g_sched), &n) != SH3MOD_OK || n != sizeof(g_sched))
        memset(&g_sched, 0, sizeof(g_sched));
    memset(&t, 0, sizeof(t));
    t.size = sizeof(t);
    g_now = g_api->GetTime(&t) == SH3MOD_OK ? Minutes(t.year * 10000L + t.month * 100L + t.day, t.hour * 100L + t.minute)
                                            : 0;
    if (g_sched.due)
        sprintf(line, "career: %u convoy(s) so far, the next due in %ld minute(s)", (unsigned)g_sched.sent,
                (long)g_sched.due - g_now);
    else
        sprintf(line, "career: no schedule yet (the first convoy comes %d hours after the first logic step)",
                FIRST_DELAY / 60);
    g_api->Log(line);
}

static int Setting(const char *key, const char *def, int lo, int hi)
{
    char v[32];
    int n;
    g_api->ReadConfig("campaign_sample/settings.ini", "Convoy", key, def, v, sizeof(v));
    n = atoi(v);
    return n < lo ? lo : n > hi ? hi : n;
}

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    char line[160];
    g_api = api;
    info->name = "Campaign sample";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = SH3MOD_AFFECTS_SIM;
    if (!SH3MOD_HAS(api, GetRandomGroup))
        return SH3MOD_E_UNSUPPORTED;        /* an older game build: no step 5F */
    api->ReadConfig("campaign_sample/settings.ini", "Convoy", "Country", "British", g_country, sizeof(g_country));
    g_side = Setting("Side", "1", 0, 3);
    g_merchants = Setting("Merchants", "6", 1, 40);
    g_merchantType = Setting("MerchantType", "102", 100, 104);
    g_escorts = Setting("Escorts", "2", 0, SH3_SPAWN_UNITS_MAX - 40);
    g_escortType = Setting("EscortType", "4", 0, 13);
    g_interval = Setting("IntervalHours", "72", 1, 24 * 60) * 60;
    sprintf(line, "settings: %d merchant(s) of type %d and %d escort(s) of type %d of %s (side %d) every %d hours",
            g_merchants, g_merchantType, g_escorts, g_escortType, g_country, g_side, g_interval / 60);
    api->Log(line);
    api->OnEvent(SH3EV_MISSION_START, OnMission, (void *)1);
    api->OnEvent(SH3EV_MISSION_END, OnMission, (void *)0);
    api->OnEvent(SH3EV_LOGIC_STEP, OnLogic, 0);
    api->OnEvent(SH3EV_CAMPAIGN_ACTION, OnAction, 0);
    api->OnEvent(SH3EV_KEY, OnKey, 0);
    g_keyLog = api->BindKey("log", "Ctrl+Shift+V");
    g_keyTurn = api->BindKey("turn", "Ctrl+Shift+B");
    g_keyRemove = api->BindKey("remove", "Ctrl+Shift+N");
    return SH3MOD_OK;
}
