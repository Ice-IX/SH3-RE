// Sides.cpp -- the default side (allied/axis/neutral) of every country over time, read from
// Data\Roster\DefSide.cfg ([SideEntry n] sections).
#include "StdAfx.h"
#include "../Kernel/EngOperators.h"
#include "SimExternalData.h"
#include "../Stability/Stability.h"
static inline CIniFile *Ini(void *f) { return (CIniFile *)f; }

// Named constants: the plain .rdata of this object, ahead of its string literals (the
// original starts the object's .rdata with the section name and a char[256] file name).
static const char s_szSideEntry[] = "SideEntry";
static const char s_szDefSideFile[256] = "Data\\Roster\\DefSide.cfg";

// FUNCTION: SIMDATA 0x10004c30
void CDefSideEntry::Save(void *f, char *sec)
{
    Ini(f)->SetPrivateProfileString(sec, "Country", m_szCountry, 0);
    Ini(f)->SetPrivateProfileInt(sec, "Side", m_nSide, 0);
    Ini(f)->SetPrivateProfileInt(sec, "StartDate", m_nStartDate, 0);
    Ini(f)->SetPrivateProfileInt(sec, "EndDate", m_nEndDate, 0);
}

// hash = hash * 33 + c
// FUNCTION: SIMDATA 0x10004c90
int HashCountryName(char *s)
{
    int h = 0; STAB_RETV(!s, 0)   // MIS-06: missing Country/Origin key
    while (*s) {
        h = h * 33 + *s;
        s++;
    }
    return h;
}

// FUNCTION: SIMDATA 0x10004cc0
CDefSideEntry::CDefSideEntry()
{
    m_szCountry = 0;
    m_nSide = 0;
    m_nStartDate = 19380101;
    m_nEndDate = 19451231;
    m_nHash = 0;
}

// FUNCTION: SIMDATA 0x10004cf0
long CDefSideEntry::GetTypeID()
{
    return 0x10001002;
}

// FUNCTION: SIMDATA 0x10004d00
bool CDefSideEntry::IsType(long id)
{
    return id == 0x10001002 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x10004d20
CDefSideEntry::~CDefSideEntry()
{
    if (m_szCountry)
        EngFree(m_szCountry);
}

// FUNCTION: SIMDATA 0x10004d50
void CDefSideEntry::Load(void *f, char *sec)
{
    m_szCountry = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Country", 0));
    m_nSide = Ini(f)->GetPrivateProfileInt(sec, "Side", 0);
    m_nStartDate = Ini(f)->GetPrivateProfileInt(sec, "StartDate", 19380101);
    m_nEndDate = Ini(f)->GetPrivateProfileInt(sec, "EndDate", 19451231);
    m_nHash = m_szCountry ? HashCountryName(m_szCountry) : 0;
}

// FUNCTION: SIMDATA 0x10004df0
CDefaultSideList::CDefaultSideList()
{
    m_dates.clear();
}

// FUNCTION: SIMDATA 0x10004e70
void CDefaultSideList::Clear()
{
    ClearTypeIDVector(&m_entries);
    m_dates.clear();
}

// The side of `country` on `date`: the first entry whose period contains the date; 0 if none.
// FUNCTION: SIMDATA 0x10004eb0
EUnitSide CDefaultSideList::GetCountryDefSide(char *country, long date)
{
    STAB_RETV(!country, (EUnitSide)0) int hash = HashCountryName(country);   // MIS-06: a RndUnit without Origin
    for (int i = 0; i < m_entries.size(); i++) {
        CDefSideEntry *e = (CDefSideEntry *)m_entries[i];
        if (date >= e->m_nStartDate && date <= e->m_nEndDate && hash == e->m_nHash &&
            STAB_SEL(e->m_szCountry && !strcmp(e->m_szCountry, country), !strcmp(e->m_szCountry, country)))   // MIS-06
            return (EUnitSide)e->m_nSide;
    }
    return (EUnitSide)0;
}

// FUNCTION: SIMDATA 0x10004f70
void CDefaultSideList::Save()
{
    CIniFile ini(s_szDefSideFile, false);
    ini.Empty();
    for (int i = 0; i < m_entries.size(); i++) {
        char sec[256];
        sprintf(sec, "%s %d", s_szSideEntry, i + 1);
        ((CDefSideEntry *)m_entries[i])->Save(&ini, sec);
    }
    ini.SaveFile(true);
}

// True on a date on which some country changes side (the campaign then re-evaluates the sides of
// the mission's units, CMission::UpdateSides).
// FUNCTION: SIMDATA 0x10005010
bool CDefaultSideList::SideChangedDate(long date)
{
    for (int i = 0; i < m_dates.size(); i++) {
        if (m_dates[i] == date)
            return true;
    }
    return false;
}

// FUNCTION: SIMDATA 0x10005040
// CDefSideEntry vector deleting destructor

// FUNCTION: SIMDATA 0x100050d0
CDefaultSideList::~CDefaultSideList()
{
    Clear();
}

// Reads [SideEntry 1], [SideEntry 2], ... (Country, Side, StartDate, EndDate) until a section is
// missing, then collects the side-change dates.
// FUNCTION: SIMDATA 0x10005130
void CDefaultSideList::Load()
{
    CIniFile ini(s_szDefSideFile, false);
    Clear();
    char sec[256];
    sprintf(sec, "%s %d", s_szSideEntry, 1);
    if (ini.SectionExists(sec)) {
        int n = 1;
        do {
            CDefSideEntry *e = new CDefSideEntry();
            e->Load(&ini, sec);
            m_entries.push_back(e);
            sprintf(sec, "%s %d", s_szSideEntry, ++n);
        } while (ini.SectionExists(sec));
    }
    // The date checks are written out (SideChangedDate's loop), not called: cl 13.10 inlines
    // TVector<long>::resize into push_back only at call sites parsed after the end of a `for`
    // statement with a condition and an increment clause (re/docs/codegen-recipes.md); the
    // (int) temporary is read before the capacity check, as in the original.
    for (int i = 0; i < m_entries.size(); i++) {
        CDefSideEntry *e = (CDefSideEntry *)m_entries[i];
        {
            bool found = false;
            for (int j = 0; j < m_dates.size(); j++)
                if (m_dates[j] == e->m_nEndDate) { found = true; break; }
            if (!found)
                m_dates.push_back((int)e->m_nEndDate);
        }
        {
            // (sic) the end date again
            bool found = false;
            for (int j = 0; j < m_dates.size(); j++)
                if (m_dates[j] == e->m_nStartDate) { found = true; break; }
            if (!found)
                m_dates.push_back((int)e->m_nEndDate);
        }
    }
}

// FUNCTION: SIMDATA 0x100053e0
// CDefaultSideList vector deleting destructor
