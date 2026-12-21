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
    if (api->OnEvent(999, OnFrame, 0) != SH3MOD_E_INVALID)     /* an unknown event id is refused */
        return 102;
    if (api->GetModFolder(folder, sizeof(folder)) != SH3MOD_OK)
        return 103;
    api->Log(folder);
    if (!api->IsMainThread())
        return 104;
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
