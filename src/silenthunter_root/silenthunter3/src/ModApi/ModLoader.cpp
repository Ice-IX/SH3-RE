// ModLoader.cpp -- finding, ordering, loading and unloading mods (docs/modernization/MOD_API_DESIGN.md 4.1,
// MOD_API_DECISIONS.md question 3).  Compiled only with SH3MOD_ENABLED.
//
//   <name>.sh3mod.dll next to sh3.exe       a DLL mod (only files with this name; no other DLL is touched)
//   Scripts\<name>\mod.lua                  a script mod (found and listed; the script host is step 6)
//   communitypatches.ini [Mods]             Enabled=0 turns mods off; Order=a,b,c loads those first, in that order,
//                                           the rest alphabetically; Disable=a,b skips those
//   communitypatches.ini [ModTunables]      the player's tunable values (read also without mods and with Enabled=0)
// A mod that declares a conflict with an earlier one (or that an earlier one declares) is refused after its
// SH3Mod_Init; `after` and `requiresOff` are checked once every mod is loaded; then the conflict report.
#include "ModInternal.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

namespace sh3mod
{
namespace
{
const char kSuffix[] = ".sh3mod.dll";
const size_t kSuffixLen = sizeof(kSuffix) - 1;

struct Found {
    char id[kIdLen];
    char path[MAX_PATH];
    int rank;                       // position in Order=, or a large number
};

bool EndsWithNoCase(const char *s, const char *suffix)
{
    size_t n = strlen(s), m = strlen(suffix);
    return n >= m && _stricmp(s + n - m, suffix) == 0;
}

// Is `id` in the comma-separated list?  Returns its position, or -1.
int ListPosition(const char *list, const char *id)
{
    int pos = 0;
    const char *p = list;
    while (*p) {
        while (*p == ',' || *p == ' ' || *p == '\t')
            p++;
        const char *start = p;
        while (*p && *p != ',')
            p++;
        const char *end = p;
        while (end > start && (end[-1] == ' ' || end[-1] == '\t'))
            end--;
        size_t len = (size_t)(end - start);
        if (len && len == strlen(id) && _strnicmp(start, id, len) == 0)
            return pos;
        if (len)
            pos++;
    }
    return -1;
}

int CompareFound(const void *a, const void *b)
{
    const Found *x = (const Found *)a, *y = (const Found *)b;
    if (x->rank != y->rank)
        return x->rank < y->rank ? -1 : 1;
    return _stricmp(x->id, y->id);
}

const char *MachineName(unsigned short m)
{
    return m == IMAGE_FILE_MACHINE_I386 ? "x86" : m == IMAGE_FILE_MACHINE_AMD64 ? "x64" : "another architecture";
}

void ListScriptMods()
{
    char pattern[MAX_PATH + 16];
    _snprintf(pattern, sizeof(pattern) - 1, "%sScripts\\*", g_exeDir);
    pattern[sizeof(pattern) - 1] = 0;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.')
            continue;
        char lua[MAX_PATH * 2];
        _snprintf(lua, sizeof(lua) - 1, "%sScripts\\%s\\mod.lua", g_exeDir, fd.cFileName);
        lua[sizeof(lua) - 1] = 0;
        if (GetFileAttributesA(lua) != INVALID_FILE_ATTRIBUTES)
            HostLog("script mod '%s' found: not loaded (the script host comes with a later API version)", fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

void LoadOne(const Found &f)
{
    if (g_modCount >= kMaxMods) {
        HostLog("'%s' not loaded: more than %d mods", f.id, (int)kMaxMods);
        return;
    }
    unsigned short machine = 0;
    const unsigned short want = sizeof(void *) == 8 ? IMAGE_FILE_MACHINE_AMD64 : IMAGE_FILE_MACHINE_I386;
    if (!ReadPeMachine(f.path, &machine)) {
        HostLog("'%s' not loaded: not a valid DLL", f.id);
        return;
    }
    if (machine != want) {
        HostLog("'%s' not loaded: built for %s, this game is %s", f.id, MachineName(machine), MachineName(want));
        return;
    }
    // Dependencies of the mod are searched in its own folder first (the game folder).
    HMODULE dll = LoadLibraryExA(f.path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!dll) {
        HostLog("'%s' not loaded: LoadLibrary failed (error %lu)", f.id, (unsigned long)GetLastError());
        return;
    }
    SH3ModInitFn init = (SH3ModInitFn)GetProcAddress(dll, "SH3Mod_Init");
    if (!init) {
        HostLog("'%s' not loaded: no SH3Mod_Init export", f.id);
        FreeLibrary(dll);
        return;
    }
    ModRecord *m = &g_mods[g_modCount];
    memset(m, 0, sizeof(*m));
    m->index = g_modCount;
    strcpy(m->id, f.id);
    strcpy(m->path, f.path);
    m->dll = dll;
    m->shutdown = (SH3ModShutdownFn)GetProcAddress(dll, "SH3Mod_Shutdown");
    m->info.size = sizeof(SH3ModInfo);
    m->active = true;                       // its registrations count while SH3Mod_Init runs
    g_modCount++;
    int r;
    {
        CurrentScope scope(m);
        r = init(&g_api, &m->info);
    }
    const char *why = 0;
    char whyBuf[120];
    sh3u32 major = m->info.apiVersion >> 16, minor = m->info.apiVersion & 0xffff;
    if (r != SH3MOD_OK) {
        sprintf(whyBuf, "SH3Mod_Init returned %d", r);
        why = whyBuf;
    } else if (major != SH3MOD_API_VERSION_MAJOR) {
        sprintf(whyBuf, "needs API %u.%u, this game has %d.%d", major, minor, SH3MOD_API_VERSION_MAJOR,
                SH3MOD_API_VERSION_MINOR);
        why = whyBuf;
    } else if (minor > SH3MOD_API_VERSION_MINOR) {
        // a mod built for a newer minor runs: the table only grows, and the mod checks each newer function
        // (SH3MOD_HAS); newer events, filters and roles are refused by their registration calls
        HostLog("'%s' was built for API %u.%u, this game has %d.%d: functions it needs may be missing", f.id, major,
                minor, SH3MOD_API_VERSION_MAJOR, SH3MOD_API_VERSION_MINOR);
    }
    bool byNew = false;
    const char *other = why ? 0 : DeclaredConflict(m, &byNew);
    if (other) {                            // WP6: the later of two conflicting mods goes, after its SH3Mod_Shutdown
        _snprintf(whyBuf, sizeof(whyBuf) - 1, byNew ? "it declares a conflict with '%s'" : "'%s' declares a conflict with it",
                  other);
        whyBuf[sizeof(whyBuf) - 1] = 0;
        why = whyBuf;
        StartupWarning("'%s' was not loaded: %s", f.id, whyBuf);
        if (m->shutdown) {
            CurrentScope scope(m);
            m->shutdown();
        }
    }
    if (why) {
        HostLog("'%s' refused: %s", f.id, why);
        m->active = false;
        RemoveHandlersOf(m);
        ReleaseActionsOf(m);                // (its record is reused by the next mod)
        ReleaseSaveDataOf(m);
        ReleaseUnitsOf(m);
        ReleaseRandomOf(m);
        ReleaseRoundsOf(m);
        ReleasePresentOf(m);
        ReleaseConflictsOf(m);
        FreeLibrary(dll);
        g_modCount--;
        memset(m, 0, sizeof(*m));
        return;
    }
    // Copies of the strings (the mod's pointers stay valid while it is loaded, but the log and the save record
    // keep their own).
    _snprintf(m->name, sizeof(m->name) - 1, "%s", m->info.name ? m->info.name : m->id);
    _snprintf(m->author, sizeof(m->author) - 1, "%s", m->info.author ? m->info.author : "");
    HostLog("loaded '%s' (%s%s%s), version %u, API %u.%u, %s", m->id, m->name, m->author[0] ? " by " : "",
            m->author, (unsigned)m->info.version, major, minor,
            (m->info.flags & SH3MOD_AFFECTS_SIM) ? "affects the simulation" : "presentation only");
}
} // namespace

bool ReadPeMachine(const char *path, unsigned short *machine)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    unsigned char dos[0x40];
    bool ok = false;
    if (fread(dos, 1, sizeof(dos), f) == sizeof(dos) && dos[0] == 'M' && dos[1] == 'Z') {
        long pe = (long)(dos[0x3c] | (dos[0x3d] << 8) | (dos[0x3e] << 16) | ((unsigned)dos[0x3f] << 24));
        unsigned char hdr[6];
        if (pe > 0 && pe < 0x10000000 && fseek(f, pe, SEEK_SET) == 0 && fread(hdr, 1, sizeof(hdr), f) == sizeof(hdr)
            && hdr[0] == 'P' && hdr[1] == 'E' && hdr[2] == 0 && hdr[3] == 0) {
            *machine = (unsigned short)(hdr[4] | (hdr[5] << 8));
            ok = true;
        }
    }
    fclose(f);
    return ok;
}

void Startup(const char *exeDir)
{
    if (g_mainThread)
        return;                             // once
    g_mainThread = GetCurrentThreadId();
    MarkHookSites();                        // the filters this build hooks accept registrations from now on
    _snprintf(g_exeDir, sizeof(g_exeDir) - 1, "%s", exeDir ? exeDir : "");
    size_t n = strlen(g_exeDir);
    if (n && g_exeDir[n - 1] != '\\' && n + 1 < sizeof(g_exeDir)) {
        g_exeDir[n] = '\\';
        g_exeDir[n + 1] = 0;
    }

    // Find the mod DLLs first: with none and no script mod there is no log and nothing else happens.
    static Found found[kMaxMods * 2];
    int count = 0;
    char pattern[MAX_PATH + 16];
    _snprintf(pattern, sizeof(pattern) - 1, "%s*%s", g_exeDir, kSuffix);
    pattern[sizeof(pattern) - 1] = 0;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                continue;
            // FindFirstFile also matches short (8.3) names; check the real name ends in .sh3mod.dll
            if (!EndsWithNoCase(fd.cFileName, kSuffix))
                continue;
            size_t len = strlen(fd.cFileName) - kSuffixLen;
            if (len == 0 || len >= kIdLen || count >= kMaxMods * 2)
                continue;
            Found &f = found[count++];
            memcpy(f.id, fd.cFileName, len);
            f.id[len] = 0;
            _snprintf(f.path, sizeof(f.path) - 1, "%s%s", g_exeDir, fd.cFileName);
            f.path[sizeof(f.path) - 1] = 0;
            f.rank = 0x7fffffff;
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    char scripts[MAX_PATH + 16];
    _snprintf(scripts, sizeof(scripts) - 1, "%sScripts", g_exeDir);
    scripts[sizeof(scripts) - 1] = 0;
    DWORD sa = GetFileAttributesA(scripts);
    bool haveScripts = sa != INVALID_FILE_ATTRIBUTES && (sa & FILE_ATTRIBUTE_DIRECTORY);
    char ini[MAX_PATH + 32];
    _snprintf(ini, sizeof(ini) - 1, "%scommunitypatches.ini", g_exeDir);
    ini[sizeof(ini) - 1] = 0;
    bool iniTunables = TunablesFromIni(ini);
    if (count == 0 && !haveScripts && !iniTunables)
        return;

    OpenLog();
    InitTunables(ini);                      // the player's values, before any mod (they win over mods)
    if (count == 0 && !haveScripts)
        return;
    if (GetPrivateProfileIntA("Mods", "Enabled", 1, ini) == 0) {
        HostLog("[Mods] Enabled=0 in communitypatches.ini: no mod is loaded");
        return;
    }
    char order[2048], disable[2048];
    GetPrivateProfileStringA("Mods", "Order", "", order, sizeof(order), ini);
    GetPrivateProfileStringA("Mods", "Disable", "", disable, sizeof(disable), ini);
    int kept = 0;
    for (int i = 0; i < count; i++) {
        if (ListPosition(disable, found[i].id) >= 0) {
            HostLog("'%s' not loaded: [Mods] Disable", found[i].id);
            continue;
        }
        int pos = ListPosition(order, found[i].id);
        found[i].rank = pos >= 0 ? pos : 0x7fffffff;
        found[kept++] = found[i];
    }
    qsort(found, kept, sizeof(Found), CompareFound);
    HostLog("%d mod DLL(s) found", kept);
    InstallCrashNote();
    for (int i = 0; i < kept; i++)
        LoadOne(found[i]);
    if (haveScripts)
        ListScriptMods();
    HostLog("%d mod(s) active", g_modCount);
    CheckDeclarations(ini);
    WriteReport();
    ShowStartupWarnings();
}

void Shutdown()
{
    if (!g_modCount) {
        RemoveCrashNote();
        return;
    }
    if (g_eventHandlers[SH3EV_SHUTDOWN]) {
        SH3EvHeader ev = { sizeof(SH3EvHeader) };
        Raise(SH3EV_SHUTDOWN, &ev);
    }
    EndClaims();                            // the owners' Release callbacks, while their DLLs are loaded
    for (int i = g_modCount - 1; i >= 0; i--) {    // (all first, every DLL still loaded: a shutdown's API call may
        ModRecord *m = &g_mods[i];                 // reach another mod's filter)
        if (m->shutdown) {
            CurrentScope scope(m);
            m->shutdown();
        }
    }
    for (int i = g_modCount - 1; i >= 0; i--) {
        ModRecord *m = &g_mods[i];
        m->active = false;
        RemoveHandlersOf(m);
        FreeLibrary(m->dll);
        HostLog("unloaded '%s'", m->id);
    }
    ShutdownActions();
    ShutdownUnits();
    ShutdownRandom();
    ShutdownRounds();
    ShutdownCareer();
    ShutdownPresent();
    ShutdownSaveData();
    ShutdownConflicts();
    g_modCount = 0;
    RemoveCrashNote();
}
} // namespace sh3mod
