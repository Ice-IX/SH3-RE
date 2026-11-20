// _pending_engine_decls.h -- engine DLL declarations used by the sh3commands
// library.  Now a thin wrapper around the published engine headers
// (../ENGINE_HEADERS.md); kept so that every TU has a single include point.
//
// Call conventions observed in sh3commands (all provided by the headers):
//   * Kernel, FileManager, MessageNet, StateMachine: `call [__imp_X]` (dllimport)
//   * Utils.dll: jmp thunks (plain declarations)
//   * `new`/`delete`: Kernel.h's inline wrappers around EngAlloc/EngFree.
#ifndef SH3COMMANDS_PENDING_ENGINE_DECLS_H
#define SH3COMMANDS_PENDING_ENGINE_DECLS_H

#if _MSC_VER > 1000
#pragma once
#endif

#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "../Utils/Utils.h"

#endif
