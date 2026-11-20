// Unit test for the fmutil.cpp helpers (FileManager.dll 0x10003410-0x1000389f, FM-A):
// string/path helpers, file blocks, file memory and the little-endian accessors.
#define FILEMANAGER_EXPORTS
#define FM_USE_STRUCTS
#include "../../silenthunter_root/silenthunter3/src/FileManager/FileManager.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define FAIL() (fails++, printf("  %s(%d): check failed\n", __FILE__, __LINE__))
#define CHECKS(a, b) do { if (strcmp((a), (b))) { FAIL(); printf("    got \"%s\", want \"%s\"\n", (a), (b)); } } while (0)

extern "C" void *fake_unused = 0;
static int s_allocs, s_frees, s_line;
static char const *s_file;
static void *FakeAlloc(unsigned int n, char const *file, int line)
{
    s_allocs++;
    s_file = file;
    s_line = line;
    return malloc(n);
}
static void FakeFree(void *p) { s_frees++; free(p); }
extern "C" void *fake_EngAlloc = (void *)&FakeAlloc;
extern "C" void *fake_EngFree = (void *)&FakeFree;

int test_fm_fmutil()
{
    int fails = 0;
    char buf[0x200], dir[0x100], name[0x100];

    // StrCopyN copies n-1 chars and terminates
    memset(buf, 'x', sizeof(buf));
    if (StrCopyN(buf, "abcdef", 4) != buf) FAIL();
    CHECKS(buf, "abc");
    StrCopyN(buf, "abcdef", 1);
    CHECKS(buf, "");
    buf[0] = 'z';
    StrCopyN(buf, "abcdef", 0);       // n - 1 < 0: untouched
    if (buf[0] != 'z') FAIL();

    // PathCopy/PathCat: 0xff-char paths
    PathCopy(buf, "data/cfg");
    PathCat(buf, "/main.cfg");
    CHECKS(buf, "data/cfg/main.cfg");
    {
        char longp[0x200];
        memset(longp, 'a', 0x1ff);
        longp[0x1ff] = 0;
        PathCopy(buf, longp);
        if (strlen(buf) != 0xff) FAIL();
    }

    // MakePath joins with one '/', dropping a trailing separator of the directory
    if (!MakePath(buf, "data\\", "x.txt")) FAIL();
    CHECKS(buf, "data/x.txt");
    MakePath(buf, "data", "x.txt");
    CHECKS(buf, "data/x.txt");
    MakePath(buf, "", "x.txt");
    CHECKS(buf, "x.txt");
    MakePath(buf, "data/", "");
    CHECKS(buf, "data");
    {
        char longp[0x120];
        memset(longp, 'a', 0x11f);
        longp[0x11f] = 0;
        if (MakePath(buf, longp, "x")) FAIL();      // > 0xfe chars
    }

    // IsPathEqual: case-insensitive, '/' == '\', trailing separator ignored
    if (!IsPathEqual("Data/Cfg", "data\\cfg\\")) FAIL();
    if (IsPathEqual("data/cfg", "data/cfx")) FAIL();
    if (IsPathEqual("data", "data/cfg")) FAIL();
    if (!IsPathEqual("", "/")) FAIL();

    // FindPathSepReverse
    if (FindPathSepReverse("a/b\\c", 0x100) != 3) FAIL();
    if (FindPathSepReverse("a/b\\c", 2) != 1) FAIL();
    if (FindPathSepReverse("abc", 0x100) != -1) FAIL();
    if (FindPathSepReverse("", 0x100) != -1) FAIL();
    if (FindPathSepReverse("a/b", -1) != -1) FAIL();

    // ConvertToLocalPath / CopyToLocalPath
    strcpy(buf, "a\\b/c\\d");
    ConvertToLocalPath(buf);
    CHECKS(buf, "a/b/c/d");
    CopyToLocalPath(buf, "x\\y");
    CHECKS(buf, "x/y");

    if (!PathCmpWildcard("*.txt", "anything")) FAIL();

    // SplitFilePath
    if (!SplitFilePath("data/cfg/main.cfg", dir, name)) FAIL();
    CHECKS(dir, "data/cfg");
    CHECKS(name, "main.cfg");
    SplitFilePath("main.cfg", dir, name);
    CHECKS(dir, "");
    CHECKS(name, "main.cfg");
    if (SplitFilePath(0, dir, name)) FAIL();

    // little endian accessors
    {
        char b[4];
        SetU16LE(b, 0x1234);
        if ((unsigned char)b[0] != 0x34 || (unsigned char)b[1] != 0x12) FAIL();
        if (GetU16LE(b) != 0x1234) FAIL();
        SetU32LE(b, 0x89abcdefUL);
        if ((unsigned char)b[0] != 0xef || (unsigned char)b[3] != 0x89) FAIL();
        if (GetU32LE(b) != 0x89abcdefUL) FAIL();
    }

    // file memory and blocks
    {
        char *p = FileMemAlloc(16);
        if (!p || s_allocs != 1 || s_line != 207 || strcmp(s_file, ".\\fmutil.cpp")) FAIL();
        FileMemFree(p);
        FileMemFree(0);
        if (s_frees != 1) FAIL();
        SFileBlock bl[3];
        bl[0].data = 0; bl[0].size = 5;
        bl[1].data = FileMemAlloc(8); bl[1].size = 8;
        bl[2].data = (char *)1; bl[2].size = 1;
        ResetFileBlocks(bl, 1);
        if (bl[0].data || bl[0].size) FAIL();
        if (!bl[1].data) FAIL();
        FreeFileBlocks(bl, 2);
        if (bl[1].data || bl[1].size || s_frees != 2) FAIL();
        if (bl[2].size != 1) FAIL();
        ResetFileBlocks(0, 5);
        FreeFileBlocks(0, 5);
    }
    return fails;
}
