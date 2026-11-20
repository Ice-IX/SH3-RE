// fmutil.cpp - FileManager utilities: string/path helpers, file blocks, file memory,
// little-endian accessors (FileManager.dll 0x10003410-0x1000389f).
//
// Original file name (__FILE__ ".\fmutil.cpp" in FileMemAlloc, whose EngAlloc call is on
// line 207: keep it there).  '/' is the "local" separator: ConvertToLocalPath turns every
// '\' into '/'.
#define FM_USE_STRUCTS
#include "FileManager.h"
#include <string.h>
#include <ctype.h>
#include "../Kernel/Kernel.h"

// strncpy that always terminates: n is the destination size (at most n-1 characters).
// FUNCTION: FILEMANAGER 0x10003410
char *StrCopyN(char *dst, char const *src, int n)
{
    n--;
    if (n < 0)
        return dst;
    if (n > 0)
        strncpy(dst, src, n);
    dst[n] = 0;
    return dst;
}

// Path buffers are 0x100 bytes: PathCopy/PathCat truncate to 255 characters.
// FUNCTION: FILEMANAGER 0x10003440
void PathCopy(char *dst, char const *src)
{
    strncpy(dst, src, 0xff);
    dst[0xff] = 0;
}

// FUNCTION: FILEMANAGER 0x10003470
void PathCat(char *dst, char const *src)
{
    strncat(dst, src, 0xff - strlen(dst));
    dst[0xff] = 0;
}

// out = dir + '/' + name, with at most one separator between them; false when the
// result would not fit in 0xfe characters.
// FUNCTION: FILEMANAGER 0x100034b0
bool MakePath(char *out, char const *dir, char const *name)
{
    int i = 0;
    for (; *dir; dir++) {
        if (i >= 0xfe)
            return false;
        out[i++] = *dir;
    }
    if (i > 0) {
        if (IsPathSep(out[i - 1]))
            i--;
        if (i > 0 && *name) {
            if (i >= 0xfe)
                return false;
            out[i++] = '/';
        }
    }
    for (; *name; name++) {
        if (i >= 0xfe)
            return false;
        out[i++] = *name;
    }
    out[i] = 0;
    return true;
}

// Case-insensitive path compare; '/' equals '\', a trailing separator is ignored.
// FUNCTION: FILEMANAGER 0x10003530
bool IsPathEqual(char const *a, char const *b)
{
    int la = strlen(a);
    int lb = strlen(b);
    if (la > 0 && IsPathSep(a[la - 1]))
        la--;
    if (lb > 0 && IsPathSep(b[lb - 1]))
        lb--;
    if (la != lb)
        return false;
    for (int i = 0; i < la; i++) {
        if (IsPathSep(a[i]) && IsPathSep(b[i]))
            continue;
        if (toupper(a[i]) != toupper(b[i]))
            return false;
    }
    return true;
}

// Index of the last separator at or before `from` (clamped to the length), or -1.
// FUNCTION: FILEMANAGER 0x10003600
int FindPathSepReverse(char const *path, int from)
{
    int len = strlen(path);
    if (len < 1 || from < 0)
        return -1;
    if (from >= len)
        from = len;
    for (; from >= 0; from--)
        if (IsPathSep(path[from]))
            return from;
    return -1;
}

// FUNCTION: FILEMANAGER 0x10003650
void ConvertToLocalPath(char *path)
{
    int len = strlen(path);
    for (int i = 0; i < len; i++)
        if (IsPathSep(path[i]))
            path[i] = '/';
}

// FUNCTION: FILEMANAGER 0x10003690
void CopyToLocalPath(char *dst, char const *src)
{
    strncpy(dst, src, 0xff);
    dst[0xff] = 0;
    ConvertToLocalPath(dst);
}

// Wildcard match placeholder: the shipped DLL accepts every name.
// FUNCTION: FILEMANAGER 0x100036c0
bool PathCmpWildcard(char const *, char const *)
{
    return true;
}

// dir = everything up to the last separator (exclusive), name = the rest.
// FUNCTION: FILEMANAGER 0x100036d0
bool SplitFilePath(char const *path, char *dir, char *name)
{
    if (!path || !dir || !name)
        return false;
    int i = FindPathSepReverse(path, 0x100);
    if (i >= 0) {
        StrCopyN(dir, path, i + 1);
        PathCopy(name, path + i + 1);
    } else {
        PathCopy(dir, "");
        PathCopy(name, path);
    }
    return true;
}

// FUNCTION: FILEMANAGER 0x10003750
void ResetFileBlocks(SFileBlock *const blocks, int count)
{
    if (!blocks)
        return;
    for (int i = 0; i < count; i++) {
        blocks[i].data = 0;
        blocks[i].size = 0;
    }
}














































// (blank lines: keep FileMemAlloc's EngAlloc call on line 207)
// FUNCTION: FILEMANAGER 0x10003790
char *FileMemAlloc(int size)
{
    return (char *)EngAlloc(size, __FILE__, __LINE__);
}

// FUNCTION: FILEMANAGER 0x100037b0
unsigned short GetU16LE(char const *p)
{
    return ((unsigned char)p[1] << 8) + (unsigned char)p[0];
}

// FUNCTION: FILEMANAGER 0x100037d0
unsigned long GetU32LE(char const *p)
{
    return ((((((unsigned char)p[3] << 8) + (unsigned char)p[2]) << 8) + (unsigned char)p[1]) << 8) +
           (unsigned char)p[0];
}

// FUNCTION: FILEMANAGER 0x10003800
void SetU16LE(char *p, unsigned short v)
{
    p[0] = (char)v;
    p[1] = (char)(v >> 8);
}

// FUNCTION: FILEMANAGER 0x10003810
void SetU32LE(char *p, unsigned long v)
{
    p[0] = (char)v;
    p[1] = (char)(v >> 8);
    p[2] = (char)(v >> 16);
    p[3] = (char)(v >> 24);
}

// FUNCTION: FILEMANAGER 0x10003840
void FileMemFree(char *p)
{
    if (p)
        EngFree(p);
}

// FUNCTION: FILEMANAGER 0x10003860
void FreeFileBlocks(SFileBlock *const blocks, int count)
{
    if (!blocks)
        return;
    for (int i = 0; i < count; i++) {
        if (blocks[i].data)
            EngFree(blocks[i].data);
        blocks[i].data = 0;
        blocks[i].size = 0;
    }
}
