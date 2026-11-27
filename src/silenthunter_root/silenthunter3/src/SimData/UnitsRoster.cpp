// UnitsRoster.cpp -- the units roster: countries (Data\Roster\<country>\), their unit classes
// per kind and the unit names of each class; plus the localized display/category names
// (CDisplayNames) and the global Get*CatName/GetDisplayName helpers.
#include "StdAfx.h"
#include "../Kernel/EngOperators.h"
#include "SimExternalData.h"
#include <io.h>
#include "../Stability/Stability.h"
static inline CIniFile *Ini(void *f) { return (CIniFile *)f; }

// Sort order inside each kind (same tables as Platforms.cpp), indexed by EUnitType - first type.
static const int s_aSurfaceOrder[14] = { 13, 10, 9, 8, 7, 12, 5, 4, 3, 2, 1, 0, 11, 6 };
static const int s_aSubmarineOrder[6] = { 3, 1, 2, 0, 4, 99 };
static const int s_aAirOrder[4] = { 0, 1, 2, 99 };
static const int s_aLandOrder[7] = { 3, 0, 1, 2, 4, 5, 99 };
static const int s_aOrdnanceOrder[9] = { 4, 0, 1, 2, 3, 5, 6, 7, 99 };
static const int s_aCategoryOrder[7] = { 0, 1, 2, 3, 4, 5, 6 };

static const char s_szRosterPath[] = "Data\\Roster\\";
static const char s_szNames[] = "Names";
static const char s_szClassNames[] = "ClassNames";

static const char s_szCfgExt[256] = ".cfg";
static const char s_szRosterDir[256] = "Data\\Roster\\";
static const char s_szSeaDir[256] = "\\Sea";
static const char s_szSubmarineDir[256] = "\\Submarine";
static const char s_szAirDir[256] = "\\Air";
static const char s_szLandDir[256] = "\\Land";
static const char s_szOrdnanceDir[256] = "\\Ordnance";

// <dir><language>Names.cfg: display names of the platforms of each kind
static char *s_aszNamesDirs[5] = { "Data\\Sea\\", "Data\\Submarine\\", "Data\\Air\\", "Data\\Land\\", "Data\\Ordnance\\" };

// FUNCTION: SIMDATA 0x10011690
void CName::Save(void *f, char *sec)
{
    Ini(f)->SetPrivateProfileString(sec, "Name", m_szName, 0);
    Ini(f)->SetPrivateProfileInt(sec, "DOC", m_nCommissionDate, 0);
    Ini(f)->SetPrivateProfileInt(sec, "DOD", m_nDecommissionDate, 0);
}

// FUNCTION: SIMDATA 0x100116e0
void CClassRoster::Clear()
{
    m_pPlatform = 0;
    m_pCountry = 0;
    if (m_szClassName)
        EngFree(m_szClassName);
    if (m_szDisplayName)
        EngFree(m_szDisplayName);
    m_nNameHash = 0;
    ClearTypeIDVector(&m_names);
}

// FUNCTION: SIMDATA 0x10011730
void CCountry::Clear()
{
    for (int i = 0; i < 5; i++)
        ClearTypeIDVector(&m_rosters[i]);
}

// ---------------------------------------------------------------------------------------
// CDisplayNames
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10011760
void CDisplayNames::Clear()
{
    for (int i = 0; i < 5; i++)
    {
        if (m_apNames[i])
        {
            delete m_apNames[i];
            m_apNames[i] = 0;
        }
    }
    if (m_pClassNames)
    {
        delete m_pClassNames;
        m_pClassNames = 0;
    }
}

// FUNCTION: SIMDATA 0x100117a0
void CDisplayNames::LoadNames()
{
    Clear();
    char file[512];
    for (int i = 0; i < 5; i++)
    {
        sprintf(file, "%s%sNames.cfg", s_aszNamesDirs[i], m_szLanguage);
        m_apNames[i] = new CIniFile(file, false);
    }
    sprintf(file, "%s%s.cfg", s_szRosterPath, m_szLanguage);
    m_pClassNames = new CIniFile(file, false);
}

// FUNCTION: SIMDATA 0x10011880
// CIniFile `scalar deleting destructor' (local copy for the dllimport class)

// FUNCTION: SIMDATA 0x100118a0
char *CDisplayNames::GetMainCatName(EUnitType type)
{
    switch (type)
    {
    case 0:
        return m_pClassNames->GetPrivateProfileStringPtr(s_szClassNames, "Ship", 0);
    case 200:
        return m_pClassNames->GetPrivateProfileStringPtr(s_szClassNames, "Submarine", 0);
    case 300:
        return m_pClassNames->GetPrivateProfileStringPtr(s_szClassNames, "Air", 0);
    case 400:
        return m_pClassNames->GetPrivateProfileStringPtr(s_szClassNames, "Land", 0);
    case 500:
        return m_pClassNames->GetPrivateProfileStringPtr(s_szClassNames, "Ordnance", 0);
    }
    return 0;
}

// FUNCTION: SIMDATA 0x10011940
char *CDisplayNames::GetSubCatName(EUnitType type)
{
    if (type == 0)
        return m_pClassNames->GetPrivateProfileStringPtr(s_szClassNames, "Warship", 0);
    if (type == 100)
        return m_pClassNames->GetPrivateProfileStringPtr(s_szClassNames, "Merchant", 0);
    return GetMainCatName(type);
}

// FUNCTION: SIMDATA 0x10011990
char *CDisplayNames::GetClassCatName(EUnitType type)
{
    char key[256];
    sprintf(key, "%s%d", "Type", type);
    return m_pClassNames->GetPrivateProfileStringPtr(s_szClassNames, key, 0);
}

// FUNCTION: SIMDATA 0x100119e0
char *GetMainCatName(EUnitType type)
{
    if (!CSimData::ms_pstSimData)
        return 0;
    return CSimData::ms_pstSimData->m_names.GetMainCatName(type);
}

// FUNCTION: SIMDATA 0x10011a00
char *GetSubCatName(EUnitType type)
{
    if (!CSimData::ms_pstSimData)
        return 0;
    return CSimData::ms_pstSimData->m_names.GetSubCatName(type);
}

// FUNCTION: SIMDATA 0x10011a50
char *GetClassCatName(EUnitType type)
{
    if (!CSimData::ms_pstSimData)
        return 0;
    return CSimData::ms_pstSimData->m_names.GetClassCatName(type);
}

// ---------------------------------------------------------------------------------------
// CName / CClassRoster / CCountry
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10011ab0
CName::CName()
{
    m_szName = 0;
    m_nCommissionDate = 19380101;
    m_nDecommissionDate = 19451231;
    m_nNameHash = 0;
}

// FUNCTION: SIMDATA 0x10011ae0
CName::~CName()
{
    if (m_szName)
        EngFree(m_szName);
}

// FUNCTION: SIMDATA 0x10011b10
void CName::Load(void *f, char *sec)
{
    m_szName = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Name", 0));
    m_nCommissionDate = Ini(f)->GetPrivateProfileInt(sec, "DOC", 19380101);
    m_nDecommissionDate = Ini(f)->GetPrivateProfileInt(sec, "DOD", 19451231);
    m_nNameHash = m_szName ? HashName(m_szName) : 0;
}

// FUNCTION: SIMDATA 0x10011ba0
CClassRoster::CClassRoster()
{
    m_szClassName = 0;
    m_szDisplayName = 0;
    m_pPlatform = 0;
    m_pCountry = 0;
    m_nNameHash = 0;
    m_nAppearanceDate = 19380101;
    m_nDisappearanceDate = 19451231;
    m_eType = -1;
}

// FUNCTION: SIMDATA 0x10011c10
long CClassRoster::GetTypeID()
{
    return 0x10004002;
}

// FUNCTION: SIMDATA 0x10011c20
bool CClassRoster::IsType(long id)
{
    return id == 0x10004002 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x10011c40
CClassRoster::~CClassRoster()
{
    Clear();
}

// FUNCTION: SIMDATA 0x10011cb0
void CClassRoster::Save(void *f, char *sec)
{
    Ini(f)->SetPrivateProfileString(sec, "ClassName", m_szClassName, 0);
    Ini(f)->SetPrivateProfileInt(sec, "UnitType", m_eType, 0);
    Ini(f)->SetPrivateProfileInt(sec, "AppearanceDate", m_nAppearanceDate, 0);
    Ini(f)->SetPrivateProfileInt(sec, "DisappearanceDate", m_nDisappearanceDate, 0);
    Ini(f)->SetPrivateProfileString(sec, "DisplayName", m_szDisplayName, 0);
    char key[256];
    for (int i = 0; i < m_names.size(); i++)
    {
        sprintf(key, "Unit %d", i + 1);
        ((CName *)m_names[i])->Save(f, key);
    }
}

// FUNCTION: SIMDATA 0x10011d70
CCountry::CCountry(char *name)
{
    if (name)
        m_szName = StrDup(name);
    else
        m_szName = 0;
    if (m_szName)
        m_nNameHash = HashName(m_szName);
    else
        m_nNameHash = 0;
}

// (CName's GetTypeID/IsType are byte-identical and folded into these)
// FUNCTION: SIMDATA 0x10011e20
long CCountry::GetTypeID()
{
    return 0x10004001;
}

// FUNCTION: SIMDATA 0x10011e30
bool CCountry::IsType(long id)
{
    return id == 0x10004001 || id == 0x10000000;
}

long CName::GetTypeID()
{
    return 0x10004001;
}

bool CName::IsType(long id)
{
    return id == 0x10004001 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x10011e50
CCountry::~CCountry()
{
    if (m_szName)
        EngFree(m_szName);
    Clear();
}

// FUNCTION: SIMDATA 0x10011eb0
CClassRoster *CCountry::FindClassRosterByName(char *name)
{
    STAB_RETV(!name, 0) long hash = HashName(name);   // MIS-06: null name is no match
    for (int k = 0; k < 5; k++)
    {
        for (int i = 0; i < m_rosters[k].size(); i++)
        {
            CClassRoster *r = (CClassRoster *)m_rosters[k][i];
            if (hash == r->m_nNameHash && STAB_SEL(r->m_szClassName && !strcmp(name, r->m_szClassName), !strcmp(name, r->m_szClassName)))   // MIS-06
                return r;
        }
    }
    return 0;
}

// FUNCTION: SIMDATA 0x10011f90
void CCountry::SaveRoster(char *dir, TVector<void *> *list)
{
    char file[256] = "";
    for (int i = 0; i < list->size(); i++)
    {
        CClassRoster *r = (CClassRoster *)(*list)[i];
        sprintf(file, "%s/%s%s", dir, r->m_szClassName, s_szCfgExt);
        CIniFile ini(file, false);
        ini.Empty();
        r->Save(&ini, "UnitClass");
        ini.SaveFile(true);
    }
}

// FUNCTION: SIMDATA 0x10012050
void CCountry::Save(char *name)
{
    char air[256] = "";
    char land[256] = "";
    char sea[256] = "";
    char sub[256] = "";
    char ord[256] = "";
    strcpy(sea, s_szRosterDir);
    strcat(sea, name);
    strcat(sea, s_szSeaDir);
    strcpy(sub, s_szRosterDir);
    strcat(sub, name);
    strcat(sub, s_szSubmarineDir);
    strcpy(air, s_szRosterDir);
    strcat(air, name);
    strcat(air, s_szAirDir);
    strcpy(land, s_szRosterDir);
    strcat(land, name);
    strcat(land, s_szLandDir);
    strcpy(ord, s_szRosterDir);
    strcat(ord, name);
    strcat(ord, s_szOrdnanceDir);
    SaveRoster(sea, &m_rosters[0]);
    SaveRoster(sub, &m_rosters[1]);
    SaveRoster(air, &m_rosters[2]);
    SaveRoster(land, &m_rosters[3]);
    SaveRoster(ord, &m_rosters[4]);
}

// ---------------------------------------------------------------------------------------
// CUnitsRoster
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x100123b0
CUnitsRoster::CUnitsRoster()
{
}

// FUNCTION: SIMDATA 0x100123f0
CUnitsRoster::~CUnitsRoster()
{
    ClearTypeIDVector(&m_countries);
}

// Byte-identical to CCargoList::Clear (Equipment.cpp); /OPT:ICF keeps that copy (both names
// are exported at 0x10005600).
void CUnitsRoster::Clear()
{
    ClearTypeIDVector(&m_countries);
}

// FUNCTION: SIMDATA 0x10012420
CCountry *CUnitsRoster::FindCountryByName(char *name)
{
    STAB_RETV(!name, 0) long hash = HashName(name);   // MIS-06
    for (int i = 0; i < m_countries.size(); i++)
    {
        CCountry *c = (CCountry *)m_countries[i];
        if (hash == c->m_nNameHash && !strcmp(name, c->m_szName))
            return c;
    }
    return 0;
}

// FUNCTION: SIMDATA 0x100124d0
void CUnitsRoster::Save()
{
    for (int i = 0; i < m_countries.size(); i++)
    {
        CCountry *c = (CCountry *)m_countries[i];
        c->Save(c->m_szName);
    }
}

// Connects every roster class to its platform (unit class definition) by name and type; a
// missing platform is reported through the game's message callback.
// FUNCTION: SIMDATA 0x10012500
void CUnitsRoster::LinkClassesToPlatforms()
{
    if (!CSimData::ms_pstSimData)
        return;
    for (int i = 0; i < m_countries.size(); i++)
    {
        CCountry *c = (CCountry *)m_countries[i];
        for (int k = 0; k < 4; k++)
        {
            for (int j = 0; j < c->m_rosters[k].size(); j++)
            {
                CClassRoster *r = (CClassRoster *)c->m_rosters[k][j];
                r->m_pPlatform = CSimData::ms_pstSimData->m_platforms.FindPlatform(r->m_szClassName, (EUnitType)r->m_eType);
                if (!r->m_pPlatform && WriteMessage)
                {
                    char msg[256];
                    sprintf(msg, "The unit class %s from country %s not found in the platforms library", r->m_szClassName, c->m_szName);
                    WriteMessage(msg);
                }
            }
        }
        for (int j = 0; j < c->m_rosters[4].size(); j++)
        {
            CClassRoster *r = (CClassRoster *)c->m_rosters[4][j];
            r->m_pPlatform = CSimData::ms_pstSimData->m_platforms.FindOrdnancePlatform(r->m_szClassName, (EUnitType)r->m_eType);
            if (!r->m_pPlatform && WriteMessage)
            {
                char msg[256];
                sprintf(msg, "The ordnance unit class %s from country %s not found in the platforms library", r->m_szClassName, c->m_szName);
                WriteMessage(msg);
            }
        }
    }
}

// FUNCTION: SIMDATA 0x10012650
CName *CUnitsRoster::FindUnitCName(CUnit *unit)
{
    if (!unit->m_pszName)
        return 0;
    CCountry *c = FindCountryByName(unit->m_pszCountry);
    if (!c)
        return 0;
    CClassRoster *r = c->FindClassRosterByName(unit->m_pszClass);
    if (!r)
        return 0;
    for (int i = 0; i < r->m_names.size(); i++)
    {
        CName *n = (CName *)r->m_names[i];
        if (!strcmp(n->m_szName, unit->m_pszName))
            return n;
    }
    return 0;
}

// FUNCTION: SIMDATA 0x10012700
CName *CUnitsRoster::FindUnitCName(CUnit *unit, char *name)
{
    if (unit->m_pszName)
        return FindUnitCName(unit);
    if (!name)
        return 0;
    CCountry *c = FindCountryByName(unit->m_pszCountry);
    if (!c)
        return 0;
    CClassRoster *r = c->FindClassRosterByName(unit->m_pszClass);
    if (!r)
        return 0;
    for (int i = 0; i < r->m_names.size(); i++)
    {
        CName *n = (CName *)r->m_names[i];
        if (!strcmp(n->m_szName, name))
            return n;
    }
    return 0;
}

// FUNCTION: SIMDATA 0x100127b0
CName *CUnitsRoster::FindUnitCNameNotUnique(CUnit *unit)
{
    CCountry *c = FindCountryByName(unit->m_pszCountry);
    if (c)
    {
        CClassRoster *r = c->FindClassRosterByName(unit->m_pszClass);
        if (r && r->m_names.size() > 0)
            return (CName *)r->m_names[0];
    }
    return 0;
}

// FUNCTION: SIMDATA 0x100127f0
CName *CUnitsRoster::FindOrdnanceUnitCName(COrdnanceUnit *unit)
{
    CCountry *c = FindCountryByName(unit->m_pszCountry);
    if (c)
    {
        CClassRoster *r = c->FindClassRosterByName(unit->m_pszClass);
        if (r && r->m_names.size() > 0)
            return (CName *)r->m_names[0];
    }
    return 0;
}

// FUNCTION: SIMDATA 0x10012830
CClassRoster *CUnitsRoster::FindUnitRoster(char *country, char *cls)
{
    CCountry *c = FindCountryByName(country);
    if (!c)
        return 0;
    return c->FindClassRosterByName(cls);
}

// FUNCTION: SIMDATA 0x10012850
CClassRoster *CUnitsRoster::FindUnitRoster(CUnit *unit)
{
    CCountry *c = FindCountryByName(unit->m_pszCountry);
    if (!c)
        return 0;
    return c->FindClassRosterByName(unit->m_pszClass);
}

// FUNCTION: SIMDATA 0x10012880
CClassRoster *CUnitsRoster::FindOrdnanceUnitRoster(COrdnanceUnit *unit)
{
    CCountry *c = FindCountryByName(unit->m_pszCountry);
    if (!c)
        return 0;
    return c->FindClassRosterByName(unit->m_pszClass);
}

// The localized name of a platform class (the class name itself when there is none).
// FUNCTION: SIMDATA 0x100128b0
char *CDisplayNames::GetDisplayName(char *name, EUnitType type)
{
    if ((IsSurfaceType(type) || IsSubmarineType(type)) && m_apNames[0])
        return m_apNames[0]->GetPrivateProfileStringPtr(s_szNames, name, name);
    if (IsAirType(type) && m_apNames[1])
        return m_apNames[1]->GetPrivateProfileStringPtr(s_szNames, name, name);
    if (IsLandType(type) && m_apNames[2])
        return m_apNames[2]->GetPrivateProfileStringPtr(s_szNames, name, name);
    if (IsOrdnanceType(type) && m_apNames[3])
        return m_apNames[3]->GetPrivateProfileStringPtr(s_szNames, name, name);
    if (type >= 500 && type <= 501 && m_apNames[4])
        return m_apNames[4]->GetPrivateProfileStringPtr(s_szNames, name, name);
    return name;
}

// FUNCTION: SIMDATA 0x100129a0
char *GetDisplayName(char *name, EUnitType type)
{
    if (!CSimData::ms_pstSimData)
        return name;
    return CSimData::ms_pstSimData->m_names.GetDisplayName(name, type);
}

// FUNCTION: SIMDATA 0x100129d0
// CName `vector deleting destructor'
// FUNCTION: SIMDATA 0x10012a60
// CClassRoster `vector deleting destructor'
// FUNCTION: SIMDATA 0x10012b40
// CCountry `vector deleting destructor'
// FUNCTION: SIMDATA 0x10012bb0
// CUnitsRoster `vector deleting destructor'

// A class file Data\Roster\<country>\<kind>\<class>.cfg: ClassName, UnitType, AppearanceDate,
// DisappearanceDate, DisplayName and the names [Unit 1], [Unit 2], ... (Name, DOC = date of
// commission, DOD = date of decommission).
// FUNCTION: SIMDATA 0x10012c60
void CClassRoster::Load(void *f, char *sec)
{
    m_szClassName = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "ClassName", 0));
    m_eType = Ini(f)->GetPrivateProfileInt(sec, "UnitType", 0);
    m_nAppearanceDate = Ini(f)->GetPrivateProfileInt(sec, "AppearanceDate", 19380101);
    m_nDisappearanceDate = Ini(f)->GetPrivateProfileInt(sec, "DisappearanceDate", 19451231);
    m_szDisplayName = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "DisplayName", 0));
    m_nNameHash = m_szClassName ? HashName(m_szClassName) : 0;

    char key[256];
    sprintf(key, "Unit %d", 1);
    if (Ini(f)->SectionExists(key))
    {
        TVector<void *> *v = &m_names;
        int i = 1;
        do
        {
            CName *n = new CName;
            n->Load(f, key);
            v->push_back((void *&)n);
            sprintf(key, "Unit %d", ++i);
        } while (Ini(f)->SectionExists(key));
    }
}

// Collects the classes of the given type (all kinds) into `out`; returns the first one.
// FUNCTION: SIMDATA 0x10012de0
CClassRoster *CCountry::FindClassRosterByType(EUnitType type, TVector<void *> &out)
{
    for (int k = 0; k < 5; k++)
    {
        for (int i = 0; i < m_rosters[k].size(); i++)
        {
            CClassRoster *r = (CClassRoster *)m_rosters[k][i];
            if (type == r->m_eType)
                out.push_back((void *&)r);
        }
    }
    if (out.size() > 0)
        return (CClassRoster *)out[0];
    return 0;
}

// Every <dir>/*.cfg is one unit class.
// FUNCTION: SIMDATA 0x10012ef0
void CCountry::LoadRoster(char *dir, TVector<void *> *list)
{
    char mask[256] = "";
    char file[256] = "";
    STAB_RET(strlen(dir) + 2 + strlen(s_szCfgExt) >= 256) strcpy(mask, dir);   // MIS-25: mask[256]
    strcat(mask, "\\*");
    strcat(mask, s_szCfgExt);
    _finddata_t fd;
    long h = _findfirst(mask, &fd);
    if (h == -1)
    {
        _findclose(h);
        return;
    }
    do
    {
        if (STAB_SEL(!(fd.attrib & _A_SUBDIR) && strcmp(fd.name, ".") && strcmp(fd.name, "..") && strlen(dir) + 1 + strlen(fd.name) < 256, !(fd.attrib & _A_SUBDIR) && strcmp(fd.name, ".") && strcmp(fd.name, "..")))   // MIS-25: file[256]
        {
            strcpy(file, dir);
            strcat(file, "\\");
            strcat(file, fd.name);
            FILE *fp = fopen(file, "rt");
            if (fp)
            {
                fclose(fp);
                CIniFile ini(file, false);
                CClassRoster *r = new CClassRoster;
                r->m_pCountry = this;
                r->Load(&ini, "UnitClass");
                list->push_back((void *&)r);
            }
        }
    } while (_findnext(h, &fd) == 0); STAB_DO(_findclose(h))     // MIS-24: the find handle
}

// FUNCTION: SIMDATA 0x10013160
void CCountry::Load(char *name)
{
    char air[256] = "";
    char land[256] = "";
    char sea[256] = "";
    char sub[256] = "";
    char ord[256] = "";
    STAB_RET(strlen(s_szRosterDir) + strlen(name) + strlen(s_szSubmarineDir) >= 256) strcpy(sea, s_szRosterDir);   // MIS-25: the 256-byte folder paths (Submarine is the longest)
    strcat(sea, name);
    strcat(sea, s_szSeaDir);
    strcpy(sub, s_szRosterDir);
    strcat(sub, name);
    strcat(sub, s_szSubmarineDir);
    strcpy(air, s_szRosterDir);
    strcat(air, name);
    strcat(air, s_szAirDir);
    strcpy(land, s_szRosterDir);
    strcat(land, name);
    strcat(land, s_szLandDir);
    strcpy(ord, s_szRosterDir);
    strcat(ord, name);
    strcat(ord, s_szOrdnanceDir);
    LoadRoster(sea, &m_rosters[0]);
    LoadRoster(sub, &m_rosters[1]);
    LoadRoster(air, &m_rosters[2]);
    LoadRoster(land, &m_rosters[3]);
    LoadRoster(ord, &m_rosters[4]);
}

// Every sub-directory of Data\Roster\ is one country.
// FUNCTION: SIMDATA 0x100134c0
void CUnitsRoster::Load()
{
    char mask[256] = "";
    strcpy(mask, s_szRosterDir);
    strcat(mask, "*");
    _finddata_t fd;
    long h = _findfirst(mask, &fd);
    if (h == -1)
    {
        _findclose(h);
        return;
    }
    do
    {
        if ((fd.attrib & _A_SUBDIR) && strcmp(fd.name, ".") && strcmp(fd.name, ".."))
        {
            CCountry *c = new CCountry(fd.name);
            c->Load(fd.name);
            m_countries.push_back((void *&)c);
        }
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
}

// qsort order of the classes of a kind (as ComparePlatforms in Platforms.cpp).
// FUNCTION: SIMDATA 0x10013610
static int __cdecl CompareRosters(void const *a, void const *b)
{
    int t1 = (*(CClassRoster **)a)->m_eType;
    int c1 = GetTypeCategory(t1);
    int t2 = (*(CClassRoster **)b)->m_eType;
    int c2 = GetTypeCategory(t2);
    if (c1 == c2)
    {
        if (t1 == t2)
            return strcmp(CSimData::ms_pstSimData->m_names.GetDisplayName((*(CClassRoster **)a)->m_szClassName, (EUnitType)(*(CClassRoster **)a)->m_eType),
                          CSimData::ms_pstSimData->m_names.GetDisplayName((*(CClassRoster **)b)->m_szClassName, (EUnitType)t2));
        if (IsSubmarineType(t1))
            return s_aSubmarineOrder[t1 - 100] - s_aSubmarineOrder[t2 - 100];
        if (IsSurfaceType(t1))
            return s_aSurfaceOrder[t1] - s_aSurfaceOrder[t2];
        // FITTED: IsLandType(t1) written out.  The original inlines IsLandType here (no out-of-line
        // IsLandType COMDAT in the image); cl inlines only the first two predicates of this chain.
        if (t1 >= 300 && t1 <= 306)
            return s_aLandOrder[t1 - 300] - s_aLandOrder[t2 - 300];
        if (IsAirType(t1))
            return s_aAirOrder[t1 - 200] - s_aAirOrder[t2 - 200];
        if (IsOrdnanceType(t1))
            return s_aOrdnanceOrder[t1 - 400] - s_aOrdnanceOrder[t2 - 400];
        return strcmp(CSimData::ms_pstSimData->m_names.GetDisplayName((*(CClassRoster **)a)->m_szClassName, (EUnitType)(*(CClassRoster **)a)->m_eType),
                      CSimData::ms_pstSimData->m_names.GetDisplayName((*(CClassRoster **)b)->m_szClassName, (EUnitType)t2));
    }
    return s_aCategoryOrder[c1] - s_aCategoryOrder[c2];
}

// FUNCTION: SIMDATA 0x100137e0
void CUnitsRoster::SortRoster()
{
    if (!CSimData::ms_pstSimData)
        return;
    for (int i = 0; i < m_countries.size(); i++)
    {
        CCountry *c = (CCountry *)m_countries[i];
        for (int k = 0; k < 5; k++)
            qsort(c->m_rosters[k].m_data, c->m_rosters[k].m_size, sizeof(void *), CompareRosters);
    }
}
