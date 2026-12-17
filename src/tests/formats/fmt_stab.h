// fmt_stab.h -- the stability side of a format test program built twice by run_tests.py (TEST_DECISIONS item 12,
// [Stability] CheckBrokenFiles, BROKEN-FILES in docs/stability/GAMEPLAY_FIXES.md):
//
//   plain (<name>):        the game's TUs without STAB_ENABLED: every fix compiles out, 1.4b's code.  The test runs
//                          once and expects 1.4b's behaviour (FmtFixed() == false).
//   stab  (<name>_stab):   the TUs with STAB_ENABLED (sh3.exe's TUs also STAB_EXE), the test with FMT_STAB.  This file
//                          is then what sh3.exe gives the fixes: g_stabEnabled, StabEnabledRead, StabSwitchRead,
//                          StabFileExists, StabFileSize for the exe's TUs, the exports SH3_StabilityEnabled /
//                          SH3_StabilitySwitch for the DLLs' TUs (Stability/Stability.h).  [Stability] Enabled and
//                          CheckBrokenFiles come from the environment (FMT_STAB_ENABLED, FMT_STAB_CHECK; every other
//                          switch keeps its default).  The switch values are read before main (.CRT$XCL), so the
//                          program runs itself once per setting (FmtStabMain): Enabled=1 CheckBrokenFiles=1 (the fix),
//                          CheckBrokenFiles=0 and Enabled=0 (both 1.4b).
//
// The fix's lines go to SH3Stability.log in the current folder (the run folder); FmtLogLines counts the lines that
// name a file.
#ifndef FMT_STAB_H
#define FMT_STAB_H

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int FmtEnvInt(const char *name, int def)
{
    char v[16];
    DWORD n = GetEnvironmentVariableA(name, v, sizeof(v));
    return n && n < sizeof(v) ? atoi(v) : def;
}

#ifdef FMT_STAB
extern "C" int __cdecl StabEnabledRead(void) { return FmtEnvInt("FMT_STAB_ENABLED", 1); }
extern "C" volatile int g_stabEnabled = 0;
static int s_fmtStabInit = (g_stabEnabled = StabEnabledRead(), 0);     // (before main; StabOn() reads it)
extern "C" int __cdecl StabSwitchRead(const char *name, int def)
{
    if (name && !strcmp(name, "CheckBrokenFiles"))
        return FmtEnvInt("FMT_STAB_CHECK", def) != 0;
    return def != 0;
}
extern "C" int __cdecl StabFileExists(const char *name)
{
    FILE *f = name ? fopen(name, "rb") : 0;
    if (f)
        fclose(f);
    return f != 0;
}
extern "C" long __cdecl StabFileSize(const char *name)
{
    FILE *f = name ? fopen(name, "rb") : 0;
    if (!f)
        return 0;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fclose(f);
    return n;
}
extern "C" __declspec(dllexport) int __cdecl SH3_StabilityEnabled(void) { return StabEnabledRead(); }
extern "C" __declspec(dllexport) int __cdecl SH3_StabilitySwitch(const char *name, int def)
{
    return StabSwitchRead(name, def);
}
#endif

// true when this run has the fix: the stab build with Enabled=1 and CheckBrokenFiles=1
static bool FmtFixed()
{
#ifdef FMT_STAB
    return FmtEnvInt("FMT_STAB_ENABLED", 1) && FmtEnvInt("FMT_STAB_CHECK", 1);
#else
    return false;
#endif
}

static const char *FmtMode()
{
#ifdef FMT_STAB
    static char s[64];
    sprintf(s, "stab build, Enabled=%d CheckBrokenFiles=%d", FmtEnvInt("FMT_STAB_ENABLED", 1),
            FmtEnvInt("FMT_STAB_CHECK", 1));
    return s;
#else
    return "plain build (1.4b)";
#endif
}

#define FMT_LOG "SH3Stability.log"

// the lines of the log that contain `needle` (all lines: NULL)
static int FmtLogLines(const char *needle)
{
    FILE *f = fopen(FMT_LOG, "rb");
    if (!f)
        return 0;
    char line[1024];
    int n = 0;
    while (fgets(line, sizeof(line), f))
        if (strstr(line, "BROKEN-FILES: ") && (!needle || strstr(line, needle)))
            n++;
    fclose(f);
    return n;
}

static void FmtLogClear() { remove(FMT_LOG); }

// prints the log (after a case, for the record)
static void FmtLogPrint()
{
    FILE *f = fopen(FMT_LOG, "rb");
    if (!f)
        return;
    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        printf("    log: %s\n", line);
    }
    fclose(f);
}

// The stab build's main: without FMT_STAB_CHILD set, runs this program once per setting (each child prints its own
// lines) and returns the number of failed children; in a child (or the plain build) returns -1: the caller runs.
static int FmtStabMain()
{
#ifdef FMT_STAB
    if (FmtEnvInt("FMT_STAB_CHILD", 0))
        return -1;
    static const int kSet[3][2] = { { 1, 1 }, { 1, 0 }, { 0, 1 } };
    char exe[MAX_PATH];
    if (!GetModuleFileNameA(NULL, exe, MAX_PATH))
        return 1;
    int bad = 0;
    for (int i = 0; i < 3; i++) {
        char v[8];
        SetEnvironmentVariableA("FMT_STAB_CHILD", "1");
        sprintf(v, "%d", kSet[i][0]);
        SetEnvironmentVariableA("FMT_STAB_ENABLED", v);
        sprintf(v, "%d", kSet[i][1]);
        SetEnvironmentVariableA("FMT_STAB_CHECK", v);
        printf("--- %s\n", FmtMode());
        fflush(stdout);
        STARTUPINFOA si;
        PROCESS_INFORMATION pi;
        memset(&si, 0, sizeof(si));
        si.cb = sizeof(si);
        DWORD code = 1;
        if (CreateProcessA(exe, NULL, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, INFINITE);
            GetExitCodeProcess(pi.hProcess, &code);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
        if (code) {
            bad++;
            printf("FAIL: the run with %s exited with %lu\n", FmtMode(), code);
        }
    }
    printf("%d of 3 settings failed\n", bad);
    return bad;
#else
    return -1;
#endif
}

#endif  // FMT_STAB_H
