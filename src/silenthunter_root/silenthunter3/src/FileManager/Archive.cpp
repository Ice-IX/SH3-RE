// Archive.cpp - CArchiveProto: read-only "archive" files (an index of up to 799 entries in
// the first 0x7d00 bytes, then the file data), FileManager.dll 0x10006500-0x10006b1f.
//
// Original file name unknown.  No literals of its own ("" is fmutil's, "." ".." BigFile's).
#define FM_USE_STRUCTS
#define FM_USE_ARCHIVE
#define FM_USE_LOCALPROTO
#include "FileManager.h"
#include <string.h>

#define ARCHIVE_INDEX_SIZE 0x7d00
#define ARCHIVE_MAX        0x10

// .bss order m_tmpBuff, m_aArchives, m_nArchives is definition order, i.e. all three are
// explicitly zero-initialised (uninitialised class statics would be laid out by the hash
// of their decorated names: m_aArchives, m_tmpBuff, m_nArchives; re/docs/cl-data-order.md).
char CArchiveProto::m_tmpBuff[ARCHIVE_INDEX_SIZE] = {0};
SArchive CArchiveProto::m_aArchives[ARCHIVE_MAX] = {0};
int CArchiveProto::m_nArchives = 0;

// Archives are registered by their disk path (relative to the current directory; read
// through CLocalProto with an empty root) and matched case-insensitively.  The index and
// the data part are loaded separately on request (LoadIndex/LoadData); without the data in
// memory, FileRead reads straight from the archive file.  Archive file names are flat
// (no folders) and archives are read-only.

// Registers an archive (at most 16); nothing is read yet.
// FUNCTION: FILEMANAGER 0x10006500
bool CArchiveProto::AddArchive(char const *name)
{
    if (m_nArchives >= ARCHIVE_MAX)
        return false;
    if (strlen(name) >= 0x100)
        return false;
    SArchive *a = &m_aArchives[m_nArchives];
    StrCopyN(a->szName, name, 0x100);
    a->nFiles = 0;
    a->pFiles = 0;
    a->pData = 0;
    m_nArchives++;
    return true;
}

// FUNCTION: FILEMANAGER 0x10006580
SArchive *CArchiveProto::FindArchive(char const *name)
{
    if (!name)
        return 0;
    for (int i = 0; i < m_nArchives; i++) {
        SArchive *a = &m_aArchives[i];
        if (!strcmpi(a->szName, name))
            return a;
    }
    return 0;
}

// FUNCTION: FILEMANAGER 0x100065d0
SArchiveFile *CArchiveProto::FindArchiveFile(SArchive *a, char const *name)
{
    if (!a || !name || !a->pFiles)
        return 0;
    for (int i = 0; i < a->nFiles; i++) {
        SArchiveFile *f = &a->pFiles[i];
        if (!strcmpi(name, f->szName))
            return f;
    }
    return 0;
}

// load: reads the index (at most 799 entries; the file offsets are the running sum of the
// sizes, each rounded up to 4 bytes); !load: frees it.  The return value is true only when
// there was nothing to do (already loaded / not loaded); a successful load returns false.
// FUNCTION: FILEMANAGER 0x10006640
bool CArchiveProto::LoadIndex(char const *name, bool load)
{
    SArchive *a = FindArchive(name);
    if (!a)
        return false;
    if (load) {
        if (a->pFiles)
            return true;
        char *buf = m_tmpBuff;
        if (CLocalProto::FileRead("", name, 0, ARCHIVE_INDEX_SIZE, &buf) < 0x10)
            return false;
        int n = GetU32LE(buf + 0xc);
        if (n < 0 || n > 799)
            return false;
        a->nFiles = n;
        a->pFiles = (SArchiveFile *)FileMemAlloc(n * sizeof(SArchiveFile));
        if (!a->pFiles)
            return false;
        int offset = 0;
        for (int i = 0; i < n; i++) {
            SArchiveFile *f = &a->pFiles[i];
            char *e = buf + 0x10 + i * 0x28;
            f->nId = GetU32LE(e);
            f->nOffset = offset;
            f->nSize = GetU32LE(e + 4);
            StrCopyN(f->szName, e + 8, 0x20);
            offset = (f->nSize + offset + 3) & ~3;
        }
        return false;
    }
    if (!a->pFiles)
        return true;
    FileMemFree((char *)a->pFiles);
    a->pFiles = 0;
    return false;
}

// Loads (or frees) everything after the index in one buffer; same return convention.
// FUNCTION: FILEMANAGER 0x100067b0
bool CArchiveProto::LoadData(char const *name, bool load)
{
    SArchive *a = FindArchive(name);
    if (!a)
        return false;
    if (load) {
        if (a->pData)
            return true;
        CLocalProto::FileRead("", name, ARCHIVE_INDEX_SIZE, 0, &a->pData);
        return false;
    }
    if (!a->pData)
        return true;
    FileMemFree(a->pData);
    a->pData = 0;
    return false;
}

// Lists the archive's files (the mask is not applied: PathCmpWildcard accepts all);
// folders are never listed.  Needs the index loaded.
// FUNCTION: FILEMANAGER 0x10006820
bool CArchiveProto::EnumItems(char const *archive, char const *mask, SFindItem *items, int *count, ENUMITEM kind)
{
    if (!archive || !mask || !items || !count)
        return false;
    SArchive *a = FindArchive(archive);
    if (!a)
        return false;
    if (!a->pFiles)
        return false;
    int n = 0;
    int max = *count;
    if (max < 0)
        return false;
    if (max == 0)
        return true;
    if (kind == ENUMITEM_FILES) {
        for (int i = 0; i < a->nFiles; i++) {
            SArchiveFile *f = &a->pFiles[i];
            if (PathCmpWildcard(mask, f->szName)) {
                StrCopyN(items[n].szName, f->szName, 0x20);
                n++;
                if (n >= max)
                    break;
            }
        }
    }
    *count = n;
    return true;
}

// FUNCTION: FILEMANAGER 0x10006910
bool CArchiveProto::RemoveFile(char const *, char const *)
{
    return false;
}

// Pointer to a file's bytes inside the loaded data part (no copy; needs LoadData).
// FUNCTION: FILEMANAGER 0x10006920
char *CArchiveProto::GetFileData(char const *archive, char const *file)
{
    if (!archive || !file || !*file)
        return 0;
    SArchive *a = FindArchive(archive);
    if (!a)
        return 0;
    if (!a->pFiles)
        return 0;
    SArchiveFile *f = FindArchiveFile(a, file);
    if (!f)
        return 0;
    return a->pData + f->nOffset;
}

// Same contract as the other FileRead functions (size 0 = to the end, clamped; *data
// allocated when null; returns the byte count or -1).
// FUNCTION: FILEMANAGER 0x10006980
int CArchiveProto::FileRead(char const *archive, char const *file, int offset, int size, char **data)
{
    if (!data || !archive || !file || !*file)
        return -1;
    SArchive *a = FindArchive(archive);
    if (!a)
        return -1;
    if (!a->pFiles)
        return -1;
    SArchiveFile *f = FindArchiveFile(a, file);
    if (!f)
        return -1;
    int n = f->nSize;
    if (offset < 0 || offset >= n)
        return -1;
    if (!size)
        size = n;
    if (offset + size > n)
        size = n - offset;
    if (!a->pData)
        return CLocalProto::FileRead("", archive, f->nOffset + offset + ARCHIVE_INDEX_SIZE, size, data);
    if (!*data) {
        *data = FileMemAlloc(size);
        if (!*data)
            return -1;
    }
    memcpy(*data, a->pData + f->nOffset + offset, size);
    return size;
}

// FUNCTION: FILEMANAGER 0x10006aa0
int CArchiveProto::FileWriteEx(char const *, char const *, int, SFileBlock const *const)
{
    return -1;
}

// FUNCTION: FILEMANAGER 0x10006ab0
SArchiveFile *CArchiveProto::FindFile(char const *archive, char const *file)
{
    SArchive *a = FindArchive(archive);
    return FindArchiveFile(a, file);
}

// FUNCTION: FILEMANAGER 0x10006ad0
bool CArchiveProto::FileExists(char const *archive, char const *file)
{
    return FindFile(archive, file) != 0;
}

// FUNCTION: FILEMANAGER 0x10006af0
long CArchiveProto::GetFileSize(char const *archive, char const *file)
{
    SArchiveFile *f = FindFile(archive, file);
    if (!f)
        return 0;
    return f->nSize;
}
