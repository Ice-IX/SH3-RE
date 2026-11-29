// UnitNames.cpp -- unit names in use: sNameInfo (name, class and roster of a unit), the plain
// list CUnitNamesList and the std::multimap based CUnitNamesMap / CUsedNamesMap (keyed by the name
// hash), which hands out the next free "<DisplayName>#<n>" name of a class.
//
// The std::multimap<long, sNameInfo *> internals (_Tree members, the length_error/out_of_range
// helpers and their deleting destructors) are compiler-generated COMDATs first used here;
// their try/catch blocks (_Buynode) compile without /EHsc (C4530 only), as in the original.
#include "StdAfx.h"
#include "../Kernel/EngOperators.h"
#include "SimExternalData.h"
// <map> is included by the TUs that use it, not by StdAfx.h: inside the PCH, logic_error::what
// was compiled before basic_string::c_str (a call through the 68th import instead of the
// original's inlined c_str) and the head-node _Buynode() came after the value _Buynode
// (re/docs/simdata.md, "Fourth pass").  CUnitNamesMap's name table (SimData.h declares it):
#include <map>
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif
class TNamesMap : public std::multimap<long, sNameInfo *> { SH3_STL_PAD };

int HashCountryName(char *s);   // Sides.cpp (h = h * 33 + c)

// FUNCTION: SIMDATA 0x1000b8c0
// std::logic_error::what (<stdexcept>, c_str inlined): the first function of this object, because
// <map> is included here, outside the precompiled header (re/docs/simdata.md, "Fourth pass")
#include "../Stability/Stability.h"

// ---------------------------------------------------------------------------------------
// sNameInfo
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x1000b8d0
sNameInfo::sNameInfo()
{
    m_szName = 0;
    m_szClass = 0;
    m_pRoster = 0;
    m_eType = (EUnitType)-1;
    m_pData = 0;
    m_nHash = 0;
    m_nClassHash = 0;
}

// FUNCTION: SIMDATA 0x1000b8f0
sNameInfo::~sNameInfo()
{
    if (m_szName)
        EngFree(m_szName);
    if (m_szClass)
        EngFree(m_szClass);
}

// FUNCTION: SIMDATA 0x1000b920
bool CUsedNamesMap::NamesAvailable(CClassRoster *roster, long date)
{
    if (roster->m_nAppearanceDate <= date && roster->m_nDisappearanceDate >= date)
        return true;
    return false;
}

// FUNCTION: SIMDATA 0x1000b940
// std::_Tree<...>::_Max

// FUNCTION: SIMDATA 0x1000b960
// std::_Tree<...>::_Rrotate

// FUNCTION: SIMDATA 0x1000b9c0
// std::_Tree_nod<...>::_Node::_Node

// FUNCTION: SIMDATA 0x1000ba00
// std::logic_error scalar deleting destructor

// FUNCTION: SIMDATA 0x1000ba40
// std::length_error scalar deleting destructor

// FUNCTION: SIMDATA 0x1000ba70
// std::out_of_range scalar deleting destructor

// FUNCTION: SIMDATA 0x1000baa0
sNameInfo::sNameInfo(char *name, char *cls, CClassRoster *roster, EUnitType type, void *data)
{
    m_szName = StrDup(name);
    m_szClass = StrDup(cls);
    m_pRoster = roster;
    m_eType = type;
    m_pData = data;
    m_nHash = m_szName ? HashName(m_szName) : 0;
    m_nClassHash = STAB_SEL(m_szName && cls ? HashName(cls) : 0, m_szName ? HashName(cls) : 0);   // MIS-06: a destroyed unit without Class
}

// ---------------------------------------------------------------------------------------
// CUnitNamesList
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x1000bb30
void CUnitNamesList::Clear()
{
    for (int i = 0; i < m_names.size(); i++) {
        sNameInfo *info = m_names[i];
        if (info)
            delete info;
    }
    m_names.clear();
}

// FUNCTION: SIMDATA 0x1000bba0
bool CUnitNamesList::IsUnitInList(char *name)
{
    long h = HashName(name);
    for (int i = 0; i < m_names.size(); i++) {
        if (h == m_names[i]->m_nHash)
            return true;
    }
    return false;
}

// FUNCTION: SIMDATA 0x1000bbf0
void CUnitNamesList::RemoveUnit(char *name)
{
    long h = HashName(name);
    for (int i = 0; i < m_names.size(); i++) {
        sNameInfo *info = m_names[i];
        if (h == info->m_nHash && !strcmp(info->m_szName, name)) {
            delete info;
            m_names.erase(i);
            return;
        }
    }
}

// FUNCTION: SIMDATA 0x1000bd10
// std::_Tree<...>::_Lrotate

// FUNCTION: SIMDATA 0x1000bd70
CUnitNamesList::CUnitNamesList()
{
    Clear();
}

// FUNCTION: SIMDATA 0x1000bdc0
long CUnitNamesList::GetTypeID()
{
    return 0x20000051;
}

// FUNCTION: SIMDATA 0x1000bdd0
bool CUnitNamesList::IsType(long id)
{
    return id == 0x20000051 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x1000bdf0
CUnitNamesList::~CUnitNamesList()
{
    Clear();
}

// FUNCTION: SIMDATA 0x1000be20
void CUnitNamesList::AddUnit(char *name, char *cls, CClassRoster *roster, EUnitType type, void *data)
{
    m_names.push_back(new sNameInfo(name, cls, roster, type, data));
}

// FUNCTION: SIMDATA 0x1000be90
// std::_Tree<...>::_Erase

// FUNCTION: SIMDATA 0x1000bee0
// std::_Tree<...>::_Buynode() (head node)

// FUNCTION: SIMDATA 0x1000bf90
// std::_Tree<...>::_Buynode(...)

// FUNCTION: SIMDATA 0x1000c0e0
// std::_Tree<...>::erase(iterator)

// FUNCTION: SIMDATA 0x1000c380
// std::logic_error::~logic_error

// FUNCTION: SIMDATA 0x1000c400
// std::_Tree<...>::find

// FUNCTION: SIMDATA 0x1000c470
// std::_Tree<...>::erase(iterator, iterator)

// FUNCTION: SIMDATA 0x1000c530
// std::_Tree<...>::_Insert

// ---------------------------------------------------------------------------------------
// CUnitNamesMap, CUsedNamesMap
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x1000c6f0
void CUnitNamesMap::Clear()
{
    for (TNamesMap::iterator it = m_pMap->begin(); it != m_pMap->end(); ++it) {
        sNameInfo *info = (*it).second;
        if (info)
            delete info;
    }
    m_pMap->clear();
}

// FUNCTION: SIMDATA 0x1000c780
bool CUnitNamesMap::IsUnitInList(char *name)
{
    long h = HashName(name);
    TNamesMap::iterator it = m_pMap->find(h); STAB_DO(while (it != m_pMap->end() && (*it).first == h && (*it).second && (*it).second->m_szName && strcmp((*it).second->m_szName, name)) ++it; if (it != m_pMap->end() && (*it).first != h) it = m_pMap->end())   // MIS-30: the entry with this name, not only this hash
    if (it == m_pMap->end())
        return false;
    return true;
}

// FUNCTION: SIMDATA 0x1000c7d0
void CUnitNamesMap::RemoveUnit(char *name)
{
    long h = HashName(name);
    TNamesMap::iterator it = m_pMap->find(h); STAB_DO(while (it != m_pMap->end() && (*it).first == h && (*it).second && (*it).second->m_szName && strcmp((*it).second->m_szName, name)) ++it; if (it != m_pMap->end() && (*it).first != h) it = m_pMap->end())   // MIS-30: remove the entry with this name, not another with the same hash
    if (it != m_pMap->end()) {
        sNameInfo *info = (*it).second;
        if (info)
            delete info;
        m_pMap->erase(it);
    }
}

// "<DisplayName>#<n>" with n one above the highest number in use for the class.
// FUNCTION: SIMDATA 0x1000c860
void CUsedNamesMap::GetUnitAvailableName(CClassRoster *roster, char *out)
{
    if (!roster->m_szClassName || !out || !roster->m_szDisplayName)
        return;
    int max = 0;
    int len = strlen(roster->m_szDisplayName);
    long h = HashCountryName(roster->m_szClassName);
    for (TNamesMap::iterator it = m_pMap->begin(); it != m_pMap->end(); ++it) {
        sNameInfo *info = (*it).second;
        if (h == info->m_nClassHash && info->m_eType == roster->m_eType &&
            !strncmp(info->m_szName, roster->m_szDisplayName, len)) {
            char *p = info->m_szName + len;
            if (*p != '#')
                continue;
            int n = atoi(p + 1);
            if (max < n)
                max = n;
        }
    }
    sprintf(out, "%s%c%d", roster->m_szDisplayName, '#', max + 1);
}

// FUNCTION: SIMDATA 0x1000c950
// std::map<...>::insert(value_type const &)

static char s_szName[512];

// A free name for a new unit of `roster`'s class on `date` (0 when the class is not in service
// then, or no name is left).  The result lives in a static buffer.
// FUNCTION: SIMDATA 0x1000c9c0
char *CUsedNamesMap::GetNextAvailableName(CClassRoster *roster, long date)
{
    STAB_RETV(!roster, 0) if (roster->m_nAppearanceDate <= date && roster->m_nDisappearanceDate >= date) {   // MIS-16 (SimData part): no roster, no name
        s_szName[0] = 0; STAB_DO(if (roster->m_szDisplayName && strlen(roster->m_szDisplayName) > sizeof s_szName - 13) { char big[0x2c00]; big[0] = 0; GetUnitAvailableName(roster, big); if (strlen(big) >= sizeof s_szName) return 0; strcpy(s_szName, big); return strlen(s_szName) > 1 ? s_szName : 0; })   // MIS-25: a long DisplayName is built aside; a name that does not fit s_szName is none
        GetUnitAvailableName(roster, s_szName);
        return strlen(s_szName) > 1 ? s_szName : 0;
    }
    return 0;
}

// FUNCTION: SIMDATA 0x1000ca10
void CUnitNamesMap::AddUnit(char *name, char *cls, CClassRoster *roster, EUnitType type, void *data)
{
    sNameInfo *info = new sNameInfo(name, cls, roster, type, data);
    m_pMap->insert(TNamesMap::value_type(info->m_nHash, info));
}

// Marks as used the names of every unit of a mission (groups and single units) and of the units
// destroyed so far, so random groups never duplicate a ship name.
// FUNCTION: SIMDATA 0x1000ca70
void CUsedNamesMap::FillFromMission(CMission *mission)
{
    int i;
    for (i = 0; i < mission->m_groups.size(); i++) {
        CUnitGroup *group = mission->m_groups[i];
        for (int j = 0; j < group->m_units.size(); j++) {
            CUnit *unit = group->m_units[j];
            CClassRoster *roster = CSimData::ms_pstSimData->m_roster.FindUnitRoster(unit);
            AddUnit(unit->m_pszName, unit->m_pszClass, roster, (EUnitType)unit->m_eType, 0);
        }
    }
    for (i = 0; i < mission->m_units.size(); i++) {
        CUnit *unit = mission->m_units[i];
        CClassRoster *roster = CSimData::ms_pstSimData->m_roster.FindUnitRoster(unit);
        AddUnit(unit->m_pszName, unit->m_pszClass, roster, (EUnitType)unit->m_eType, 0);
    }
    for (TNamesMap::iterator it = mission->m_destroyedNames.m_pMap->begin();
         it != mission->m_destroyedNames.m_pMap->end(); ++it) {
        sNameInfo *info = (*it).second;
        AddUnit(info->m_szName, info->m_szClass, info->m_pRoster, info->m_eType, 0);
    }
}

// FUNCTION: SIMDATA 0x1000ccf0
void CUsedNamesMap::FillFromMissionWithOrdnance(CMission *mission)
{
    FillFromMission(mission);
    for (int i = 0; i < mission->m_ordnance.size(); i++) {
        COrdnanceUnit *unit = mission->m_ordnance[i];
        CClassRoster *roster = CSimData::ms_pstSimData->m_roster.FindOrdnanceUnitRoster(unit); STAB_DO(if (!roster) continue)   // MIS-09: unknown ordnance class
        AddUnit(unit->m_pszName, roster->m_szClassName, roster, (EUnitType)unit->m_eType, 0);
    }
}

// FUNCTION: SIMDATA 0x1000cdd0
CUnitNamesMap::CUnitNamesMap()
{
    m_pMap = new TNamesMap;
}

// FUNCTION: SIMDATA 0x1000ce20
CUnitNamesMap::~CUnitNamesMap()
{
    Clear();
    delete m_pMap;
}
