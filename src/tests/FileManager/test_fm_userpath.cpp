// Unit test for the path getters/setters of FileManager/UserPath.cpp (FileManager.dll
// 0x10007940-0x10007b2a, FM-B).  SetUserPath is not called (it creates folders below
// "My Documents").
#define FILEMANAGER_EXPORTS
#include "../../silenthunter_root/silenthunter3/src/FileManager/FileManager.h"
#include <string.h>
#include <stdio.h>
#define FAIL() (fails++, printf("  %s(%d): check failed\n", __FILE__, __LINE__))

int test_fm_userpath()
{
    int fails = 0;
    // all buffers start empty and are distinct
    if (*GetUserPath() || *GetDataPath() || *GetPlayerPath() || *GetSaveLoadPath() ||
        *GetSaveLoadFile() || *GetCurrentPlayer()) FAIL();
    if (GetUserPath() == GetDataPath() || GetPlayerPath() == GetCurrentPlayer()) FAIL();

    SetCurrentPlayer("Kretschmer");
    if (strcmp(GetCurrentPlayer(), "Kretschmer")) FAIL();
    // "<data path>/Careers/<player>"; the data path is empty until SetUserPath ran
    if (strcmp(GetPlayerPath(), "/Careers/Kretschmer")) FAIL();
    strcpy(GetDataPath(), "D:\\u\\data\\cfg");
    SetCurrentPlayer("Prien");
    if (strcmp(GetPlayerPath(), "D:\\u\\data\\cfg/Careers/Prien")) FAIL();

    SetSaveLoadPath("saves\\a");
    SetSaveLoadFile("slot1.sav");
    if (strcmp(GetSaveLoadPath(), "saves\\a") || strcmp(GetSaveLoadFile(), "slot1.sav")) FAIL();
    if (strcmp(GetCurrentPlayer(), "Prien")) FAIL();
    return fails;
}
