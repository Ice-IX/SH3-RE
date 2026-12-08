// test_stab_exe_switch.cpp -- native tests of the exe side of the category B switches (Stability/Stability.cpp,
// compiled here with STAB_EXE as in sh3.exe): SH3_StabilitySwitch reads [Stability] <Name> from communitypatches.ini
// next to the exe at each request, and a switch that moved to [Stability] is read under its old name when
// [Stability] has no such key: IniParserFix <- [Misc] IniNewSectionFix, then [GWX] IniNewSectionFix ([GWX] is the old
// name of [Misc]).  The DLL side (STAB_SWITCH, Enabled) is test_stab_switch.cpp's; the read before WinMain and the
// parser itself are src/tests/FileManager test_fm_inifile_parser's.  Built by run_tests.py with STAB_ENABLED.
#define STAB_EXE
#include "../../silenthunter_root/silenthunter3/src/Stability/Stability.cpp"
#include <string.h>

// Stability.cpp's StabFileSize imports FileManager's GetFileSize (not called here)
extern "C" void *g_fakeImp = 0;
#pragma comment(linker, "/alternatename:__imp_?GetFileSize@@YAJPAD@Z=_g_fakeImp")

static int g_checks = 0, g_failed = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_failed++; printf("FAILED line %d: %s\n", __LINE__, #c); } } while (0)

static char g_ini[MAX_PATH + 32];

static void Ini(const char *text)
{
    DeleteFileA(g_ini);
    if (!text)
        return;
    FILE *f = fopen(g_ini, "wb");
    fputs(text, f);
    fclose(f);
}

// what a DLL asks (Stability.h): the export of the exe
static int Ask(const char *name, int def)
{
    typedef int (__cdecl *SwFn)(const char *, int);
    SwFn fn = (SwFn)GetProcAddress(GetModuleHandleA(NULL), "SH3_StabilitySwitch");
    return fn ? fn(name, def) : -1;
}

// StabOn() reads g_stabEnabled, which Stability.cpp's .CRT$XCL initializer sets before any static constructor
static int s_earlyOn = StabOn(), s_earlyRead = StabEnabledRead();

int main()
{
    CHECK(s_earlyOn == s_earlyRead && StabOn() == s_earlyRead);
    DWORD n = GetModuleFileNameA(NULL, g_ini, MAX_PATH);
    CHECK(n && n < MAX_PATH);
    char *slash = strrchr(g_ini, '\\');
    strcpy(slash ? slash + 1 : g_ini, "communitypatches.ini");

    Ini(0);                                                     // no file: the defaults
    CHECK(Ask("IniParserFix", 1) == 1 && Ask("IniParserFix", 0) == 0 && Ask("FixOther", 1) == 1);
    Ini("[Stability]\nIniParserFix=0\nFixOther=0 ; off\n");      // read at each request
    CHECK(Ask("IniParserFix", 1) == 0 && Ask("FixOther", 1) == 0);
    Ini("[Stability]\nIniParserFix=1\n");
    CHECK(Ask("IniParserFix", 0) == 1);
    // the old name, when [Stability] has no IniParserFix
    Ini("[Misc]\nIniNewSectionFix=0\n");
    CHECK(Ask("IniParserFix", 1) == 0);
    Ini("[GWX]\nIniNewSectionFix=0\n");
    CHECK(Ask("IniParserFix", 1) == 0);
    Ini("[GWX]\nIniNewSectionFix=1\n");
    CHECK(Ask("IniParserFix", 0) == 1);
    Ini("[GWX]\nIniNewSectionFix=off\n");
    CHECK(Ask("IniParserFix", 1) == 0);
    Ini("[Misc]\nIniNewSectionFix=1\n[GWX]\nIniNewSectionFix=0\n");    // [Misc] first
    CHECK(Ask("IniParserFix", 0) == 1);
    Ini("[Stability]\nIniParserFix=1\n[Misc]\nIniNewSectionFix=0\n[GWX]\nIniNewSectionFix=0\n");   // [Stability] wins
    CHECK(Ask("IniParserFix", 0) == 1);
    Ini("[Stability]\nIniParserFix=\n[GWX]\nIniNewSectionFix=0\n");    // present but empty: the default, no old name
    CHECK(Ask("IniParserFix", 1) == 1);
    Ini("[Misc]\nIniNewSectionFix=\n[GWX]\nIniNewSectionFix=0\n");     // the same for the old key in [Misc]
    CHECK(Ask("IniParserFix", 1) == 1);
    Ini("[Stability]\niniparserfix=0\n");                       // (ini keys are case-insensitive)
    CHECK(Ask("IniParserFix", 1) == 0);
    // only the listed switch has an old name; the old key is not a [Stability] key of its own
    Ini("[Misc]\nFixOther=0\nIniNewSectionFix=0\n[GWX]\nFixOther=0\n");
    CHECK(Ask("FixOther", 1) == 1 && Ask("IniNewSectionFix", 1) == 1);
    Ini("[GWX]\nIniParserFix=0\n");                             // (the 2026-11-29 community-patch key: not read)
    CHECK(Ask("IniParserFix", 1) == 1);
    // the master switch is not affected by any of this
    Ini("[Misc]\nIniNewSectionFix=0\n");
    CHECK(StabOn() == 1 && Ask(0, 1) == 1 && Ask("", 0) == 0);
    Ini(0);

    printf("test_stab_exe_switch: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
