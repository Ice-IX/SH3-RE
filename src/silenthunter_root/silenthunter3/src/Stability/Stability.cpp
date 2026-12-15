// Stability.cpp -- the sh3.exe side of Stability.h (STAB_ENABLED builds only: re/archive/tools/build_cp.py links it
// in every mode).  The master switch communitypatches.ini [Stability] Enabled (default 1), read on the first
// StabEnabledRead() call from the ini next to sh3.exe; the DLLs read the same value through the SH3_StabilityEnabled
// export (Stability.h), so the whole game uses one setting.  StabOn() itself is a read of g_stabEnabled (no call:
// docs/stability/FLOAT_RESTORE.md), set by this file's .CRT$XCL initializer before any static constructor.
//
// No new import: GetModuleFileNameA, GetPrivateProfileStringA and sprintf are already sh3.exe's (WinMain,
// CWindow, the CRT), as for the modernization's [Display] reader.
#if defined(STAB_ENABLED) && defined(STAB_EXE)
#include <windows.h>
#include <stdio.h>
#include "Stability.h"

static int s_stabOn = -1;           // -1 until read
static char s_iniPath[MAX_PATH + 32];
static int s_iniPathState = -1;     // -1 not yet, 0 no path (the defaults apply), 1 s_iniPath set

static const char *IniPath()
{
    if (s_iniPathState < 0) {
        s_iniPathState = 0;
        DWORD n = GetModuleFileNameA(NULL, s_iniPath, MAX_PATH);
        if (n && n < MAX_PATH) {
            s_iniPath[n] = 0;
            int dir = 0;
            for (int i = 0; s_iniPath[i]; i++)
                if (s_iniPath[i] == '\\' || s_iniPath[i] == '/')
                    dir = i + 1;
            sprintf(s_iniPath + dir, "%s", "communitypatches.ini");
            s_iniPathState = 1;
        }
    }
    return s_iniPathState > 0 ? s_iniPath : 0;
}

// Switches that moved to [Stability] from another section: when [Stability] has no such key, the old key is read
// ([Misc] first, then [GWX], the section's name until 2026-11-29).  IniParserFix (INI-PARSER) was the community
// patches' [GWX] IniNewSectionFix.
static const char *const kOldNames[][2] = {
    { "IniParserFix", "IniNewSectionFix" },
};
static const char kNoKey[] = "\x01";        // GetPrivateProfileString's default: the key is missing

// [Stability] key as 1/0 (Stability.h StabSwitchValue)
static int ReadSwitch(const char *key, int def)
{
    const char *path = IniPath();
    if (!path)
        return def != 0;
    char buf[16];
    buf[0] = 0;
    GetPrivateProfileStringA("Stability", key, kNoKey, buf, sizeof(buf), path);
    if (buf[0] == kNoKey[0] && !buf[1]) {
        buf[0] = 0;                         // missing: the default, unless an old name has a value
        for (int i = 0; i < (int)(sizeof(kOldNames) / sizeof(kOldNames[0])); i++) {
            if (!StabIEq(key, kOldNames[i][0]))
                continue;
            GetPrivateProfileStringA("Misc", kOldNames[i][1], kNoKey, buf, sizeof(buf), path);
            if (buf[0] == kNoKey[0] && !buf[1])
                GetPrivateProfileStringA("GWX", kOldNames[i][1], "", buf, sizeof(buf), path);
            break;
        }
    }
    return StabSwitchValue(buf, def);
}

// Read on the first call, which may come from a DLL's DllMain before sh3.exe's C runtime is initialised (FileManager.dll,
// Kernel.dll: static imports): it uses only constant-initialised statics and functions of kernel32 / MSVCR71.
extern "C" int __cdecl StabEnabledRead(void)
{
    if (s_stabOn < 0)
        s_stabOn = ReadSwitch("Enabled", 1);    // 0 / off / false / no turn the fixes off (A2-CPK-13)
    return s_stabOn;
}

// What StabOn() reads (Stability.h): set before any static constructor of sh3.exe runs (.CRT$XCL), 0 until then.
extern "C" volatile int g_stabEnabled = 0;
static void __cdecl StabInitEnabled(void) { g_stabEnabled = StabEnabledRead(); }
STAB_CRT_INIT(StabInitEnabled)

// A category B switch (Stability.h STAB_SWITCH); the callers cache the value.
extern "C" int __cdecl StabSwitchRead(const char *name, int def)
{
    return name && name[0] ? ReadSwitch(name, def) : def != 0;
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
    return StabEnabledRead();
}

// For the DLLs' category B switches (Stability.h); the DLL applies Enabled itself.
extern "C" __declspec(dllexport) int __cdecl SH3_StabilitySwitch(const char *name, int def)
{
    return StabSwitchRead(name, def);
}
#endif
