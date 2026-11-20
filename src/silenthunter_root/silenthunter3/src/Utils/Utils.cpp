// Utils.cpp - DllMain of Utils.dll (0x100013a0).
#include <windows.h>
#include "UtilsInternal.h"

HINSTANCE g_hInstance;

// FUNCTION: UTILS 0x100013a0
BOOL APIENTRY DllMain(HINSTANCE hModule, DWORD reason, LPVOID reserved)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        g_hInstance = hModule;
        InitLog(0, hModule);
        break;
    }
    return TRUE;
}
