// ModHost.h -- the mod API host inside sh3.exe (docs/modernization/MOD_API_DESIGN.md, MOD_API_STEP1_WORKPLAN.md).
// Internal: the game's code uses ModHooks.h; mods use sh3mod.h.  Compiled only with SH3MOD_ENABLED.
#ifndef MODHOST_H
#define MODHOST_H

#include "sh3mod.h"

namespace sh3mod
{
// Handlers per event id: the hook macros test this before building a payload, so a hook costs one load and
// one compare when no mod listens.
extern int g_eventHandlers[SH3EV_COUNT_];
extern bool g_inMission;                    // between SH3EV_MISSION_START and SH3EV_MISSION_END (set by the hooks)
extern bool g_multiplayer;                  // that mission is a multiplayer game (set by the hooks)
extern int g_keyBindings;                   // active key bindings: the frame hook runs for them as well (WP4)
extern bool g_timeCapActive;                // a mod's time compression cap stands (WP4)
void ApplyTimeCaps();                       // CGame::Action, next to the game's own causes

// The save side file (ModSave.cpp, WP5): <folder>\<name>.sh3mods next to the game's save files.
void SaveBegin(const char *folder, const char *name);              // SH3EV_SAVE_BEGIN, then the temporary file
void SaveEnd(const char *folder, const char *name, bool saved);    // the temporary in place (or gone); SAVE_WRITTEN
void SaveLoading(const char *folder, const char *name);            // reads the file, compares the simulation mods

void Startup(const char *exeDir);           // WinMain, after communitypatches.ini: find, load and initialize mods
void Shutdown();                            // WinMain's end: SH3EV_SHUTDOWN, SH3Mod_Shutdown, FreeLibrary
void Raise(int eventId, const void *payload);

int  ModCount();                            // loaded mods
const char *CurrentModId();                 // the mod whose code runs now (crash attribution), or 0

// The payload builders of the game's events (ModEvents.cpp; called through ModHooks.h's SH3MOD_EV_* macros).
void EvFrame(float dt, float timeCompression, bool paused, bool windowActive);
void EvSimStep(float gameDt);
void EvLogicStep(float gameDt, long date, long time);
void EvRender(int layer, int width, int height);
void EvHeader(int eventId);
void EvMission(int eventId, int gameMode, bool multiplayer);
void EvCommand(int command, const char *name, intptr_t p1, intptr_t p2, intptr_t p3);

// The host's log, SH3Mods.log in the game folder (started anew each run, written only when there is a mod).
void HostLog(const char *fmt, ...);

// ---- internal, shared between the host's files
struct ModRecord;
ModRecord *Current();
}

#endif // MODHOST_H
