// FolderManager.cpp - CFolderManager, the virtual folder map: a path "<folder>/<rest>"
// is resolved to a local directory (type 1) or an archive (type 3)
// (FileManager.dll 0x100038a0-0x10003ecf).  Original file name unknown; its vector
// deleting dtor (0x10002e50) is emitted in FileManager.cpp, which calls this
// object's ~CFolderManager out of line.
#define FM_USE_FOLDERMANAGER
#define FM_USE_ARCHIVE
#define FM_USE_LOCALPROTO
#define FM_USE_STRUCTS
#include "FileManager.h"
#include <string.h>
#include "../Kernel/Kernel.h"

// Several maps may share one virtual name: they then form a search path in FolderAddPath
// order (GetFileInfo takes the first one that has the file, EnumItems merges them).

// FUNCTION: FILEMANAGER 0x100038a0
CFolderManager::~CFolderManager()
{
}

// FUNCTION: FILEMANAGER 0x100038b0
void CFolderManager::ResetData()
{
    memset(m_aMaps, 0, sizeof(m_aMaps));
    m_nMaps = 0;
}

// Adds a mapping (at most 0x80): virtual folder `name` -> `root` of the given type
// (1 local directory, 3 archive).  `archive` is stored but not used by this DLL's lookups.
// FUNCTION: FILEMANAGER 0x100038d0
bool CFolderManager::FolderAddPath(char const *name, int type, char const *archive, char const *root)
{
    if (m_nMaps >= 0x80)
        return false;
    SFolderMap *map = &m_aMaps[m_nMaps];
    PathCopy(map->szName, name);
    PathCopy(map->szArchive, archive);
    PathCopy(map->szRoot, root);
    map->nType = type;
    m_nMaps++;
    return true;
}

// FUNCTION: FILEMANAGER 0x10003940
int CFolderManager::FindMapIndex(char const *name, int start) const
{
    if (name == NULL)
        return -1;
    if (!IsMapListValidIndex(start))
        return -1;
    for (int i = start; i < m_nMaps; i++) {
        if (IsPathEqual(name, m_aMaps[i].szName))
            return i;
    }
    return -1;
}

// Splits a directory path into the longest leading part that is a mapped folder name and
// the rest below it.  Without any match the path belongs to the map named "" (if any).
// FUNCTION: FILEMANAGER 0x100039b0
bool CFolderManager::SplitFolderStringAuto(char const *path, char *folder, char *rest)
{
    char buf[0x100];
    *folder = 0;
    *rest = 0;
    int len = strlen(path);
    if (len < 1)
        return true;
    if (len >= 0x100)
        return false;
    if (FindMapIndex(path, 0) != -1) {
        PathCopy(folder, path);
        return true;
    }
    for (int i = FindPathSepReverse(path, 0x100); i > 0; i = FindPathSepReverse(path, i - 1)) {
        StrCopyN(buf, path, i + 1);
        if (FindMapIndex(buf, 0) != -1) {
            PathCopy(folder, buf);
            PathCopy(rest, path + i + 1);
            return true;
        }
    }
    if (FindMapIndex("", 0) != -1) {
        PathCopy(folder, "");
        PathCopy(rest, path);
        return true;
    }
    return false;
}

// Lists matching names from every map of the folder; a name already returned by an
// earlier map is skipped (case-insensitive).  *count: capacity in, number found out.  The
// capacity test only ends the current map's list (as in the original).
// FUNCTION: FILEMANAGER 0x10003b00
bool CFolderManager::EnumItems(char const *mask, SFindItem *items, int *count, ENUMITEM kind)
{
    char name[0x100];
    char folder[0x100];
    char rest[0x100];
    char dir[0x100];
    char path[0x100];
    SFindItem found[0x100];
    int max = *count;
    if (max < 0)
        return false;
    if (max == 0)
        return true;
    if (!SplitFilePath(mask, dir, name))
        return false;
    if (!SplitFolderStringAuto(dir, folder, rest))
        return false;
    if (!MakePath(path, rest, name))
        return false;
    bool any = false;
    int n = 0;
    for (int m = 0; m < m_nMaps; m++) {
        if (IsPathEqual(folder, m_aMaps[m].szName)) {
            int nfound = 0x100;
            bool ok;
            switch (m_aMaps[m].nType) {
            case 1:
                ok = CLocalProto::EnumItems(m_aMaps[m].szRoot, path, found, &nfound, kind);
                break;
            case 3:
                ok = CArchiveProto::EnumItems(m_aMaps[m].szRoot, path, found, &nfound, kind);
                break;
            default:
                return false;
            }
            if (!ok)
                return false;
            any = true;
            int old = n;
            for (int f = 0; f < nfound; f++) {
                for (int k = 0; k < old; k++)
                    if (strcmpi(items[k].szName, found[f].szName) == 0)
                        goto next;
                StrCopyN(items[n].szName, found[f].szName, 0x20);
                n++;
                if (n >= max)
                    break;
            next:;
            }
        }
    }
    *count = n;
    return any;
}

// Resolves a path to the first map of its folder that contains the file (`check`), or
// simply the first map of the folder (no check: used when creating files).
// FUNCTION: FILEMANAGER 0x10003d50
bool CFolderManager::GetFileInfo(char const *file, SGetFileInfo *info, bool check)
{
    char dir[0x100];
    char folder[0x100];
    char rest[0x100];
    char name[0x100];
    if (!SplitFilePath(file, dir, name))
        return false;
    if (!SplitFolderStringAuto(dir, folder, rest))
        return false;
    if (!MakePath(info->szPath, rest, name))
        return false;
    for (int m = 0; m < m_nMaps; m++) {
        if (IsPathEqual(folder, m_aMaps[m].szName)) {
            switch (m_aMaps[m].nType) {
            case 1:
                if (check && !CLocalProto::FileExists(m_aMaps[m].szRoot, info->szPath))
                    continue;
                break;
            case 3:
                if (check && !CArchiveProto::FileExists(m_aMaps[m].szRoot, info->szPath))
                    continue;
                break;
            default:
                return false;
            }
            PathCopy(info->szRoot, m_aMaps[m].szRoot);
            info->nType = m_aMaps[m].nType;
            return true;
        }
    }
    return false;
}

// FUNCTION: FILEMANAGER 0x10003eb0
CFolderManager::CFolderManager()
{
    memset(m_aMaps, 0, sizeof(m_aMaps));
    m_nMaps = 0;
}

#include "../Kernel/EngOperators.h"
