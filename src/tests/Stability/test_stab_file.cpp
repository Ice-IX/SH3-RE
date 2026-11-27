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
    FILE *f = fopen("career.cfg" STAB_TMP_SUFFIX, "wb");
    fputs("new", f);
    CHECK(StabCloseAndReplace(f, "career.cfg" STAB_TMP_SUFFIX, "career.cfg") == 1);
    CHECK(Is("career.cfg", "new"));
    CHECK(!Exists("career.cfg" STAB_TMP_SUFFIX));
    // a write error (the stream's error flag, read with ferror: A2-MP-12) keeps the old file and removes the temporary
    f = fopen("career.cfg" STAB_TMP_SUFFIX, "wb");
    fputs("broken", f);
    f->_flag |= _IOERR;
    CHECK(StabCloseAndReplace(f, "career.cfg" STAB_TMP_SUFFIX, "career.cfg") == 0);
    CHECK(Is("career.cfg", "new"));
    CHECK(!Exists("career.cfg" STAB_TMP_SUFFIX));
    // a new file (no old one) is created
    DeleteFileA("fresh.cfg");
    f = fopen("fresh.cfg" STAB_TMP_SUFFIX, "wb");
    fputs("x", f);
    CHECK(StabCloseAndReplace(f, "fresh.cfg" STAB_TMP_SUFFIX, "fresh.cfg") == 1);
    CHECK(Is("fresh.cfg", "x"));
}

static void TestReplaceFile()
{
    Write("a.sav", "old");
    Write("a.sav" STAB_TMP_SUFFIX, "new");
    CHECK(StabReplaceFile("a.sav" STAB_TMP_SUFFIX, "a.sav") == 1);
    CHECK(Is("a.sav", "new") && !Exists("a.sav" STAB_TMP_SUFFIX) && !Exists("a.sav" STAB_BAK_SUFFIX));
    // no temporary: the old file stays (restored from the .sh3bak)
    CHECK(StabReplaceFile("a.sav" STAB_TMP_SUFFIX, "a.sav") == 0);
    CHECK(Is("a.sav", "new") && !Exists("a.sav" STAB_BAK_SUFFIX));
    // A2-MP-08: a read-only file is not replaced (the original's fopen "wb" refused it) and no .sh3bak is left
    Write("a.sav" STAB_TMP_SUFFIX, "newer");
    SetFileAttributesA("a.sav", FILE_ATTRIBUTE_READONLY);
    CHECK(StabReplaceFile("a.sav" STAB_TMP_SUFFIX, "a.sav") == 0);
    CHECK(Is("a.sav", "new") && !Exists("a.sav" STAB_BAK_SUFFIX));
    SetFileAttributesA("a.sav", FILE_ATTRIBUTE_NORMAL);
    DeleteFileA("a.sav" STAB_TMP_SUFFIX);
}

static const char *const kExt[4] = { "rsf", "psc", "isf", "sav" };
static void WriteSet(const char *dir, const char *name, const char *suffix, const char *text)
{
    char n[128];
    for (int i = 0; i < 4; i++) {
        sprintf(n, "%s/%s.%s%s", dir, name, kExt[i], suffix);
        Write(n, text);
    }
}
// every file of the set has the text (text 0: none of them exists)
static bool SetIs(const char *dir, const char *name, const char *suffix, const char *text)
{
    char n[128];
    for (int i = 0; i < 4; i++) {
        sprintf(n, "%s/%s.%s%s", dir, name, kExt[i], suffix);
        if (!Is(n, text))
            return false;
    }
    return true;
}

static void TestSaveSet()
{
    CreateDirectoryA("saves", 0);
    WriteSet("saves", "s1", "", "old");
    WriteSet("saves", "s1", STAB_TMP_SUFFIX, "new");
    CHECK(StabCommitSaveSet("saves", "s1") == 1);
    CHECK(SetIs("saves", "s1", "", "new") && SetIs("saves", "s1", STAB_TMP_SUFFIX, 0)
          && SetIs("saves", "s1", STAB_BAK_SUFFIX, 0));
    // a failed save: the temporaries go, the set stays
    WriteSet("saves", "s1", STAB_TMP_SUFFIX, "half");
    StabDiscardSaveSet("saves", "s1");
    CHECK(SetIs("saves", "s1", "", "new") && SetIs("saves", "s1", STAB_TMP_SUFFIX, 0));

    // A2-MP-01: a temporary missing: nothing is touched
    WriteSet("saves", "s1", STAB_TMP_SUFFIX, "newer");
    DeleteFileA("saves/s1.isf" STAB_TMP_SUFFIX);
    CHECK(StabCommitSaveSet("saves", "s1") == 0);
    CHECK(SetIs("saves", "s1", "", "new") && SetIs("saves", "s1", STAB_BAK_SUFFIX, 0));
    StabDiscardSaveSet("saves", "s1");

    // A2-MP-08: a read-only .isf: refused before anything is touched
    WriteSet("saves", "s1", STAB_TMP_SUFFIX, "newer");
    SetFileAttributesA("saves/s1.isf", FILE_ATTRIBUTE_READONLY);
    CHECK(StabCommitSaveSet("saves", "s1") == 0);
    CHECK(SetIs("saves", "s1", "", "new") && SetIs("saves", "s1", STAB_BAK_SUFFIX, 0));
    SetFileAttributesA("saves/s1.isf", FILE_ATTRIBUTE_NORMAL);
    StabDiscardSaveSet("saves", "s1");

    // A2-MP-01: the last old file (.sav) cannot be moved (another process holds it without delete sharing): the
    // three already moved come back, the temporaries stay for StabDiscardSaveSet
    WriteSet("saves", "s1", STAB_TMP_SUFFIX, "newer");
    HANDLE h = CreateFileA("saves/s1.sav", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    CHECK(h != INVALID_HANDLE_VALUE);
    CHECK(StabCommitSaveSet("saves", "s1") == 0);
    CloseHandle(h);
    CHECK(SetIs("saves", "s1", "", "new") && SetIs("saves", "s1", STAB_BAK_SUFFIX, 0)
          && SetIs("saves", "s1", STAB_TMP_SUFFIX, "newer"));
    StabDiscardSaveSet("saves", "s1");
    CHECK(SetIs("saves", "s1", STAB_TMP_SUFFIX, 0));

    // a new name (no old set) is committed as well
    WriteSet("saves", "s9", STAB_TMP_SUFFIX, "first");
    CHECK(StabCommitSaveSet("saves", "s9") == 1);
    CHECK(SetIs("saves", "s9", "", "first") && SetIs("saves", "s9", STAB_TMP_SUFFIX, 0));
}

static void TestCleanLeftovers()
{
    _mkdir("left");
    _chdir("left");
    // A2-MP-01: a commit cut in step 2 (all old files aside, .rsf and .psc already in): everything goes back
    Write("x.rsf" STAB_BAK_SUFFIX, "old"); Write("x.psc" STAB_BAK_SUFFIX, "old");
    Write("x.isf" STAB_BAK_SUFFIX, "old"); Write("x.sav" STAB_BAK_SUFFIX, "old");
    Write("x.rsf", "new"); Write("x.psc", "new");
    Write("x.isf" STAB_TMP_SUFFIX, "new"); Write("x.sav" STAB_TMP_SUFFIX, "new");
    // a commit cut in step 3 (every new file in, two .sh3bak left): the new set stays
    Write("y.rsf", "new"); Write("y.psc", "new"); Write("y.isf", "new"); Write("y.sav", "new");
    Write("y.isf" STAB_BAK_SUFFIX, "old"); Write("y.sav" STAB_BAK_SUFFIX, "old");
    // a commit cut in step 1 (.rsf aside, the rest untouched)
    Write("w.rsf" STAB_BAK_SUFFIX, "old"); Write("w.psc", "old"); Write("w.isf", "old"); Write("w.sav", "old");
    Write("w.rsf" STAB_TMP_SUFFIX, "new"); Write("w.psc" STAB_TMP_SUFFIX, "new");
    Write("w.isf" STAB_TMP_SUFFIX, "new"); Write("w.sav" STAB_TMP_SUFFIX, "new");
    // an uncommitted save (temporaries only)
    Write("v.sav", "cur"); Write("v.sav" STAB_TMP_SUFFIX, "half");
    // an unfinished ini temporary next to its file, and one without
    Write("crew_config_y.cfg", "cur");
    Write("crew_config_y.cfg" STAB_TMP_SUFFIX, "half");
    Write("crew_config_z.cfg" STAB_TMP_SUFFIX, "half");
    // A2-EXE-06: not ours: a player's backups and the game's own working files stay as they are
    Write("save.tmp", "keep");
    Write("notes.txt.bak", "keep");
    Write("MySave.sav.bak", "keep");
    Write("z.sav.tmp", "keep");
    Write("crew_config_q.cfg.tmp", "keep");
    StabCleanSaveLeftovers();
    CHECK(SetIs(".", "x", "", "old") && SetIs(".", "x", STAB_BAK_SUFFIX, 0) && SetIs(".", "x", STAB_TMP_SUFFIX, 0));
    CHECK(SetIs(".", "y", "", "new") && SetIs(".", "y", STAB_BAK_SUFFIX, 0));
    CHECK(SetIs(".", "w", "", "old") && SetIs(".", "w", STAB_BAK_SUFFIX, 0) && SetIs(".", "w", STAB_TMP_SUFFIX, 0));
    CHECK(Is("v.sav", "cur") && !Exists("v.sav" STAB_TMP_SUFFIX));
    CHECK(Is("crew_config_y.cfg", "cur") && !Exists("crew_config_y.cfg" STAB_TMP_SUFFIX));
    CHECK(!Exists("crew_config_z.cfg" STAB_TMP_SUFFIX) && !Exists("crew_config_z.cfg"));
    CHECK(Is("save.tmp", "keep") && Is("notes.txt.bak", "keep") && Is("MySave.sav.bak", "keep"));
    CHECK(Is("z.sav.tmp", "keep") && Is("crew_config_q.cfg.tmp", "keep") && !Exists("MySave.sav") && !Exists("z.sav"));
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
