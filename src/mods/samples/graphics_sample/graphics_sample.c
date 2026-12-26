/* graphics_sample.c -- the step 5C calls (API 0.7) of the Silent Hunter III mod API: the sky layer, the scene's
 * picture, mod shaders and the sky's visibility.
 *
 *   Ctrl+Shift+8   the demo on or off (off at the start):
 *                    stars of its own in the sky layer at night (SH3RL_3D_SKY, Draw3DSprites at the layer's
 *                    skyRadius), in the sky and in the water's reflection; they fade in as the sun goes down
 *                    water drops on the lens: the scene's picture (RequestSceneTexture, GetSceneTexture) drawn over
 *                    the view through a drop map with a shader (CreateShader, SetShaderConstants, DrawShaded)
 *                    a glow around the moon that fades when something hides the moon (QuerySkyVisibility)
 *   Ctrl+Shift+9   logs the demo's state: the shader, the picture, the moon's visibility, the last sky layer
 *   events         a lost and a reset graphics device (SH3EV_DEVICE_LOST, SH3EV_DEVICE_RESET): the shader, the
 *                  images and the queries are the engine's and come back by themselves; the sample only logs them
 *
 * The shaders are Direct3D 9 assembly (below), as the game's own; graphics_sample\drops.tga is made by
 * build_samples.py (the red and green channels: how far a drop bends the view, 128 = not at all; alpha: the drop).
 * A presentation mod (no SH3MOD_AFFECTS_SIM).
 *
 * Build: cl /nologo /LD /O2 /W4 /I<path to ModApi> graphics_sample.c /Fegraphics_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
 * MIT No Attribution, like the other samples.
 */
#define _CRT_SECURE_NO_WARNINGS     /* (sprintf, as the other samples) */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "sh3mod.h"

/* The drops: two triangles over the whole view.  The vertex shader ignores the position the host gives it and puts
 * each corner on the screen from its third texture coordinate set (stage 2 has no image: its u, v arrive as given);
 * stage 0 carries the scene's picture, stage 1 the drop map. */
static const char kDropsVs[] =
    "vs_1_1\n"
    "dcl_position v0\n"
    "dcl_texcoord0 v1\n"
    "dcl_texcoord1 v2\n"
    "dcl_texcoord2 v3\n"
    "mad oPos.xy, v3.xy, c16.xy, c16.zw     ; x = 2u - 1, y = 1 - 2v\n"
    "mov oPos.zw, c17.xy                    ; z 0.5, w 1\n"
    "mov oT0.xy, v1.xy                      ; the picture\n"
    "mov oT1.xy, v2.xy                      ; the drop map\n";
static const char kDropsPs[] =
    "ps_2_0\n"
    "def c2, -0.5, -0.5, 0, 0\n"
    "dcl t0.xy\n"
    "dcl t1.xy\n"
    "dcl_2d s0\n"
    "dcl_2d s1\n"
    "texld r0, t1, s1                       ; the drop: bend in r, g; alpha its shape\n"
    "add r1.xy, r0, c2\n"
    "mad r1.xy, r1, c0.x, t0                ; c0.x: how far, in the picture's coordinates\n"
    "texld r2, r1, s0\n"
    "mul r2.a, r0.a, c0.y                   ; c0.y: how much of the drop shows\n"
    "mov oC0, r2\n";

#define STARS 600

static const SH3ModApi *g_api;
static sh3i32 g_keyDemo, g_keyLog;
static int g_demo;
static SH3Shader g_drops;
static int g_dropsState = 1;                /* CreateShader's answer (1: not made yet) */
static SH3Image g_dropMap;
static int g_dropMapTried;
static float g_star[STARS][4];              /* a unit vector (x east, y up, z north) and a brightness */
static SH3Environment g_env;
static SH3CameraState g_cam;
static int g_frameOk;                       /* g_env and g_cam are this frame's */
static float g_moonSeen = -1.0f;            /* QuerySkyVisibility's last answer */
static int g_moonAnswer = SH3MOD_E_NOTFOUND;
static int g_lastPicture = SH3MOD_E_NOTFOUND, g_lastDraw = SH3MOD_OK, g_starsDrawn;
static float g_lastRadius;

static void Line(const char *text) { g_api->Log(text); }

/* the same stars every run: a small generator of its own (not the game's random streams, which a presentation
 * mod should leave alone) */
static unsigned g_seed = 12345u;
static float Rand01(void)
{
    g_seed = g_seed * 1664525u + 1013904223u;
    return (float)(g_seed >> 8) / 16777216.0f;
}

static void MakeStars(void)
{
    int i;
    for (i = 0; i < STARS; i++) {
        float y = 0.03f + 0.97f * Rand01(), a = 6.2831853f * Rand01(), r = sqrtf(1.0f - y * y);
        float b = Rand01();
        g_star[i][0] = r * sinf(a);
        g_star[i][1] = y;
        g_star[i][2] = r * cosf(a);
        g_star[i][3] = 0.25f + 0.75f * b * b * b;      /* few bright ones */
    }
}

static float Clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }

static void SH3MOD_CALL OnFrame(void *user, const void *payload)
{
    (void)user; (void)payload;
    g_frameOk = 0;
    if (!g_demo)
        return;
    memset(&g_env, 0, sizeof(g_env));
    g_env.size = sizeof(g_env);
    memset(&g_cam, 0, sizeof(g_cam));
    g_cam.size = sizeof(g_cam);
    g_frameOk = g_api->GetEnvironment(&g_env) == SH3MOD_OK && g_api->GetCamera(&g_cam) == SH3MOD_OK;
}

/* the stars, just inside the dome (the sky layer: depth-tested, no fog, added to the sky's colour) */
static void Stars(const SH3EvRender *e)
{
    static SH3Sprite3D s[STARS];
    float night = Clamp01(-g_env.sunAltitude / 8.0f), clear = Clamp01(1.0f - g_env.cloudWeather), r, size;
    int i, n = 0;
    if (night <= 0.0f || clear <= 0.0f || e->skyRadius <= 0.0f)
        return;
    r = e->skyRadius * 0.95f;
    size = r * 0.0025f;                     /* about 0.15 degrees across */
    for (i = 0; i < STARS; i++) {
        unsigned a = (unsigned)(255.0f * night * clear * g_star[i][3]);
        if (!a)
            continue;
        s[n].x = g_star[i][0] * r;
        s[n].y = g_star[i][1] * r;
        s[n].z = g_star[i][2] * r;
        s[n].size = size * (0.6f + 0.6f * g_star[i][3]);
        s[n].color = SH3_RGBA(a, a, a, 255);            /* (additive: the colour is the light) */
        n++;
    }
    /* the origin at the camera: the sky layer's points are metres from it ((0, 0, 0) of the sprites) */
    if (n && g_api->Draw3DSprites(g_cam.x, g_cam.y, g_cam.z, s, n, 0, SH3D3_ADDITIVE) == SH3MOD_OK)
        g_starsDrawn = n;
    g_lastRadius = e->skyRadius;
}

/* the moon's glow: over the scene (no depth test), as bright as the moon is lit and seen */
static void MoonGlow(void)
{
    SH3Sprite3D s;
    float k;
    if (g_env.moonAltitude <= -1.0f)
        return;
    g_moonAnswer = g_api->QuerySkyVisibility(0, g_env.moonAzimuth, g_env.moonAltitude, 0.4f, &g_moonSeen);
    if (g_moonAnswer != SH3MOD_OK || g_moonSeen <= 0.0f)
        return;
    k = g_moonSeen * g_env.moonIllumination * Clamp01(-g_env.sunAltitude / 8.0f) * 0.35f;
    s.x = g_env.moonDirection[0] * 1000.0f;
    s.y = g_env.moonDirection[1] * 1000.0f;
    s.z = g_env.moonDirection[2] * 1000.0f;
    s.size = 120.0f;                        /* about 7 degrees across at 1 km */
    s.color = SH3_RGBA((unsigned)(200.0f * k), (unsigned)(215.0f * k), (unsigned)(255.0f * k), 255);
    if (k > 0.0f)
        g_api->Draw3DSprites(g_cam.x, g_cam.y, g_cam.z, &s, 1, 0, SH3D3_ADDITIVE);
}

/* the drops over the scene's picture */
static void Drops(void)
{
    SH3SceneTexture st;
    SH3ShadedDraw d;
    SH3Vertex3D v[6];
    static const float kU[6] = { 0, 1, 1, 0, 1, 0 }, kV[6] = { 0, 0, 1, 0, 1, 1 };
    float c[4];
    int i;
    memset(&st, 0, sizeof(st));
    st.size = sizeof(st);
    g_lastPicture = g_api->GetSceneTexture(&st);
    if (g_lastPicture != SH3MOD_OK || !g_drops || !g_dropMap)
        return;
    c[0] = 0.04f * (st.u1 - st.u0);         /* the bend: 4% of the view at a drop's edge */
    c[1] = 0.85f;
    c[2] = c[3] = 0.0f;
    g_api->SetShaderConstants(g_drops, SH3SH_PIXEL, 0, 1, c);
    for (i = 0; i < 6; i++) {
        /* the vertex shader places the corners on the screen; these points (a square 10 m in front of the camera,
         * from its rotation: columns x right, y up, z ahead) only keep the triangles in view for the engine */
        const float *m = g_cam.rotation;
        float a = (kU[i] - 0.5f) * 10.0f, b = (0.5f - kV[i]) * 10.0f;
        v[i].x = m[2] * 10.0f + m[0] * a + m[1] * b;
        v[i].y = m[5] * 10.0f + m[3] * a + m[4] * b;
        v[i].z = m[8] * 10.0f + m[6] * a + m[7] * b;
        v[i].color = 0xffffffffu;
        v[i].u = kU[i];
        v[i].v = kV[i];
    }
    memset(&d, 0, sizeof(d));
    d.size = sizeof(d);
    d.shader = g_drops;
    d.originX = g_cam.x;
    d.originY = g_cam.y;
    d.originZ = g_cam.z;
    d.vertices = v;
    d.count = 6;
    d.images[0] = st.image;
    d.images[1] = g_dropMap;
    d.flags = SH3D3_NO_DEPTH_TEST;
    g_lastDraw = g_api->DrawShaded(&d);
    if (g_lastDraw != SH3MOD_OK)
        g_drops = 0;                        /* (logged by the host; not tried every frame) */
}

static void SH3MOD_CALL OnRender(void *user, const void *payload)
{
    const SH3EvRender *e = (const SH3EvRender *)payload;
    (void)user;
    if (!g_demo || !g_frameOk)
        return;
    if (!g_dropMapTried) {                  /* images are loaded inside SH3EV_RENDER */
        g_dropMapTried = 1;
        g_dropMap = g_api->LoadImageFile("graphics_sample/drops.tga");
        if (!g_dropMap)
            Line("no graphics_sample\\drops.tga: no drops");
    }
    if (e->layer == SH3RL_3D_SKY)
        Stars(e);
    else if (e->layer == SH3RL_3D_OVERLAY) {
        Drops();
        MoonGlow();
    }
}

static void LogState(void)
{
    char line[300];
    sprintf(line, "demo %s; shader %u (create %d), drop map %u; picture %d, drops %d; moon seen %.2f (%d); "
            "stars %d at %.0f m", g_demo ? "on" : "off", g_drops, g_dropsState, g_dropMap, g_lastPicture, g_lastDraw,
            g_moonSeen, g_moonAnswer, g_starsDrawn, g_lastRadius);
    Line(line);
}

static void SH3MOD_CALL OnKey(void *user, const void *payload)
{
    const SH3EvKey *e = (const SH3EvKey *)payload;
    (void)user;
    if (e->binding == g_keyLog)
        LogState();
    else if (e->binding == g_keyDemo) {
        g_demo = !g_demo;
        g_api->RequestSceneTexture(g_demo);    /* (the copy costs a little each frame: only while it is used) */
        Line(g_demo ? "graphics demo on" : "graphics demo off");
    }
}

static void SH3MOD_CALL OnDevice(void *user, const void *payload)
{
    (void)payload;
    Line(user ? "device reset: the engine made the shader, the images and the queries again" : "device lost");
}

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    float k[8] = { 2.0f, -2.0f, -1.0f, 1.0f, 0.5f, 1.0f, 0.0f, 0.0f };
    g_api = api;
    info->name = "Graphics sample";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = 0;                        /* presentation: only what is drawn */
    if (!SH3MOD_HAS(api, QuerySkyVisibility))
        return SH3MOD_E_UNSUPPORTED;        /* an older game build: no step 5C */
    MakeStars();
    /* made here, before the game's 3D engine runs: the host assembles them at the first draw (an error then goes
     * to the mods log and DrawShaded answers it) */
    g_dropsState = api->CreateShader(kDropsVs, kDropsPs, &g_drops);
    if (g_drops)
        api->SetShaderConstants(g_drops, SH3SH_VERTEX, SH3_SHADER_MOD_CONSTANT, 2, k);
    api->OnEvent(SH3EV_FRAME, OnFrame, 0);
    api->OnEvent(SH3EV_RENDER, OnRender, 0);
    api->OnEvent(SH3EV_KEY, OnKey, 0);
    api->OnEvent(SH3EV_DEVICE_LOST, OnDevice, (void *)0);
    api->OnEvent(SH3EV_DEVICE_RESET, OnDevice, (void *)1);
    g_keyDemo = api->BindKey("demo", "Ctrl+Shift+8");
    g_keyLog = api->BindKey("log", "Ctrl+Shift+9");
    return SH3MOD_OK;
}

SH3MOD_EXPORT void SH3MOD_CALL SH3Mod_Shutdown(void)
{
    if (g_drops)
        g_api->DestroyShader(g_drops);      /* (the host would too) */
}
