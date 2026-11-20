// GameplaySettings.cpp - the realism settings (Data/Cfg/GameplaySettings.cfg and the
// user's copy) behind GetGameplaySettings() (Utils.dll 0x100013d0-0x10001a4b).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "GameplaySettings.h"

// Files: the shipped defaults "Data/Cfg/GameplaySettings.cfg" (relative to the game folder:
// sections Easy/Normal/Hard/Realistic with the 17 switches, [RealismPercentage] with
// <Switch>RealismPercentage weights, [MiscSettings]) and the player's copy
// "<user path>/Data/Cfg/GameplaySettings.cfg" (section [Current] and [MiscSettings]).

// Section names of the preset difficulty levels (EDefaultSettings 0..3).
static char *s_szDifficulty[4] = { "Easy", "Normal", "Hard", "Realistic" };
static char *s_szSwitch[17] = {
    "LimitedBatteries", "LimitedCompressedAir", "LimitedO2", "LimitedFuel", "RealisticVulnerability",
    "RealisticRepairTime", "RealisticShipSinkingTime", "ManualTargetingSystem", "NoMapUpdate",
    "RealisticSensors", "DudTorpedoes", "RealisticReload", "NoEventCamera", "NoExternalView",
    "NoStabilizeView", "NoNoiseMeter", "NoWeaponOfficerAssist" };

// The one instance; its destructor (DLL unload) saves [Current] and [MiscSettings].
static GameplaySettings s_Settings;

// FUNCTION: UTILS 0x100013f0
GameplaySettings *GetGameplaySettings()
{
    return &s_Settings;
}

// FUNCTION: UTILS 0x10001400
GameplaySettings::GameplaySettings()
{
    _unk_0x9c = 6000.0f;
}

// The 17 switches from one section (true/false, missing = false).
// FUNCTION: UTILS 0x10001410
void GameplaySettings::LoadSettings(char const *section, char const *file)
{
    CIniFile ini(file, false);
    for (int i = 0; i < 17; i++)
        m_bSwitch[i] = ini.GetPrivateProfileBool(section, s_szSwitch[i], false);
}

// FUNCTION: UTILS 0x10001480
void GameplaySettings::SaveSettings(char const *section, char const *file)
{
    CIniFile ini(file, false);
    for (int i = 0; i < 17; i++)
        ini.SetPrivateProfileBool(section, s_szSwitch[i], m_bSwitch[i] != 0, NULL);
    ini.SaveFile(true);
}

// FUNCTION: UTILS 0x10001500
void GameplaySettings::LoadSettingsPercentages()
{
    CIniFile ini("Data/Cfg/GameplaySettings.cfg", false);
    char key[512];
    for (int i = 0; i < 17; i++)
    {
        sprintf(key, "%sRealismPercentage", s_szSwitch[i]);
        m_nPercent[i] = ini.GetPrivateProfileInt("RealismPercentage", key, 0);
    }
}

// FUNCTION: UTILS 0x10001580
void GameplaySettings::SaveSettingsPercentages()
{
    CIniFile ini("Data/Cfg/GameplaySettings.cfg", false);
    char key[512];
    for (int i = 0; i < 17; i++)
    {
        sprintf(key, "%sRealismPercentage", s_szSwitch[i]);
        ini.SetPrivateProfileInt("RealismPercentage", key, m_nPercent[i], NULL);
    }
    ini.SaveFile(true);
}

// The realism rating shown to the player: the sum of the weights of the enabled switches
// (the weights are presumably chosen to add up to 100).
// FUNCTION: UTILS 0x10001610
int GameplaySettings::GetCurrentRealismPercentage()
{
    int sum = 0;
    for (int i = 0; i < 17; i++)
        if (m_bSwitch[i])
            sum += m_nPercent[i];
    return sum;
}

// FUNCTION: UTILS 0x10001630
void GameplaySettings::LoadDefaultSettings(EDefaultSettings which)
{
    LoadSettings(s_szDifficulty[which], "Data/Cfg/GameplaySettings.cfg");
}

// FUNCTION: UTILS 0x10001650
void GameplaySettings::SaveCurrentSettings()
{
    char path[1024];
    sprintf(path, "%s/Data/Cfg/%s", GetUserPath(), "GameplaySettings.cfg");
    SaveSettings("Current", path);
}

// FUNCTION: UTILS 0x100016a0
void GameplaySettings::LoadCurrentSettings()
{
    char path[1024];
    sprintf(path, "%s/Data/Cfg/%s", GetUserPath(), "GameplaySettings.cfg");
    LoadSettings("Current", path);
}

// AlwaysAutotargeting: five comma-separated integers (warships, merchants, U-boats, aircraft,
// land targets); the player's value, or the default file's when empty.
// FUNCTION: UTILS 0x100016f0
void GameplaySettings::LoadMiscSettings()
{
    char path[1024];
    sprintf(path, "%s/Data/Cfg/%s", GetUserPath(), "GameplaySettings.cfg");
    CIniFile *user = new CIniFile(path, false);
    CIniFile *def = new CIniFile("Data/Cfg/GameplaySettings.cfg", false);
    char *s = user->GetPrivateProfileStringPtr("MiscSettings", "AlwaysAutotargeting", "");
    if (!s || !*s)
        s = def->GetPrivateProfileStringPtr("MiscSettings", "AlwaysAutotargeting", "");
    for (int i = 0; i < 5; i++)
    {
        m_nAutoTargeting[i] = atoi(s);
        char c;
        do
        {
            c = *s;
            if (!c)
                break;
            s++;
        } while (c != ',');
    }
    delete user;
    delete def;
}

// FUNCTION: UTILS 0x10001830
void GameplaySettings::SaveMiscSettings()
{
    char path[1024];
    sprintf(path, "%s/Data/Cfg/%s", GetUserPath(), "GameplaySettings.cfg");
    CIniFile *ini = new CIniFile(path, false);
    char buf[512] = { 0 };
    for (int i = 0; i < 5; i++)
        sprintf(buf + strlen(buf), "%d,", m_nAutoTargeting[i]);
    buf[strlen(buf) - 1] = 0;
    ini->SetPrivateProfileString("MiscSettings", "AlwaysAutotargeting", buf,
                                 "for warships, merchants, uboats, air and, respectively, land targets");
    ini->SaveFile(true);
    delete ini;
}

// FUNCTION: UTILS 0x10001940
GameplaySettings::~GameplaySettings()
{
    char path[1024];
    sprintf(path, "%s/Data/Cfg/%s", GetUserPath(), "GameplaySettings.cfg");
    SaveSettings("Current", path);
    SaveMiscSettings();
}

// Loads the weights, then the player's [Current] settings; on first run (no player file)
// the "Normal" preset is loaded and written as the player's [Current].
// FUNCTION: UTILS 0x10001990
void GameplaySettings::Init()
{
    _unk_0x88 = 0;
    _unk_0x8c = 0;
    _unk_0x90 = 0;
    _unk_0x94 = 0;
    _unk_0x98 = false;
    char path[1024];
    sprintf(path, "%s/Data/Cfg/%s", GetUserPath(), "GameplaySettings.cfg");
    LoadSettingsPercentages();
    FILE *f = fopen(path, "r");
    if (!f)
    {
        LoadSettings(s_szDifficulty[1], "Data/Cfg/GameplaySettings.cfg");
        SaveSettings("Current", path);
    }
    else
    {
        fclose(f);
        LoadSettings("Current", path);
        LoadMiscSettings();
    }
}

// Compiler-generated / local members:
// FUNCTION: UTILS 0x100013d0
// ??4GameplaySettings@@QAEAAU0@ABU0@@Z
// FUNCTION: UTILS 0x10001810
// ??_GCIniFile@@UAEPAXI@Z
