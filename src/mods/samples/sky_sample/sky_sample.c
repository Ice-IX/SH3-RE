/* sky_sample.c -- the step 5B calls (API 0.5) of the Silent Hunter III mod API: the optics, the sea and the sky.
 *
 *   Ctrl+Shift+6   logs what the player looks through (GetOptics), the sea under the camera (SeaHeight, nearest
 *                  and bilinear; GetSeaPatch's highest and lowest point) and the sun's and moon's bearings
 *                  (GetEnvironment, 0.5 fields)
 *   Ctrl+Shift+7   the sky demo on or off (off at the start):
 *                    the stars twice as large at night (SH3F_STARS)
 *                    the clouds lit by the moon while the sun is down and the moon up (SH3F_CLOUD_LIGHT)
 *                    no sun disc and no glare in the periscopes, binoculars and UZO under rain clouds
 *                    (SH3F_SUN_VISIBILITY)
 *                    no water drops on the lens (SH3F_GAME_LENS_EFFECT; the blur of diving stays)
 *   events         a camera change or the map shown (SH3EV_VIEW_CHANGED), a periscope or the snorkel moving or
 *                  breaking the surface (SH3EV_MAST_MOVED), a lightning strike with its thunder's delay
 *                  (SH3EV_LIGHTNING)
 *
 * A presentation mod (no SH3MOD_AFFECTS_SIM): its filters change only what is drawn.
 *
 * Build: cl /nologo /LD /O2 /W4 /I<path to ModApi> sky_sample.c /Fesky_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
 * MIT No Attribution, like the other samples.
 */
#define _CRT_SECURE_NO_WARNINGS     /* (sprintf, as the other samples) */
#include <stdio.h>
#include <string.h>
#include "sh3mod.h"

static const SH3ModApi *g_api;
static sh3i32 g_keyLog, g_keyDemo;
static int g_demo;
static SH3Environment g_env;                /* this frame's, while the demo is on */
static int g_envOk;

static void Line(const char *text) { g_api->Log(text); }

static const char *CameraName(int c)
{
    switch (c) {
    case SH3CAM_PERISCOPE: return "attack periscope";
    case SH3CAM_OBSERVATION_PERISCOPE: return "observation periscope";
    case SH3CAM_BINOCULAR: return "binoculars";
    case SH3CAM_UZO: return "UZO";
    case SH3CAM_CONNING_DECK: return "bridge";
    case SH3CAM_FREE: return "free camera";
    case SH3CAM_NAVIGATOR: return "navigator";
    case SH3CAM_NONE: return "none";
    default: return "other";
    }
}

static int Optical(int c)
{
    return c == SH3CAM_PERISCOPE || c == SH3CAM_OBSERVATION_PERISCOPE || c == SH3CAM_BINOCULAR || c == SH3CAM_UZO;
}

static void LogAll(void)
{
    SH3Optics o;
    SH3CameraState cam;
    static SH3SeaPatch patch;               /* (17 KB: not on the stack) */
    SH3Environment env;
    char line[400];
    float h = 0.0f, hb = 0.0f, lo = 1e9f, hi = -1e9f;
    int i, r;
    memset(&o, 0, sizeof(o));
    o.size = sizeof(o);
    r = g_api->GetOptics(&o);
    if (r != SH3MOD_OK) {
        sprintf(line, "optics: %d (not in a mission)", r);
        Line(line);
        return;
    }
    sprintf(line, "optics: %s (%d), scene %d, zoom %.1f, eye %.1f m above the water; attack periscope %.2f raised, "
            "head %.1f m; observation %.2f, head %.1f m; snorkel %.2f, head %.1f m; lens effect %d at %.2f",
            CameraName(o.camera), o.camera, o.scene, o.zoom, o.eyeAboveWater, o.mastRaised[0], o.mastHead[0],
            o.mastRaised[1], o.mastHead[1], o.mastRaised[2], o.mastHead[2], o.lensEffect, o.lensAmount);
    Line(line);
    memset(&cam, 0, sizeof(cam));
    cam.size = sizeof(cam);
    if (g_api->GetCamera(&cam) == SH3MOD_OK && g_api->SeaHeight(cam.x, cam.z, 0, &h) == SH3MOD_OK
        && g_api->SeaHeight(cam.x, cam.z, SH3SEA_BILINEAR, &hb) == SH3MOD_OK) {
        sprintf(line, "sea under the camera: %.2f m (nearest vertex), %.2f m (bilinear)", h, hb);
        Line(line);
    }
    patch.size = sizeof(patch);
    if (g_api->GetSeaPatch(&patch) == SH3MOD_OK) {
        for (i = 0; i < SH3_SEA_GRID * SH3_SEA_GRID; i++) {
            if (patch.heights[i] < lo)
                lo = patch.heights[i];
            if (patch.heights[i] > hi)
                hi = patch.heights[i];
        }
        sprintf(line, "sea patch: %.0f x %.0f m, heights %.2f to %.2f m", patch.periodX, patch.periodZ, lo, hi);
        Line(line);
    }
    memset(&env, 0, sizeof(env));
    env.size = sizeof(env);
    if (g_api->GetEnvironment(&env) == SH3MOD_OK) {
        sprintf(line, "sky: sun %.1f deg up at bearing %.0f, moon %.1f deg up at bearing %.0f (%.0f%% lit)",
                env.sunAltitude, env.sunAzimuth, env.moonAltitude, env.moonAzimuth, env.moonIllumination * 100.0f);
        Line(line);
    }
}

/* ---- the sky demo's filters */
static void SH3MOD_CALL OnFrame(void *user, const void *payload)
{
    (void)user; (void)payload;
    if (!g_demo)
        return;
    memset(&g_env, 0, sizeof(g_env));
    g_env.size = sizeof(g_env);
    g_envOk = g_api->GetEnvironment(&g_env) == SH3MOD_OK;
}

static int SH3MOD_CALL OnStars(void *user, const SH3FilterArgs *a)
{
    float *v = (float *)a->value;
    (void)user;
    if (!g_demo || *v <= 0.0f)
        return SH3MOD_DEFAULT;
    *v = *v * 2.0f > 4.0f ? 4.0f : *v * 2.0f;   /* (4 at most) */
    return SH3MOD_OK;
}

static int SH3MOD_CALL OnCloudLight(void *user, const SH3FilterArgs *a)
{
    SH3CloudLight *l = (SH3CloudLight *)a->value;
    float k;
    int i;
    (void)user;
    if (!g_demo || !g_envOk || g_env.sunAltitude > 0.0f || g_env.moonAltitude <= 0.0f)
        return SH3MOD_DEFAULT;
    k = 0.35f * g_env.moonIllumination;     /* a pale blue moonlight */
    l->lightColor[0] = 0.8f * k;
    l->lightColor[1] = 0.85f * k;
    l->lightColor[2] = 1.0f * k;
    for (i = 0; i < 3; i++)
        l->direction[i] = g_env.moonDirection[i];
    return SH3MOD_OK;
}

static int SH3MOD_CALL OnSun(void *user, const SH3FilterArgs *a)
{
    const SH3CtxSunVisibility *c = (const SH3CtxSunVisibility *)a->context;
    SH3SunVisibility *v = (SH3SunVisibility *)a->value;
    (void)user;
    if (!g_demo || !g_envOk || !Optical(c->camera) || g_env.cloudWeather < 1.5f)
        return SH3MOD_DEFAULT;
    v->disc = 0;
    v->halo = 0.0f;
    return SH3MOD_OK;
}

static int SH3MOD_CALL OnLens(void *user, const SH3FilterArgs *a)
{
    SH3LensEffect *v = (SH3LensEffect *)a->value;
    (void)user;
    if (!g_demo || v->effect != SH3LE_DROPLETS)
        return SH3MOD_DEFAULT;
    v->effect = SH3LE_NONE;
    v->amount = 0.0f;
    return SH3MOD_OK;
}

/* ---- the events */
static void SH3MOD_CALL OnView(void *user, const void *payload)
{
    const SH3EvViewChanged *e = (const SH3EvViewChanged *)payload;
    char line[160];
    (void)user;
    sprintf(line, "view: %s -> %s%s", CameraName(e->previousCamera), CameraName(e->camera),
            e->scene != e->previousScene ? (e->scene ? ", the scene back" : ", a full-screen page") : "");
    Line(line);
}

static void SH3MOD_CALL OnMast(void *user, const void *payload)
{
    static const char *const kMast[] = { "attack periscope", "observation periscope", "snorkel" };
    static const char *const kChange[] = { "", "starts moving", "stops", "breaks the surface", "goes under" };
    const SH3EvMastMoved *e = (const SH3EvMastMoved *)payload;
    char line[160];
    (void)user;
    if (e->mast < 0 || e->mast > 2 || e->change < 1 || e->change > 4)
        return;
    sprintf(line, "mast: the %s %s (%.2f raised, head %.1f m)", kMast[e->mast], kChange[e->change], e->raised, e->head);
    Line(line);
}

static void SH3MOD_CALL OnLightning(void *user, const void *payload)
{
    const SH3EvLightning *e = (const SH3EvLightning *)payload;
    char line[160];
    (void)user;
    sprintf(line, "lightning: %.0f m away at bearing %.0f%s; thunder in %.1f s", e->distance, e->bearing,
            e->inView ? " (in view)" : "", e->distance / 343.0f);
    Line(line);
}

static void SH3MOD_CALL OnKey(void *user, const void *payload)
{
    const SH3EvKey *e = (const SH3EvKey *)payload;
    (void)user;
    if (e->binding == g_keyLog)
        LogAll();
    else if (e->binding == g_keyDemo) {
        g_demo = !g_demo;
        g_envOk = 0;
        Line(g_demo ? "sky demo on" : "sky demo off");
    }
}

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    g_api = api;
    info->name = "Sky sample";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = 0;                        /* presentation: only what is drawn */
    if (!SH3MOD_HAS(api, GetOptics))
        return SH3MOD_E_UNSUPPORTED;        /* an older game build: no step 5B */
    api->OnEvent(SH3EV_FRAME, OnFrame, 0);
    api->OnEvent(SH3EV_VIEW_CHANGED, OnView, 0);
    api->OnEvent(SH3EV_MAST_MOVED, OnMast, 0);
    api->OnEvent(SH3EV_LIGHTNING, OnLightning, 0);
    api->OnEvent(SH3EV_KEY, OnKey, 0);
    api->OnFilter(SH3F_STARS, OnStars, 0);
    api->OnFilter(SH3F_CLOUD_LIGHT, OnCloudLight, 0);
    api->OnFilter(SH3F_SUN_VISIBILITY, OnSun, 0);
    api->OnFilter(SH3F_GAME_LENS_EFFECT, OnLens, 0);
    g_keyLog = api->BindKey("log", "Ctrl+Shift+6");
    g_keyDemo = api->BindKey("demo", "Ctrl+Shift+7");
    return SH3MOD_OK;
}

SH3MOD_EXPORT void SH3MOD_CALL SH3Mod_Shutdown(void)
{
}
