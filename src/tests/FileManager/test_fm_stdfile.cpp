// Unit test for CStdFile (FileManager/StdFile.cpp, FileManager.dll 0x10007070-0x1000793f, FM-B).
// The fmutil.cpp functions CStdFile calls (FileRead, FileWriteEx, FileMemAlloc/Free,
// Reset/FreeFileBlocks, PathCopy) are replaced by in-memory fakes defined here, so only
// StdFile.obj is linked.
#define FILEMANAGER_EXPORTS
#define FM_USE_STDFILE
#include "../../silenthunter_root/silenthunter3/src/FileManager/FileManager.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define FAIL() (fails++, printf("  %s(%d): check failed\n", __FILE__, __LINE__))

// ---- fakes of the fmutil.cpp functions ------------------------------------------------
static const char *s_fileData = 0;      // what FileRead returns
static char s_written[0x20000];         // what FileWriteEx received
static int s_writtenLen = -1;
static char s_writtenName[0x100];

int FileRead(char const *file, int offset, int size, char **data)
{
    if (!s_fileData)
        return -1;
    int len = (int)strlen(s_fileData) - offset;
    if (size && size < len)
        len = size;
    if (!*data)
        *data = (char *)malloc(len ? len : 1);
    memcpy(*data, s_fileData + offset, len);
    return len;
}

int FileWriteEx(char const *file, int count, SFileBlock const *const blocks)
{
    s_writtenLen = 0;
    strcpy(s_writtenName, file);
    for (int i = 0; i < count; i++) {
        memcpy(s_written + s_writtenLen, blocks[i].data, blocks[i].size);
        s_writtenLen += blocks[i].size;
    }
    return s_writtenLen;
}

char *FileMemAlloc(int size) { return (char *)malloc(size); }
void FileMemFree(char *p) { free(p); }
void ResetFileBlocks(SFileBlock *const blocks, int count)
{
    for (int i = 0; i < count; i++) {
        blocks[i].data = 0;
        blocks[i].size = 0;
    }
}
void FreeFileBlocks(SFileBlock *const blocks, int count)
{
    for (int i = 0; i < count; i++) {
        free(blocks[i].data);
        blocks[i].data = 0;
        blocks[i].size = 0;
    }
}
void PathCopy(char *dst, char const *src) { strcpy(dst, src); }

// Engine imports (EngFree in CStdFile's deleting destructor) are only referenced:
// the runner binds unresolved __imp_ symbols to fake_unused.
extern "C" void *fake_unused = 0;

int test_fm_stdfile()
{
    int fails = 0;
    char line[0x200];

    // ---- read mode ----
    s_fileData = "[Sect]\r\nkey=value\n\nlast";
    CStdFile f;
    if (f.IsOpen() || !f.Eof() || f.GetChar() != -1) FAIL();
    if (f.Open("a.cfg", 1, 0, 5)) FAIL();            // size without a buffer: rejected
    if (!f.Open("a.cfg", 1, 0, 0)) FAIL();
    if (!f.IsOpen() || f.GetSize() != 23 || f.Tell() != 0 || f.Eof()) FAIL();
    if (strcmp(f.m_szName, "a.cfg")) FAIL();
    if (f.ReadTextLine(line) != 0 || strcmp(line, "[Sect]")) FAIL();       // '\r' dropped
    if (f.ReadTextLine(line) != 0 || strcmp(line, "key=value")) FAIL();
    if (f.ReadTextLine(line) != 0 || strcmp(line, "")) FAIL();
    if (f.ReadTextLine(line) != 0 || strcmp(line, "last")) FAIL();         // ends at EOF
    if (!f.Eof() || f.ReadTextLine(line) != -1 || f.GetChar() != -1) FAIL();
    if (f.Seek(-4, SEEK_END) != 0 || f.Tell() != 19) FAIL();
    if (f.GetChar() != 'l' || f.UngetChar('L') != 'L' || f.GetChar() != 'L') FAIL();
    if (f.Seek(0, SEEK_END) != -1 || f.Seek(-1, SEEK_SET) != -1) FAIL();  // outside [0, size)
    if (f.Seek(1, SEEK_SET) != 0 || f.Seek(2, SEEK_CUR) != 0 || f.Tell() != 3) FAIL();
    char buf[64];
    if (f.Read(buf, 100) != 20 || memcmp(buf, "ct]\r\n", 5) || !f.Eof()) FAIL();   // clipped
    if (f.Write("x", 1) != -1) FAIL();                 // not opened for writing
    if (!f.Close() || f.IsOpen() || f.m_szName[0] || f.m_nBlocks) FAIL();
    if (s_writtenLen != -1) FAIL();                    // read mode writes nothing
    if (f.Close()) FAIL();                             // closing a closed file fails

    // ---- write mode, growing blocks of 0x7d00 bytes ----
    if (!f.Open("out.cfg", 2, 0, 0) || f.m_nBlocks != 1) FAIL();
    if (f.WriteText("hello ") != 0 || f.WriteTextF("%d-%s", 42, "x") != 0) FAIL();
    static char big[0x9000];
    for (int i = 0; i < (int)sizeof(big); i++)
        big[i] = (char)('a' + i % 26);
    if (f.Write(big, sizeof(big)) != (int)sizeof(big) || f.m_nBlocks != 2) FAIL();
    if (f.Write(big, 0) != 0 || f.Write(big, -1) != -1) FAIL();
    if (f.Tell() != 0 || f.GetChar() != -1) FAIL();    // Tell/GetChar are read-mode only
    if (!f.Close()) FAIL();
    if (s_writtenLen != 10 + (int)sizeof(big) || strcmp(s_writtenName, "out.cfg")) FAIL();
    if (memcmp(s_written, "hello 42-x", 10) || memcmp(s_written + 10, big, sizeof(big))) FAIL();

    // ---- write mode into a caller buffer (clipped, never grown, not freed) ----
    char ext[8];
    if (f.Open("ext", 2, ext, 0) || f.Open("ext", 2, 0, 8)) FAIL();   // buffer/size mismatch
    if (!f.Open("ext", 2, ext, sizeof(ext)) || !f.m_bExtBuffer) FAIL();
    if (f.Write("0123456789", 10) != 8 || memcmp(ext, "01234567", 8)) FAIL();
    if (f.Write("z", 1) != 0) FAIL();
    if (!f.Close() || s_writtenLen != 8 || f.m_bExtBuffer) FAIL();   // block size = position
    return fails;
}
