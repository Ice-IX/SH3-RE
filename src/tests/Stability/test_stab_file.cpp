// test_stab_file.cpp -- native tests of Stability/StabFile.h (the stage-2 file helpers): a file is replaced only
// when its new content is complete; a failed write leaves the old file as it was.  Built by run_tests.py with
// STAB_ENABLED, run in a scratch folder.
#include <direct.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../../silenthunter_root/silenthunter3/src/Stability/StabFile.h"

static int g_checks = 0, g_failed = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_failed++; printf("FAILED line %d: %s\n", __LINE__, #c); } } while (0)

// Stability.h's DLL-side StabOn asks the exe; this test is no exe export, so it answers 1 (on)
static void Write(const char *name, const char *text)
{
    FILE *f = fopen(name, "wb");
    fputs(text, f);
    fclose(f);
}

static bool Is(const char *name, const char *text)
{
    char buf[256] = {0};
    FILE *f = fopen(name, "rb");
    if (!f)
        return text == 0;
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    return text && strcmp(buf, text) == 0;
}

static bool Exists(const char *name)
{
    return GetFileAttributesA(name) != INVALID_FILE_ATTRIBUTES;
}

static void TestCloseAndReplace()
{
    Write("career.cfg", "old");
    // a complete write replaces the file
    FILE *f = fopen("career.cfg.tmp", "wb");
    fputs("new", f);
    CHECK(StabCloseAndReplace(f, "career.cfg.tmp", "career.cfg") == 1);
    CHECK(Is("career.cfg", "new"));
    CHECK(!Exists("career.cfg.tmp"));
    // a write error (the stream's error flag) keeps the old file and removes the temporary
    f = fopen("career.cfg.tmp", "wb");
    fputs("broken", f);
    f->_flag |= _IOERR;
    CHECK(StabCloseAndReplace(f, "career.cfg.tmp", "career.cfg") == 0);
    CHECK(Is("career.cfg", "new"));
    CHECK(!Exists("career.cfg.tmp"));
    // a new file (no old one) is created
    DeleteFileA("fresh.cfg");
    f = fopen("fresh.cfg.tmp", "wb");
    fputs("x", f);
    CHECK(StabCloseAndReplace(f, "fresh.cfg.tmp", "fresh.cfg") == 1);
    CHECK(Is("fresh.cfg", "x"));
}

static void TestReplaceFile()
{
    Write("a.sav", "old");
    Write("a.sav.tmp", "new");
    CHECK(StabReplaceFile("a.sav.tmp", "a.sav") == 1);
    CHECK(Is("a.sav", "new") && !Exists("a.sav.tmp") && !Exists("a.sav.bak"));
    // no temporary: the old file stays (restored from the .bak)
    CHECK(StabReplaceFile("a.sav.tmp", "a.sav") == 0);
    CHECK(Is("a.sav", "new") && !Exists("a.sav.bak"));
}

static void TestSaveSet()
{
    static const char *ext[4] = { "rsf", "psc", "isf", "sav" };
    char n[64];
    CreateDirectoryA("saves", 0);
    for (int i = 0; i < 4; i++) {
        sprintf(n, "saves/s1.%s", ext[i]);
        Write(n, "old");
        sprintf(n, "saves/s1.%s.tmp", ext[i]);
        Write(n, "new");
    }
    CHECK(StabCommitSaveSet("saves", "s1") == 1);
    for (int i = 0; i < 4; i++) {
        sprintf(n, "saves/s1.%s", ext[i]);
        CHECK(Is(n, "new"));
        sprintf(n, "saves/s1.%s.tmp", ext[i]);
        CHECK(!Exists(n));
    }
    // a failed save: the temporaries go, the set stays
    for (int i = 0; i < 4; i++) {
        sprintf(n, "saves/s1.%s.tmp", ext[i]);
        Write(n, "half");
    }
    StabDiscardSaveSet("saves", "s1");
    for (int i = 0; i < 4; i++) {
        sprintf(n, "saves/s1.%s", ext[i]);
        CHECK(Is(n, "new"));
        sprintf(n, "saves/s1.%s.tmp", ext[i]);
        CHECK(!Exists(n));
    }
}

static void TestCleanLeftovers()
{
    // an interrupted commit: x.sav moved to x.sav.bak, the new x.sav.tmp not yet in place
    _mkdir("left");
    _chdir("left");
    Write("x.sav.bak", "old");
    Write("x.sav.tmp", "half");
    // a finished replace whose .bak removal was cut off
    Write("y.isf", "new");
    Write("y.isf.bak", "old");
    // an uncommitted ini temporary next to its file, and one without
    Write("crew_config_y.cfg", "cur");
    Write("crew_config_y.cfg.tmp", "half");
    Write("crew_config_z.cfg.tmp", "half");
    // not a save leftover: no save extension (the game's own working files look like this)
    Write("save.tmp", "keep");
    Write("notes.txt.bak", "keep");
    StabCleanSaveLeftovers();
    CHECK(Is("x.sav", "old") && !Exists("x.sav.bak") && !Exists("x.sav.tmp"));
    CHECK(Is("y.isf", "new") && !Exists("y.isf.bak"));
    CHECK(Is("crew_config_y.cfg", "cur") && !Exists("crew_config_y.cfg.tmp"));
    CHECK(!Exists("crew_config_z.cfg.tmp") && !Exists("crew_config_z.cfg"));
    CHECK(Is("save.tmp", "keep") && Is("notes.txt.bak", "keep"));
    _chdir("..");
}

int main()
{
    CHECK(StabOn() == 1);
    TestCloseAndReplace();
    TestReplaceFile();
    TestSaveSet();
    TestCleanLeftovers();
    printf("test_stab_file: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
