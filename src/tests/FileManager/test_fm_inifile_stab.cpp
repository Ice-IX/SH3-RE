// Unit test of the stage-2 CIniFile fixes (IniFile.cpp compiled with STAB_ENABLED: run_tests.py --stability).
// Original behaviour is covered by test_fm_inifile.cpp (run in both modes); this file checks the fixed cases:
// GW-CreateIniData (a too-long line no longer ends the parse), KRN-22 (the crypted-object early return closes the
// file and leaves no name), GW-SaveFileAs (no temporary left, the file replaced), GW-SetPrivateProfileString
// (an entry too long for the line buffer is refused).
#define FILEMANAGER_EXPORTS
#define FM_USE_INIFILE
#define FM_USE_TEXTFILE
#include "../../silenthunter_root/silenthunter3/src/FileManager/FileManager.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define FAIL() (fails++, printf("  %s(%d): check failed\n", __FILE__, __LINE__))

// the fakes of test_fm_inifile.cpp (EngAlloc/EngFree are malloc/free, the other Kernel imports are not called)
extern "C" void *fake_unused = 0;
extern "C" void fake_unused_fn() {}
static void *FakeAlloc(unsigned int n, char const *, int) { return malloc(n); }
static void FakeFree(void *p) { free(p); }
extern "C" void *fake_EngAlloc = (void *)&FakeAlloc;
extern "C" void *fake_EngFree = (void *)&FakeFree;
void GetFileCallback(sVirtual **cb, unsigned int *param)
{
    if (cb) *cb = 0;
    if (param) *param = 0;
}

static void WriteRaw(char const *path, char const *text, int n)
{
    FILE *f = fopen(path, "wb");
    fwrite(text, 1, n, f);
    fclose(f);
}

static bool Exists(const char *name)
{
    return GetFileAttributesA(name) != INVALID_FILE_ATTRIBUTES;
}

int test_fm_inifile_stab()
{
    int fails = 0;
    // a 0x3000-character value line, then a later section: the later section must still be read
    {
        int n = 0x3000;
        char *buf = (char *)malloc(n + 64);
        int k = sprintf(buf, "[A]\nlong=");
        memset(buf + k, 'x', n);
        k += n;
        k += sprintf(buf + k, "\n[B]\nafter=7\n");
        WriteRaw("stab_long.ini", buf, k);
        free(buf);
        CIniFile f("stab_long.ini", false);
        if (f.GetPrivateProfileInt("B", "after", -1) != 7) FAIL();
        remove("stab_long.ini");
    }
    // KRN-22: a crypted CIniFile given a plain file refuses it, closes it and keeps no name (SaveFile refuses)
    {
        WriteRaw("stab_plain.ini", "[A]\nk=1\n", 8);
        CIniFile c(0, true);
        if (c.CreateIniData("stab_plain.ini")) FAIL();
        if (c.SaveFile(true)) FAIL();                           // no name: nothing written
        FILE *f = fopen("stab_plain.ini", "rb");
        char got[16] = {0};
        if (f) { fread(got, 1, 15, f); fclose(f); }
        if (strcmp(got, "[A]\nk=1\n")) FAIL();                   // the user's file is untouched
        if (remove("stab_plain.ini") != 0) FAIL();              // and not held open
    }
    // GW-SaveFileAs: a save replaces the file and leaves no temporary
    {
        WriteRaw("stab_save.ini", "[A]\nk=1\n", 8);
        CIniFile s("stab_save.ini", false);
        s.SetPrivateProfileInt("A", "k", 2, 0);
        if (!s.SaveFile(false)) FAIL();
        if (Exists("stab_save.ini.tmp") || Exists("stab_save.ini.sh3tmp")) FAIL();   // A2-EXE-06: the temporary is <file>.sh3tmp now
        CIniFile r("stab_save.ini", false);
        if (r.GetPrivateProfileInt("A", "k", -1) != 2) FAIL();
        remove("stab_save.ini");
    }
    // GW-SetPrivateProfileString: an entry longer than the line buffer is refused (it overflowed the stack)
    {
        CIniFile s(0, false);
        char *v = (char *)malloc(0x3000 + 1);
        memset(v, 'y', 0x3000);
        v[0x3000] = 0;
        if (s.SetPrivateProfileString("A", "k", v, 0)) FAIL();
        if (!s.SetPrivateProfileString("A", "k", "short", 0)) FAIL();
        if (!s.SetPrivateProfileString("A", "k", v, 0)) FAIL();     // kind3a: an existing key is not printed into the buffer: any length, as 1.4b
        if (s.SetPrivateProfileString("B", "k", v, 0)) FAIL();      // a new key in a new section still is (the section is created first, as 1.4b)
        free(v);
    }
    return fails;
}
