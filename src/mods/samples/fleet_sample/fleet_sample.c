/* fleet_sample.c -- the step 5E roles (API 0.8) of the Silent Hunter III mod API, one small model each:
 *
 *   an escort doctrine           SH3OV_UNIT_AI for every AI ship (Decide for three decisions):
 *                                - a formation's leader with a confirmed submarine contact sends a hunting pair that
 *                                  takes turns (SH3AT_HUNT_WAIT: one escort listens, the other runs in) where the game
 *                                  would send its escorts in together (SH3AT_HUNT); with one escort free the game's
 *                                  task stands;
 *                                - a hunting group that is due keeps hunting once more (each group leader keeps one
 *                                  extension per contact), then gives up as the game does;
 *                                - a damaged escort fights on until its flooding weight is 0.9 (the game retires it
 *                                  at 0.8); the other ships retire as the game decides.
 *   progressive flooding         SH3OV_DAMAGE with SH3DMG_FLOOD: a zone that is destroyed floods faster than the game
 *                                lets it (strained bulkheads: a further 1% of the zone a minute), one that is damaged
 *                                but not destroyed is pumped out (1% a minute), down to empty.
 *   Ctrl+Shift+Z                 logs the counts of this mission and the zones of the player's locked target
 *                                (GetZone: how many zones, how many flooded, the most flooded one).
 *
 * It is a simulation mod (SH3MOD_AFFECTS_SIM): it changes what happens.  It decides from the game's state only, never
 * from the wall clock, so a save and its load go on the same way (the extensions it has granted are not saved: after
 * a load a due group may get one more).  The roles are claimed in SH3Mod_Init (simulation roles can't be claimed
 * during a mission); in a multiplayer mission the host does not give them to it.
 *
 * Build: cl /nologo /LD /O2 /W4 /I<path to ModApi> fleet_sample.c /Fefleet_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
 */
#define _CRT_SECURE_NO_WARNINGS     /* (the plain C library calls, as on every compiler) */
#include <stdio.h>
#include <string.h>
#include "sh3mod.h"

static const SH3ModApi *g_api;
static sh3i32 g_keyLog;
static unsigned g_pairs, g_extended, g_foughtOn, g_floodFaster, g_pumped;   /* this mission */

#define EXTENSIONS 64
static struct { SH3Unit leader, contact; } g_ext[EXTENSIONS];   /* the groups given their extension */
static int g_extCount;

#define BULKHEAD_RATE (0.01f / 60.0f)   /* a further 1% of a destroyed zone a minute */
#define PUMP_RATE (0.01f / 60.0f)       /* 1% of a damaged zone pumped out a minute */

/* ---- the escort doctrine */
static int Extended(SH3Unit leader, SH3Unit contact)
{
    int i;
    for (i = 0; i < g_extCount; i++)
        if (g_ext[i].leader == leader && g_ext[i].contact == contact)
            return 1;
    if (g_extCount == EXTENSIONS)
        return 1;                           /* (no room: the game decides) */
    g_ext[g_extCount].leader = leader;
    g_ext[g_extCount].contact = contact;
    g_extCount++;
    return 0;
}

static int SH3MOD_CALL Decide(void *user, const SH3AIDecide *d, SH3AIChoice *c)
{
    (void)user;
    switch (d->decision) {
    case SH3AD_ESCORT_TASK:
        if (d->game != SH3AT_HUNT || d->gameTarget == SH3_NO_UNIT)
            return SH3MOD_DEFAULT;
        c->choice = SH3AT_HUNT_WAIT;        /* (with fewer than 2 escorts free the host keeps the game's) */
        g_pairs++;
        return SH3MOD_OK;
    case SH3AD_GIVE_UP:
        if (!d->game || Extended(d->unit, d->gameTarget))
            return SH3MOD_DEFAULT;
        c->choice = 0;
        g_extended++;
        return SH3MOD_OK;
    case SH3AD_RETIRE:
        if (!d->game || d->kind != SH3AIK_ESCORT || d->flooding >= 0.9f)
            return SH3MOD_DEFAULT;
        c->choice = 0;
        g_foughtOn++;
        return SH3MOD_OK;
    default:
        return SH3MOD_DEFAULT;
    }
}

/* ---- the flooding */
static int SH3MOD_CALL Flood(void *user, const SH3ZoneFlood *z, float *flood)
{
    float f = z->flood;
    (void)user;
    if (z->level >= 1.0f) {
        if (f <= 0.0f || f >= 1.0f)
            return SH3MOD_DEFAULT;          /* not flooding yet, or full */
        f += BULKHEAD_RATE * z->dt;
        g_floodFaster++;
    } else {
        if (f <= 0.0f)
            return SH3MOD_DEFAULT;
        f -= PUMP_RATE * z->dt;
        if (f < 0.0f)
            f = 0.0f;
        g_pumped++;
    }
    *flood = f;                             /* (the host clamps to 0..1; the game adds its own step after it) */
    return SH3MOD_OK;
}

/* ---- events */
static void Report(const char *what)
{
    char line[256];
    sprintf(line, "%s: %u hunting pair(s), %u hunt(s) extended, %u escort(s) fought on; flooding %u faster, %u pumped "
            "(zone frames)", what, g_pairs, g_extended, g_foughtOn, g_floodFaster, g_pumped);
    g_api->Log(line);
}

static void TargetZones(void)
{
    SH3Contact t;
    SH3ZoneInfo z;
    char line[256];
    int i, count, flooded = 0, worst = -1, r;
    float most = 0.0f;
    memset(&t, 0, sizeof(t));
    t.size = sizeof(t);
    if (g_api->GetLockedTarget(&t) != SH3MOD_OK || t.unit == SH3_NO_UNIT) {
        g_api->Log("zones: no locked target");
        return;
    }
    memset(&z, 0, sizeof(z));
    z.size = sizeof(z);
    r = g_api->GetZone(t.unit, 0, &z);
    if (r != SH3MOD_OK) {
        sprintf(line, "zones: target %08x: none (%d)", (unsigned)t.unit, r);
        g_api->Log(line);
        return;
    }
    count = z.count;
    for (i = 0; i < count && g_api->GetZone(t.unit, i, &z) == SH3MOD_OK; i++) {
        if (z.flood > 0.0f)
            flooded++;
        if (z.flood > most) {
            most = z.flood;
            worst = i;
        }
    }
    if (worst >= 0 && g_api->GetZone(t.unit, worst, &z) == SH3MOD_OK)
        sprintf(line, "zones: target %08x: %d zone(s), %d flooded, most zone %d '%s' (%s) %.0f%%", (unsigned)t.unit,
                count, flooded, worst, z.typeName, z.compartment[0] ? z.compartment : "no compartment", most * 100.0f);
    else
        sprintf(line, "zones: target %08x: %d zone(s), none flooded", (unsigned)t.unit, count);
    g_api->Log(line);
}

static void SH3MOD_CALL OnMission(void *user, const void *payload)
{
    (void)payload;
    if (!user)
        Report("mission end");
    g_pairs = g_extended = g_foughtOn = g_floodFaster = g_pumped = 0;
    g_extCount = 0;
}

static void SH3MOD_CALL OnKey(void *user, const void *payload)
{
    const SH3EvKey *e = (const SH3EvKey *)payload;
    (void)user;
    if (e->binding == g_keyLog) {
        Report("state");
        TargetZones();
    }
}

static void SH3MOD_CALL Released(void *user)
{
    char line[64];
    sprintf(line, "role %d released", (int)(sh3iptr)user);
    g_api->Log(line);
}

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    static SH3UnitAIProvider ai = { sizeof(SH3UnitAIProvider), (void *)SH3OV_UNIT_AI,
                                    SH3AD_BIT(SH3AD_ESCORT_TASK) | SH3AD_BIT(SH3AD_GIVE_UP) | SH3AD_BIT(SH3AD_RETIRE),
                                    0, Decide, Released };
    static SH3DamageProvider dmg = { sizeof(SH3DamageProvider), (void *)SH3OV_DAMAGE, SH3DMG_FLOOD, 0, 0, Flood,
                                     Released };
    char line[128];
    int a, b;
    g_api = api;
    info->name = "Fleet sample";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = SH3MOD_AFFECTS_SIM;
    if (!SH3MOD_HAS(api, SinkUnit))
        return SH3MOD_E_UNSUPPORTED;        /* an older game build: no step 5E */
    a = api->ClaimOverride(SH3OV_UNIT_AI, 0, &ai, sizeof(ai));
    b = api->ClaimOverride(SH3OV_DAMAGE, 0, &dmg, sizeof(dmg));
    sprintf(line, "claims: unit AI %s, damage %s", a > 0 ? "ok" : "refused", b > 0 ? "ok" : "refused");
    api->Log(line);
    api->OnEvent(SH3EV_MISSION_START, OnMission, (void *)1);
    api->OnEvent(SH3EV_MISSION_END, OnMission, (void *)0);
    api->OnEvent(SH3EV_KEY, OnKey, 0);
    g_keyLog = api->BindKey("log", "Ctrl+Shift+Z");
    return SH3MOD_OK;
}
