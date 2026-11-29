// Unit test of [Stability] IniParserFix (INI-PARSER, docs/stability/GAMEPLAY_FIXES.md) in FileManager's ini parser
// (IniFile.cpp).  Every case knows its result with the fix off (1.4b's parser: the values keep their padding, the
// typed getters miss "true\t\t", a comment-only section line leaves the section's hash uninitialised) and on (the
// padding before an inline comment dropped, the typed getters trim, the hash zeroed).
//
// Plain build (run_tests.py without --stability, no STAB_ENABLED): the switch compiles to 0, so 1.4b's results.
// --stability: IniFile.cpp is compiled as in FileManager.dll (STAB_ENABLED, it asks the exe), and this test exe is the
// exe: it links Stability/Stability.cpp with STAB_EXE, whose SH3_StabilityEnabled / SH3_StabilitySwitch exports read
// communitypatches.ini next to the exe, as sh3.exe's do.  The test writes that file once per setting and runs itself
// for each (FM_IPF_EXPECT = the expected switch): the child reads a padded file through CIniFile in a static
// constructor, before main, as sh3.exe's g_SensorsConfig constructor reads Sensors.cfg before WinMain, and then runs
// every case.  So the switch is seen before WinMain (no second read of Sensors.cfg is needed), [Stability] Enabled=0
// and IniParserFix=0 both give 1.4b, and the old key [Misc] / [GWX] IniNewSectionFix is read when [Stability] has none.
#define FILEMANAGER_EXPORTS
#define FM_USE_INIFILE
#define FM_USE_TEXTFILE
#include "../../silenthunter_root/silenthunter3/src/FileManager/FileManager.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define FAIL() (fails++, printf("  %s(%d): check failed (switch %d)\n", __FILE__, __LINE__, g_fix))
#define CHECK(c) do { if (!(c)) FAIL(); } while (0)
#define CHECKS(a, b) do { const char *a_ = (a), *b_ = (b); \
    if (!a_ || !b_ || strcmp(a_, b_)) { FAIL(); printf("    got \"%s\", want \"%s\"\n", a_ ? a_ : "(null)", b_ ? b_ : "(null)"); } } while (0)

static int g_fix;           // the switch this run expects
static int g_enabled;       // [Stability] Enabled this run expects (KRN-20 guards the section lookup)
static unsigned g_fill;     // FakeAlloc: 0 = fill with 0xcd, else this dword repeated (a stale value in reused memory)

extern "C" void *fake_unused = 0;
extern "C" void fake_unused_fn() {}
// EngAlloc fills new blocks with 0xcd (as a debug heap would): an uninitialised field reads 0xcdcdcdcd
static void *FakeAlloc(unsigned int n, char const *, int)
{
    void *p = malloc(n);
    memset(p, 0xcd, n);
    if (g_fill)
        for (unsigned i = 0; i + 4 <= n; i += 4)
            memcpy((char *)p + i, &g_fill, 4);
    return p;
}
static void FakeFree(void *p) { free(p); }
extern "C" void *fake_EngAlloc = (void *)&FakeAlloc;
extern "C" void *fake_EngFree = (void *)&FakeFree;
void GetFileCallback(sVirtual **cb, unsigned int *param)
{
    if (cb) *cb = 0;
    if (param) *param = 0;
}

static void WriteText(char const *path, char const *text)
{
    FILE *f = fopen(path, "wb");
    fwrite(text, 1, strlen(text), f);
    fclose(f);
}

// Before main (the first use of the switch in IniFile.cpp, which then keeps it): Sensors.cfg's padded key.
// -1 = not read.
struct EarlyRead {
    int crewEfficiency, critical;
    EarlyRead() : crewEfficiency(-1), critical(-1)
    {
        WriteText("fm_ipf_early.cfg", "[SensorParameters]\r\nVisual uses crew efficiency=true\t\t;[true or false]\r\n"
                                      "[NKeel]\r\nCritical=Yes          \r\n");
        CIniFile ini("fm_ipf_early.cfg", false);
        crewEfficiency = ini.GetPrivateProfileBool("SensorParameters", "Visual uses crew efficiency", false);
        critical = ini.GetPrivateProfileYesNo("NKeel", "Critical", false);
        remove("fm_ipf_early.cfg");
    }
};
static EarlyRead s_early;

// CIniFile::strSection (IniFileData.h)
struct SectionView { char *name; char *comment; int hash; void *entries; SectionView *next; };

static char *ReadText(char const *path, char *buf, int size)
{
    buf[0] = 0;
    FILE *f = fopen(path, "rt");      // (SaveFileAs writes a plain file in text mode)
    if (!f)
        return buf;
    int n = (int)fread(buf, 1, size - 1, f);
    buf[n] = 0;
    fclose(f);
    return buf;
}

static const char kFile[] =
    "[SensorParameters]\r\n"
    "Visual uses crew efficiency=true\t\t;[true or false]\r\n"     // Sensors.cfg (GWX / OneAlex)
    "Radar uses crew efficiency=true\r\n"
    "[NKeel]\r\n"
    "Critical=Yes                        \r\n"                      // Zones.cfg (GWX / OneAlex): no comment
    "Category=Engines Room   \r\n"
    "Critical Chance=1.0 \r\n"
    "[Location 1]\r\n"
    "OnLand=  true\t ;on land\r\n"
    "HitPoints=42                                      \r\n"       // padded past 0x20: 1.4b returns the default
    "Big=7                                                                       \r\n"   // past 0x40 (Double)
    "Digits=123456789012345678901234567890123\r\n"                  // 33 characters: too long either way
    "Pi=3.25\t;x\r\n"
    "[Texts]\r\n"
    "33= Mission completed\r\n"                                     // en_menu.txt: blanks are text
    "34=lead and pad   \r\n"
    "35=  both  ;comment\r\n"
    "36=   ;only blanks\r\n"
    "37=;empty\r\n"
    "38=a=b  ;eq\r\n";

static int TestValues(bool crypted)
{
    int fails = 0;
    char buf[0x100];
    if (crypted) {
        // the same lines through SetPrivateProfileString (which never trims), saved scrambled and loaded again: the
        // parser sees the decoded characters, so the fix works on crypted files alike
        CIniFile w(0, true);
        w.SetPrivateProfileString("SensorParameters", "Visual uses crew efficiency", "true\t\t", "[true or false]");
        w.SetPrivateProfileString("NKeel", "Critical", "Yes      ", 0);
        w.SetPrivateProfileString("Texts", "35", "  both  ", "comment");
        CHECK(w.SaveFileAs("fm_cp_crypt.cfg"));
    } else {
        WriteText("fm_cp.cfg", kFile);
    }
    CIniFile ini(crypted ? "fm_cp_crypt.cfg" : "fm_cp.cfg", crypted);
    CHECK(ini.GetPrivateProfileBool("SensorParameters", "Visual uses crew efficiency", false) == (g_fix != 0));
    CHECK(ini.GetPrivateProfileBool("SensorParameters", "Visual uses crew efficiency", true) == (g_fix != 0));   // (found: not the default)
    CHECK(ini.GetPrivateProfileYesNo("NKeel", "Critical", false) == (g_fix != 0));
    if (crypted) {
        ini.GetPrivateProfileString("SensorParameters", "Visual uses crew efficiency", "", buf, sizeof(buf));
        CHECKS(buf, g_fix ? "true" : "true\t\t");
        // the stored strings are scrambled; compare the decoded text
        ini.GetPrivateProfileString("Texts", "35", "", buf, sizeof(buf));
        CHECKS(buf, g_fix ? "  both" : "  both  ");
        ini.GetPrivateProfileString("NKeel", "Critical", "", buf, sizeof(buf));
        CHECKS(buf, "Yes      ");                  // no comment: the blanks stay (the getter trims)
        remove("fm_cp_crypt.cfg");
        return fails;
    }
    CHECKS(ini.GetPrivateProfileStringPtr("SensorParameters", "Visual uses crew efficiency", 0), g_fix ? "true" : "true\t\t");
    CHECKS(ini.GetPrivateProfileCommentPtr("SensorParameters", "Visual uses crew efficiency", 0), "[true or false]");
    CHECKS(ini.GetPrivateProfileStringPtr("NKeel", "Critical", 0), "Yes                        ");   // no comment: kept
    CHECK(ini.GetPrivateProfileBool("SensorParameters", "Radar uses crew efficiency", false));
    CHECKS(ini.GetPrivateProfileStringPtr("NKeel", "Category", 0), "Engines Room   ");   // the value stays
    CHECK(ini.GetPrivateProfileFloat("NKeel", "Critical Chance", 0.0f) == 1.0f);
    CHECK(ini.GetPrivateProfileBool("Location 1", "OnLand", false) == (g_fix != 0));
    CHECKS(ini.GetPrivateProfileStringPtr("Location 1", "OnLand", 0), g_fix ? "  true" : "  true\t ");
    CHECKS(ini.GetPrivateProfileCommentPtr("Location 1", "OnLand", 0), "on land");
    CHECK(ini.GetPrivateProfileInt("Location 1", "HitPoints", -1) == (g_fix ? 42 : -1));
    CHECK(ini.GetPrivateProfileFloat("Location 1", "HitPoints", -1.0f) == (g_fix ? 42.0f : -1.0f));
    CHECK(ini.GetPrivateProfileDouble("Location 1", "Big", -1.0) == (g_fix ? 7.0 : -1.0));
    CHECK(ini.GetPrivateProfileDouble("Location 1", "HitPoints", -1.0) == 42.0);   // fits 0x40 either way
    CHECK(ini.GetPrivateProfileInt("Location 1", "Digits", -1) == -1);            // the limit counts the text itself
    CHECK(ini.GetPrivateProfileFloat("Location 1", "Pi", 0.0f) == 3.25f);
    CHECKS(ini.GetPrivateProfileStringPtr("Location 1", "Pi", 0), g_fix ? "3.25" : "3.25\t");
    // texts: no comment = every blank stays; before a comment only the trailing padding goes
    CHECKS(ini.GetPrivateProfileStringPtr("Texts", "33", 0), " Mission completed");
    CHECKS(ini.GetPrivateProfileStringPtr("Texts", "34", 0), "lead and pad   ");
    CHECKS(ini.GetPrivateProfileStringPtr("Texts", "35", 0), g_fix ? "  both" : "  both  ");
    CHECKS(ini.GetPrivateProfileCommentPtr("Texts", "35", 0), "comment");
    CHECKS(ini.GetPrivateProfileStringPtr("Texts", "36", 0), g_fix ? "" : "   ");
    CHECKS(ini.GetPrivateProfileCommentPtr("Texts", "36", 0), "only blanks");
    CHECKS(ini.GetPrivateProfileStringPtr("Texts", "37", 0), "");
    CHECKS(ini.GetPrivateProfileStringPtr("Texts", "38=a", 0), g_fix ? "b" : "b  ");   // (the last '=' ends the key)
    CHECKS(ini.GetPrivateProfileCommentPtr("Texts", "38=a", 0), "eq");
    ini.GetPrivateProfileString("Texts", "33", "", buf, sizeof(buf));
    CHECKS(buf, " Mission completed");          // GetPrivateProfileString itself never trims
    // a typed getter's miss returns the default text as 1.4b does
    CHECK(ini.GetPrivateProfileInt("Texts", "nope", 5) == 5);
    CHECK(ini.GetPrivateProfileYesNo("nope", "nope", true));

    // SaveFileAs: no value text or comment is lost; with the switch on the padding in front of a comment is gone
    // ("key=value;comment"), with it off the file is written back as read
    CHECK(ini.SaveFileAs("fm_cp_saved.cfg"));
    static char text[0x2000];
    ReadText("fm_cp_saved.cfg", text, sizeof(text));
    CHECK(strstr(text, g_fix ? "\nVisual uses crew efficiency=true;[true or false]\n"
                             : "\nVisual uses crew efficiency=true\t\t;[true or false]\n") != 0);
    CHECK(strstr(text, g_fix ? "\nOnLand=  true;on land\n" : "\nOnLand=  true\t ;on land\n") != 0);
    CHECK(strstr(text, "\n33= Mission completed\n") != 0);
    CHECK(strstr(text, "\n34=lead and pad   \n") != 0);
    CHECK(strstr(text, "\nCritical=Yes                        \n") != 0);
    CHECK(strstr(text, g_fix ? "\n36=;only blanks\n" : "\n36=   ;only blanks\n") != 0);
    {
        CIniFile again("fm_cp_saved.cfg", false);
        CHECKS(again.GetPrivateProfileStringPtr("Texts", "35", 0), g_fix ? "  both" : "  both  ");
        CHECKS(again.GetPrivateProfileCommentPtr("Texts", "35", 0), "comment");
        CHECKS(again.GetPrivateProfileStringPtr("Texts", "33", 0), " Mission completed");
        CHECK(again.GetPrivateProfileBool("SensorParameters", "Visual uses crew efficiency", false) == (g_fix != 0));
    }
    remove("fm_cp_saved.cfg");
    remove("fm_cp.cfg");
    return fails;
}

// GW-NewSection (gwx.filemanager_newsection_fix): a comment-only line before the first section creates a nameless
// section whose hash 1.4b never sets (here 0xcdcdcdcd from the allocator); NewSection always zeroes it (no switch).
static int TestNewSection()
{
    int fails = 0;
    WriteText("fm_cp_ns.cfg", "; top comment\r\n[A]\r\nk=1\r\n");
    CIniFile ini("fm_cp_ns.cfg", false);
    SectionView *s = (SectionView *)ini.m_pSections;
    CHECK(s && !s->name && s->comment);
    if (s) {
        CHECK(s->hash == 0);
    }
    CHECK(ini.GetPrivateProfileInt("A", "k", 0) == 1);
    remove("fm_cp_ns.cfg");
    return fails;
}

// The fault GW-NewSection fixes, made deterministic: the nameless section's unset hash holds a stale value from reused
// memory; when that value is the hash of a real section, 1.4b's FindSection takes the nameless section (the first of
// the equal keys) and every key of the real one was missing.  NewSection now always zeroes the hash (no switch), so the
// section is found in every setting (KRN-20, [Stability] Enabled, also checks the name among equal hashes).
static int TestSectionCollision()
{
    int fails = 0;
    unsigned target;
    {
        WriteText("fm_cp_col.cfg", "[Target]\r\nkey=5\r\n");
        CIniFile probe("fm_cp_col.cfg", false);
        SectionView *s = (SectionView *)probe.m_pSections;
        CHECK(s && s->name);
        target = s ? (unsigned)s->hash : 0;
    }
    WriteText("fm_cp_col.cfg", "; header comment\r\n[Target]\r\nkey=5\r\n[Other]\r\nx=1\r\n");
    g_fill = target;
    CIniFile ini("fm_cp_col.cfg", false);
    g_fill = 0;
    SectionView *s = (SectionView *)ini.m_pSections;
    CHECK(s && !s->name);
    if (s)
        CHECK(s->hash == 0);                                    // (1.4b: the stale value stayed)
    int got = ini.GetPrivateProfileInt("Other", "x", -1);    // (makes [Other] the last section looked up)
    CHECK(got == 1);
    got = ini.GetPrivateProfileInt("Target", "key", -1);
    int want = 5;                                              // (1.4b: missed)
    CHECK(got == want);
    printf("    section collision (fix %d, Enabled %d): [Target] key = %d\n", g_fix, g_enabled, got);
    remove("fm_cp_col.cfg");
    return fails;
}

// One run: the static constructor's results and every case, for the switch this run expects.
static int RunCases()
{
    int fails = 0;
    CHECK(s_early.crewEfficiency == g_fix && s_early.critical == g_fix);
    fails += TestValues(false);
    fails += TestValues(true);
    fails += TestNewSection();
    fails += TestSectionCollision();
    return fails;
}

// The settings of communitypatches.ini next to the exe (NULL text: no file) and the switch each must give.
static const struct { const char *ini; int fix; int enabled; } kSettings[] = {
    { 0, 1, 1 },                                                       // no file: the default 1
    { "[Stability]\nIniParserFix=1\n", 1, 1 },
    { "[Stability]\nIniParserFix=0\n", 0, 1 },
    { "[Stability]\nIniParserFix=0 ; off\n", 0, 1 },
    { "[Stability]\nEnabled=0\nIniParserFix=1\n", 0, 0 },              // Enabled=0: every stage-2 fix off
    { "[Stability]\nEnabled=0\n", 0, 0 },
    { "[Stability]\nEnabled=1\n", 1, 1 },
    { "[Misc]\nIniNewSectionFix=0\n", 0, 1 },                          // the old key, in [Misc] ...
    { "[GWX]\nIniNewSectionFix=0\n", 0, 1 },                           // ... and in [GWX], the section's old name
    { "[GWX]\nIniNewSectionFix=1\n", 1, 1 },
    { "[Misc]\nIniNewSectionFix=1\n[GWX]\nIniNewSectionFix=0\n", 1, 1 },   // [Misc] first
    { "[Stability]\nIniParserFix=1\n[GWX]\nIniNewSectionFix=0\n", 1, 1 },  // [Stability] wins
    { "[Stability]\nEnabled=0\n[GWX]\nIniNewSectionFix=1\n", 0, 0 },
    { "[GWX]\nIniParserFix=0\n", 1, 1 },                               // (only the old name IniNewSectionFix is read)
};

int test_fm_inifile_parser()
{
    char expect[8];
    if (GetEnvironmentVariableA("FM_IPF_EXPECT", expect, sizeof(expect))) {
        g_fix = atoi(expect);                                       // a child run (below)
        char en[8];
        g_enabled = GetEnvironmentVariableA("FM_IPF_ENABLED", en, sizeof(en)) ? atoi(en) : 1;
        return RunCases();
    }
    if (!GetProcAddress(GetModuleHandleA(NULL), "SH3_StabilitySwitch")) {
        g_fix = 0;                                                  // plain build: no fix, 1.4b
        g_enabled = 0;
        printf("  plain build: the switch is compiled out\n");
        return RunCases();
    }
    char exe[MAX_PATH], ini[MAX_PATH + 32];
    DWORD n = GetModuleFileNameA(NULL, exe, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return 1;
    strcpy(ini, exe);
    char *slash = strrchr(ini, '\\');
    strcpy(slash ? slash + 1 : ini, "communitypatches.ini");
    int fails = 0;
    for (int i = 0; i < (int)(sizeof(kSettings) / sizeof(kSettings[0])); i++) {
        DeleteFileA(ini);
        if (kSettings[i].ini)
            WriteText(ini, kSettings[i].ini);
        char v[4];
        sprintf(v, "%d", kSettings[i].fix);
        SetEnvironmentVariableA("FM_IPF_EXPECT", v);
        sprintf(v, "%d", kSettings[i].enabled);
        SetEnvironmentVariableA("FM_IPF_ENABLED", v);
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
            fails++;
            printf("  setting %d (%s): child failed, exit code %lu\n", i, kSettings[i].ini ? kSettings[i].ini : "no file",
                   code);
        }
    }
    SetEnvironmentVariableA("FM_IPF_EXPECT", NULL);
    SetEnvironmentVariableA("FM_IPF_ENABLED", NULL);
    DeleteFileA(ini);
    printf("  %d settings of communitypatches.ini, each in its own process\n",
           (int)(sizeof(kSettings) / sizeof(kSettings[0])));
    return fails;
}
