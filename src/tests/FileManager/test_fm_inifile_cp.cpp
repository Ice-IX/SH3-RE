// Unit test of [GWX] IniParserFix (IniFile.cpp compiled with FILEMANAGER_CP; the switch is this test's
// CPFm_IniParserFix, i.e. what CPFileManager.cpp reads from the exe's interface).  Every case runs with the switch
// off (1.4b's parser: the values keep their padding, the typed getters miss "true\t\t", a comment-only section line
// leaves the section's hash uninitialised) and on (the padding before an inline comment dropped, the typed getters
// trim, the hash zeroed).  The stage-2 build (--stability) runs it too, with the fixes switched off at run time
// (SH3_StabilityEnabled below: GW-NewSection would zero the hash whatever the switch), so that "off" is 1.4b.
#define FILEMANAGER_EXPORTS
#define FM_USE_INIFILE
#define FM_USE_TEXTFILE
#include "../../silenthunter_root/silenthunter3/src/FileManager/FileManager.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define FAIL() (fails++, printf("  %s(%d): check failed (switch %d)\n", __FILE__, __LINE__, g_fix))
#define CHECK(c) do { if (!(c)) FAIL(); } while (0)
#define CHECKS(a, b) do { const char *a_ = (a), *b_ = (b); \
    if (!a_ || !b_ || strcmp(a_, b_)) { FAIL(); printf("    got \"%s\", want \"%s\"\n", a_ ? a_ : "(null)", b_ ? b_ : "(null)"); } } while (0)

static int g_fix;
int CPFm_IniParserFix() { return g_fix; }
// what a DLL built with STAB_ENABLED asks the exe (Stability.h): the stage-2 fixes off
extern "C" __declspec(dllexport) int __cdecl SH3_StabilityEnabled() { return 0; }

extern "C" void *fake_unused = 0;
extern "C" void fake_unused_fn() {}
// EngAlloc fills new blocks with 0xcd (as a debug heap would): an uninitialised field reads 0xcdcdcdcd
static void *FakeAlloc(unsigned int n, char const *, int) { void *p = malloc(n); memset(p, 0xcd, n); return p; }
static void FakeFree(void *p) { free(p); }
extern "C" void *fake_EngAlloc = (void *)&FakeAlloc;
extern "C" void *fake_EngFree = (void *)&FakeFree;
void GetFileCallback(sVirtual **cb, unsigned int *param)
{
    if (cb) *cb = 0;
    if (param) *param = 0;
}

// CIniFile::strSection (IniFileData.h)
struct SectionView { char *name; char *comment; int hash; void *entries; SectionView *next; };

static void WriteText(char const *path, char const *text)
{
    FILE *f = fopen(path, "wb");
    fwrite(text, 1, strlen(text), f);
    fclose(f);
}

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

// gwx.filemanager_newsection_fix: a comment-only line before the first section creates a nameless section whose
// hash 1.4b never sets (here 0xcdcdcdcd from the allocator); IniParserFix (and the stage-2 GW-NewSection) zero it.
static int TestNewSection()
{
    int fails = 0;
    WriteText("fm_cp_ns.cfg", "; top comment\r\n[A]\r\nk=1\r\n");
    CIniFile ini("fm_cp_ns.cfg", false);
    SectionView *s = (SectionView *)ini.m_pSections;
    CHECK(s && !s->name && s->comment);
    if (s) {
        CHECK(s->hash == (g_fix ? 0 : (int)0xcdcdcdcd));
    }
    CHECK(ini.GetPrivateProfileInt("A", "k", 0) == 1);
    remove("fm_cp_ns.cfg");
    return fails;
}

int test_fm_inifile_cp()
{
    int fails = 0;
    for (g_fix = 0; g_fix <= 1; g_fix++) {
        fails += TestValues(false);
        fails += TestValues(true);
        fails += TestNewSection();
    }
    return fails;
}
