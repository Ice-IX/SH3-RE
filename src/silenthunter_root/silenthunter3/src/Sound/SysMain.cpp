// SysMain.cpp - the DLL entry point of Sound.act (0x10008ed0).  The TU's name is not
// attested (no __FILE__).  DllMain lies after SSource.cpp's code and its module handle
// (0x10033014) after SSource.cpp's .bss, so it is its own TU that follows SSource.cpp in link
// order (not Sound.cpp, whose code ends at 0x10005720).  re/archive/docs/sound.md.
#include <windows.h>

HINSTANCE g_hInstance = 0;          // 0x10033014 (name is ours)

// FUNCTION: SOUND 0x10008ed0
BOOL APIENTRY DllMain(HANDLE hModule, DWORD reason, LPVOID)
{
    switch (reason) {
    case DLL_PROCESS_ATTACH:
        g_hInstance = (HINSTANCE)hModule;
        break;
    }
    return TRUE;
}
