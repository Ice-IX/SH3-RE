/* weather_sample.c -- a sample weather provider for the SH3 mod API (API 0.2, step 3; drizzle: API 0.5, step 5B).
 *
 * It claims SH3OV_WEATHER (the weather provider) and supplies the weather in one of four modes, chosen in
 * weather_sample\settings.ini ([Weather] Mode=):
 *
 *   game   (the default) the game's own weather: every update returns the game's targets of that frame (after its
 *          weather step, when one ran) unchanged.  The provider's whole path runs, but the state it applies is the
 *          game's, so a state dump with this mod is bit-identical to one without it (design 15 step 3's test; the
 *          in-game check, docs/modernization/MOD_API_STEP3_INGAME_CHECK.md, part A).  The start weather stays the
 *          mission's or the save's (Init answers SH3MOD_DEFAULT).
 *   calm   clear sky, no rain, no fog, 2 m/s from the west (the wind now follows at the game's speed); from the start
 *   storm  rain clouds, heavy rain, 15 m/s from the north-west, lightning on; from the start
 *   drizzle  rain clouds, a light rain (intensity 0.25) under a light fog (fog 1: SH3WS_FOG_IN_RAIN; the game would
 *          have fog 3 while it rains), 5 m/s from the south-west, no lightning; from the start.  A game older than API
 *          0.5 has neither flag: the mode is then the game's
 *
 * Each mission end logs how often the provider was updated, in how many of those the game's step ran, and the last
 * targets.  A weather provider affects the simulation (the AI's sight, the sea, the sensors): SH3MOD_AFFECTS_SIM, and
 * what it decides follows from the context and the mod's settings only, never from wall-clock time (MOD_API_GUIDE.md,
 * "Simulation mods").
 *
 * Build: cl /nologo /LD /O2 /W4 /I<path to ModApi> weather_sample.c /Feweather_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
 * MIT No Attribution, like the other samples.
 */
#define _CRT_SECURE_NO_WARNINGS     /* (sprintf, as the other samples) */
#include <stdio.h>
#include <string.h>
#include "sh3mod.h"

static const SH3ModApi *g_api;

enum { M_GAME, M_CALM, M_STORM, M_DRIZZLE };
static const char *const kModes[] = { "game", "calm", "storm", "drizzle" };
static int g_mode;
static unsigned g_updates, g_steps;
static SH3Weather g_last;

/* the fixed weather of calm, storm and drizzle */
static void Fixed(SH3WeatherState *s)
{
    if (g_mode == M_CALM) {
        s->weather.clouds = 0;
        s->weather.precipitation = 0;
        s->weather.fog = 0;
        s->weather.windSpeed = 2.0f;
        s->weather.windHeading = 270.0f;
        s->lightning = 0;
    } else if (g_mode == M_DRIZZLE) {
        s->weather.clouds = 2;
        s->weather.precipitation = 1;
        s->precipIntensity = 0.25f;
        s->weather.fog = 1;
        s->weather.windSpeed = 5.0f;
        s->weather.windHeading = 225.0f;
        s->lightning = 0;
        s->mask = SH3WS_CLOUDS | SH3WS_PRECIPITATION | SH3WS_PRECIP_INTENSITY | SH3WS_FOG | SH3WS_FOG_IN_RAIN | SH3WS_WIND
                  | SH3WS_LIGHTNING;
        return;
    } else {
        s->weather.clouds = 2;
        s->weather.precipitation = 2;
        s->weather.fog = 3;
        s->weather.windSpeed = 15.0f;
        s->weather.windHeading = 315.0f;
        s->lightning = 1;
    }
    s->mask = SH3WS_CLOUDS | SH3WS_PRECIPITATION | SH3WS_FOG | SH3WS_WIND | SH3WS_LIGHTNING;
}

static int SH3MOD_CALL Init(void *user, const SH3WeatherCtx *ctx, SH3WeatherState *s)
{
    char line[160];
    (void)user;
    sprintf(line, "init (%s): the %s weather is clouds %d, precipitation %d, fog %d, wind %.1f m/s from %.0f",
            kModes[g_mode], ctx->load ? "save's" : "mission's", ctx->game.clouds, ctx->game.precipitation,
            ctx->game.fog, ctx->game.windSpeed, ctx->game.windHeading);
    g_api->Log(line);
    g_updates = g_steps = 0;
    if (g_mode == M_GAME)
        return SH3MOD_DEFAULT;              /* the start weather stays the game's */
    Fixed(s);
    g_last = s->weather;
    return SH3MOD_OK;
}

static int SH3MOD_CALL Update(void *user, const SH3WeatherCtx *ctx, SH3WeatherState *s)
{
    (void)user;
    g_updates++;
    if (ctx->gameStep)
        g_steps++;
    if (g_mode == M_GAME) {
        s->weather = ctx->game;             /* the game's targets of this frame, unchanged */
        s->mask = SH3WS_CLOUDS | SH3WS_PRECIPITATION | SH3WS_FOG | SH3WS_WIND;
    } else
        Fixed(s);
    g_last = s->weather;
    return SH3MOD_OK;
}

static void SH3MOD_CALL Release(void *user)
{
    (void)user;
    g_api->Log("the weather claim ended");
}

static const SH3WeatherProvider g_provider = { sizeof(SH3WeatherProvider), 0, Init, Update, Release };

static void SH3MOD_CALL OnMissionEnd(void *user, const void *payload)
{
    char line[200];
    (void)user; (void)payload;
    sprintf(line, "mission end: %u update(s), the game's step in %u; last targets clouds %d, precipitation %d, fog %d, "
            "wind %.1f m/s from %.0f", g_updates, g_steps, g_last.clouds, g_last.precipitation, g_last.fog,
            g_last.windSpeed, g_last.windHeading);
    g_api->Log(line);
}

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    char mode[32], line[96];
    int i, r;
    g_api = api;
    info->name = "Weather sample";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = SH3MOD_AFFECTS_SIM;
    if (!SH3MOD_HAS(api, SetWeather)) {     /* a game built for API 0.1: no weather provider */
        api->Log("this game has no weather provider (API 0.1)");
        return SH3MOD_OK;
    }
    api->ReadConfig("weather_sample/settings.ini", "Weather", "Mode", "game", mode, sizeof(mode));
    g_mode = M_GAME;
    for (i = 0; i < 4; i++)
        if (!_stricmp(mode, kModes[i]))
            g_mode = i;
    if (g_mode == M_DRIZZLE && !SH3MOD_HAS(api, GetOptics)) {      /* (a game older than 0.5: no fog in rain) */
        api->Log("drizzle needs API 0.5: the game's weather");
        g_mode = M_GAME;
    }
    r = api->ClaimOverride(SH3OV_WEATHER, 0, &g_provider, sizeof(g_provider));
    sprintf(line, "mode %s, weather claim %s", kModes[g_mode], r > 0 ? "granted" : "refused");
    api->Log(line);
    api->OnEvent(SH3EV_MISSION_END, OnMissionEnd, 0);
    return SH3MOD_OK;
}

SH3MOD_EXPORT void SH3MOD_CALL SH3Mod_Shutdown(void)
{
}
