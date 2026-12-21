// ModInternal.h -- what the host's own files share (ModHost.cpp, ModLoader.cpp, later the queries, actions, the
// save side file).  Not for the game's code (ModHooks.h) and not for mods (sh3mod.h).
#ifndef MODINTERNAL_H
#define MODINTERNAL_H

#include <windows.h>
#include "ModHost.h"

namespace sh3mod
{
enum { kMaxMods = 64, kIdLen = 64, kTextLen = 96 };

struct ModRecord {
    int index;                      // position in s_mods = load order
    char id[kIdLen];                // the file name without ".sh3mod.dll"
    char path[MAX_PATH];
    HMODULE dll;
    SH3ModShutdownFn shutdown;
    SH3ModInfo info;                // as the mod filled it in (the string pointers point into the mod's DLL)
    char name[kTextLen];            // copies of info.name / info.author
    char author[kTextLen];
    bool active;                    // initialized and not refused
    int errors;                     // API errors logged for this mod (logged once per kind and call site)
};

// ---- ModHost.cpp
extern ModRecord g_mods[kMaxMods];
extern int g_modCount;
extern char g_exeDir[MAX_PATH];
extern DWORD g_mainThread;
extern const SH3ModApi g_api;

// Runs `fn` with `mod` as the current mod (crash attribution, API calls' owner); restores the previous one.
struct CurrentScope {
    ModRecord *saved;
    explicit CurrentScope(ModRecord *mod);
    ~CurrentScope();
};
void RemoveHandlersOf(ModRecord *mod);      // a refused or failed mod: drop everything it registered
void InstallCrashNote();                    // the unhandled-exception filter that names the running mod
void RemoveCrashNote();
void OpenLog();                             // SH3Mods.log, started anew
void ModLog(ModRecord *mod, const char *text);

// ---- the game's side of the queries (WP3): ModGame.cpp in sh3.exe, a fake in the host test.  Called only on the
// main thread from an API call of a mod; the mission queries only while g_inMission.
struct GameAdapter {
    int (*GetTime)(SH3Time *out);
    SH3Unit (*PlayerUnit)();
    SH3Unit (*UnitFirst)();
    SH3Unit (*UnitNext)(SH3Unit unit);
    int (*GetUnit)(SH3Unit unit, SH3UnitInfo *out);
    int (*GetContact)(int index, SH3Contact *out);
    int (*GetCamera)(SH3CameraState *out);
    int (*GridName)(double lon, double lat, char *buffer, sh3u32 size);
    const char *(*UserFolder)();
    const char *(*ProfileFolder)();
};
const GameAdapter &Game();

// ---- ModLoader.cpp
bool ReadPeMachine(const char *path, unsigned short *machine);
}

#endif // MODINTERNAL_H
