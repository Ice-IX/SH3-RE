// Unit test for CArchiveProto (FileManager/Archive.cpp, FileManager.dll 0x10006500-0x10006b1f,
// FM-B).  CLocalProto::FileRead and the fmutil.cpp helpers are in-memory fakes defined here,
// so only Archive.obj is linked.  The archive "pak" is built in memory: a 0x7d00-byte index
// (header with the file count at +0xc, 0x28-byte entries {id, size, name[0x20]}) followed by
// the data, every file 4-byte aligned.
#define FILEMANAGER_EXPORTS
#define FM_USE_STRUCTS
#define FM_USE_ARCHIVE
#define FM_USE_LOCALPROTO
#include "../../silenthunter_root/silenthunter3/src/FileManager/FileManager.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define FAIL() (fails++, printf("  %s(%d): check failed\n", __FILE__, __LINE__))

extern "C" void *fake_unused = 0;

static char s_pak[0x7d00 + 0x40];
static int s_pakSize;
static int s_reads;

static void Put32(char *p, unsigned long v) { memcpy(p, &v, 4); }

// ---- fakes ----------------------------------------------------------------------------
int CLocalProto::FileRead(char const *root, char const *file, int offset, int size, char **data)
{
    s_reads++;
    if (strcmp(root, "") || strcmp(file, "pak") || offset >= s_pakSize)
        return -1;
    if (!size || offset + size > s_pakSize)
        size = s_pakSize - offset;
    if (!*data)
        *data = (char *)malloc(size);
    memcpy(*data, s_pak + offset, size);
    return size;
}
char *StrCopyN(char *dst, char const *src, int n)
{
    strncpy(dst, src, n - 1);
    dst[n - 1] = 0;
    return dst;
}
unsigned long GetU32LE(char const *p) { unsigned long v; memcpy(&v, p, 4); return v; }
char *FileMemAlloc(int size) { return (char *)malloc(size); }
void FileMemFree(char *p) { free(p); }
bool PathCmpWildcard(char const *mask, char const *name)     // "*" or "*.ext" or exact
{
    if (!strcmp(mask, "*"))
        return true;
    if (mask[0] == '*') {
        size_t lm = strlen(mask + 1), ln = strlen(name);
        return ln >= lm && !stricmp(name + ln - lm, mask + 1);
    }
    return !stricmp(mask, name);
}

static void MakePak()
{
    static const char *names[] = { "a.txt", "b.dat", "c.txt" };
    static const char *data[] = { "alpha", "be", "charlie!" };
    memset(s_pak, 0, sizeof(s_pak));
    Put32(s_pak + 0xc, 3);
    int off = 0;
    for (int i = 0; i < 3; i++) {
        char *e = s_pak + 0x10 + i * 0x28;
        Put32(e, 100 + i);
        Put32(e + 4, (unsigned long)strlen(data[i]));
        strcpy(e + 8, names[i]);
        memcpy(s_pak + 0x7d00 + off, data[i], strlen(data[i]));
        off = (off + (int)strlen(data[i]) + 3) & ~3;
    }
    s_pakSize = 0x7d00 + off;
}

int test_fm_archive()
{
    int fails = 0;
    MakePak();
    char *p = 0;
    if (CArchiveProto::LoadIndex("pak", true) || CArchiveProto::FileExists("pak", "a.txt")) FAIL();  // not added
    if (!CArchiveProto::AddArchive("pak")) FAIL();
    if (CArchiveProto::FileExists("pak", "a.txt") || CArchiveProto::FileRead("pak", "a.txt", 0, 0, &p) != -1) FAIL();
    // LoadIndex/LoadData return true only when there was nothing to do (original behaviour).
    if (CArchiveProto::LoadIndex("pak", true) != false || !CArchiveProto::LoadIndex("PAK", true)) FAIL();
    if (!CArchiveProto::FileExists("pak", "B.DAT") || CArchiveProto::FileExists("pak", "d.txt")) FAIL();
    if (CArchiveProto::GetFileSize("pak", "c.txt") != 8 || CArchiveProto::GetFileSize("pak", "x") != 0) FAIL();
    if (CArchiveProto::RemoveFile("pak", "a.txt") || CArchiveProto::FileWriteEx("pak", "a.txt", 0, 0) != -1) FAIL();

    // reads before LoadData go to the file (offset 0x7d00 + file offset)
    int reads = s_reads;
    if (CArchiveProto::FileRead("pak", "c.txt", 2, 3, &p) != 3 || memcmp(p, "arl", 3) || s_reads != reads + 1) FAIL();
    free(p);
    p = 0;
    if (CArchiveProto::FileRead("pak", "c.txt", 8, 0, &p) != -1 || CArchiveProto::FileRead("pak", "c.txt", -1, 0, &p) != -1) FAIL();
    if ((size_t)CArchiveProto::GetFileData("pak", "c.txt") != 12) FAIL();   // no data loaded: pData(0) + offset

    // with the data in memory
    if (CArchiveProto::LoadData("pak", true) != false || !CArchiveProto::LoadData("pak", true)) FAIL();
    char *d = CArchiveProto::GetFileData("pak", "c.txt");
    if (!d || memcmp(d, "charlie!", 8)) FAIL();
    reads = s_reads;
    if (CArchiveProto::FileRead("pak", "b.dat", 1, 10, &p) != 1 || p[0] != 'e' || s_reads != reads) FAIL();
    free(p);
    p = 0;
    char buf[8];
    char *bp = buf;
    if (CArchiveProto::FileRead("pak", "a.txt", 0, 0, &bp) != 5 || memcmp(buf, "alpha", 5)) FAIL();

    // EnumItems: files only, limited by *count
    SFindItem items[4];
    int n = 4;
    if (!CArchiveProto::EnumItems("pak", "*.txt", items, &n, ENUMITEM_FILES) || n != 2) FAIL();
    if (strcmp(items[0].szName, "a.txt") || strcmp(items[1].szName, "c.txt")) FAIL();
    n = 1;
    if (!CArchiveProto::EnumItems("pak", "*", items, &n, ENUMITEM_FILES) || n != 1) FAIL();
    n = 4;
    if (!CArchiveProto::EnumItems("pak", "*", items, &n, ENUMITEM_FOLDERS) || n != 0) FAIL();
    n = -1;
    if (CArchiveProto::EnumItems("pak", "*", items, &n, ENUMITEM_FILES)) FAIL();

    if (CArchiveProto::LoadData("pak", false) || !CArchiveProto::LoadData("pak", false)) FAIL();
    if (CArchiveProto::LoadIndex("pak", false) || CArchiveProto::FileExists("pak", "a.txt")) FAIL();
    return fails;
}
