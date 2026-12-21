/* testmod.c -- the sample mods of the ModApi host test (run_tests.py).  One source, several DLLs, chosen by defines:
 *   TM_ID          the mod's display name (string)
 *   TM_API         the apiVersion it declares (default SH3MOD_API_VERSION)
 *   TM_NO_INIT     no SH3Mod_Init export (the host must refuse the DLL)
 *   TM_FAIL_INIT   SH3Mod_Init returns an error
 * Every loaded mod listens to SH3EV_FRAME and SH3EV_SHUTDOWN and logs one line for each, so the test can check the
 * order of the calls in SH3Mods.log.  The exported Test_* functions let the test call the API from outside a
 * callback and from another thread.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "sh3mod.h"

#ifndef TM_API
#define TM_API SH3MOD_API_VERSION
#endif

static const SH3ModApi *g_api;
static int g_frames;

static void SH3MOD_CALL OnFrame(void *user, const void *payload)
{
    const SH3EvFrame *ev = (const SH3EvFrame *)payload;
    char line[96];
    (void)user;
    g_frames++;
    sprintf(line, "frame %d dt %.3f", g_frames, ev->size >= sizeof(SH3EvFrame) ? ev->realDt : -1.0f);
    g_api->Log(line);
}

/* WP3: every query once, at mission start; one log line each */
static void RunQueries(void)
{
    char line[256], buf[128];
    SH3Time t;
    SH3UnitInfo u;
    SH3Contact c;
    SH3CameraState cam;
    SH3Unit h;
    int n = 0, r;
    t.size = sizeof(t);
    r = g_api->GetTime(&t);
    sprintf(line, "q time %d %04d-%02d-%02d %02d:%02d:%02d ms %.0f tc %.0f", r, t.year, t.month, t.day, t.hour, t.minute,
            t.second, t.missionSeconds, t.timeCompression);
    g_api->Log(line);
    for (h = g_api->UnitFirst(); h != SH3_NO_UNIT; h = g_api->UnitNext(h)) {
        u.size = sizeof(u);
        r = g_api->GetUnit(h, &u);
        sprintf(line, "q unit %d %08x %s %s type %d side %d flags %02x lon %.2f leader %08x", r, h, u.className, u.name,
                u.type, u.side, u.flags, u.lon, u.groupLeader);
        g_api->Log(line);
        n++;
    }
    sprintf(line, "q units %d player %08x", n, g_api->GetPlayerUnit());
    g_api->Log(line);
    u.size = 8;                                         /* too small for API 0.1: refused */
    sprintf(line, "q small struct %d", g_api->GetUnit(g_api->GetPlayerUnit(), &u));
    g_api->Log(line);
    sprintf(line, "q no such unit %d", (u.size = sizeof(u), g_api->GetUnit(0x7777, &u)));
    g_api->Log(line);
    c.size = sizeof(c);
    r = g_api->GetContact(0, &c);
    sprintf(line, "q contact %d unit %08x kind %d speed %.0f age %.0f; next %d", r, c.unit, c.kind, c.speed, c.age,
            g_api->GetContact(1, &c));
    g_api->Log(line);
    cam.size = sizeof(cam);
    r = g_api->GetCamera(&cam);
    sprintf(line, "q camera %d %dx%d y %.0f", r, cam.viewportWidth, cam.viewportHeight, cam.y);
    g_api->Log(line);
    r = g_api->GetGridName(-5.0, 50.0, buf, sizeof(buf));
    sprintf(line, "q grid %d %s", r, buf);
    sprintf(line + strlen(line), "; outside %d", g_api->GetGridName(-50.0, 50.0, buf, sizeof(buf)));
    g_api->Log(line);
    g_api->GetProfileFolder(buf, sizeof(buf));
    sprintf(line, "q profile %s", buf);
    g_api->Log(line);
    r = g_api->ReadConfig("good/settings.ini", "Main", "Colour", "none", buf, sizeof(buf));
    sprintf(line, "q config %d %s", r, buf);
    g_api->Log(line);
    r = g_api->ReadConfig("good/missing.ini", "Main", "Colour", "none", buf, sizeof(buf));
    sprintf(line, "q config missing %d %s", r, buf);
    g_api->Log(line);
    sprintf(line, "q config outside %d %d", g_api->ReadConfig("../x.ini", "a", "b", 0, buf, sizeof(buf)),
            g_api->ReadConfig("C:/x.ini", "a", "b", 0, buf, sizeof(buf)));
    g_api->Log(line);
}

/* the WP2 events: one log line per event with its payload, user = the event id */
static void SH3MOD_CALL OnAny(void *user, const void *payload)
{
    char line[160];
    int id = (int)(sh3iptr)user;
    line[0] = 0;
    switch (id) {
    case SH3EV_SIM_STEP: {
        const SH3EvSimStep *e = (const SH3EvSimStep *)payload;
        sprintf(line, "sim step %.2f size %u", e->gameDt, e->size);
        break; }
    case SH3EV_LOGIC_STEP: {
        const SH3EvLogicStep *e = (const SH3EvLogicStep *)payload;
        sprintf(line, "logic step %.0f %d %04d", e->gameDt, e->date, e->time);
        break; }
    case SH3EV_RENDER: {
        const SH3EvRender *e = (const SH3EvRender *)payload;
        sprintf(line, "render layer %d %dx%d", e->layer, e->width, e->height);
        break; }
    case SH3EV_DEVICE_RESET:
        sprintf(line, "device reset size %u", ((const SH3EvHeader *)payload)->size);
        break;
    case SH3EV_MISSION_START:
    case SH3EV_MISSION_END: {
        const SH3EvMission *e = (const SH3EvMission *)payload;
        sprintf(line, "mission %s mode %d mp %d", id == SH3EV_MISSION_START ? "start" : "end", e->gameMode, e->multiplayer);
        if (id == SH3EV_MISSION_START)
            RunQueries();
        break; }
    case SH3EV_COMMAND: {
        const SH3EvCommand *e = (const SH3EvCommand *)payload;
        sprintf(line, "command %d '%s' %d %d %d", e->command, e->name ? e->name : "(null)", (int)e->param[0], (int)e->param[1],
                (int)e->param[2]);
        break; }
    }
    g_api->Log(line);
}

static void SH3MOD_CALL OnShutdown(void *user, const void *payload)
{
    (void)user; (void)payload;
    g_api->Log("shutdown event");
}

#ifndef TM_NO_INIT
SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    char folder[MAX_PATH];
    g_api = api;
    info->name = TM_ID;
    info->author = "test";
    info->version = 7;
    info->apiVersion = TM_API;
    info->flags = 0;
    if (api->OnEvent(SH3EV_FRAME, OnFrame, 0) != SH3MOD_OK)
        return 100;
    if (api->OnEvent(SH3EV_SHUTDOWN, OnShutdown, 0) != SH3MOD_OK)
        return 101;
    {
        static const int ids[] = { SH3EV_SIM_STEP, SH3EV_LOGIC_STEP, SH3EV_RENDER, SH3EV_DEVICE_RESET, SH3EV_MISSION_START,
                                   SH3EV_MISSION_END, SH3EV_COMMAND };
        int i;
        for (i = 0; i < (int)(sizeof(ids) / sizeof(ids[0])); i++)
            if (api->OnEvent(ids[i], OnAny, (void *)(sh3iptr)ids[i]) != SH3MOD_OK)
                return 110 + i;
    }
    if (api->OnEvent(999, OnFrame, 0) != SH3MOD_E_INVALID)     /* an unknown event id is refused */
        return 102;
    if (api->GetModFolder(folder, sizeof(folder)) != SH3MOD_OK)
        return 103;
    api->Log(folder);
    if (!api->IsMainThread())
        return 104;
    {
        SH3Time t;
        t.size = sizeof(t);
        if (api->GetTime(&t) != SH3MOD_E_STATE)     /* no mission yet */
            return 105;
        if (api->UnitFirst() != SH3_NO_UNIT)
            return 106;
    }
#ifdef TM_FAIL_INIT
    return 5;
#else
    return SH3MOD_OK;
#endif
}
#endif

SH3MOD_EXPORT void SH3MOD_CALL SH3Mod_Shutdown(void)
{
    if (g_api)
        g_api->Log("SH3Mod_Shutdown");
}

/* called by the test program, outside any callback: the host must answer SH3MOD_E_STATE */
SH3MOD_EXPORT int SH3MOD_CALL Test_LogNow(void)
{
    return g_api ? g_api->Log("outside a callback") : 1000;
}

static DWORD WINAPI ThreadProc(LPVOID p)
{
    *(int *)p = g_api ? g_api->Log("from a thread") : 1000;
    return 0;
}

/* calls the API from another thread: the host must answer SH3MOD_E_THREAD */
SH3MOD_EXPORT int SH3MOD_CALL Test_LogFromThread(void)
{
    int r = 1001;
    HANDLE h = CreateThread(0, 0, ThreadProc, &r, 0, 0);
    if (!h)
        return 1002;
    WaitForSingleObject(h, INFINITE);
    CloseHandle(h);
    return r;
}

SH3MOD_EXPORT int SH3MOD_CALL Test_Frames(void) { return g_frames; }
