// ModHost.cpp -- the mod API host: registry, event dispatch, the current-mod record, the log, the crash note and the
// API table of sh3mod.h (docs/modernization/MOD_API_STEP1_WORKPLAN.md WP1).  Compiled only with SH3MOD_ENABLED.
#include "ModInternal.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#include <vector>

namespace sh3mod
{
int g_eventHandlers[SH3EV_COUNT_];
ModRecord g_mods[kMaxMods];
int g_modCount = 0;
char g_exeDir[MAX_PATH];
DWORD g_mainThread = 0;

namespace
{
struct Handler {
    ModRecord *mod;
    SH3EventFn fn;
    void *user;
};
std::vector<Handler> s_handlers[SH3EV_COUNT_];
ModRecord *s_current = 0;
FILE *s_log = 0;
LPTOP_LEVEL_EXCEPTION_FILTER s_prevFilter = 0;
bool s_filterInstalled = false;

const char *const kEventNames[] = {
    "", "FRAME", "SIM_STEP", "LOGIC_STEP", "RENDER", "DEVICE_LOST", "DEVICE_RESET", "MISSION_START",
    "MISSION_END", "SAVE_LOADED", "SAVE_WRITTEN", "COMMAND", "KEY", "SHUTDOWN"
};
const int kKnownEvents = (int)(sizeof(kEventNames) / sizeof(kEventNames[0]));

// The calling mod of an API function, or 0 with the reason in *err.
ModRecord *Caller(int *err)
{
    if (GetCurrentThreadId() != g_mainThread) {
        *err = SH3MOD_E_THREAD;
        return 0;
    }
    if (!s_current) {
        *err = SH3MOD_E_STATE;
        return 0;
    }
    *err = SH3MOD_OK;
    return s_current;
}

int ApiError(ModRecord *mod, const char *function, int err)
{
    if (mod && mod->errors < 50) {
        mod->errors++;
        char line[160];
        _snprintf(line, sizeof(line) - 1, "API error %d in %s", err, function);
        line[sizeof(line) - 1] = 0;
        ModLog(mod, line);
    }
    return err;
}

int CopyString(char *buffer, sh3u32 size, const char *text)
{
    if (!buffer || !size)
        return SH3MOD_E_INVALID;
    size_t n = strlen(text);
    if (n + 1 > size) {
        buffer[0] = 0;
        return SH3MOD_E_INVALID;
    }
    memcpy(buffer, text, n + 1);
    return SH3MOD_OK;
}

// ------------------------------------------------------------------------------------------- the API, 0.1
int SH3MOD_CALL Api_OnEvent(int eventId, SH3EventFn fn, void *user)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (eventId <= 0 || eventId >= kKnownEvents || !fn)
        return ApiError(mod, "OnEvent", SH3MOD_E_INVALID);
    Handler h = { mod, fn, user };
    std::vector<Handler> &list = s_handlers[eventId];
    size_t at = list.size();                    // keep load order: after every handler of an earlier mod
    while (at > 0 && list[at - 1].mod->index > mod->index)
        at--;
    list.insert(list.begin() + at, h);
    g_eventHandlers[eventId] = (int)list.size();
    char line[80];
    sprintf(line, "listens to SH3EV_%s", kEventNames[eventId]);
    ModLog(mod, line);
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_Log(const char *text)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!text)
        return ApiError(mod, "Log", SH3MOD_E_INVALID);
    ModLog(mod, text);
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetModFolder(char *buffer, sh3u32 size)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    char path[MAX_PATH + kIdLen + 2];
    _snprintf(path, sizeof(path) - 1, "%s%s\\", g_exeDir, mod->id);
    path[sizeof(path) - 1] = 0;
    int r = CopyString(buffer, size, path);
    return r == SH3MOD_OK ? r : ApiError(mod, "GetModFolder", r);
}

int SH3MOD_CALL Api_GetGameFolder(char *buffer, sh3u32 size)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    int r = CopyString(buffer, size, g_exeDir);
    return r == SH3MOD_OK ? r : ApiError(mod, "GetGameFolder", r);
}

int SH3MOD_CALL Api_IsMainThread(void)
{
    return GetCurrentThreadId() == g_mainThread ? 1 : 0;
}

// The crash note: names the mod whose code was running, then lets the crash go on (Windows Error Reporting still
// writes its dump).
LONG WINAPI CrashFilter(EXCEPTION_POINTERS *info)
{
    if (s_log) {
        if (s_current)
            fprintf(s_log, "CRASH (exception %08lX) while mod '%s' was running\r\n",
                    info && info->ExceptionRecord ? (unsigned long)info->ExceptionRecord->ExceptionCode : 0ul,
                    s_current->id);
        else
            fprintf(s_log, "CRASH (exception %08lX) in the game's own code (no mod code was running)\r\n",
                    info && info->ExceptionRecord ? (unsigned long)info->ExceptionRecord->ExceptionCode : 0ul);
        fflush(s_log);
    }
    return s_prevFilter ? s_prevFilter(info) : EXCEPTION_CONTINUE_SEARCH;
}
} // namespace

const SH3ModApi g_api = {
    sizeof(SH3ModApi),
    SH3MOD_API_VERSION,
    sizeof(void *) == 8 ? "SH3-RE x64" : "SH3-RE x86",
    Api_OnEvent,
    Api_Log,
    Api_GetModFolder,
    Api_GetGameFolder,
    Api_IsMainThread,
};

CurrentScope::CurrentScope(ModRecord *mod) : saved(s_current) { s_current = mod; }
CurrentScope::~CurrentScope() { s_current = saved; }

ModRecord *Current() { return s_current; }
const char *CurrentModId() { return s_current ? s_current->id : 0; }
int ModCount() { return g_modCount; }

void Raise(int eventId, const void *payload)
{
    if (eventId <= 0 || eventId >= SH3EV_COUNT_)
        return;
    std::vector<Handler> &list = s_handlers[eventId];
    // A handler may register more handlers: iterate over a copy of the count, by index.
    size_t n = list.size();
    for (size_t i = 0; i < n && i < list.size(); i++) {
        Handler h = list[i];
        if (!h.mod->active)
            continue;
        CurrentScope scope(h.mod);
        h.fn(h.user, payload);
    }
}

void RemoveHandlersOf(ModRecord *mod)
{
    for (int e = 0; e < SH3EV_COUNT_; e++) {
        std::vector<Handler> &list = s_handlers[e];
        for (size_t i = list.size(); i > 0; i--)
            if (list[i - 1].mod == mod)
                list.erase(list.begin() + (i - 1));
        g_eventHandlers[e] = (int)list.size();
    }
}

void OpenLog()
{
    if (s_log)
        return;
    char path[MAX_PATH + 16];
    _snprintf(path, sizeof(path) - 1, "%sSH3Mods.log", g_exeDir);
    path[sizeof(path) - 1] = 0;
    s_log = fopen(path, "wb");
    if (s_log) {
        char stamp[32] = "";
        time_t t = time(0);
        struct tm *lt = localtime(&t);
        if (lt)
            strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", lt);
        fprintf(s_log, "SH3-RE mods log, %s, API %d.%d, %s\r\n", stamp, SH3MOD_API_VERSION_MAJOR,
                SH3MOD_API_VERSION_MINOR, g_api.gameBuild);
        fflush(s_log);
    }
}

void HostLog(const char *fmt, ...)
{
    if (!s_log)
        return;
    char text[700];
    va_list a;
    va_start(a, fmt);
    _vsnprintf(text, sizeof(text) - 1, fmt, a);
    va_end(a);
    text[sizeof(text) - 1] = 0;
    fprintf(s_log, "[host] %s\r\n", text);
    fflush(s_log);
}

void ModLog(ModRecord *mod, const char *text)
{
    if (!s_log)
        return;
    // one line: strip line breaks the mod may have put in
    char line[700];
    size_t n = 0;
    for (const char *p = text; *p && n < sizeof(line) - 1; p++)
        line[n++] = (*p == '\r' || *p == '\n') ? ' ' : *p;
    line[n] = 0;
    fprintf(s_log, "[%s] %s\r\n", mod ? mod->id : "?", line);
    fflush(s_log);
}

void InstallCrashNote()
{
    if (s_filterInstalled)
        return;
    s_prevFilter = SetUnhandledExceptionFilter(CrashFilter);
    s_filterInstalled = true;
}

void RemoveCrashNote()
{
    if (!s_filterInstalled)
        return;
    SetUnhandledExceptionFilter(s_prevFilter);
    s_filterInstalled = false;
    if (s_log) {
        fclose(s_log);
        s_log = 0;
    }
}
} // namespace sh3mod
