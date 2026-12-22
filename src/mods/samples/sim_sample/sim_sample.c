/* sim_sample.c -- a minimal simulation mod for the Silent Hunter III mod API (API 0.1).
 *
 * It declares SH3MOD_AFFECTS_SIM and changes nothing: it counts the simulation steps and game seconds of the
 * mission, keeps them in the save (PutSaveData / GetSaveData), and registers pass-through filters on the hooked
 * simulation filters (each returns SH3MOD_DEFAULT, so the game's value stays; it counts how often the game asked,
 * logged at the mission end), and counts the simulation's events (weapons fired, explosions, groups arranged, weather
 * changes).  So:
 *   - the in-game check (docs/modernization/MOD_API_INGAME_CHECK.md) plays the same mission with and without it and
 *     compares the state dumps: they must be bit-identical;
 *   - a save made with it records it (<save>.sh3mods); loading that save without it, or a save made without it
 *     with it, shows the "different set of simulation mods" message once and goes on.
 * What a simulation mod decides must follow from the game state and its own saved state, never from wall-clock
 * time, files or the network (MOD_API_GUIDE.md, "Simulation mods").
 *
 * Build: cl /nologo /LD /O2 /W4 /I<path to ModApi> sim_sample.c /Fesim_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
 */
#define _CRT_SECURE_NO_WARNINGS     /* (the plain C library calls, as on every compiler) */
#include <stdio.h>
#include <string.h>
#include "sh3mod.h"

static const SH3ModApi *g_api;

typedef struct State {                      /* what goes into the save: a fixed layout of our own */
    sh3u32 version;
    sh3u32 steps;
    double gameSeconds;
} State;
static State g_state;

/* the pass-through filters and the events: how often each was asked or raised this mission, its loading included
 * (not saved: only log lines at the mission end) */
enum { F_LIGHT, F_COLOR, F_MOON, F_TABLE, F_FOG_OBJECT, F_FOG_SEA, F_SENSOR, F_DIVE, F_SPACING, F_SLOT, F_WEATHER,
       F_LIGHTNING, F_PROFILE, F_COUNT };
static const sh3i32 kFilters[F_COUNT] = { SH3F_AMBIENT_LIGHT, SH3F_LIGHT_COLOR, SH3F_MOON_PHASE, SH3F_ENV_COLOR,
                                          SH3F_CREW_FOG_DISTANCE_OBJECT, SH3F_CREW_FOG_DISTANCE_SEA, SH3F_SENSOR_RANGE,
                                          SH3F_CRASH_DIVE_DEPTH, SH3F_GROUP_SPACING, SH3F_GROUP_SLOT,
                                          SH3F_WEATHER_TRANSITION, SH3F_LIGHTNING, SH3F_ENV_PROFILE };
static sh3u32 g_asked[F_COUNT];
enum { E_FIRED, E_EXPLOSION, E_GROUP, E_WEATHER, E_COUNT };
static const sh3i32 kEvents[E_COUNT] = { SH3EV_WEAPON_FIRED, SH3EV_EXPLOSION, SH3EV_GROUP_ARRANGED,
                                         SH3EV_WEATHER_CHANGED };
static sh3u32 g_raised[E_COUNT];

static void SH3MOD_CALL OnCount(void *user, const void *payload)
{
    (void)payload;
    g_raised[(int)(sh3iptr)user]++;
}

static void SH3MOD_CALL OnSimStep(void *user, const void *payload)
{
    const SH3EvSimStep *e = (const SH3EvSimStep *)payload;
    (void)user;
    g_state.steps++;
    g_state.gameSeconds += e->gameDt;
}

static void SH3MOD_CALL OnMission(void *user, const void *payload)
{
    (void)payload;
    if (user) {                             /* a new mission starts from zero; a loaded save's state comes next */
        g_state.version = 1;
        g_state.steps = 0;
        g_state.gameSeconds = 0;
    } else {
        char line[512];
        sprintf(line, "mission end: %u steps, %.0f game seconds", g_state.steps, g_state.gameSeconds);
        g_api->Log(line);
        sprintf(line, "filters asked: light %u, light colour %u, moon phase %u, colour table %u, fog objects %u, "
                "fog sea %u, sensor range %u, crash dive %u, group spacing %u, group slot %u, weather %u, lightning %u, "
                "sea type %u",
                g_asked[F_LIGHT], g_asked[F_COLOR], g_asked[F_MOON], g_asked[F_TABLE], g_asked[F_FOG_OBJECT],
                g_asked[F_FOG_SEA], g_asked[F_SENSOR], g_asked[F_DIVE], g_asked[F_SPACING], g_asked[F_SLOT],
                g_asked[F_WEATHER], g_asked[F_LIGHTNING], g_asked[F_PROFILE]);
        g_api->Log(line);
        sprintf(line, "events: weapons fired %u, explosions %u, groups arranged %u, weather changes %u",
                g_raised[E_FIRED], g_raised[E_EXPLOSION], g_raised[E_GROUP], g_raised[E_WEATHER]);
        g_api->Log(line);
        memset(g_asked, 0, sizeof(g_asked));    /* (here, not at the start: a mission's loading asks some already) */
        memset(g_raised, 0, sizeof(g_raised));
    }
}

static void SH3MOD_CALL OnSave(void *user, const void *payload)
{
    const SH3EvSave *e = (const SH3EvSave *)payload;
    char line[128];
    State s;
    sh3u32 n = 0;
    if (user) {                             /* SAVE_BEGIN */
        g_api->PutSaveData("state", &g_state, sizeof(g_state));
        return;
    }
    if (g_api->GetSaveData("state", &s, sizeof(s), &n) == SH3MOD_OK && n == sizeof(s) && s.version == 1)
        g_state = s;
    sprintf(line, "save '%s' loaded (flags %u): %u steps, %.0f game seconds", e->name, e->flags, g_state.steps,
            g_state.gameSeconds);
    g_api->Log(line);
}

static int SH3MOD_CALL PassThrough(void *user, const SH3FilterArgs *a)
{
    (void)a;
    g_asked[(int)(sh3iptr)user]++;
    return SH3MOD_DEFAULT;                  /* the game's value stays */
}

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    char line[96];
    int r[F_COUNT], i;
    g_api = api;
    info->name = "Sample simulation mod";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = SH3MOD_AFFECTS_SIM;
    api->OnEvent(SH3EV_SIM_STEP, OnSimStep, 0);
    api->OnEvent(SH3EV_MISSION_START, OnMission, (void *)1);
    api->OnEvent(SH3EV_MISSION_END, OnMission, (void *)0);
    api->OnEvent(SH3EV_SAVE_BEGIN, OnSave, (void *)1);
    api->OnEvent(SH3EV_SAVE_LOADED, OnSave, (void *)0);
    for (i = 0; i < E_COUNT; i++)
        api->OnEvent(kEvents[i], OnCount, (void *)(sh3iptr)i);
    for (i = 0; i < F_COUNT; i++)
        r[i] = api->OnFilter(kFilters[i], PassThrough, (void *)(sh3iptr)i);
    sprintf(line, "pass-through filters: %d %d %d %d %d %d %d %d %d %d %d %d %d", r[0], r[1], r[2], r[3], r[4], r[5],
            r[6], r[7], r[8], r[9], r[10], r[11], r[12]);
    api->Log(line);
    return SH3MOD_OK;
}
