// ModHooks.h -- the mod API's hook macros for the game's own source (docs/modernization/MOD_API_DESIGN.md 4.5).
//
// Only the VS2022 sh3.exe defines SH3MOD_ENABLED (vs/gen_projects.py EXE_DEFINES).  Without it every macro expands
// to nothing or to the plain value, like the community-patch macros, so the other builds are unchanged.
//
//   SH3MOD_STARTUP(exeDir)          WinMain, after communitypatches.ini is read
//   SH3MOD_SHUTDOWN()               WinMain, before it returns
//   SH3MOD_RAISE(id, payloadPtr)    raise an event; payloadPtr is evaluated only when a mod listens
//   SH3MOD_LISTENING(id)            true when a mod listens (to skip building an expensive payload)
#ifndef MODHOOKS_H
#define MODHOOKS_H

#ifdef SH3MOD_ENABLED
#include "ModHost.h"
#define SH3MOD_STARTUP(exeDir)          sh3mod::Startup(exeDir);
#define SH3MOD_SHUTDOWN()               sh3mod::Shutdown();
#define SH3MOD_LISTENING(id)            (sh3mod::g_eventHandlers[id] != 0)
#define SH3MOD_RAISE(id, payloadPtr)    if (sh3mod::g_eventHandlers[id]) sh3mod::Raise(id, payloadPtr);
#else
#define SH3MOD_STARTUP(exeDir)
#define SH3MOD_SHUTDOWN()
#define SH3MOD_LISTENING(id)            false
#define SH3MOD_RAISE(id, payloadPtr)
#endif

#endif // MODHOOKS_H
