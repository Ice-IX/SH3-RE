/* director_sample.c -- the step 5I calls (API 0.12) of the Silent Hunter III mod API: music and the camera director.
 *
 *   music from the mod's folder  SH3OV_MUSIC's Track: when the game draws a track of a state and the file
 *                                director_sample\music\<the state's name>.wav exists, that file plays instead.
 *   music when deep              SH3OV_MUSIC's State: with DeepState set (0 or above), that state plays while the
 *                                game's music rule counts the boat deep; otherwise the game's state.
 *   a crane shot                 SH3OV_CAMERA_DIRECTOR: a ship's sinking is directed: the game's view (its path,
 *                                its look direction and shake), raised by up to Rise metres over the view's life.
 *   the exterior field of view   SH3F_CAMERA: with ExteriorFov set (above 0), the exterior cameras open with it.
 *   the events                   SH3EV_MUSIC_CHANGED and SH3EV_CAMERA_EVENT are logged.
 *   Ctrl+Shift+M                 logs GetSituation and GetEventView.
 *
 * A presentation mod: every call of step 5I is presentation, so it may run in multiplayer too.
 *
 * Chosen in director_sample\settings.ini ([Music] DeepState=-1 ; [Camera] Rise=60, ExteriorFov=0).
 *
 * Build: cl /nologo /LD /O2 /W4 /I<path to ModApi> director_sample.c /Fedirector_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
 */
#define _CRT_SECURE_NO_WARNINGS     /* (the plain C library calls, as on every compiler) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sh3mod.h"

static const SH3ModApi *g_api;
static sh3i32 g_keyLog;
static char g_folder[260];                  /* "<game folder>\director_sample\" */
static int g_deepState;                     /* settings */
static float g_rise, g_exteriorFov;
static unsigned g_tracks, g_ownTracks, g_views, g_directed;     /* this mission */

/* SH3OV_MUSIC Track: a file of the mod's folder named after the state */
static int SH3MOD_CALL Track(void *user, const SH3MusicPick *p, SH3MusicTrack *t)
{
    char path[400], line[400];
    FILE *f;
    (void)user;
    if (!p->stateName[0])
        return SH3MOD_DEFAULT;
    sprintf(path, "%smusic\\%s.wav", g_folder, p->stateName);
    f = fopen(path, "rb");
    if (!f)
        return SH3MOD_DEFAULT;
    fclose(f);
    sprintf(t->file, "director_sample/music/%.200s.wav", p->stateName);
    g_ownTracks++;
    sprintf(line, "state '%s': '%s' instead of the game's track %d", p->stateName, t->file, (int)t->track + 1);
    g_api->Log(line);
    return SH3MOD_OK;
}

/* SH3OV_MUSIC State: DeepState while deep */
static int SH3MOD_CALL State(void *user, const SH3MusicSituation *s, sh3i32 *state)
{
    (void)user;
    if (g_deepState < 0 || !s->deep || g_deepState >= s->states)
        return SH3MOD_DEFAULT;
    *state = g_deepState;
    return SH3MOD_OK;
}

/* SH3OV_CAMERA_DIRECTOR Event: a ship's sinking */
static int SH3MOD_CALL Event(void *user, const SH3CameraEvent *e, sh3i32 *direct)
{
    (void)user;
    if (e->event != SH3CE_SHIP_SINK || g_rise <= 0.0f)
        return SH3MOD_DEFAULT;
    *direct = 1;
    return SH3MOD_OK;
}

/* SH3OV_CAMERA_DIRECTOR Frame: the game's pose, raised as the view runs */
static int SH3MOD_CALL Frame(void *user, const SH3CameraFrame *f, SH3CameraPose *pose)
{
    float done;
    (void)user;
    if (f->lifeTime <= 0.0f)
        return SH3MOD_DEFAULT;
    done = 1.0f - f->timeLeft / f->lifeTime;
    if (done < 0.0f)
        done = 0.0f;
    else if (done > 1.0f)
        done = 1.0f;
    pose->y = f->game.y + g_rise * done;
    return SH3MOD_OK;
}

/* SH3F_CAMERA (chain, SH3CameraParams): the exterior cameras' field of view */
static int SH3MOD_CALL CameraParams(void *user, const SH3FilterArgs *a)
{
    const SH3CtxCamera *c = (const SH3CtxCamera *)a->context;
    SH3CameraParams *p = (SH3CameraParams *)a->value;
    (void)user;
    if (!c || c->size < sizeof(*c) || c->environment != 3 || g_exteriorFov <= 0.0f)
        return SH3MOD_DEFAULT;
    p->fov = g_exteriorFov;
    return SH3MOD_OK;
}

static void SH3MOD_CALL OnMusic(void *user, const void *payload)
{
    const SH3EvMusicChanged *e = (const SH3EvMusicChanged *)payload;
    char line[400];
    (void)user;
    g_tracks++;
    sprintf(line, "music: state %d -> %d '%s', %s", (int)e->from, (int)e->to, e->stateName,
            e->track >= 0 ? "the game's track" : "a mod's file");
    g_api->Log(line);
}

static void SH3MOD_CALL OnCamera(void *user, const void *payload)
{
    const SH3EvCameraEvent *e = (const SH3EvCameraEvent *)payload;
    char line[160];
    (void)user;
    if (e->kind == SH3CEK_STARTED) {
        g_views++;
        if (e->directed)
            g_directed++;
    }
    sprintf(line, "event view %s: '%s'%s", e->kind == SH3CEK_STARTED ? "started" : "ended", e->name,
            e->directed ? " (directed)" : "");
    g_api->Log(line);
}

static void LogState(void)
{
    SH3Situation s;
    SH3EventView v;
    char line[400];
    memset(&s, 0, sizeof(s));
    s.size = sizeof(s);
    if (g_api->GetSituation(&s) == SH3MOD_OK) {
        sprintf(line, "situation %d%s; music state %d '%s', %s", (int)s.situation, s.deep ? " (deep)" : "",
                (int)s.musicState, s.musicStateName, s.musicFile[0] ? s.musicFile : "no track yet");
        g_api->Log(line);
    }
    memset(&v, 0, sizeof(v));
    v.size = sizeof(v);
    if (g_api->GetEventView(&v) == SH3MOD_OK) {
        if (v.active)
            sprintf(line, "event view: '%s', %.1f s left%s, %s, at height %.1f m", v.name, v.timeLeft,
                    v.directed ? " (directed)" : "", v.mainView ? "the main view" : "the corner view", v.pose.y);
        else
            sprintf(line, "event view: none");
        g_api->Log(line);
    }
    sprintf(line, "this mission: %u track(s), %u of them the mod's, %u event view(s), %u directed", g_tracks,
            g_ownTracks, g_views, g_directed);
    g_api->Log(line);
}

static void SH3MOD_CALL OnKey(void *user, const void *payload)
{
    (void)user;
    if (((const SH3EvKey *)payload)->binding == g_keyLog)
        LogState();
}

static void SH3MOD_CALL OnMission(void *user, const void *payload)
{
    char line[160];
    (void)payload;
    if (!user) {
        sprintf(line, "mission end: %u track(s), %u of them the mod's, %u event view(s), %u directed", g_tracks,
                g_ownTracks, g_views, g_directed);
        g_api->Log(line);
    }
    g_tracks = g_ownTracks = g_views = g_directed = 0;
}

static SH3MusicProvider g_music = { sizeof(SH3MusicProvider), 0, 0, State, Track, 0 };
static SH3CameraDirector g_director = { sizeof(SH3CameraDirector), 0, 0, Event, Frame, 0 };

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    char line[256], v[32];
    sh3i32 music, director;
    g_api = api;
    info->name = "Director sample";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = 0;
    if (!SH3MOD_HAS(api, GetEventView))
        return SH3MOD_E_UNSUPPORTED;        /* an older game build: no step 5I */
    api->GetModFolder(g_folder, sizeof(g_folder));
    api->ReadConfig("director_sample/settings.ini", "Music", "DeepState", "-1", v, sizeof(v));
    g_deepState = atoi(v);
    api->ReadConfig("director_sample/settings.ini", "Camera", "Rise", "60", v, sizeof(v));
    g_rise = (float)atof(v);
    api->ReadConfig("director_sample/settings.ini", "Camera", "ExteriorFov", "0", v, sizeof(v));
    g_exteriorFov = (float)atof(v);
    music = api->ClaimOverride(SH3OV_MUSIC, 0, &g_music, sizeof(g_music));
    director = api->ClaimOverride(SH3OV_CAMERA_DIRECTOR, 0, &g_director, sizeof(g_director));
    sprintf(line, "settings: deep state %d, rise %.0f m, exterior field of view %.0f; music %s, director %s",
            g_deepState, g_rise, g_exteriorFov, music > 0 ? "claimed" : "another mod's",
            director > 0 ? "claimed" : "another mod's");
    api->Log(line);
    api->OnFilter(SH3F_CAMERA, CameraParams, 0);
    api->OnEvent(SH3EV_MUSIC_CHANGED, OnMusic, 0);
    api->OnEvent(SH3EV_CAMERA_EVENT, OnCamera, 0);
    api->OnEvent(SH3EV_MISSION_START, OnMission, (void *)1);
    api->OnEvent(SH3EV_MISSION_END, OnMission, (void *)0);
    api->OnEvent(SH3EV_KEY, OnKey, 0);
    g_keyLog = api->BindKey("log", "Ctrl+Shift+M");
    return SH3MOD_OK;
}
