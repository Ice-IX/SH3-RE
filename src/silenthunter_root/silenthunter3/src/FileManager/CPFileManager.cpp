// CPFileManager.cpp -- community-patch features of FileManager.dll (docs/community-patches/N4.md; the
// interface: ../CommunityPatches/CPInterface.h, docs/community-patches/NATIVE_DLLS.md).
//
// gwx.filemanager_userfolder: SetUserPath's per-user folder "My Documents\SH3" takes the name [GWX]
//   UserFolderName (GWX's FileManager.dll has "KC" in place of the "SH3" literal; "" = the original "SH3").
// [GWX] IniParserFix (was IniNewSectionFix), the fixes of 1.4b's ini parser (IniFile.cpp):
//   * gwx.filemanager_newsection_fix: CIniFile::NewSection also zeroes the new section's hash, so a comment-only
//     section line no longer leaves it uninitialised (GWX zeroes all five dwords);
//   * CreateIniData: the spaces / tabs in front of an inline ';' comment are not part of the value;
//   * the typed getters (Int, Float, Double, YesNo, Bool) read the value without leading / trailing spaces and
//     tabs, and their length limit applies to the trimmed text.
// The hooks are in UserPath.cpp and IniFile.cpp (FILEMANAGER_CP).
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

// 1 = [GWX] IniParserFix (0 before the exe's start-up has read communitypatches.ini, and with an exe without
// the interface: 1.4b's parser).
__declspec(noinline) int CPFm_IniParserFix()
{
    const CPPluginOptions *o = CPFm_Options();
    return o && o->iniParserFix;
}
