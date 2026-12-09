// ContactSettings.h -- the contact classification settings of Data/Cfg/Contacts.cfg (CContactSettings, global
// g_ContactSettings 0x554aa0; ContactSettings.cpp / MisFight.cpp).  Part of sh3.exe (Mission).
#ifndef MISSION_CONTACTSETTINGS_H
#define MISSION_CONTACTSETTINGS_H

// Settings read from Data/Cfg/Contacts.cfg (global object g_ContactSettings).
class CContactSettings {
public:
    float m_displayRangeOpportunity;   // +00
    float m_displayRangeImportant;     // +04
    int m_minSize[4];                  // +08 single, small, medium, large
    int m_decayImportantRadio;         // +18
    int m_decayOpportunityRadio;       // +1c
    int m_decayImpreciseSensor;        // +20
    int m_decayPreciseSensor;          // +24
    float m_range[3];                  // +28 short, medium, long
    float m_speed[4][4];               // +34 merchant, warship, air, convoy

    CContactSettings() { Load(); }
    void Load();
    int GetSizeClass(int count);
    int GetRangeClass(float range);
    int GetSpeedClass(float speed, int category, int unitType);
};
extern CContactSettings g_ContactSettings;       // 0x554aa0 (ContactSettings.cpp)

#endif // MISSION_CONTACTSETTINGS_H
