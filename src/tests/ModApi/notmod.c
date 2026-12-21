/* notmod.c -- a DLL in the game folder that is NOT a mod (named notmod.dll).  If the host ever loaded it, its
 * DllMain would create notmod_loaded.txt next to it; the test checks that the file never appears. */
#include <windows.h>
#include <stdio.h>

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        char path[MAX_PATH];
        DWORD n = GetModuleFileNameA(inst, path, MAX_PATH);
        if (n && n < MAX_PATH - 20) {
            char *slash = strrchr(path, '\\');
            if (slash) {
                FILE *f;
                strcpy(slash + 1, "notmod_loaded.txt");
                f = fopen(path, "wb");
                if (f)
                    fclose(f);
            }
        }
    }
    return TRUE;
}

__declspec(dllexport) int SH3Mod_Init(void) { return 0; }    /* even with the export: wrong name, never loaded */
