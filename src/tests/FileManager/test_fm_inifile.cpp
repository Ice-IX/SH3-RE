// Unit test for IniFile.cpp (FileManager.dll 0x10003ed0-0x100064ff, FM-A + FM-B): CTextFile's
// tokenizer and CIniFile's parse / query / modify / save, plain and scrambled.  CfgCrypt.cpp
// is linked too; EngAlloc/EngFree are malloc/free, the other Kernel imports are not called.
#define FILEMANAGER_EXPORTS
#define FM_USE_INIFILE
#define FM_USE_TEXTFILE
#include "../../silenthunter_root/silenthunter3/src/FileManager/FileManager.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define FAIL() (fails++, printf("  %s(%d): check failed\n", __FILE__, __LINE__))
#define CHECKS(a, b) do { if (strcmp((a), (b))) { FAIL(); printf("    got \"%s\", want \"%s\"\n", (a), (b)); } } while (0)

extern "C" void *fake_unused = 0;
extern "C" void fake_unused_fn() {}
static void *FakeAlloc(unsigned int n, char const *, int) { return malloc(n); }
static void FakeFree(void *p) { free(p); }
extern "C" void *fake_EngAlloc = (void *)&FakeAlloc;
extern "C" void *fake_EngFree = (void *)&FakeFree;
// --stability: what a DLL built with STAB_ENABLED asks the exe (Stability.h).  [Stability] Enabled is not exported (so
// on: the category A fixes must keep this behaviour); the category B switches are off: this test checks 1.4b's
// results, [Stability] IniParserFix (trimmed values) is test_fm_inifile_parser's.
extern "C" __declspec(dllexport) int __cdecl SH3_StabilitySwitch(const char *, int) { return 0; }
// FileManager.cpp functions used by the IniFile object (CIniFile::inilist is defined in IniFile.cpp)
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

struct CCountText : public CTextFile
{
    int calls;
    char last;
    CCountText() { calls = 0; last = 0; }
    virtual void Callback(char c) { calls++; last = c; }
};

static int TestTextFile()
{
    // Lines end at '\r' (class 1) or end of file (0xff, class 2); '\n' and '\t' are
    // separators, so a line may start with the previous line's '\n'.
    int fails = 0;
    WriteText("fm_test.txt", "alpha beta,gamma\r\n  12 3.5 0\r\n#x\r\n");
    CCountText t;
    t.SetSeparator(" ,", "", "", "#");
    if (!t.AssignFile("fm_test.txt")) FAIL();
    if (!t.NewLine()) FAIL();
    if (t.GetWordsNo() != 3) FAIL();
    else {
        CHECKS(t.GetWordNo(1), "alpha");
        CHECKS(t.GetWordNo(2), "beta");
        CHECKS(t.GetWordNo(3), "gamma");
        if (!t.IsWordNo(2, "BETA")) FAIL();
        if (t.IsWordNo(4, "x")) FAIL();
        if (t.GetWordNo(0) || t.GetWordNo(4)) FAIL();
    }
    if (!t.NewLine()) FAIL();
    if (t.GetWordsNo() != 3 || t.GetIntNo(1) != 12 || t.GetFloatNo(2) != 3.5f || t.GetBoolNo(3)) FAIL();
    if (!t.NewLine()) FAIL();
    if (t.calls != 1 || t.last != '#') FAIL();
    if (t.GetWordsNo() != 1) FAIL();
    else CHECKS(t.GetWordNo(1), "#x");
    if (t.NewLine()) FAIL();                // end of file
    t.Seek(0);
    t.NewLine();
    if (t.GetWordsNo() != 3) FAIL();
    if (t.AssignFile(0)) FAIL();
    if (t.AssignFile("does_not_exist.txt")) FAIL();
    remove("fm_test.txt");
    return fails;
}

static int TestIniFile(bool crypted)
{
    int fails = 0;
    char buf[0x100];
    WriteText("fm_test.ini",
              "[General]\r\n"
              "Count=12\r\n"
              "Ratio=0.25\r\n"
              "Enabled=Yes\r\n"
              "Flag=true\r\n"
              "Name=Type VIIC ;the boat\r\n"
              "[Empty]\r\n");
    CIniFile src("fm_test.ini", false);
    if (!src.SectionExists("General") || !src.SectionExists("Empty") || src.SectionExists("None")) FAIL();
    if (!src.EntryExists("General", "Count") || src.EntryExists("General", "Nope")) FAIL();
    if (src.GetPrivateProfileInt("General", "Count", -1) != 12) FAIL();
    if (src.GetPrivateProfileInt("General", "Missing", -1) != -1) FAIL();
    if (src.GetPrivateProfileFloat("General", "Ratio", 0) != 0.25f) FAIL();
    if (src.GetPrivateProfileDouble("General", "Ratio", 0) != 0.25) FAIL();
    if (!src.GetPrivateProfileYesNo("General", "Enabled", false)) FAIL();
    if (!src.GetPrivateProfileBool("General", "Flag", false)) FAIL();
    if (!src.GetPrivateProfileString("General", "Name", "", buf, sizeof(buf))) FAIL();
    else CHECKS(buf, "Type VIIC ");

    // modify, save (plain or scrambled) and reload
    src.SetPrivateProfileInt("General", "Count", 34, 0);
    src.SetPrivateProfileYesNo("General", "Enabled", false, 0);
    src.SetPrivateProfileBool("Other", "New", true, 0);
    src.SetPrivateProfileFloat("Other", "F", 1.5f, 0);
    if (crypted) {
        // a scrambled file: the in-memory strings of a crypted CIniFile are encoded, so
        // build it through the Set* calls of an empty crypted CIniFile
        CIniFile c(0, true);
        c.SetPrivateProfileInt("General", "Count", 34, 0);
        c.SetPrivateProfileYesNo("General", "Enabled", false, 0);
        c.SetPrivateProfileFloat("General", "Ratio", 0.25f, 0);
        c.SetPrivateProfileBool("Other", "New", true, 0);
        c.SetPrivateProfileFloat("Other", "F", 1.5f, 0);
        if (!c.SaveFileAs("fm_test2.ini")) FAIL();
    } else if (!src.SaveFileAs("fm_test2.ini"))
        FAIL();
    {
        FILE *f = fopen("fm_test2.ini", "rb");
        int c = f ? fgetc(f) : -1;
        if (f) fclose(f);
        if (crypted != (c == 0xae)) FAIL();
    }
    CIniFile dst("fm_test2.ini", crypted);
    if (dst.GetPrivateProfileInt("General", "Count", -1) != 34) FAIL();
    if (dst.GetPrivateProfileYesNo("General", "Enabled", true)) FAIL();
    if (!dst.GetPrivateProfileBool("Other", "New", false)) FAIL();
    if (dst.GetPrivateProfileFloat("Other", "F", 0) != 1.5f) FAIL();
    if (dst.GetPrivateProfileFloat("General", "Ratio", 0) != 0.25f) FAIL();
    if (!dst.DeleteEntry("General", "Count") || dst.EntryExists("General", "Count")) FAIL();
    // (DeleteSection clears the section but leaves it in the list, as reconstructed)
    if (!dst.DeleteSection("Other")) FAIL();
    remove("fm_test.ini");
    remove("fm_test2.ini");
    return fails;
}

int test_fm_inifile()
{
    int fails = TestTextFile();
    fails += TestIniFile(false);
    fails += TestIniFile(true);
    return fails;
}
