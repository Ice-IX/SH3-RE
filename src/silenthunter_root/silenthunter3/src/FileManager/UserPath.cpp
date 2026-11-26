// UserPath.cpp - the user / data / career / save-load paths (FileManager.dll).
//
// Original file name unknown (no __FILE__ survives); the functions form the last
// object of the DLL's own code (0x10007940-0x10007b2a) and own the six 0x400-byte
// path buffers at 0x10016ea8-0x100186a7 (.bss).  The buffer names are chosen so that
// cl's .bss walk (re/docs/cl-data-order.md) lays them out as in the original:
// player path, save-load file, current player, data path, save-load path, user path.
#include "FileManager.h"
#include <stdio.h>
#include <direct.h>

static char szPlayerPathBuff[0x400];        // 0x10016ea8
static char szSaveLoadFileNameBuff[0x400];  // 0x100172a8
static char szCurrentPlayerBuff[0x400];     // 0x100176a8
static char szDataDirBuff[0x400];           // 0x10017aa8
static char szSavePathBuff[0x400];          // 0x10017ea8
static char szUserDirBuff[0x400];           // 0x100182a8

typedef HRESULT (WINAPI *PFNSHGETFOLDERPATHA)(HWND, int, HANDLE, DWORD, LPSTR);

// gwx.filemanager_userfolder (CPFileManager.cpp): the user folder's name
#ifdef FILEMANAGER_CP
const char *CPFm_UserFolder();
#define CPFM_USERFOLDER CPFm_UserFolder()
#else
#define CPFM_USERFOLDER "SH3"
#endif

// FUNCTION: FILEMANAGER 0x10007940
char *GetUserPath()
{
    return szUserDirBuff;
}

// Builds and creates the per-user folders: "<My Documents>\SH3" (user path) and
// "<My Documents>\SH3\data\cfg" (the data path, despite its name), and clears the player
// and save-load paths.  `path` is used uninitialised if shfolder.dll or SHGetFolderPathA is
// missing (as in the original).
// FUNCTION: FILEMANAGER 0x10007950
int SetUserPath()
{
    char path[0x400];
    HMODULE hLib = LoadLibrary("shfolder.dll");
    if (hLib != NULL) {
        PFNSHGETFOLDERPATHA pfn = (PFNSHGETFOLDERPATHA)GetProcAddress(hLib, "SHGetFolderPathA");
        if (pfn != NULL)
            pfn(NULL, 0x8005, NULL, 0, path);   // CSIDL_PERSONAL | CSIDL_FLAG_CREATE
    }
    if (path[strlen(path) - 1] == '\\')
        path[strlen(path) - 1] = 0;
    wsprintf(szUserDirBuff, "%s\\%s", path, CPFM_USERFOLDER);
    _mkdir(szUserDirBuff);
    sprintf(path, "%s\\data", szUserDirBuff);
    _mkdir(path);
    sprintf(path, "%s\\data\\cfg", szUserDirBuff);
    _mkdir(path);
    strcpy(szDataDirBuff, path);
    szPlayerPathBuff[0] = 0;
    szSavePathBuff[0] = 0;
    szSaveLoadFileNameBuff[0] = 0;
    szCurrentPlayerBuff[0] = 0;
    return 0;
}

// FUNCTION: FILEMANAGER 0x10007a60
char *GetDataPath()
{
    return szDataDirBuff;
}

// FUNCTION: FILEMANAGER 0x10007a70
char *GetPlayerPath()
{
    return szPlayerPathBuff;
}

// FUNCTION: FILEMANAGER 0x10007a80
char *GetSaveLoadPath()
{
    return szSavePathBuff;
}

// FUNCTION: FILEMANAGER 0x10007a90
char *GetSaveLoadFile()
{
    return szSaveLoadFileNameBuff;
}

// FUNCTION: FILEMANAGER 0x10007aa0
char *GetCurrentPlayer()
{
    return szCurrentPlayerBuff;
}

// Selects the career: the player path becomes "<data path>/Careers/<name>".
// FUNCTION: FILEMANAGER 0x10007ab0
void SetCurrentPlayer(char *name)
{
    strcpy(szCurrentPlayerBuff, name);
    sprintf(szPlayerPathBuff, "%s/Careers/%s", szDataDirBuff, szCurrentPlayerBuff);
}

// FUNCTION: FILEMANAGER 0x10007af0
void SetSaveLoadPath(char *path)
{
    strcpy(szSavePathBuff, path);
}

// FUNCTION: FILEMANAGER 0x10007b10
void SetSaveLoadFile(char *file)
{
    strcpy(szSaveLoadFileNameBuff, file);
}
