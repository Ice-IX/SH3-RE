// MisUnitsDestroyed.h -- the patrol's list of sunk/destroyed units (tonnage tally).
#ifndef MISUNITSDESTROYED_H
#define MISUNITSDESTROYED_H

#include "MissionBase.h"

// One destroyed unit (vtable 0x52c358; size 0x34).
struct CDestroyedUnit : public sAutoList {
    char* m_pszName;                // +0c
    char* m_pszClass;               // +10
    int m_nTonnage;                 // +14
    EUnitType m_eType;              // +18 unit type
    int m_nSide;                    // +1c the unit's side 0..2 (MisUnits.cpp passes unit->m_nSide; gameinfo: [RENOWN] NEUTRAL/ALLIED/AXIS)
    float m_pos[3];                 // +20 where it was sunk
    long m_nDate;                   // +2c yyyymmdd
    long m_nTime;                   // +30 hhmm

    CDestroyedUnit(char* name, char* cls, int tonnage, int type, int side, float* pos, SYSTEMTIME st);
    // noinline + in-class: ??_G calls it (cl would inline it), and only so it is emitted right after ??_G (0x4c8370 after 0x4c8350; out of line ??_G waits for it).
    __declspec(noinline) virtual ~CDestroyedUnit() { if (m_pszName) EngFree(m_pszName); if (m_pszClass) EngFree(m_pszClass); }
};

// Tally per side (size 0x20).
struct CDestroyedUnits {
    CDestroyedUnit* m_pFirst;       // +00
    int m_nCount;                   // +04
    int m_nTonnage[3];              // +08
    int m_nUnits[3];                // +14
    CDestroyedUnits()
    {
        m_pFirst = 0; m_nCount = 0;
        m_nTonnage[0] = 0; m_nTonnage[1] = 0; m_nTonnage[2] = 0; m_nUnits[0] = 0; m_nUnits[1] = 0; m_nUnits[2] = 0;
    }
    ~CDestroyedUnits()          // the CMisUnitsConfig members (+0x27f8, +0x2818)
    {
        while (m_pFirst)
            delete m_pFirst;
    }

    void Clear();
    CDestroyedUnit* Add(CDestroyedUnit* unit);
    CDestroyedUnit* Add(char* name, char* cls, int tonnage, int type, int side, float* pos, SYSTEMTIME st);
};

// Air-strike settings (Data/Cfg/AirStrike.cfg, section [AirStrikeSettings]; the key names are in
// CAirStrikeSettings::Load, MisUnitsDestroyed.cpp).  How they are used: the comment at the top of
// MisFight.cpp.  The five airbase modifiers are indexed by the base's crew rating (poor..elite).
// Global 0x554c48 (g_AirStrike); its dynamic initializer (0x51b5f0) is the inline ctor -> Load().
struct CAirStrikeSettings {
    double m_dMaxRange;             // +00 metres
    float m_fPoorAirbase;           // +08 crew-rating modifiers
    float m_fNoviceAirbase;         // +0c
    float m_fCompetentAirbase;      // +10
    float m_fVeteranAirbase;        // +14
    float m_fEliteAirbase;          // +18
    float m_fNight;                 // +1c
    float m_fDefaultProbability;    // +20
    float m_fEnemyRadioIncrease;    // +24 per radio message sent by the player
    float m_fFriendlyReportIncrease;// +28 per contact report
    float m_fAttenuation;           // +2c
    float m_fEnemyDetectionIncrease;// +30 per detection of the player
    int m_nStepsBetweenSessions;    // +34 logic steps between air sessions

    CAirStrikeSettings() { Load(); }
    void Load();
};

extern CAirStrikeSettings g_AirStrike;  // 0x554c48

// Logging.cpp: last link of an engine auto list.
sAutoList** GetListTail(sAutoList** pp);

#endif // MISUNITSDESTROYED_H
