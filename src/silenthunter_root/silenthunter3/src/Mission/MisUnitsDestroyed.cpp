#include "MisUnitsDestroyed.h"   // TU 0x4c81c0-0x4c844f (rdata 0x52c340 __FILE__, vtable 0x52c358)
// FUNCTION: SH3 0x004c81c0
void CDestroyedUnits::Clear()
{
    while (m_pFirst)
        delete m_pFirst;
    m_nCount = 0; m_nTonnage[0] = 0; m_nTonnage[1] = 0; m_nTonnage[2] = 0;
    m_nUnits[0] = 0; m_nUnits[1] = 0; m_nUnits[2] = 0; }
#include "../Stability/Stability.h"
// FUNCTION: SH3 0x004c8200
CDestroyedUnit* CDestroyedUnits::Add(CDestroyedUnit* unit)
{
    unit->Link(GetListTail((sAutoList**)&m_pFirst)); m_nCount++;
    STAB_RETV((unsigned)unit->m_nCategory > 2, unit) m_nTonnage[unit->m_nCategory] += unit->m_nTonnage; m_nUnits[unit->m_nCategory]++;   // MIS-14: side outside 0..2: listed, not tallied
    return unit;
}
// FUNCTION: SH3 0x004c8250
CDestroyedUnit::CDestroyedUnit(char* name, char* cls, int tonnage, int type, int category, float* pos, SYSTEMTIME st)
    : sAutoList(0)
{
    if (name) {
        m_pszName = (char*)EngAlloc(strlen(name) + 1, __FILE__, __LINE__);
        strcpy(m_pszName, name);
    }
    else {
        m_pszName = 0;
    }
    if (cls) {
        m_pszClass = (char*)EngAlloc(strlen(cls) + 1, __FILE__, __LINE__);
        strcpy(m_pszClass, cls);
    } else {
        m_pszClass = 0;
    }
    m_nTonnage = tonnage;
    m_nType = type;
    m_nCategory = category;
    m_nDate = (st.wYear * 100 + st.wMonth) * 100 + st.wDay;
    m_nTime = st.wHour * 100 + st.wMinute;
    m_pos[0] = pos[0];
    m_pos[1] = pos[1];
    m_pos[2] = pos[2];
}

// FUNCTION: SH3 0x004c8370








// FUNCTION: SH3 0x004c8350
// CDestroyedUnit `scalar deleting destructor'

// FUNCTION: SH3 0x004c83b0
CDestroyedUnit* CDestroyedUnits::Add(char* name, char* cls, int tonnage, int type, int category, float* pos, SYSTEMTIME st)
{
    CDestroyedUnit* unit = new(__FILE__, __LINE__) CDestroyedUnit(name, cls, tonnage, type, category, pos, st);
    unit->Link(GetListTail((sAutoList**)&m_pFirst));
    m_nCount++;
    STAB_RETV((unsigned)category > 2, unit) m_nTonnage[category] += tonnage;   // MIS-14
    m_nUnits[category]++;
    return unit;
}

// Air-strike settings (Data/Cfg/AirStrike.cfg).  Placed here by evidence: g_AirStrike (.bss
// 0x554c48) precedes CampaignRadioMessages' line buffer (0x554c80) and its strings precede
// CampaignRadioMessages' vtable 0x52c554.
// FUNCTION: SH3 0x0051b5f0
CAirStrikeSettings g_AirStrike;         // 0x554c48

// FUNCTION: SH3 0x004c8450
void CAirStrikeSettings::Load()
{
    CIniFile ini("Data/Cfg/AirStrike.cfg", false);
    m_dMaxRange = ini.GetPrivateProfileFloat("AirStrikeSettings", "Maximum Aircraft Range", 1500.0f) * 1000.0;
    m_fPoorAirbase = ini.GetPrivateProfileFloat("AirStrikeSettings", "Poor Airbase Modifier", 0.2f);
    m_fNoviceAirbase = ini.GetPrivateProfileFloat("AirStrikeSettings", "Novice Airbase Modifier", 0.4f);
    m_fCompetentAirbase = ini.GetPrivateProfileFloat("AirStrikeSettings", "Competent Airbase Modifier", 0.5f);
    m_fVeteranAirbase = ini.GetPrivateProfileFloat("AirStrikeSettings", "Veteran Airbase Modifier", 0.7f);
    m_fEliteAirbase = ini.GetPrivateProfileFloat("AirStrikeSettings", "Elite Airbase Modifier", 1.0f);
    m_fNight = ini.GetPrivateProfileFloat("AirStrikeSettings", "Night Modifier", 0.5f);
    m_fDefaultProbability = ini.GetPrivateProfileFloat("AirStrikeSettings", "Default Air Strike Probability", 3.0f);
    m_fEnemyRadioIncrease = ini.GetPrivateProfileFloat("AirStrikeSettings", "Enemy Air Strike Probability Increase on Radio Messages Sent", 15.0f);
    m_fFriendlyReportIncrease = ini.GetPrivateProfileFloat("AirStrikeSettings", "Friendly Air Strike Probability Increase on Contact Report Sent", 45.0f);
    m_fEnemyDetectionIncrease = ini.GetPrivateProfileFloat("AirStrikeSettings", "Enemy Air Strike Probability Increase on Player Detection", 45.0f);
    m_fAttenuation = ini.GetPrivateProfileFloat("AirStrikeSettings", "Atenuation Factor", 1.0f);
    m_nStepsBetweenSessions = ini.GetPrivateProfileInt("AirStrikeSettings", "Logic Steps Between Air Sessions", 10);
}

