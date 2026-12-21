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

void Startup(const char *exeDir);           // WinMain, after communitypatches.ini: find, load and initialize mods
void Shutdown();                            // WinMain's end: SH3EV_SHUTDOWN, SH3Mod_Shutdown, FreeLibrary
void Raise(int eventId, const void *payload);

int  ModCount();                            // loaded mods
const char *CurrentModId();                 // the mod whose code runs now (crash attribution), or 0

// The host's log, SH3Mods.log in the game folder (started anew each run, written only when there is a mod).
void HostLog(const char *fmt, ...);

// ---- internal, shared between the host's files
struct ModRecord;
ModRecord *Current();
}

#endif // MODHOST_H
