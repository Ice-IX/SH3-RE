// PageNetMissionSettings.h -- "Page net mission settings" (id 0x59000000): the settings of
// a randomly generated multiplayer mission (Mission's CMissionGenerator, embedded).  Part of
// sh3.exe.  Reached from Page net session settings when the session type is "generated".
#pragma once
#include "menucontrols.h"

// Mission/MissionGenerator.h (owner: Mission).  Only the layout and the members the page
// calls; same decorated names.
class CTerrainSampler;
class CMissionGenerator {
public:
    long m_nMonth;              // +00  1..12 (the page edits it 0-based)
    long m_nYear;               // +04  (the page edits it as year - 1939)
    // The page's list boxes store choice indexes (0-based) in the following fields.
    long m_nTimeOfDay;          // +08  4 choices
    long m_nWeather;            // +0c  3 choices
    long m_nSeaState;           // +10  3 choices
    long m_n14;                 // +14
    long m_nMissionType;        // +18  3 choices
    long m_nEscort;             // +1c  4 choices
    long m_nTraffic;            // +20  5 choices
    long m_n24;                 // +24  3 choices (meaning not identified)
    bool m_b28;                 // +28  on/off option (meaning not identified)
    long m_nDistance;           // +2c  3 choices
    long m_nEnabled;            // +30  player boats to generate: the session's maximum players, 1..8
    long m_n34;                 // +34
    char m_szCountry[0x40];     // +38
    char m_szSubClass[0x40];    // +78
    CTerrainSampler* m_pTerrain;    // +b8

    CMissionGenerator();                    // 0x4bc5b0
    ~CMissionGenerator();                   // 0x4bcb90
    void SetDefaults();                     // 0x4bc2e0
    bool Generate(const char* file);        // 0x4be820
};

class CPageNetMissionSettings : public MenuPage {
public:
    CPageNetMissionSettings(MenuItem* parent, const char* name);
    virtual ~CPageNetMissionSettings() {}
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void FormatBriefing(CMissionGenerator* gen, char* out);

    CMissionGenerator m_gen;    // +0x108
    int m_generate;             // +0x1c4  0 idle; 1 requested (status text shown this frame);
                                //         2 generate now (blocking)
};
