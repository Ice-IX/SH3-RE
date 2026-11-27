// MessageNet.cpp - DllMain and the DLL's global objects (the creator registry and the
// owners of the default ID manager and messenger).  MessageNet.dll 0x10001000-0x100016a4;
// their dynamic initialisers/atexit thunks are at 0x10006260-0x10006324.
//
// MessageNet.dll is the engine's message layer: the queue/dispatcher (CMessenger, Message.cpp),
// network object IDs (CIDManager, IDManager.cpp) and the object-creator registry that lets a
// receiving machine rebuild a message object from its 16-bit type.  sh3.exe, SimData.dll and
// several plugins import it; see docs/mechanics/messagenet.md.
#include "StdAfx.h"

// FITTED (not recovered source; messagenet.md "Third pass", tools/mn_icfplace.py): two dead
// functions without relocations, 31 and 32 bytes, as the first code COMDATs of the link.  /OPT:REF
// discards them, but link's ICF sort still sees their (relocation count, size) keys, and with
// them every fold group keeps the original's survivor (CIDManager::SetTraceFile's group in
// Message.obj, ??_G of TIDManager in DefaultIDManager.obj, ...).  Any code whose keys and position
// in the COMDAT array are the same would do; re-run mn_icf.py / mn_icfplace.py after any change
// of a code COMDAT's size, relocation count or presence.
__declspec(naked) void FittedIcfNode31()
{
    __asm {
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        ret
    }
}

__declspec(naked) void FittedIcfNode32()
{
    __asm {
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        ret
    }
}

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

