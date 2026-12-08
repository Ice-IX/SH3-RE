// MessageNet.cpp - DllMain and the DLL's global objects (the creator registry and the
// owners of the default ID manager and messenger).  MessageNet.dll 0x10001000-0x100016a4;
// their dynamic initialisers/atexit thunks are at 0x10006260-0x10006324.
//
// MessageNet.dll is the engine's message layer: the queue/dispatcher (CMessenger, Message.cpp),
// network object IDs (CIDManager, IDManager.cpp) and the object-creator registry that lets a
// receiving machine rebuild a message object from its 16-bit type.  sh3.exe, SimData.dll and
// several plugins import it; see docs/mechanics/messagenet.md.
#include "StdAfx.h"

HMODULE g_hModule;

// FUNCTION: MESSAGENET 0x10001000
BOOL APIENTRY DllMain(HANDLE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
    switch (ul_reason_for_call) {
    case DLL_PROCESS_ATTACH:
        g_hModule = (HMODULE)hModule;
        break;
    }
    return TRUE;
}

#include "../Stability/Stability.h"
// <string> (after DllMain, so that the std exception members follow it): its iostream/locale
// instances are discarded by /OPT:REF, but their 55 MSVCP71/MSVCR71 imports are loaded and
// counted.  This gives the Rich header's Import0 count (85, against 30 without it) and, through
// the IAT qsort (link710-search-order.md), the original MSVCR71 IAT order (messagenet.md).
#include <string>
#include "MessageNetImpl.h"

namespace MsgNet {

CCreatorMap       g_creators;
CDefaultIDManager g_defIDManager;
CDefaultMessenger g_defMessenger;

} // namespace MsgNet

