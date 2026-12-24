/* world_sample.c -- a sample presentation mod for the SH3 mod API (API 0.2, step 3): 3D drawing, the rain's look and
 * the reports' text.
 *
 *   Markers   (SH3RL_3D_WORLD) a mast over every ship and boat in the 3D scene: a line from 20 to 60 m above it and
 *             a light at its top, blue for the Allies, red for the Axis, white for neutrals (the player's boat and
 *             sunk ones have none).  The lines are hidden behind nearer things and fade in the scene's fog; the
 *             lights are added to the picture and seen through everything.
 *   Rain      (SH3F_PRECIP_RENDER) "snow": the rain's streaks white and short (a tenth of their length); "off": no
 *             streaks; "game": the game's rain (the filter is not registered).
 *   Reports   (SH3F_REPORT_TEXT) a line added to each report with the game's values behind it: the weather report's
 *             fog index and wind, the patrol report's torpedoes and tonnage, the contact report's bearing.
 *
 * Chosen in world_sample\settings.ini ([World] Markers=1, Rain=snow, Reports=1).  A presentation mod: it changes what
 * the player sees, never the simulation (no SH3MOD_AFFECTS_SIM), so it may be added or removed at any time.
 *
 * Build: cl /nologo /LD /O2 /W4 /I<path to ModApi> world_sample.c /Feworld_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
 * MIT No Attribution, like the other samples.
 */
#define _CRT_SECURE_NO_WARNINGS     /* (sprintf, as the other samples) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sh3mod.h"

static const SH3ModApi *g_api;

#define MAX_MARKERS 512
static SH3Vertex3D g_lines[MAX_MARKERS * 2];
static SH3Sprite3D g_lights[MAX_MARKERS];
static unsigned g_drawn, g_rainFrames, g_reports;
enum { R_GAME, R_SNOW, R_OFF };
static int g_rain;

static sh3u32 SideColor(int side, int alpha)
{
    return side == 1 ? SH3_RGBA(80, 140, 255, alpha) : side == 2 ? SH3_RGBA(255, 70, 50, alpha)
                                                    : SH3_RGBA(240, 240, 240, alpha);
}

static void SH3MOD_CALL OnRender(void *user, const void *payload)
{
    const SH3EvRender *ev = (const SH3EvRender *)payload;
    SH3CameraState cam;
    SH3UnitInfo u;
    SH3Unit h;
    int n = 0;
    (void)user;
    if (ev->layer != SH3RL_3D_WORLD || ev->underwater)
        return;
    cam.size = sizeof(cam);
    if (g_api->GetCamera(&cam) != SH3MOD_OK)
        return;
    for (h = g_api->UnitFirst(); h != SH3_NO_UNIT && n < MAX_MARKERS; h = g_api->UnitNext(h)) {
        float dx, dz, y;
        u.size = sizeof(u);
        if (g_api->GetUnit(h, &u) != SH3MOD_OK || !(u.flags & SH3UF_SPAWNED) || (u.flags & (SH3UF_PLAYER | SH3UF_SUNK)))
            continue;
        dx = (float)(u.x - cam.x);          /* metres from the camera: the origin of the batch */
        dz = (float)(u.z - cam.z);
        y = u.y - cam.y;
        g_lines[n * 2].x = dx;      g_lines[n * 2].y = y + 20.0f;     g_lines[n * 2].z = dz;
        g_lines[n * 2 + 1].x = dx;  g_lines[n * 2 + 1].y = y + 60.0f; g_lines[n * 2 + 1].z = dz;
        g_lines[n * 2].color = SideColor(u.side, 255);
        g_lines[n * 2 + 1].color = SideColor(u.side, 96);
        g_lines[n * 2].u = g_lines[n * 2].v = g_lines[n * 2 + 1].u = g_lines[n * 2 + 1].v = 0.0f;
        g_lights[n].x = dx;
        g_lights[n].y = y + 62.0f;
        g_lights[n].z = dz;
        g_lights[n].size = 8.0f;
        g_lights[n].color = SideColor(u.side, 200);
        n++;
    }
    if (!n)
        return;
    g_api->Draw3DLines(cam.x, cam.y, cam.z, g_lines, n * 2, SH3D3_FOG);
    g_api->Draw3DSprites(cam.x, cam.y, cam.z, g_lights, n, 0, SH3D3_NO_DEPTH_TEST | SH3D3_ADDITIVE);
    g_drawn++;
}

static int SH3MOD_CALL OnRain(void *user, const SH3FilterArgs *a)
{
    SH3PrecipRender *r = (SH3PrecipRender *)a->value;
    (void)user;
    g_rainFrames++;
    if (g_rain == R_OFF) {
        r->draw = 0;
        return SH3MOD_OK;
    }
    r->headColor = SH3_RGBA(255, 255, 255, 230);
    r->tailColor = SH3_RGBA(255, 255, 255, 90);
    r->lengthFactor *= 0.1f;
    return SH3MOD_OK;
}

static int SH3MOD_CALL OnReport(void *user, const SH3FilterArgs *a)
{
    const SH3CtxReport *c = (const SH3CtxReport *)a->context;
    char *text = (char *)a->value, line[128];
    size_t len = strlen(text);
    (void)user;
    if (c->kind == SH3RK_WEATHER)
        sprintf(line, " [fog %d, wind %.0f m/s from %03d]", c->fog, c->windSpeed, c->windHeading);
    else if (c->kind == SH3RK_PATROL)
        sprintf(line, "\n[world_sample: %d torpedoes aboard, %d GRT this patrol]", c->torpedoes, c->tonnage);
    else if (c->kind == SH3RK_CONTACT)
        sprintf(line, " [bearing %03d]", c->bearing);
    else
        return SH3MOD_DEFAULT;
    if (len + strlen(line) >= 4096)
        return SH3MOD_DEFAULT;
    strcpy(text + len, line);           /* (the host cuts the result to the game's buffer, c->maxLength) */
    g_reports++;
    return SH3MOD_OK;
}

static void SH3MOD_CALL OnMissionEnd(void *user, const void *payload)
{
    char line[160];
    (void)user; (void)payload;
    sprintf(line, "mission end: markers drawn in %u frame(s), the rain filtered in %u, %u report(s) tagged",
            g_drawn, g_rainFrames, g_reports);
    g_api->Log(line);
    g_drawn = g_rainFrames = g_reports = 0;
}

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    char v[32], line[160];
    int markers, reports, r1 = 0, r2 = 0, r3 = 0;
    g_api = api;
    info->name = "World sample";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = 0;
    if (!SH3MOD_HAS(api, Draw3DSprites)) {  /* a game built for API 0.1: no 3D drawing */
        api->Log("this game has no 3D drawing (API 0.1)");
        return SH3MOD_OK;
    }
    api->ReadConfig("world_sample/settings.ini", "World", "Markers", "1", v, sizeof(v));
    markers = atoi(v) != 0;
    api->ReadConfig("world_sample/settings.ini", "World", "Rain", "snow", v, sizeof(v));
    g_rain = !_stricmp(v, "off") ? R_OFF : !_stricmp(v, "game") ? R_GAME : R_SNOW;
    api->ReadConfig("world_sample/settings.ini", "World", "Reports", "1", v, sizeof(v));
    reports = atoi(v) != 0;
    if (markers)
        r1 = api->OnEvent(SH3EV_RENDER, OnRender, 0);
    if (g_rain != R_GAME)
        r2 = api->OnFilter(SH3F_PRECIP_RENDER, OnRain, 0);
    if (reports)
        r3 = api->OnFilter(SH3F_REPORT_TEXT, OnReport, 0);
    sprintf(line, "markers %s %d, rain %s %d, reports %s %d", markers ? "on" : "off", r1,
            g_rain == R_OFF ? "off" : g_rain == R_GAME ? "game" : "snow", r2, reports ? "on" : "off", r3);
    api->Log(line);
    api->OnEvent(SH3EV_MISSION_END, OnMissionEnd, 0);
    return SH3MOD_OK;
}

SH3MOD_EXPORT void SH3MOD_CALL SH3Mod_Shutdown(void)
{
}
