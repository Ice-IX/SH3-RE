// UnitRenown.h -- UnitRenown, shared by PageNetClassament.cpp and PageNetResults.cpp. Each file includes it where its own copy stood (every caller follows).
// Needs CDestroyedUnit (Mission/MisUnitsDestroyed.h), CareerM() and SimData.h first.
#ifndef SH3_PAGES_UNITRENOWN_H
#define SH3_PAGES_UNITRENOWN_H

// The renown a sunk unit is worth: the renown of its platform class (SimData m_fRenown) times
// the career's factor for the unit's side (CCareer::m_sideRenown); the record's count does not
// enter it.
inline float UnitRenown(CDestroyedUnit* u)
{
    CPlatform* p = CSimData::ms_pstSimData->m_platforms.FindPlatform(u->m_pszClass, (EUnitType)u->m_eType);
    if (p)
        return CareerM()->m_sideRenown[u->m_nSide] * p->m_fRenown;
    return 0.0f;
}

#endif
