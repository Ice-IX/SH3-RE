// FileManager.cpp - the exported file API: folder-manager dispatch to the local/archive
// protocols, the progress callback, binary files and TGA textures
// (FileManager.dll 0x10002b50-0x1000340f).  Original file name unknown; the next object
// is fmutil.cpp (its __FILE__ line numbers put FileMemAlloc at line 207, so these
// functions cannot be in it).
#define FM_USE_FOLDERMANAGER
#define FM_USE_ARCHIVE
#define FM_USE_LOCALPROTO
#define FM_USE_STRUCTS
#include "FileManager.h"
#include <stdio.h>
#include "../Kernel/Kernel.h"
#include "../Kernel/LoadTimes.h"       // [Debug] LoadTimeLog: FileRead timed
// Kernel.dll's table when the log is on, else NULL (read when FileManager.dll initialises; this TU's own copy, so
// that a test linking this TU alone needs nothing more)
static const SH3LoadTimes *s_fmLtRead = SH3LoadTimesLog();

// The class definitions emit IsMapListValidIndex (0x10002b50), CFolderManager's copy
// ctor/operator= (0x10002b70/0x10002ba0), SArchiveFile/SArchive operator=
// (0x10002be0/0x10002c00) and CArchiveProto::operator= (0x10002c20, ICF-folded with
// CLocalProto's and CIBigFileManager's).

// Path resolution: with no folder manager installed (SetFolderManager), every path is a
// plain local path relative to the current directory (type 1).  With one, the first path
// component selects a mapped folder, which is either a local directory (type 1,
// CLocalProto) or a loaded archive (type 3, CArchiveProto).  The big files of BigFile.cpp
// are a separate mechanism, reached through CIBigFileManager::ms_pIBFManager.
static CFolderManager *s_pFolderManager;     // 0x1000e0d0
// Progress callback: Message(param, bytes, 0) after each whole-file read or write
// (ReadBinaryFile, WriteBinaryFile, LoadTgaTexture); presumably drives a loading bar.
static sVirtual *s_pFileCallback;            // 0x1000e0d4
static unsigned int s_nFileCallbackParam;    // 0x1000e0d8

// FUNCTION: FILEMANAGER 0x10002c30
void SetFileCallback(sVirtual *cb, unsigned int param)
{
    s_pFileCallback = cb;
    s_nFileCallbackParam = param;
}

// FUNCTION: FILEMANAGER 0x10002c50
void GetFileCallback(sVirtual **cb, unsigned int *param)
{
    if (cb)
        *cb = s_pFileCallback;
    if (param)
        *param = s_nFileCallbackParam;
}

// Lists the files (EnumFolders: the subfolders) matching a wildcard mask into items[];
// *count is the capacity on entry and the number found on return (see the protocols'
// EnumItems).
// FUNCTION: FILEMANAGER 0x10002c80
bool EnumFiles(char const *mask, SFindItem *items, int *count)
{
    if (!mask || !items || !count)
        return false;
    if (!s_pFolderManager)
        return CLocalProto::EnumItems("", mask, items, count, ENUMITEM_FILES);
    return s_pFolderManager->EnumItems(mask, items, count, ENUMITEM_FILES);
}

// FUNCTION: FILEMANAGER 0x10002cd0
bool EnumFolders(char const *mask, SFindItem *items, int *count)
{
    if (!mask || !items || !count)
        return false;
    if (!s_pFolderManager)
        return CLocalProto::EnumItems("", mask, items, count, ENUMITEM_FOLDERS);
    return s_pFolderManager->EnumItems(mask, items, count, ENUMITEM_FOLDERS);
}

// Writes a whole buffer to a plain disk path (no folder mapping); append opens "ab+".
// FUNCTION: FILEMANAGER 0x10002d20
bool WriteBinaryFile(char *file, char *data, int size, bool append)
{
    bool ok;
    FILE *f = fopen(file, append ? "ab+" : "wb");
    if (f && fwrite(data, 1, size, f) == (size_t)size)
        ok = true;
    else
        ok = false;
    if (f)
        fclose(f);
    if (ok && s_pFileCallback)
        s_pFileCallback->Message(s_nFileCallbackParam, size, 0);
    return ok;
}

// Returns the Kernel texture `name`, loading it from `path` through Kernel's texture
// manager when it is not loaded yet (Kernel reads the file itself).
// FUNCTION: FILEMANAGER 0x10002da0
sTexture *LoadTgaTexture(char *name, char *path, unsigned int flag, unsigned int format)
{
    sTexture *tex = Tex.GetTexture(name);
    if (tex)
        return tex;
    return Tex.AddTexture(name, path, (MatFlag)flag, (TexFormat)format, 0, 0, (DataFormat)2, (TexType)0, 1,
                          path != 0);
}

// FUNCTION: FILEMANAGER 0x10002df0
void SetFolderManager(CFolderManager *fm)
{
    s_pFolderManager = fm;
}

// RemoveFile..FileWriteEx: resolve the path (FileGetInfo) and dispatch on the mapped
// folder's type to the local or the archive implementation.
// FUNCTION: FILEMANAGER 0x10002ed0
bool RemoveFile(char *file)
{
    SGetFileInfo info;
    if (!FileGetInfo(file, &info, true))
        return false;
    switch (info.nType) {
    case 1:
        return CLocalProto::RemoveFile(info.szRoot, info.szPath);
    case 3:
        return CArchiveProto::RemoveFile(info.szRoot, info.szPath);
    default:
        return false;
    }
}

// FUNCTION: FILEMANAGER 0x10002f70
bool ExistFile(char *file)
{
    SGetFileInfo info;
    if (!FileGetInfo(file, &info, true))
        return false;
    switch (info.nType) {
    case 1:
        return CLocalProto::FileExists(info.szRoot, info.szPath);
    case 3:
        return CArchiveProto::FileExists(info.szRoot, info.szPath);
    default:
        return false;
    }
}

// FUNCTION: FILEMANAGER 0x10003010
unsigned int FileGetSize(char *file)
{
    SGetFileInfo info;
    if (!FileGetInfo(file, &info, true))
        return 0;
    switch (info.nType) {
    case 1:
        return CLocalProto::GetFileSize(info.szRoot, info.szPath);
    case 3:
        return CArchiveProto::GetFileSize(info.szRoot, info.szPath);
    default:
        return 0;
    }
}

// FUNCTION: FILEMANAGER 0x100030b0
int FileRead(char const *file, int offset, int size, char **data)
{
    SGetFileInfo info;
    LONGLONG ltT0 = s_fmLtRead ? LtNow() : 0;   // [Debug] LoadTimeLog (Kernel/LoadTimes.h)
    if (!FileGetInfo(file, &info, true))
        return -1;
    int r;
    switch (info.nType) {
    case 1:
        r = CLocalProto::FileRead(info.szRoot, info.szPath, offset, size, data);
        break;
    case 3:
        r = CArchiveProto::FileRead(info.szRoot, info.szPath, offset, size, data);
        break;
    default:
        r = -1;
        break;
    }
    if (ltT0)
        s_fmLtRead->File(LT_READ, file, r > 0 ? (unsigned int)r : 0, LtNow() - ltT0, 0);
    return r;
}

// FUNCTION: FILEMANAGER 0x10003190
int FileWriteEx(char const *file, int count, SFileBlock const *const blocks)
{
    SGetFileInfo info;
    if (!blocks)
        return -1;
    if (!FileGetInfo(file, &info, false))
        return -1;
    switch (info.nType) {
    case 1:
        return CLocalProto::FileWriteEx(info.szRoot, info.szPath, count, blocks);
    case 3:
        return CArchiveProto::FileWriteEx(info.szRoot, info.szPath, count, blocks);
    default:
        return -1;
    }
}

// The real disk path of a mapped file (local folders only; false for archive files).
// FUNCTION: FILEMANAGER 0x10003230
bool FileGetPath(char const *file, char *path, bool)
{
    SGetFileInfo info;
    if (!FileGetInfo(file, &info, true))
        return false;
    if (info.nType == 1 && MakePath(path, info.szRoot, info.szPath)) {
        ConvertToLocalPath(path);
        return true;
    }
    return false;
}

// Reads a whole (mapped) file into a newly allocated buffer; free it with FileMemFree.
// FUNCTION: FILEMANAGER 0x100032d0
char *ReadBinaryFile(char *file, int *size)
{
    if (size)
        *size = 0;
    char *data = 0;
    int n = FileRead(file, 0, 0, &data);
    if (n < 0)
        return 0;
    if (s_pFileCallback)
        s_pFileCallback->Message(s_nFileCallbackParam, n, 0);
    if (size)
        *size = n;
    return data;
}

// As above, but the file is read through the folder manager (so it may come from an
// archive) and handed to Kernel as a memory image; `name` defaults to the file path.
// FUNCTION: FILEMANAGER 0x10003330
sTexture *LoadTgaTexture(char *file, unsigned int flag, unsigned int format, char *name)
{
    if (!name)
        name = file;
    sTexture *tex = Tex.GetTexture(name);
    if (!tex) {
        char *data = 0;
        int n = FileRead(file, 0, 0, &data);
        char *buf;
        if (n < 0) {
            buf = 0;
        } else {
            if (s_pFileCallback)
                s_pFileCallback->Message(s_nFileCallbackParam, n, 0);
            buf = data;
        }
        if (buf)
            tex = Tex.AddTexture(name, buf, (MatFlag)flag, (TexFormat)format, 0, 0, (DataFormat)2, (TexType)0, 1,
                                 true);
        FileMemFree(buf);
    }
    return tex;
}

// FUNCTION: FILEMANAGER 0x100033e0
int FileWrite(char const *file, int size, char const *data)
{
    SFileBlock block;
    block.data = (char *)data;
    block.size = size;
    return FileWriteEx(file, 1, &block);
}

// Resolves a path to {root, relative path, type}; `check` is passed on to
// CFolderManager::GetFileInfo (false only for writes).
// FUNCTION: FILEMANAGER 0x10002e00
inline bool FileGetInfo(char const *file, SGetFileInfo *info, bool check)
{
    if (!info || !file || !*file)
        return false;
    if (!s_pFolderManager) {
        info->nType = 1;
        info->szRoot[0] = 0;
        CopyToLocalPath(info->szPath, file);
        return true;
    }
    return s_pFolderManager->GetFileInfo(file, info, check);
}


// Compiler-generated members emitted at the class definitions (FileManager.h):
// FUNCTION: FILEMANAGER 0x10002b50
// ?IsMapListValidIndex@CFolderManager@@IBE_NH@Z
// FUNCTION: FILEMANAGER 0x10002b70
// ??0CFolderManager@@QAE@ABV0@@Z
// FUNCTION: FILEMANAGER 0x10002ba0
// ??4CFolderManager@@QAEAAV0@ABV0@@Z
// FUNCTION: FILEMANAGER 0x10002be0
// ??4SArchiveFile@@QAEAAU0@ABU0@@Z
// FUNCTION: FILEMANAGER 0x10002c00
// ??4SArchive@@QAEAAU0@ABU0@@Z
// FUNCTION: FILEMANAGER 0x10002c20
// ??4CArchiveProto@@QAEAAV0@ABV0@@Z
// FUNCTION: FILEMANAGER 0x10002e50
// ??_ECFolderManager@@UAEPAXI@Z
