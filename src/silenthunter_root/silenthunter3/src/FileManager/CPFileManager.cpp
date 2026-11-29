// CPFileManager.cpp -- community-patch features of FileManager.dll (docs/community-patches/N4.md; the
// interface: ../CommunityPatches/CPInterface.h, docs/community-patches/NATIVE_DLLS.md).
//
// gwx.filemanager_userfolder: SetUserPath's per-user folder "My Documents\SH3" takes the name [Misc]
//   UserFolderName (GWX's FileManager.dll has "KC" in place of the "SH3" literal; "" = the original "SH3").
// The hook is in UserPath.cpp (FILEMANAGER_CP).
// (gwx.filemanager_newsection_fix and the other fixes of 1.4b's ini parser are the stage-2 switch [Stability]
// IniParserFix since 2026-11-29: IniFile.cpp, docs/stability/GAMEPLAY_FIXES.md INI-PARSER.)
//
// FileManager.dll is a static import of the exe, loaded before the exe's start-up has read
// communitypatches.ini, so the interface is looked up at each use (CPFindInterface asks the export again
// while it returns NULL and keeps the first valid result) instead of once at load.
#include <string.h>
#include "../CommunityPatches/CPInterface.h"

static const CPPluginOptions *CPFm_Options()
{
    const CPInterface *cp = CPFindInterface();
    return cp ? cp->options : 0;
}

// SetUserPath's folder name: the ini's UserFolderName when the exe provides one, else the original "SH3".
char g_cpFmUserFolder[sizeof(((CPPluginOptions *)0)->userFolderName)];
__declspec(noinline) const char *CPFm_UserFolder()
{
    const CPPluginOptions *o = CPFm_Options();
    if (!o || !o->userFolderName[0])
        return "SH3";
    memcpy(g_cpFmUserFolder, o->userFolderName, sizeof(g_cpFmUserFolder));
    g_cpFmUserFolder[sizeof(g_cpFmUserFolder) - 1] = 0;     // (the exe terminates it too)
    return g_cpFmUserFolder;
}
