/* filter_demo.c -- a sample mod for the SH3 mod API: every hooked filter of step 2, each with a change you can see.
 *
 * The in-game check of step 2 (docs/modernization/MOD_API_STEP2_INGAME_CHECK.md, part C) uses it to see each filter
 * change the game.  filter_demo\settings.ini names the filters to change ([Demo] Filters=, a comma-separated list,
 * "none" by default: then the mod registers nothing and the game is unchanged).  Each filter logs its first change
 * with the game's value and the new one into filter_demo\filter_demo.log, and how often it changed something at
 * each mission end.
 *
 *   AMBIENT_LIGHT     the light level x0.1 (the AI's night rules see night; nothing on the screen)
 *   LIGHT_COLOR       the sun and the ambient light lose most of their green and blue: the boat, the crew and
 *                     ships lit red (the sky, clouds and sea keep their colours: they come from the colour tables,
 *                     ENV_COLOR, not from the scene's lights)
 *   MOON_PHASE        always a full moon (the moon's picture at night)
 *   ENV_COLOR         the fog colour magenta
 *   FOG_OBJECT        the fog over objects at a quarter of the distance (ships vanish sooner)
 *   FOG_SEA           the fog over the water at a quarter of the distance
 *   SENSOR_RANGE      the player's lookouts see a quarter as far; the AI's sensors reach three times as far
 *   CRASH_DIVE        a crash dive stops at 30 m keel depth
 *   GROUP_SPACING     formations three times as wide (a convoy on the map)
 *   GROUP_SLOT        every unit of a formation 300 m further to starboard of its place
 *   WEATHER           every weather step goes to a storm: rain clouds, heavy rain, wind 15 m/s
 *   LIGHTNING         lightning always on (flashes in any weather)
 *   ENV_PROFILE       the sea type of [Demo] SeaType (default 80: GWX's and OneAlex's Mediterranean colours; 00 is
 *                     the Atlantic, 150 the Arctic); a type without colour tables is refused by the game
 *   CLOUD_TEXTURE     the rain clouds get the clear sky's cloud picture
 *   AMBIENT_VOLUME    the ambient loops (sea, underwater, interior, hydrophone, wind) at a fifth of their level
 *   HYDROPHONE        the hydrophone gain 80 (the game's 90 at each patrol start)
 *
 * MIT No Attribution, like the other samples.
 */
#define _CRT_SECURE_NO_WARNINGS     /* (sprintf, strcpy: plain C, as the other samples) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sh3mod.h"

static const SH3ModApi *g_api;

enum { D_LIGHT, D_COLOR, D_MOON, D_ENVCOLOR, D_FOGOBJ, D_FOGSEA, D_SENSOR, D_DIVE, D_SPACING, D_SLOT, D_WEATHER,
       D_LIGHTNING, D_PROFILE, D_CLOUDS, D_VOLUME, D_COUNT };
static const char *const kNames[D_COUNT] = { "AMBIENT_LIGHT", "LIGHT_COLOR", "MOON_PHASE", "ENV_COLOR", "FOG_OBJECT",
    "FOG_SEA", "SENSOR_RANGE", "CRASH_DIVE", "GROUP_SPACING", "GROUP_SLOT", "WEATHER", "LIGHTNING", "ENV_PROFILE",
    "CLOUD_TEXTURE", "AMBIENT_VOLUME" };
static const sh3i32 kFilters[D_COUNT] = { SH3F_AMBIENT_LIGHT, SH3F_LIGHT_COLOR, SH3F_MOON_PHASE, SH3F_ENV_COLOR,
    SH3F_CREW_FOG_DISTANCE_OBJECT, SH3F_CREW_FOG_DISTANCE_SEA, SH3F_SENSOR_RANGE, SH3F_CRASH_DIVE_DEPTH,
    SH3F_GROUP_SPACING, SH3F_GROUP_SLOT, SH3F_WEATHER_TRANSITION, SH3F_LIGHTNING, SH3F_ENV_PROFILE, SH3F_CLOUD_TEXTURE,
    SH3F_AMBIENT_VOLUME };
static unsigned g_changed[D_COUNT];
static int g_seaType = 80;
static int g_hydrophone;
static char g_clearClouds[128];         /* the clear sky's cloud file (weather 0), for the rain clouds */

static void Logf(const char *fmt, double a, double b, double c, double d)
{
    char line[256];
    sprintf(line, fmt, a, b, c, d);
    g_api->LogFile(line);
}

/* the first change of a filter goes into the log */
static int First(int d)
{
    return g_changed[d]++ == 0;
}

static int SH3MOD_CALL OnFloatFactor(void *user, const SH3FilterArgs *a)
{
    int d = (int)(size_t)user;
    float f = 1.0f;
    if (d == D_LIGHT)
        f = 0.1f;
    else if (d == D_FOGOBJ || d == D_FOGSEA)
        f = 0.25f;
    else if (d == D_SPACING)
        f = 3.0f;
    else if (d == D_VOLUME)
        f = 0.2f;
    else if (d == D_SENSOR) {
        const SH3CtxSensor *c = (const SH3CtxSensor *)a->context;
        f = c->player ? (c->kind == SH3SK_VISUAL ? 0.25f : 1.0f) : 3.0f;
        if (f == 1.0f)
            return SH3MOD_DEFAULT;
    }
    *(float *)a->value = f;
    if (First(d)) {
        char line[128];
        sprintf(line, "%s: the game's value %.3f, the factor %.2f", kNames[d], *(const float *)a->original, f);
        g_api->LogFile(line);
    }
    return SH3MOD_OK;
}

static int SH3MOD_CALL OnLightColor(void *user, const SH3FilterArgs *a)
{
    const SH3CtxLight *c = (const SH3CtxLight *)a->context;
    SH3LightColor *v = (SH3LightColor *)a->value;
    (void)user;
    if (c->light == SH3LIGHT_SUN_REFLECTION)
        return SH3MOD_DEFAULT;
    if (First(D_COLOR))
        Logf("LIGHT_COLOR: the game's (%.2f %.2f %.2f), green and blue x0.3", v->r, v->g, v->b, 0);
    v->g *= 0.3f;
    v->b *= 0.3f;
    return SH3MOD_OK;
}

static int SH3MOD_CALL OnMoon(void *user, const SH3FilterArgs *a)
{
    (void)user;
    if (First(D_MOON))
        Logf("MOON_PHASE: the game's %.3f, now 0.5 (full)", *(const float *)a->original, 0, 0, 0);
    *(float *)a->value = 0.5f;
    return SH3MOD_OK;
}

static int SH3MOD_CALL OnEnvColor(void *user, const SH3FilterArgs *a)
{
    const SH3CtxEnvColor *c = (const SH3CtxEnvColor *)a->context;
    (void)user;
    if (c->slot != SH3EC_FOG)
        return SH3MOD_DEFAULT;
    if (First(D_ENVCOLOR)) {
        char line[96];
        sprintf(line, "ENV_COLOR: the fog colour 0x%08X, now magenta", (unsigned)*(const sh3u32 *)a->original);
        g_api->LogFile(line);
    }
    *(sh3u32 *)a->value = 0xff00ffffu;          /* 0xRRGGBBAA */
    return SH3MOD_OK;
}

static int SH3MOD_CALL OnDive(void *user, const SH3FilterArgs *a)
{
    (void)user;
    if (*(const float *)a->current <= 30.0f)
        return SH3MOD_DEFAULT;
    if (First(D_DIVE))
        Logf("CRASH_DIVE: the game's %.1f m, now 30 m", *(const float *)a->original, 0, 0, 0);
    *(float *)a->value = 30.0f;
    return SH3MOD_OK;
}

static int SH3MOD_CALL OnSlot(void *user, const SH3FilterArgs *a)
{
    SH3GroupSlot *v = (SH3GroupSlot *)a->value;
    (void)user;
    if (First(D_SLOT))
        Logf("GROUP_SLOT: the game's (%.0f, %.0f) m, now 300 m to starboard", v->x, v->z, 0, 0);
    v->x += 300.0;
    return SH3MOD_OK;
}

static int SH3MOD_CALL OnWeather(void *user, const SH3FilterArgs *a)
{
    SH3Weather *v = (SH3Weather *)a->value;
    (void)user;
    if (First(D_WEATHER))
        Logf("WEATHER: the game's clouds %.0f, rain %.0f, wind %.1f m/s; now a storm", v->clouds, v->precipitation,
             v->windSpeed, 0);
    v->clouds = 2;
    v->precipitation = 2;
    v->fog = 3;
    v->windSpeed = 15.0f;
    return SH3MOD_OK;
}

static int SH3MOD_CALL OnLightning(void *user, const SH3FilterArgs *a)
{
    (void)user;
    if (*(const sh3i32 *)a->current)
        return SH3MOD_DEFAULT;
    if (First(D_LIGHTNING))
        Logf("LIGHTNING: the game's off, now on (cloud weather %.2f)", ((const SH3CtxLightning *)a->context)->cloudWeather,
             0, 0, 0);
    *(sh3i32 *)a->value = 1;
    return SH3MOD_OK;
}

static int SH3MOD_CALL OnProfile(void *user, const SH3FilterArgs *a)
{
    (void)user;
    if (First(D_PROFILE))
        Logf("ENV_PROFILE: the game's sea type %.0f, now %.0f (of %.0f in Env.cfg)", *(const sh3i32 *)a->original,
             g_seaType, ((const SH3CtxEnvProfile *)a->context)->seaTypes, 0);
    *(sh3i32 *)a->value = g_seaType;
    return SH3MOD_OK;
}

static int SH3MOD_CALL OnClouds(void *user, const SH3FilterArgs *a)
{
    const SH3CtxCloudTexture *c = (const SH3CtxCloudTexture *)a->context;
    char *v = (char *)a->value;
    (void)user;
    if (c->weather == 0) {                      /* (asked first: remember the clear sky's file) */
        strncpy(g_clearClouds, v, sizeof(g_clearClouds) - 1);
        return SH3MOD_DEFAULT;
    }
    if (c->weather != 2 || !g_clearClouds[0])
        return SH3MOD_DEFAULT;
    if (First(D_CLOUDS)) {
        g_api->LogFile("CLOUD_TEXTURE: the rain clouds' file");
        g_api->LogFile(v);
        g_api->LogFile("  replaced by the clear sky's");
        g_api->LogFile(g_clearClouds);
    }
    strcpy(v, g_clearClouds);
    return SH3MOD_OK;
}

static void SH3MOD_CALL OnMission(void *user, const void *payload)
{
    int i;
    (void)payload;
    if (user) {
        if (g_hydrophone) {
            sh3i32 v = 0;
            int r = g_api->SetGameOption(SH3OPT_VOLUME_HYDROPHONE, 80);
            g_api->GetGameOption(SH3OPT_VOLUME_HYDROPHONE, &v);
            Logf("HYDROPHONE: set 80: %.0f, now %.0f (the patrol start uses it too)", r, v, 0, 0);
        }
        return;
    }
    for (i = 0; i < D_COUNT; i++)
        if (g_changed[i]) {
            char line[96];
            sprintf(line, "mission end: %s changed the game %u times", kNames[i], g_changed[i]);
            g_api->LogFile(line);
            g_changed[i] = 0;
        }
}

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    char list[512], line[160];
    const char *p;
    int i, n = 0;
    g_api = api;
    info->name = "Filter demo";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = SH3MOD_AFFECTS_SIM;
    api->ReadConfig("filter_demo/settings.ini", "Demo", "Filters", "none", list, sizeof(list));
    api->ReadConfig("filter_demo/settings.ini", "Demo", "SeaType", "80", line, sizeof(line));
    g_seaType = atoi(line);
    for (i = 0; i < D_COUNT; i++) {
        size_t len = strlen(kNames[i]);
        int r;
        for (p = strstr(list, kNames[i]); p; p = strstr(p + 1, kNames[i]))
            if ((p == list || p[-1] == ',' || p[-1] == ' ') && (p[len] == 0 || p[len] == ',' || p[len] == ' '))
                break;
        if (!p)
            continue;
        switch (i) {
        case D_COLOR: r = api->OnFilter(kFilters[i], OnLightColor, 0); break;
        case D_MOON: r = api->OnFilter(kFilters[i], OnMoon, 0); break;
        case D_ENVCOLOR: r = api->OnFilter(kFilters[i], OnEnvColor, 0); break;
        case D_DIVE: r = api->OnFilter(kFilters[i], OnDive, 0); break;
        case D_SLOT: r = api->OnFilter(kFilters[i], OnSlot, 0); break;
        case D_WEATHER: r = api->OnFilter(kFilters[i], OnWeather, 0); break;
        case D_LIGHTNING: r = api->OnFilter(kFilters[i], OnLightning, 0); break;
        case D_PROFILE: r = api->OnFilter(kFilters[i], OnProfile, 0); break;
        case D_CLOUDS: r = api->OnFilter(kFilters[i], OnClouds, 0); break;
        default: r = api->OnFilter(kFilters[i], OnFloatFactor, (void *)(size_t)i); break;
        }
        sprintf(line, "filter %s: %d", kNames[i], r);
        api->Log(line);
        n++;
    }
    p = strstr(list, "HYDROPHONE");
    g_hydrophone = p != 0;
    sprintf(line, "%d filter(s) chosen%s", n, g_hydrophone ? ", and the hydrophone gain" : "");
    api->Log(line);
    api->OnEvent(SH3EV_MISSION_START, OnMission, (void *)1);
    api->OnEvent(SH3EV_MISSION_END, OnMission, (void *)0);
    return SH3MOD_OK;
}

SH3MOD_EXPORT void SH3MOD_CALL SH3Mod_Shutdown(void)
{
}
