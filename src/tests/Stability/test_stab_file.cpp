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
#if _MSC_VER >= 1900
    // UCRT's FILE is opaque: the temporary is written, then a write to a read-only stream of it sets the error flag
    Write("career.cfg" STAB_TMP_SUFFIX, "broken");
    f = fopen("career.cfg" STAB_TMP_SUFFIX, "rb");
    CHECK(fputs("broken", f) == EOF && ferror(f));
#else
    f = fopen("career.cfg" STAB_TMP_SUFFIX, "wb");
    fputs("broken", f);
    f->_flag |= _IOERR;
#endif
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

    // a new name (no old set) is committed as well (A3-FIX-01: the "no old file" markers of step 1 are gone)
    WriteSet("saves", "s9", STAB_TMP_SUFFIX, "first");
    CHECK(StabCommitSaveSet("saves", "s9") == 1);
    CHECK(SetIs("saves", "s9", "", "first") && SetIs("saves", "s9", STAB_TMP_SUFFIX, 0)
          && SetIs("saves", "s9", STAB_BAK_SUFFIX, 0));

    // A3-FIX-02: a stale .sh3bak (an unfinished commit) makes the commit refuse, and the pre-check removes nothing
    WriteSet("saves", "s9", STAB_TMP_SUFFIX, "second");
    Write("saves/s9.rsf" STAB_BAK_SUFFIX, "stale");
    SetFileAttributesA("saves/s9.sav", FILE_ATTRIBUTE_READONLY);
    CHECK(StabCommitSaveSet("saves", "s9") == 0);
    CHECK(Is("saves/s9.rsf" STAB_BAK_SUFFIX, "stale") && SetIs("saves", "s9", "", "first"));
    SetFileAttributesA("saves/s9.sav", FILE_ATTRIBUTE_NORMAL);
    CHECK(StabCommitSaveSet("saves", "s9") == 0);
    CHECK(Is("saves/s9.rsf" STAB_BAK_SUFFIX, "stale") && SetIs("saves", "s9", "", "first"));
    // (a file in place, its temporary and a .sh3bak: no commit leaves that; the file in place stays)
    CHECK(StabDiscardSaveSet("saves", "s9") == 1);
    CHECK(SetIs("saves", "s9", "", "first") && SetIs("saves", "s9", STAB_TMP_SUFFIX, 0)
          && SetIs("saves", "s9", STAB_BAK_SUFFIX, 0));
    // A3-FIX-02: while a .sh3bak cannot be put back the discard reports it and keeps the temporaries
    WriteSet("saves", "s9", STAB_TMP_SUFFIX, "second");
    DeleteFileA("saves/s9.rsf");
    Write("saves/s9.rsf" STAB_BAK_SUFFIX, "first");
    HANDLE hb = CreateFileA("saves/s9.rsf" STAB_BAK_SUFFIX, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                            OPEN_EXISTING, 0, 0);
    CHECK(hb != INVALID_HANDLE_VALUE);
    CHECK(StabDiscardSaveSet("saves", "s9") == 0);
    CHECK(SetIs("saves", "s9", STAB_TMP_SUFFIX, "second") && !Exists("saves/s9.rsf"));
    CloseHandle(hb);
    CHECK(StabDiscardSaveSet("saves", "s9") == 1);
    CHECK(SetIs("saves", "s9", "", "first") && SetIs("saves", "s9", STAB_TMP_SUFFIX, 0)
          && SetIs("saves", "s9", STAB_BAK_SUFFIX, 0));
}

// A3-FIX-01: the side files of a save (crew file, .msf, .map, the message lists) are part of the set
static const char *const kSide[9] = { "side/crew_config_t.cfg", "side/t.msf", "side/t.map", "side/t.hlm", "side/t.nav",
                                      "side/t.wea", "side/t.rad", "side/t.son", "side/t.wat" };
static void WriteSide(int i, const char *suffix, const char *text)
{
    char n[128];
    sprintf(n, "%s%s", kSide[i], suffix);
    Write(n, text);
}
static bool SideIs(int i, const char *suffix, const char *text)
{
    char n[128];
    sprintf(n, "%s%s", kSide[i], suffix);
    return Is(n, text);
}
// no temporary and no .sh3bak of the nine side files is left
static bool SideClean()
{
    for (int i = 0; i < 9; i++)
        if (!SideIs(i, STAB_TMP_SUFFIX, 0) || !SideIs(i, STAB_BAK_SUFFIX, 0))
            return false;
    return true;
}

static void TestSideFiles()
{
    int i;
    CreateDirectoryA("side", 0);
    CHECK(StabSaveSetUsesTmp("side", "t") == 1);
    char longName[300];
    memset(longName, 'x', 240);
    longName[240] = 0;
    CHECK(StabSaveSetUsesTmp("side", longName) == 0);       // too long for the temporary names: written in place

    // the old save: the four core files, crew file, .msf, .map and one message list
    WriteSet("side", "t", "", "old");
    for (i = 0; i < 4; i++)
        WriteSide(i, "", "old");
    // a new save: core, crew file, .map, a new .hlm and a .nav the old save did not have; no .msf, no other list
    WriteSet("side", "t", STAB_TMP_SUFFIX, "new");
    WriteSide(0, STAB_TMP_SUFFIX, "new"); WriteSide(2, STAB_TMP_SUFFIX, "new");
    WriteSide(3, STAB_TMP_SUFFIX, "new"); WriteSide(4, STAB_TMP_SUFFIX, "new");
    // refused (a read-only .sav, A2-MP-08): every old file stays, the side files too, and nothing new appears
    SetFileAttributesA("side/t.sav", FILE_ATTRIBUTE_READONLY);
    CHECK(StabCommitSaveSet("side", "t") == 0);
    SetFileAttributesA("side/t.sav", FILE_ATTRIBUTE_NORMAL);
    CHECK(SetIs("side", "t", "", "old") && SideIs(0, "", "old") && SideIs(1, "", "old") && SideIs(2, "", "old")
          && SideIs(3, "", "old") && SideIs(4, "", 0));
    // rolled back (the .sav cannot be moved): the same, also for the file that had no old version (its marker goes)
    HANDLE h = CreateFileA("side/t.sav", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    CHECK(h != INVALID_HANDLE_VALUE);
    CHECK(StabCommitSaveSet("side", "t") == 0);
    CloseHandle(h);
    CHECK(SetIs("side", "t", "", "old") && SideIs(0, "", "old") && SideIs(1, "", "old") && SideIs(2, "", "old")
          && SideIs(3, "", "old") && SideIs(4, "", 0));
    CHECK(SetIs("side", "t", STAB_BAK_SUFFIX, 0) && SideIs(0, STAB_TMP_SUFFIX, "new") && SideIs(4, STAB_TMP_SUFFIX, "new")
          && SideIs(0, STAB_BAK_SUFFIX, 0) && SideIs(4, STAB_BAK_SUFFIX, 0));
    // a read-only side file refuses the save as well
    SetFileAttributesA(kSide[0], FILE_ATTRIBUTE_READONLY);
    CHECK(StabCommitSaveSet("side", "t") == 0);
    SetFileAttributesA(kSide[0], FILE_ATTRIBUTE_NORMAL);
    CHECK(SetIs("side", "t", "", "old") && SideIs(0, "", "old") && SideIs(2, "", "old"));
    // the commit: the files with a temporary are replaced, the others (.msf) stay as they were
    CHECK(StabCommitSaveSet("side", "t") == 1);
    CHECK(SetIs("side", "t", "", "new") && SideIs(0, "", "new") && SideIs(1, "", "old") && SideIs(2, "", "new")
          && SideIs(3, "", "new") && SideIs(4, "", "new") && SideIs(5, "", 0));
    CHECK(SetIs("side", "t", STAB_TMP_SUFFIX, 0) && SetIs("side", "t", STAB_BAK_SUFFIX, 0) && SideClean());

    // an empty .map temporary: the save has no map file, the old one goes with the commit...
    WriteSet("side", "t", STAB_TMP_SUFFIX, "newer");
    WriteSide(2, STAB_TMP_SUFFIX, "");
    SetFileAttributesA("side/t.isf", FILE_ATTRIBUTE_READONLY);
    CHECK(StabCommitSaveSet("side", "t") == 0);             // ...and stays when the save is refused
    SetFileAttributesA("side/t.isf", FILE_ATTRIBUTE_NORMAL);
    CHECK(SideIs(2, "", "new"));
    CHECK(StabCommitSaveSet("side", "t") == 1);
    CHECK(SetIs("side", "t", "", "newer") && !Exists(kSide[2]) && SideIs(0, "", "new") && SideClean());

    // a failed save: the discard removes the temporaries of the side files too
    WriteSide(0, STAB_TMP_SUFFIX, "half"); WriteSide(1, STAB_TMP_SUFFIX, "half"); WriteSide(8, STAB_TMP_SUFFIX, "half");
    CHECK(StabDiscardSaveSet("side", "t") == 1);
    CHECK(SideClean() && SideIs(0, "", "new") && SideIs(1, "", "old") && SideIs(8, "", 0));

    // StabFinishSideFiles (a save written by a Multiplayer.act without the set commit): the waiting ones go in
    WriteSide(0, STAB_TMP_SUFFIX, "late"); WriteSide(2, STAB_TMP_SUFFIX, "late"); WriteSide(5, STAB_TMP_SUFFIX, "late");
    StabFinishSideFiles("side", "t");
    CHECK(SideClean() && SideIs(0, "", "late") && SideIs(2, "", "late") && SideIs(5, "", "late") && SideIs(1, "", "old"));
    WriteSide(2, STAB_TMP_SUFFIX, "");
    StabFinishSideFiles("side", "t");
    CHECK(SideClean() && !Exists(kSide[2]));

    // StabCopyFile (the temporary of the crew file starts as a copy of the old file)
    Write("side/src.cfg", "[CREW_MEMBER_0]\r\nName=x\r\n");
    CHECK(StabCopyFile("side/src.cfg", "side/dst.cfg") == 1 && Is("side/dst.cfg", "[CREW_MEMBER_0]\r\nName=x\r\n"));
    CHECK(StabCopyFile("side/none.cfg", "side/dst2.cfg") == 0 && !Exists("side/dst2.cfg"));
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
    // an unfinished crew file temporary next to its file, and one without (A3-FIX-01: a save that never reached
    // its commit, or an ini temporary: removed either way)
    Write("crew_config_u.cfg", "cur");
    Write("crew_config_u.cfg" STAB_TMP_SUFFIX, "half");
    Write("crew_config_z.cfg" STAB_TMP_SUFFIX, "half");
    Write("other.cfg", "cur");
    Write("other.cfg" STAB_TMP_SUFFIX, "half");
    // A3-FIX-01: a commit with side files cut in step 2 (crew file and .map already in, the .hlm, which had no old
    // version, too; the core still waiting): everything goes back, the new .hlm goes
    Write("r.rsf" STAB_BAK_SUFFIX, "old"); Write("r.psc" STAB_BAK_SUFFIX, "old");
    Write("r.isf" STAB_BAK_SUFFIX, "old"); Write("r.sav" STAB_BAK_SUFFIX, "old");
    Write("r.rsf" STAB_TMP_SUFFIX, "new"); Write("r.psc" STAB_TMP_SUFFIX, "new");
    Write("r.isf" STAB_TMP_SUFFIX, "new"); Write("r.sav" STAB_TMP_SUFFIX, "new");
    Write("crew_config_r.cfg" STAB_BAK_SUFFIX, "old"); Write("crew_config_r.cfg", "new");
    Write("r.map" STAB_BAK_SUFFIX, "old"); Write("r.map", "new");
    Write("r.hlm" STAB_BAK_SUFFIX, STAB_NOFILE_MARK); Write("r.hlm", "new");
    Write("r.nav", "old");                      // (not part of that commit: untouched)
    // the same cut in step 3 (everything in, some .sh3bak left): the new set stays
    Write("q.rsf", "new"); Write("q.psc", "new"); Write("q.isf", "new"); Write("q.sav", "new");
    Write("crew_config_q.cfg", "new"); Write("q.map", "new"); Write("q.hlm", "new");
    Write("q.map" STAB_BAK_SUFFIX, "old"); Write("q.hlm" STAB_BAK_SUFFIX, STAB_NOFILE_MARK);
    Write("q.sav" STAB_BAK_SUFFIX, "old");
    // a new name cut in step 2 (no old file at all: markers only): nothing of it stays
    Write("n.rsf" STAB_BAK_SUFFIX, STAB_NOFILE_MARK); Write("n.psc" STAB_BAK_SUFFIX, STAB_NOFILE_MARK);
    Write("n.isf" STAB_BAK_SUFFIX, STAB_NOFILE_MARK); Write("n.sav" STAB_BAK_SUFFIX, STAB_NOFILE_MARK);
    Write("crew_config_n.cfg" STAB_BAK_SUFFIX, STAB_NOFILE_MARK); Write("crew_config_n.cfg", "new");
    Write("n.rsf", "new"); Write("n.psc" STAB_TMP_SUFFIX, "new");
    Write("n.isf" STAB_TMP_SUFFIX, "new"); Write("n.sav" STAB_TMP_SUFFIX, "new");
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
    CHECK(Is("crew_config_u.cfg", "cur") && !Exists("crew_config_u.cfg" STAB_TMP_SUFFIX));
    CHECK(!Exists("crew_config_z.cfg" STAB_TMP_SUFFIX) && !Exists("crew_config_z.cfg"));
    CHECK(Is("other.cfg", "cur") && !Exists("other.cfg" STAB_TMP_SUFFIX));
    CHECK(SetIs(".", "r", "", "old") && SetIs(".", "r", STAB_BAK_SUFFIX, 0) && SetIs(".", "r", STAB_TMP_SUFFIX, 0));
    CHECK(Is("crew_config_r.cfg", "old") && Is("r.map", "old") && !Exists("r.hlm") && Is("r.nav", "old"));
    CHECK(!Exists("crew_config_r.cfg" STAB_BAK_SUFFIX) && !Exists("crew_config_r.cfg" STAB_TMP_SUFFIX)
          && !Exists("r.map" STAB_BAK_SUFFIX) && !Exists("r.map" STAB_TMP_SUFFIX)
          && !Exists("r.hlm" STAB_BAK_SUFFIX) && !Exists("r.hlm" STAB_TMP_SUFFIX));
    CHECK(SetIs(".", "q", "", "new") && SetIs(".", "q", STAB_BAK_SUFFIX, 0) && Is("crew_config_q.cfg", "new")
          && Is("q.map", "new") && Is("q.hlm", "new") && !Exists("q.map" STAB_BAK_SUFFIX)
          && !Exists("q.hlm" STAB_BAK_SUFFIX));
    CHECK(SetIs(".", "n", "", 0) && SetIs(".", "n", STAB_BAK_SUFFIX, 0) && SetIs(".", "n", STAB_TMP_SUFFIX, 0)
          && !Exists("crew_config_n.cfg") && !Exists("crew_config_n.cfg" STAB_BAK_SUFFIX)
          && !Exists("crew_config_n.cfg" STAB_TMP_SUFFIX));
    CHECK(Is("save.tmp", "keep") && Is("notes.txt.bak", "keep") && Is("MySave.sav.bak", "keep"));
    CHECK(Is("z.sav.tmp", "keep") && Is("crew_config_q.cfg.tmp", "keep") && !Exists("MySave.sav") && !Exists("z.sav"));
    _chdir("..");
}

// The no-old-file marker (A3-FIX-01): written -> recognised, for every set member; a marker cut short by a crash
// still counts, an empty .sh3bak counts except the .rsf's; teeth: a real old file (any other content, or the
// marker followed by more bytes) is not a marker.
static void TestNoFileMark()
{
    CHECK(StabWriteNoFileMark("mark.sh3bak") == 1);
    CHECK(Is("mark.sh3bak", STAB_NOFILE_MARK));
    CHECK(StabIsNoFileMark("mark.sh3bak", 0) == 1 && StabIsNoFileMark("mark.sh3bak", STAB_SET_RSF) == 1);
    Write("mark.sh3bak", "SH3NO");
    CHECK(StabIsNoFileMark("mark.sh3bak", 0) == 1);
    Write("mark.sh3bak", "");
    CHECK(StabIsNoFileMark("mark.sh3bak", 0) == 1 && StabIsNoFileMark("mark.sh3bak", STAB_SET_RSF) == 0);
    Write("mark.sh3bak", "SH3NOFILE+");
    CHECK(StabIsNoFileMark("mark.sh3bak", 0) == 0);
    Write("mark.sh3bak", "[Career]");
    CHECK(StabIsNoFileMark("mark.sh3bak", 0) == 0);
    remove("mark.sh3bak");
    CHECK(StabIsNoFileMark("mark.sh3bak", 0) == 0);
    CHECK(StabWriteNoFileMark("no_such_dir\\mark.sh3bak") == 0);
}

int main()
{
    CHECK(StabOn() == 1);
    TestCloseAndReplace();
    TestReplaceFile();
    TestSaveSet();
    TestSideFiles();
    TestCleanLeftovers();
    TestNoFileMark();
    printf("test_stab_file: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
