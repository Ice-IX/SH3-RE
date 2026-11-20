// LocalProto.cpp - CLocalProto: files of the local file system below a root folder
// (FileManager.dll 0x10006b20-0x1000706f).
//
// Original file name unknown; may have been one TU with Archive.cpp (no data of its own).
#define FM_USE_STRUCTS
#define FM_USE_LOCALPROTO
#include "FileManager.h"
#include <io.h>
#include <string.h>

// Every function takes the mapped folder's root and a path below it, joined by MakePath
// ('/' separators; Windows accepts them).

// _findfirst listing of root/mask: files or folders only, "." and ".." skipped, names cut
// to 31 characters.  *count: capacity in, number found out.
// FUNCTION: FILEMANAGER 0x10006b20
bool CLocalProto::EnumItems(char const *root, char const *mask, SFindItem *items, int *count, ENUMITEM kind)
{
    char path[0x100];
    if (!root || !mask || !items || !count || !MakePath(path, root, mask))
        return false;
    ConvertToLocalPath(path);
    int max = *count;
    int n = 0;
    if (max < 0)
        return false;
    if (max) {
        _finddata_t fd;
        long h = _findfirst(path, &fd);
        if (h != -1) {
            do {
                int r = strcmp(".", fd.name);
                if (!r)
                    continue;
                r = strcmp("..", fd.name);
                if (!r)
                    continue;
                switch (kind) {
                case ENUMITEM_FILES:
                    if (fd.attrib & _A_SUBDIR)
                        continue;
                    break;
                case ENUMITEM_FOLDERS:
                    if (!(fd.attrib & _A_SUBDIR))
                        continue;
                    break;
                default:
                    continue;
                }
                StrCopyN(items[n].szName, fd.name, 0x20);
                n++;
                if (n >= max)
                    break;
            } while (!_findnext(h, &fd));
            _findclose(h);
        }
        *count = n;
    }
    return true;
}

// FUNCTION: FILEMANAGER 0x10006c90
bool CLocalProto::FileExists(char const *root, char const *file)
{
    char path[0x100];
    if (!root || !file || !*file || !MakePath(path, root, file))
        return false;
    ConvertToLocalPath(path);
    return GetFileAttributes(path) != 0xffffffff;
}

// FUNCTION: FILEMANAGER 0x10006d00
bool CLocalProto::RemoveFile(char const *root, char const *file)
{
    char path[0x100];
    if (!root || !file || !*file || !MakePath(path, root, file))
        return false;
    ConvertToLocalPath(path);
    return DeleteFile(path) != 0;
}

// FUNCTION: FILEMANAGER 0x10006d60
long CLocalProto::GetFileSize(char const *root, char const *file)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;
    char path[0x100];
    if (!root || !file || !*file || !MakePath(path, root, file))
        return 0;
    ConvertToLocalPath(path);
    return GetFileAttributesEx(path, GetFileExInfoStandard, &fad) ? fad.nFileSizeLow : 0;
}

// Reads `size` bytes (0 = to the end; clamped) from `offset`; *data is allocated with
// FileMemAlloc when null (and freed again on a read error).  Returns the byte count or -1;
// an empty file cannot be read (offset 0 is not below its size).
// FUNCTION: FILEMANAGER 0x10006dd0
int CLocalProto::FileRead(char const *root, char const *file, int offset, int size, char **data)
{
    char path[0x100];
    if (!data || !root || !file || !*file || !MakePath(path, root, file))
        return -1;
    ConvertToLocalPath(path);
    HANDLE h = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return -1;
    int fsize = ::GetFileSize(h, NULL);
    if (offset < 0 || offset >= fsize) {
        CloseHandle(h);
        return -1;
    }
    if (!size)
        size = fsize;
    if (offset + size > fsize)
        size = fsize - offset;
    if (offset)
        SetFilePointer(h, offset, NULL, FILE_BEGIN);
    bool alloc = *data == NULL;
    if (alloc)
        *data = FileMemAlloc(size);
    if (*data) {
        DWORD read = 0;
        if (!ReadFile(h, *data, size, &read, NULL)) {
            if (alloc) {
                FileMemFree(*data);
                *data = NULL;
            }
            CloseHandle(h); return -1;   // tail-merged with the one below; one more use of h (codegen-recipes #20)
        } else {
            CloseHandle(h); return read;
        }
    }
    CloseHandle(h);
    return -1;
}

// Creates (truncates) the file and writes the blocks in order, skipping empty ones.
// Returns the total byte count or -1 (the directory must exist).
// FUNCTION: FILEMANAGER 0x10006f40
int CLocalProto::FileWriteEx(char const *root, char const *file, int count, SFileBlock const *const blocks)
{
    char path[0x100];
    if (!blocks || !root || !file || !*file || !MakePath(path, root, file))
        return -1;
    ConvertToLocalPath(path);
    HANDLE h = CreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return -1;
    DWORD written = 0;
    int total = 0;
    for (int i = 0; i < count; i++) {
        char *p = blocks[i].data;
        DWORD n = blocks[i].size;
        if (p && n) {
            written = 0;
            if (!WriteFile(h, p, n, &written, NULL) || n != written) {
                total = -1;
                break;
            }
        }
        total += written;
    }
    CloseHandle(h);
    return total;
}
