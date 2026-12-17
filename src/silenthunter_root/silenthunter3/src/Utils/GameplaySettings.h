// GameplaySettings.h - part of the public interface of Utils.dll (see Utils.h).
#ifndef UTILS_GAMEPLAYSETTINGS_H
#define UTILS_GAMEPLAYSETTINGS_H

#include "UtilsDefs.h"

// ---------------------------------------------------------------------------
// Gameplay (realism) settings; one static instance inside Utils.dll returned by
// GetGameplaySettings().  sh3.exe reads its fields directly.
// ---------------------------------------------------------------------------
struct UTILS_API GameplaySettings
{
    // Realism switches, in the order of the key-name table (Utils.dll 0x1000d058):
    // LimitedBatteries, LimitedCompressedAir, LimitedO2, LimitedFuel, RealisticVulnerability,
    // RealisticRepairTime, RealisticShipSinkingTime, ManualTargetingSystem, NoMapUpdate,
    // RealisticSensors (+0x24), DudTorpedoes, RealisticReload, NoEventCamera, NoExternalView
    // (+0x34), NoStabilizeView (+0x38), NoNoiseMeter, NoWeaponOfficerAssist.
    int   m_bSwitch[17];       // +0x00
    int   m_nPercent[17];      // +0x44 realism percentage of each switch (summed by GetCurrentRealismPercentage)
    union {
        bool m_bLocked[17];    // +0x88  per switch: the check box is locked (sh3.exe: PageGameplaySettings,
                               //        PageVideosettings locks NoEventCamera without an event camera)
        struct { int m_nLocked0_3, m_nLocked4_7, m_nLocked8_11, m_nLocked12_15; bool m_bLocked16; };   // m_bLocked as Init (0x10001990) clears it: four dwords and a byte
    };
    float m_fRangeLimit;       // +0x9C  6000.0 by the ctor; sh3.exe Terrain.cpp sets 4500, EventCamera stops an event when 10 x distance exceeds it - 2000 (a range in metres; what it limits otherwise is not settled)
    int   m_nAutoTargeting[5]; // +0xA0 MiscSettings/AlwaysAutotargeting: warships, merchants, uboats, air, land

    GameplaySettings();
    ~GameplaySettings();
    void Init();
    void LoadDefaultSettings(EDefaultSettings which);
    void LoadCurrentSettings();
    void SaveCurrentSettings();
    int GetCurrentRealismPercentage();
private:
    void LoadSettings(char const *, char const *);
    void SaveSettings(char const *, char const *);
    void LoadSettingsPercentages();
    void SaveSettingsPercentages();
    void LoadMiscSettings();
    void SaveMiscSettings();
};
ENG_ASSERT_SIZE(GameplaySettings, 0xB4);
UTILS_API GameplaySettings *GetGameplaySettings();

#endif // UTILS_GAMEPLAYSETTINGS_H
