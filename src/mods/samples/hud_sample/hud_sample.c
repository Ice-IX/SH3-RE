/* hud_sample.c -- a sample presentation mod for the Silent Hunter III mod API (API 0.1, step 1).
 *
 * It uses every function of the step-1 API once or more, so it doubles as the in-game check of the API
 * (docs/modernization/MOD_API_INGAME_CHECK.md) and as a starting point for a mod author (MOD_API_GUIDE.md):
 *   - a small status panel in the HUD layer: date and time, time compression, the own boat (heading, speed, grid
 *     square), the number of units and contacts, the locked target's bearing and range, the camera height and the
 *     last command the game executed; a compass image (hud_sample\compass.tga) with a needle at the heading;
 *   - keys (rebind them in communitypatches.ini [ModKeys] hud_sample.<name>=):
 *       Ctrl+Shift+H  show / hide the panel (kept in the save)
 *       Ctrl+Shift+P  a ping (hud_sample\ping.wav) and a line from the watch officer
 *       Ctrl+Shift+R  a radio message with the boat's grid square, and the same line in the mod's own log
 *       Ctrl+Shift+C  the game's command "Periscope camera" (if the language's command list has that name)
 *   - hud_sample\settings.ini: [HUD] Visible, X, Y, MaxCompression (a time compression cap, 0 = none),
 *     MusicVolume (-1 = leave it);
 *   - a line per mission-logic step (every 91 game seconds) in hud_sample\hud_sample.log.
 * It changes nothing in the simulation (no SH3MOD_AFFECTS_SIM): saves made with it load without it.
 *
 * Build (VS2022 developer prompt; x86 for the x86 game, x64 for the x64 game):
 *   cl /nologo /LD /O2 /W4 /I<path to ModApi> hud_sample.c /Fehud_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
 */
#define _CRT_SECURE_NO_WARNINGS     /* (the plain C library calls, as on every compiler) */
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sh3mod.h"

static const SH3ModApi *g_api;
static int g_visible = 1;
static float g_x = 20.0f, g_y = 20.0f;
static float g_maxCompression = 0.0f;
static int g_musicVolume = -1;
static SH3Image g_compass;
static int g_compassTried;
static sh3i32 g_keyToggle, g_keyPing, g_keyReport, g_keyPeriscope;
static sh3i32 g_periscopeCommand;
static char g_lastCommand[64] = "-";
static int g_commands, g_simSteps, g_replayedSteps;

static void Logf(const char *fmt, int a, int b)
{
    char line[200];
    sprintf(line, fmt, a, b);
    g_api->Log(line);
}

/* ---- the settings: hud_sample\settings.ini (ReadConfig reads only files of the game folder) */
static void ReadSettings(void)
{
    char v[32];
    g_api->ReadConfig("hud_sample/settings.ini", "HUD", "Visible", "1", v, sizeof(v));
    g_visible = v[0] != '0';
    g_api->ReadConfig("hud_sample/settings.ini", "HUD", "X", "20", v, sizeof(v));
    g_x = (float)atof(v);
    g_api->ReadConfig("hud_sample/settings.ini", "HUD", "Y", "20", v, sizeof(v));
    g_y = (float)atof(v);
    g_api->ReadConfig("hud_sample/settings.ini", "HUD", "MaxCompression", "0", v, sizeof(v));
    g_maxCompression = (float)atof(v);
    g_api->ReadConfig("hud_sample/settings.ini", "HUD", "MusicVolume", "-1", v, sizeof(v));
    g_musicVolume = atoi(v);
}

/* ---- the panel */
static float Bearing(double fromX, double fromZ, double toX, double toZ)
{
    double b = atan2(toX - fromX, toZ - fromZ) * 57.29577951308232;
    return (float)(b < 0 ? b + 360.0 : b);
}

static void Line(float *y, const char *text)
{
    g_api->DrawString(g_x + 8.0f, *y, text, SH3_RGBA(230, 230, 200, 255), SH3_DEFAULT_FONT, SH3TA_LEFT);
    *y += 18.0f;
}

static void DrawPanel(const SH3EvRender *e)
{
    char text[160], grid[16];
    SH3Time t;
    SH3UnitInfo me;
    SH3Contact c;
    SH3CameraState cam;
    SH3Unit u;
    int units = 0, contacts = 0, groups = 0, i;
    float y = g_y + 6.0f;
    (void)e;
    g_api->DrawRect(g_x, g_y, 300.0f, 190.0f, SH3_RGBA(0, 0, 0, 140));
    g_api->DrawLine(g_x, g_y, g_x + 300.0f, g_y, SH3_RGBA(200, 200, 120, 255));
    t.size = sizeof(t);
    if (g_api->GetTime(&t) == SH3MOD_OK) {
        sprintf(text, "%04d-%02d-%02d %02d:%02d:%02d   %gx%s", t.year, t.month, t.day, t.hour, t.minute, t.second,
                t.timeCompression, t.paused ? " (paused)" : "");
        Line(&y, text);
    }
    me.size = sizeof(me);
    if (g_api->GetUnit(g_api->GetPlayerUnit(), &me) == SH3MOD_OK) {
        if (g_api->GetGridName(me.lon, me.lat, grid, sizeof(grid)) != SH3MOD_OK)
            strcpy(grid, "-");
        sprintf(text, "%s: %03.0f deg  %.1f kn  %s", me.name, me.heading, me.speed, grid);
        Line(&y, text);
        /* the compass: DrawImage does not rotate, so the image stays and a needle is drawn over it */
        if (g_compass) {
            float cx = g_x + 250.0f, cy = g_y + 140.0f, a = me.heading / 57.29578f;
            g_api->DrawImage(g_compass, cx - 32.0f, cy - 32.0f, 64.0f, 64.0f, SH3_RGBA(255, 255, 255, 200));
            g_api->DrawLine(cx, cy, cx + 28.0f * (float)sin(a), cy - 28.0f * (float)cos(a), SH3_RGBA(255, 60, 40, 255));
        }
    } else {
        me.x = me.z = 0;
    }
    for (u = g_api->UnitFirst(); u != SH3_NO_UNIT; u = g_api->UnitNext(u))
        units++;
    c.size = sizeof(c);
    for (i = 0; g_api->GetContact(i, &c) == SH3MOD_OK; i++) {
        if (c.kind == SH3CK_GROUP_MEMBER || c.kind == SH3CK_LOOSE_UNIT)
            contacts++;                     /* the ships and aircraft */
        else
            groups++;                       /* a group's own entry, or a reported group */
    }
    sprintf(text, "units %d   contacts %d   groups %d", units, contacts, groups);
    Line(&y, text);
    if (g_api->GetLockedTarget(&c) == SH3MOD_OK) {
        double dx = c.x - me.x, dz = c.z - me.z;
        sprintf(text, "target: %03.0f deg  %.0f m", Bearing(me.x, me.z, c.x, c.z), sqrt(dx * dx + dz * dz));
        Line(&y, text);
    } else {
        Line(&y, "target: none");
    }
    cam.size = sizeof(cam);
    if (g_api->GetCamera(&cam) == SH3MOD_OK) {
        sprintf(text, "camera height %.1f m", cam.y);
        Line(&y, text);
    }
    sprintf(text, "last command: %s (%d)", g_lastCommand, g_commands);
    Line(&y, text);
    g_api->DrawString(g_x + 292.0f, g_y + 170.0f, "Ctrl+Shift+H", SH3_RGBA(160, 160, 160, 255), SH3_DEFAULT_FONT,
                      SH3TA_RIGHT);
}

/* ---- the events */
static void SH3MOD_CALL OnRender(void *user, const void *payload)
{
    const SH3EvRender *e = (const SH3EvRender *)payload;
    (void)user;
    if (e->layer != SH3RL_2D_HUD || !g_visible)
        return;
    if (!g_compassTried) {                  /* images are loaded inside SH3EV_RENDER */
        g_compassTried = 1;
        g_compass = g_api->LoadImageFile("hud_sample/compass.tga");
    }
    DrawPanel(e);
}

static void SH3MOD_CALL OnKey(void *user, const void *payload)
{
    const SH3EvKey *e = (const SH3EvKey *)payload;
    char text[160], grid[16];
    SH3UnitInfo me;
    (void)user;
    if (e->binding == g_keyToggle) {
        g_visible = !g_visible;
    } else if (e->binding == g_keyPing) {
        Logf("ping: sound %d, crew line %d", g_api->PlaySoundFile("hud_sample/ping.wav", 0.8f),
             g_api->CrewMessage(SH3CREW_WATCH, "Sample HUD: ping!"));
    } else if (e->binding == g_keyReport) {
        me.size = sizeof(me);
        strcpy(grid, "-");
        if (g_api->GetUnit(g_api->GetPlayerUnit(), &me) == SH3MOD_OK)
            g_api->GetGridName(me.lon, me.lat, grid, sizeof(grid));
        sprintf(text, "Our position: grid %s.", grid);
        Logf("report: radio %d", g_api->RadioMessage("Sample HUD", "Position report", text, SH3RADIO_SOUND), 0);
        g_api->LogFile(text);
    } else if (e->binding == g_keyPeriscope && g_periscopeCommand > 0) {
        Logf("periscope command %d: %d", g_periscopeCommand, g_api->PostCommand(g_periscopeCommand, 0, 0, 0));
    }
}

static void SH3MOD_CALL OnMission(void *user, const void *payload)
{
    const SH3EvMission *e = (const SH3EvMission *)payload;
    sh3i32 music = -1;
    int start = (int)(sh3iptr)user;
    if (!start) {
        g_api->Log("mission end");
        return;
    }
    Logf("mission start, mode %d, multiplayer %d", e->gameMode, e->multiplayer);
    g_periscopeCommand = g_api->GetCommandId("Periscope camera");
    g_commands = 0;
    g_simSteps = 0;
    strcpy(g_lastCommand, "-");
    if (g_maxCompression >= 1.0f)
        Logf("time compression cap: %d", g_api->CapTimeCompression(g_maxCompression), 0);
    g_api->GetGameOption(SH3OPT_VOLUME_MUSIC, &music);
    if (g_musicVolume >= 0 && g_musicVolume <= 100)
        Logf("music volume %d -> %d", music, g_api->SetGameOption(SH3OPT_VOLUME_MUSIC, g_musicVolume) == SH3MOD_OK ? g_musicVolume : music);
}

static void SH3MOD_CALL OnCommand(void *user, const void *payload)
{
    const SH3EvCommand *e = (const SH3EvCommand *)payload;
    (void)user;
    g_commands++;
    _snprintf(g_lastCommand, sizeof(g_lastCommand) - 1, "%s", e->name ? e->name : "?");
}

static void SH3MOD_CALL OnSimStep(void *user, const void *payload)
{
    (void)user;
    (void)payload;
    g_simSteps++;
}

static void SH3MOD_CALL OnLogicStep(void *user, const void *payload)
{
    const SH3EvLogicStep *e = (const SH3EvLogicStep *)payload;
    char line[160];
    SH3Contact c;
    int i;
    (void)user;
    /* a save's history replayed while it loads (the field is new in the event: check the size first) */
    if (e->size >= offsetof(SH3EvLogicStep, replaying) + sizeof(e->replaying) && e->replaying) {
        g_replayedSteps++;
        return;
    }
    if (g_replayedSteps) {
        sprintf(line, "(%d logic steps replayed while the save loaded)", g_replayedSteps);
        g_api->LogFile(line);
        g_replayedSteps = 0;
    }
    sprintf(line, "logic step %d %04d: %d sim steps, %d commands", e->date, e->time, g_simSteps, g_commands);
    g_api->LogFile(line);
    c.size = sizeof(c);
    for (i = 0; g_api->GetContact(i, &c) == SH3MOD_OK; i++) {     /* the contact list, one line each */
        sprintf(line, "  contact %d: kind %d side %d flags 0x%x age %.0f s, unit %s", i, c.kind, c.side,
                (unsigned)c.sensorFlags, c.age, c.unit != SH3_NO_UNIT ? "known" : "none");
        g_api->LogFile(line);
    }
}

static void SH3MOD_CALL OnSave(void *user, const void *payload)
{
    const SH3EvSave *e = (const SH3EvSave *)payload;
    int id = (int)(sh3iptr)user;
    unsigned char v = (unsigned char)g_visible;
    sh3u32 n = 0;
    if (id == SH3EV_SAVE_BEGIN) {
        g_api->PutSaveData("visible", &v, 1);
    } else if (id == SH3EV_SAVE_LOADED) {
        if (g_api->GetSaveData("visible", &v, 1, &n) == SH3MOD_OK && n == 1)
            g_visible = v != 0;
        Logf("save loaded (flags %d), panel %d", (int)e->flags, g_visible);
    } else {
        g_api->Log("save written");
    }
}

static void SH3MOD_CALL OnFrame(void *user, const void *payload)
{
    (void)user;
    (void)payload;                          /* (a mod that animates something counts frames here) */
}

static void SH3MOD_CALL OnShutdown(void *user, const void *payload)
{
    (void)user;
    (void)payload;
    g_api->Log("the game is closing");
}

/* a presentation filter: the report texts get a mark (no hook in this build yet: E_UNSUPPORTED) */
static int SH3MOD_CALL OnReportText(void *user, const SH3FilterArgs *a)
{
    (void)user;
    (void)a;
    return SH3MOD_DEFAULT;
}

/* presentation filters with a hook (step 2): the cloud textures and the ambient loops' level, passed through (the
 * game's file and level stay) */
static int SH3MOD_CALL OnPassThrough(void *user, const SH3FilterArgs *a)
{
    (void)user;
    (void)a;
    return SH3MOD_DEFAULT;
}

static const int g_musicCallbacks[1] = { 0 };   /* (a role's callbacks struct; none is hooked in this build) */

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    char path[260];
    double tunable;
    g_api = api;
    info->name = "Sample HUD";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = 0;                        /* presentation only */
    if (!api->IsMainThread())
        return 1;
    api->GetModFolder(path, sizeof(path));
    api->Log(path);
    api->GetGameFolder(path, sizeof(path));
    api->GetUserFolder(path, sizeof(path));
    api->GetProfileFolder(path, sizeof(path));
    ReadSettings();
    api->OnEvent(SH3EV_FRAME, OnFrame, 0);
    api->OnEvent(SH3EV_SIM_STEP, OnSimStep, 0);
    api->OnEvent(SH3EV_LOGIC_STEP, OnLogicStep, 0);
    api->OnEvent(SH3EV_RENDER, OnRender, 0);
    api->OnEvent(SH3EV_MISSION_START, OnMission, (void *)1);
    api->OnEvent(SH3EV_MISSION_END, OnMission, (void *)0);
    api->OnEvent(SH3EV_COMMAND, OnCommand, 0);
    api->OnEvent(SH3EV_KEY, OnKey, 0);
    api->OnEvent(SH3EV_SAVE_BEGIN, OnSave, (void *)SH3EV_SAVE_BEGIN);
    api->OnEvent(SH3EV_SAVE_WRITTEN, OnSave, (void *)SH3EV_SAVE_WRITTEN);
    api->OnEvent(SH3EV_SAVE_LOADED, OnSave, (void *)SH3EV_SAVE_LOADED);
    api->OnEvent(SH3EV_SHUTDOWN, OnShutdown, 0);
    g_keyToggle = api->BindKey("toggle", "Ctrl+Shift+H");
    g_keyPing = api->BindKey("ping", "Ctrl+Shift+P");
    g_keyReport = api->BindKey("report", "Ctrl+Shift+R");
    g_keyPeriscope = api->BindKey("periscope", "Ctrl+Shift+C");
    /* the report filter (hooked since API 0.2, passed through here) and a role whose hook comes later; logged with
     * their answers */
    Logf("report filter %d, music override %d", api->OnFilter(SH3F_REPORT_TEXT, OnReportText, 0),
         api->ClaimOverride(SH3OV_MUSIC, 0, g_musicCallbacks, sizeof(g_musicCallbacks)));
    Logf("cloud texture filter %d, ambient volume filter %d", api->OnFilter(SH3F_CLOUD_TEXTURE, OnPassThrough, 0),
         api->OnFilter(SH3F_AMBIENT_VOLUME, OnPassThrough, 0));
    Logf("tunable lookup %d, release %d", api->GetTunable("Sample.None", &tunable), api->ReleaseOverride(12345));
    /* (step 1 has no game tunables yet, so the lookup fails first: E_NOTFOUND.  Once the registry has a simulation
     * tunable, setting it from this presentation mod gives SH3MOD_E_PRESENTATION.) */
    Logf("set an unknown tunable: %d", api->SetTunable("Sample.None", 1.0), 0);
    return SH3MOD_OK;
}

SH3MOD_EXPORT void SH3MOD_CALL SH3Mod_Shutdown(void)
{
    if (g_api)
        g_api->Log("shut down");
}
