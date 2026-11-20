// _pending_engine_decls.h -- what the menubase library needs from the engine DLLs.
// The declarations come from the published engine headers (../ENGINE_HEADERS.md);
// this file only adds what those headers do not (yet) name.  Everything below is
// a layout fact taken from sh3.exe and the engine DLLs; nothing here is imported.
#ifndef MENUBASE_PENDING_ENGINE_DECLS_H
#define MENUBASE_PENDING_ENGINE_DECLS_H

#include "../FileManager/FileManager.h"     // includes <windows.h>
#include "../Kernel/Kernel.h"
#include "../Utils/Utils.h"

// Everything the menu code needs is now named in the engine headers (sTexture fields,
// Tex.restoreCallback, sRefTarget::controllers at +0x24, sController::running,
// sKeyController::keyCount/keyTimes/keyValues, sCamera::viewportRight/Bottom).

#endif
