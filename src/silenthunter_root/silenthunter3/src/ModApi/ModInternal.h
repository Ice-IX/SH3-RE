// ModInternal.h -- what the host's own files share (ModHost.cpp, ModLoader.cpp, later the queries, actions, the
// save side file).  Not for the game's code (ModHooks.h) and not for mods (sh3mod.h).
#ifndef MODINTERNAL_H
#define MODINTERNAL_H

#include <windows.h>
#include <stdio.h>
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
// The calling mod of an API function (main thread, inside one of its callbacks), or 0 with the reason in *err.
ModRecord *Caller(int *err);
int ApiError(ModRecord *mod, const char *function, int err);        // logs (bounded) and returns err
int CopyString(char *buffer, sh3u32 size, const char *text);
bool SafeRelativePath(const char *path);    // relative, no drive, no ".." component
void GamePath(char *out, size_t size, const char *relative);       // g_exeDir + relative, '/' -> '\'
void RaiseTo(ModRecord *mod, int eventId, const void *payload);    // only `mod`'s handlers (SH3EV_KEY)
extern bool g_multiplayer;                  // the running mission is a multiplayer game (set by the mission hooks)
extern bool g_replaying;                    // a save is loading: its history is being replayed (SaveLoading to EvMission)

// ---- a tunable of the game's table (WP6): GameAdapter::Tunables
enum { kTunableFloat = 0, kTunableInt = 1 };
struct TunableDef {
    const char *name;                       // e.g. "Mission.SpawnRadius"
    int type;                               // kTunableFloat / kTunableInt
    double def, minimum, maximum;           // the 1.4b value and the allowed range
    bool presentation;                      // false: a simulation constant (recorded in saves)
    const char *meaning;                    // one line for the hook table
};

// ---- the game's side of the queries (WP3): ModGame.cpp in sh3.exe, a fake in the host test.  Called only on the
// main thread from an API call of a mod; the mission queries only while g_inMission.
// One 3D drawing call, checked (ModActions.cpp), for the game to draw (step 3).
struct Draw3DCall {
    enum Kind { kLines = 1, kQuads = 2, kSprites = 3 };
    int kind;
    int layer;                              // SH3RL_3D_WORLD / SH3RL_3D_OVERLAY
    double origin[3];                       // map metres
    const void *items;                      // SH3Vertex3D (lines, quads) or SH3Sprite3D
    int count;
    void *image;                            // the game's material of LoadImage; 0: plain colour
    unsigned flags;                         // SH3Draw3DFlags
    void *camera;                           // the scene's sCamera
    unsigned fogColor;                      // the scene's fog (3D_WORLD), scene units
    float fogStart, fogEnd;
};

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
    // ---- the actions (WP4); ModActions.cpp has checked the caller, the arguments and the state
    int (*PostCommand)(int command, sh3iptr p1, sh3iptr p2, sh3iptr p3);    // SH3MOD_OK / E_REFUSED
    int (*CommandId)(const char *name);
    void (*CapTimeCompression)(float cap);  // this frame (the host calls it every frame while a cap stands)
    int (*RadioMessage)(const char *from, const char *title, const char *text, bool sound);
    int (*CrewMessage)(int station, const char *text);
    int (*FontCount)();
    // 2D drawing in the game's own coordinates: y up from the bottom of the layer, (x, yTop) the top left corner
    void (*DrawString)(float x, float yTop, const char *text, sh3u32 color, int font, int align);
    void (*DrawRect)(float x, float yTop, float w, float h, sh3u32 color);
    void (*DrawLine)(float x0, float y0, float x1, float y1, sh3u32 color);
    void *(*LoadImage)(const char *gamePath, int *width, int *height);   // 0 when it can't be loaded
    void (*DrawImage)(void *image, float x, float yTop, float w, float h, sh3u32 color);
    int (*KeyState)(int vk);                // bit 0: down this frame, bit 1: down the frame before
    bool (*KeyboardFree)();                 // the game window is active and no text field has the keyboard
    int (*PlaySound)(const char *gamePath, float volume);
    int (*GetVolume)(int option);           // SH3OPT_VOLUME_*: 0..100 (the hydrophone 80..100), or -1 when the sound
                                            // system (the hydrophone: the player's submarine) is missing
    void (*SetVolume)(int option, int value);
    int (*LockedTarget)(SH3Contact *out);
    // ---- the save side file (WP5)
    void (*ShowMessage)(const char *text);  // the game's OK box (modal; the load pages)
    // ---- conflicts and tunables (WP6)
    void (*StartupMessage)(const char *text);   // a Windows message box at startup, before the game window exists
    const TunableDef *(*Tunables)(int *count);  // the game's table of tunables
    // ---- step 2
    int (*GetEnvironment)(SH3Environment *out);    // E_STATE without the 3D scene
    // ---- step 3
    void (*Draw3D)(const Draw3DCall &call);
};
const GameAdapter &Game();

// ---- ModActions.cpp: the WP4 functions of the API table, and the host's per-frame work for them
int SH3MOD_CALL Api_PostCommand(sh3i32 command, sh3iptr p1, sh3iptr p2, sh3iptr p3);
sh3i32 SH3MOD_CALL Api_GetCommandId(const char *name);
int SH3MOD_CALL Api_CapTimeCompression(float cap);
int SH3MOD_CALL Api_RadioMessage(const char *from, const char *title, const char *text, sh3u32 flags);
int SH3MOD_CALL Api_CrewMessage(sh3i32 station, const char *text);
int SH3MOD_CALL Api_DrawString(float x, float y, const char *text, sh3u32 color, sh3i32 font, sh3i32 align);
int SH3MOD_CALL Api_DrawRect(float x, float y, float w, float h, sh3u32 color);
int SH3MOD_CALL Api_DrawLine(float x0, float y0, float x1, float y1, sh3u32 color);
SH3Image SH3MOD_CALL Api_LoadImageFile(const char *path);
int SH3MOD_CALL Api_DrawImage(SH3Image image, float x, float y, float w, float h, sh3u32 color);
sh3i32 SH3MOD_CALL Api_BindKey(const char *name, const char *defaultKeys);
int SH3MOD_CALL Api_PlaySoundFile(const char *path, float volume);
int SH3MOD_CALL Api_SetGameOption(sh3i32 option, sh3i32 value);
int SH3MOD_CALL Api_GetGameOption(sh3i32 option, sh3i32 *value);
int SH3MOD_CALL Api_LogFile(const char *text);
int SH3MOD_CALL Api_GetLockedTarget(SH3Contact *out);
void BeginRenderLayer(int layer, int width, int height);  // EvRender: drawing is allowed until EndRenderLayer
void BeginRender3D(int layer, void *camera, unsigned fogColor, float fogStart, float fogEnd);   // EvRender3D
int SH3MOD_CALL Api_Draw3DLines(double ox, double oy, double oz, const SH3Vertex3D *v, sh3i32 count, sh3u32 flags);
int SH3MOD_CALL Api_Draw3DQuads(double ox, double oy, double oz, const SH3Vertex3D *v, sh3i32 count, SH3Image image,
                                sh3u32 flags);
int SH3MOD_CALL Api_Draw3DSprites(double ox, double oy, double oz, const SH3Sprite3D *s, sh3i32 count, SH3Image image,
                                  sh3u32 flags);
void EndRenderLayer();
void PollKeys();                            // EvFrame: raises SH3EV_KEY for the bindings pressed this frame
void ReleaseActionsOf(ModRecord *mod);      // a refused mod: its caps, bindings and log file go
void ShutdownActions();                     // Shutdown: closes the mods' log files, drops everything

// ---- ModSave.cpp: the WP5 functions of the API table and the mission's save data
int SH3MOD_CALL Api_PutSaveData(const char *key, const void *data, sh3u32 size);
int SH3MOD_CALL Api_GetSaveData(const char *key, void *buffer, sh3u32 bufferSize, sh3u32 *size);
// EvMission, after g_inMission is set: at a start, the pending load's data becomes the mission's (true: a save
// was loaded, RaiseSaveLoaded follows the start event) or the data is cleared; at an end the data goes.
bool MissionSaveData(int gameMode);
void RaiseSaveLoaded();
void ReleaseSaveDataOf(ModRecord *mod);     // a refused mod
void ShutdownSaveData();

// ---- ModConflicts.cpp / ModTunables.cpp: the WP6 functions of the API table, the declarations and the report
int SH3MOD_CALL Api_OnFilter(sh3i32 filter, SH3FilterFn fn, void *user);
sh3i32 SH3MOD_CALL Api_ClaimOverride(sh3i32 role, const SH3Scope *scope, const void *callbacks, sh3u32 callbacksSize);
int SH3MOD_CALL Api_ReleaseOverride(sh3i32 claim);
int SH3MOD_CALL Api_SetTunable(const char *name, double value);
int SH3MOD_CALL Api_GetTunable(const char *name, double *value);
extern bool g_inMissionStart;               // SH3EV_MISSION_START is being raised (EvMission)
bool SimChangeAllowed();                    // a simulation filter, claim or tunable may change now
void ReportNote(const char *fmt, ...);      // a line of the startup conflict report
void StartupWarning(const char *fmt, ...);  // a report line that is also shown in the startup message
const char *DeclaredConflict(ModRecord *mod, bool *declaredByNew);  // an active mod `mod` conflicts with, or 0
void CheckDeclarations(const char *ini);    // after and requiresOff, once every mod is loaded
void WriteReport();
void ShowStartupWarnings();
void ReleaseConflictsOf(ModRecord *mod);    // a refused mod: its filters, claims and tunable values
void UpdateRoleOwned();                     // g_roleOwned after a claim, a release, a mission start or end
const OverrideClaim *OwnerOf(int role);     // the claim that owns a role now (g_roleOwned), or 0
void EndClaims();                           // Shutdown: every claim ends, before SH3Mod_Shutdown
void ShutdownConflicts();
void InitTunables(const char *ini);         // the game's table and the player's [ModTunables]
bool TunablesFromIni(const char *ini);      // [ModTunables] has an entry (the log is opened for it)
void SimTunableRecord(std::vector<std::pair<std::string, double> > *out);   // for a save: non-default simulation ones
bool CurrentSimTunable(const std::string &name, double *value);
void ReportTunables();
void ReleaseTunablesOf(ModRecord *mod);
void ShutdownTunables();

// ---- ModWeather.cpp: the weather provider (step 3)
int SH3MOD_CALL Api_SetWeather(const SH3WeatherState *state);
int WeatherCall(const OverrideClaim &owner, int call, const void *context, void *out);   // SH3MOD_WEATHER_*
void ClaimEnded(const OverrideClaim &claim);    // a released claim: the owner's Release callback
// the provider's report values (SH3WS_REPORT), for the environment query; false: none
bool WeatherReport(float *air, float *water, float *pressure);

const char *EventName(int id);              // ModHost.cpp: "FRAME", ...; 0 for an unknown id
void DumpHookTable(FILE *f);                // ModConflicts.cpp: the filters and roles (MOD_API_HOOKS.md)

// ---- ModLoader.cpp
bool ReadPeMachine(const char *path, unsigned short *machine);
}

#endif // MODINTERNAL_H
