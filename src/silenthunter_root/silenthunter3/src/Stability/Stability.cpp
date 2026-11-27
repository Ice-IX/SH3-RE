// Stability.cpp -- the sh3.exe side of Stability.h (STAB_ENABLED builds only: re/tools/build_cp.py links it
// in every mode).  The master switch communitypatches.ini [Stability] Enabled (default 1), read on the first
// StabOn() call from the ini next to sh3.exe; the DLLs read the same value through the SH3_StabilityEnabled
// export (Stability.h), so the whole game uses one setting.
//
// No new import: GetModuleFileNameA, GetPrivateProfileStringA and sprintf are already sh3.exe's (WinMain,
// CWindow, the CRT), as for the modernization's [Display] reader.
#if defined(STAB_ENABLED) && defined(STAB_EXE)
#include <windows.h>
#include <stdio.h>
#include "Stability.h"

static int s_stabOn = -1;           // -1 until read

static int ReadStabilitySwitch()
{
    char path[MAX_PATH + 32];
    DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return 1;
    path[n] = 0;
    int dir = 0;
    for (int i = 0; path[i]; i++)
        if (path[i] == '\\' || path[i] == '/')
            dir = i + 1;
    sprintf(path + dir, "%s", "communitypatches.ini");
    char buf[16];
    buf[0] = 0;
    GetPrivateProfileStringA("Stability", "Enabled", "1", buf, sizeof(buf), path);
    return !(buf[0] == '0' && buf[1] == 0);     // only an explicit 0 turns the fixes off
}

extern "C" int __cdecl StabOn(void)
{
    if (s_stabOn < 0)
        s_stabOn = ReadStabilitySwitch();
    return s_stabOn;
}

// The file helpers of Stability.h (STAB_EXE): imports used here are met after every original object's.
__declspec(dllimport) long __cdecl GetFileSize(char *file);    // FileManager.dll (FileManager.h FILEMANAGER_API; sh3.exe imports it)
extern "C" long __cdecl StabFileSize(const char *name)
{
    return name ? GetFileSize((char *)name) : 0;
}

extern "C" int __cdecl StabFileExists(const char *name)
{
    FILE *f = name ? fopen(name, "rb") : 0;
    if (!f)
        return 0;
    fclose(f);
    return 1;
}

// For the DLLs (Stability.h, the non-STAB_EXE StabOn).
extern "C" __declspec(dllexport) int __cdecl SH3_StabilityEnabled(void)
{
    return StabOn();
}
#endif
