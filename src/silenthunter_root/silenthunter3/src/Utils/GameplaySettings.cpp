// GameplaySettings.cpp - the realism settings (Data/Cfg/GameplaySettings.cfg and the
// user's copy) behind GetGameplaySettings() (Utils.dll 0x100013d0-0x10001a4b).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "GameplaySettings.h"
#include "../Stability/Stability.h"
#include "../Stability/StabLog.h"      // BROKEN-FILES
STAB_SWITCH(CheckBrokenFiles, 1)       // BROKEN-FILES: invalid realism switches and AlwaysAutotargeting lists

// BROKEN-FILES ([Stability] CheckBrokenFiles, docs/stability/GAMEPLAY_FIXES.md): an invalid value keeps the default
// and is logged (the rule of communitypatches.ini, TEST_DECISIONS items 1 and 3).  A realism switch is "true" or
// "false" (any case, spaces and tabs around it allowed); its default is the reader's, false, which is also what 1.4b
// reads for any other text, so only the log line is new.  AlwaysAutotargeting is five integers separated by commas;
// a list that is not, in the player's file, gives way to the default file's list (as an empty one does in 1.4b),
// instead of filling the missing numbers with 0.
static bool StabTrimmedIs(const char *s, const char *word)
{
    while (*s == ' ' || *s == '\t')
        s++;
    int n = (int)strlen(word);
    if (_strnicmp(s, word, n))
        return false;
    for (s += n; *s == ' ' || *s == '\t'; s++)
        ;
    return *s == 0;
}

static void StabCheckSwitch(CIniFile *ini, char const *section, char const *key, char const *file)
{
    char text[0x40];
    if (!ini->EntryExists(section, key))
        return;
    if (!ini->GetPrivateProfileString(section, key, "", text, sizeof(text)))
        text[0] = 0x01;     // (longer than the getter reads: not a switch value either)
    if (!StabTrimmedIs(text, "true") && !StabTrimmedIs(text, "false"))
        StabBrokenFileLog(file, "[%s] %s=%s is not true or false; the default false is used", section, key,
                          text[0] == 0x01 ? "(a long value)" : text);
}

// five integers ("1,2,3,4,5"; spaces and tabs around each allowed)
static bool StabAutoTargetingOk(const char *s)
{
    for (int i = 0; i < 5; i++) {
        while (*s == ' ' || *s == '\t')
            s++;
        if (*s == '-' || *s == '+')
            s++;
        if (*s < '0' || *s > '9')
            return false;
        while (*s >= '0' && *s <= '9')
            s++;
        while (*s == ' ' || *s == '\t')
            s++;
        if (i < 4 && *s++ != ',')
            return false;
    }
    return *s == 0;
}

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
    m_fRangeLimit = 6000.0f;
}

// The 17 switches from one section (true/false, missing = false).
// FUNCTION: UTILS 0x10001410
void GameplaySettings::LoadSettings(char const *section, char const *file)
{
    CIniFile ini(file, false);
    for (int i = 0; i < 17; i++) {
        m_bSwitch[i] = ini.GetPrivateProfileBool(section, s_szSwitch[i], false);
        if (STAB_FIX(CheckBrokenFiles))     // BROKEN-FILES: the value read stays (an invalid one reads as the default)
            StabCheckSwitch(&ini, section, s_szSwitch[i], file);
    }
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
    if (STAB_FIX(CheckBrokenFiles) && s && *s && !StabAutoTargetingOk(s)) {   // BROKEN-FILES: the default file's list
        StabBrokenFileLog(path, "[MiscSettings] AlwaysAutotargeting=%.100s is not five numbers separated by commas; "
                          "the list of Data/Cfg/GameplaySettings.cfg is used", s);
        s = 0;
    }
    if (!s || !*s)
        s = def->GetPrivateProfileStringPtr("MiscSettings", "AlwaysAutotargeting", "");
    if (STAB_FIX(CheckBrokenFiles) && s && *s && !StabAutoTargetingOk(s))      // BROKEN-FILES: no better list: 1.4b's
        StabBrokenFileLog("Data/Cfg/GameplaySettings.cfg", "[MiscSettings] AlwaysAutotargeting=%.100s is not five "
                          "numbers separated by commas; the missing numbers are 0", s);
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
    m_nLocked0_3 = 0;
    m_nLocked4_7 = 0;
    m_nLocked8_11 = 0;
    m_nLocked12_15 = 0;
    m_bLocked16 = false;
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
