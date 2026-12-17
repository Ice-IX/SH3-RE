// Mission.cpp -- CMission: a mission file (groups, units, random groups, map notes and zones,
// objectives, triggers, events, ordnance) and its loading, saving, lookup and editing.
// The inline default constructors of the trigger and event classes are first used (and so
// emitted) here.
#include "StdAfx.h"
#include "SimExternalData.h"
// <map> outside the PCH (see UnitNames.cpp)
#include "NamesMap.h"   // TNamesMap (with <map>)
#include "../Stability/Stability.h"
#include "../Stability/StabLog.h"   // BROKEN-FILES
STAB_SWITCH(CheckBrokenFiles, 1)     // BROKEN-FILES: a broken .mis is not taken (Deserialize)
#include "SimDataIni.h"   // Ini

// 0x1001a8f8: 36 bytes of plain .rdata ahead of Mission.obj's literals (0.0, 500.0, 0, 0, 5.0, 5.0,
// 90.0, 0, 0 as floats).  Nothing references them; an unused table with external linkage
// (/OPT:REF cannot drop plain .rdata).  Name and meaning unknown: 500/90 are the altitude/speed
// AddUnitsToGroupFromRandomEntry gives aircraft, 5.0 the default wind speed.
extern const float g_afMissionDefaults[9] = { 0.0f, 500.0f, 0.0f, 0.0f, 5.0f, 5.0f, 90.0f, 0.0f, 0.0f };

// FUNCTION: SIMDATA 0x100062c0
void CMission::Clear()
{
    m_nStartMonth = 1;
    m_nStartDay = 1;
    m_nStartHour = 0;
    m_nStartMinute = 0;
    m_szTitle[0] = 0;
    m_szBriefing[0] = 0;
    m_bMultiplayer = 0;
    m_nMissionDataType = 0;
    m_nFog = 0;
    m_nFogRand = 0;
    m_nClouds = 0;
    m_nCloudsRand = 0;
    m_nPrecipitation = 0;
    m_nPrecipitationRand = 0;
    m_nWindHeading = 0;
    m_nWindRand = 0;
    m_bSeaType = 0;
    m_nStartYear = 1940;
    m_fWindSpeed = 5.0f;
    m_nWeatherInterval = 5;
    ClearTypeIDVector(&m_typeIDs27cc);
    ClearTypeIDVector(&m_typeIDs27dc);
    ClearTypeIDVector((TVector<void *> *)&m_objectives);
    ClearTypeIDVector((TVector<void *> *)&m_triggers);
    ClearTypeIDVector((TVector<void *> *)&m_events);
    ClearTypeIDVector((TVector<void *> *)&m_units);
    ClearTypeIDVector((TVector<void *> *)&m_groups);
    ClearTypeIDVector((TVector<void *> *)&m_randomGroups);
    ClearTypeIDVector((TVector<void *> *)&m_ordnance);
    m_usedNames.Clear();
    m_destroyedNames.Clear();
    CSimData::ms_pstSimData->m_pIDManager->Reset();
}

// FUNCTION: SIMDATA 0x100063e0
bool CMission::Serialize(char const *file)
{
    if (!file)
        return false;
    CIniFile ini(file, false);
    ini.Empty();
    Save(&ini, "Mission");
    ini.SaveFile(true);
    return true;
}

// FUNCTION: SIMDATA 0x10006450
bool CMission::SerializeLayer(char const *file, EEditedLayer layer)
{
    if (!file)
        return false;
    CIniFile ini(file, false);
    ini.Empty();
    SaveLayer(&ini, "Mission", layer);
    ini.SaveFile(true);
    return true;
}

// The names of units already sunk in the campaign ([DestroyedUnit n]: Name, Class, Country, Type),
// so that a sunk ship's name is not reused.
// FUNCTION: SIMDATA 0x100064c0
void CMission::LoadDestroyedNames(CIniFile *ini)
{
    char sec[512] = "";
    CUnitNamesMap *names = &m_destroyedNames;
    names->Clear();
    sprintf(sec, "DestroyedUnit %d", 1);
    if (ini->SectionExists(sec)) {
        int n = 1;
        do {
            char *name = ini->GetPrivateProfileStringPtr(sec, "Name", 0);
            char *cls = ini->GetPrivateProfileStringPtr(sec, "Class", 0);
            char *country = ini->GetPrivateProfileStringPtr(sec, "Country", 0);
            CClassRoster *roster = CSimData::ms_pstSimData->m_roster.FindUnitRoster(country, cls);
            names->AddUnit(name, cls, roster, (EUnitType)ini->GetPrivateProfileInt(sec, "Type", -1), 0);
            sprintf(sec, "DestroyedUnit %d", ++n);
        } while (ini->SectionExists(sec));
    }
}

// (0x100065f0 is the out-of-line copy of SimExternalData.h's inline IsOrdnanceType(int),
// called from Platforms.cpp and UnitsRoster.cpp.)

// FUNCTION: SIMDATA 0x10006610
// std::_Tree<...>::_Min (CUnitNamesMap's multimap)

// FUNCTION: SIMDATA 0x10006630
CMEditorParams::CMEditorParams()
{
    m_fInitLatOff = 0;
    m_fInitLongOff = 0;
    m_nZoomIndex = 0;
}

// FUNCTION: SIMDATA 0x10006650
CMEditorParams::~CMEditorParams()
{
}

// FUNCTION: SIMDATA 0x100066c0
CUsedNamesMap::CUsedNamesMap()
{
}

// FUNCTION: SIMDATA 0x100066d0
CUsedNamesMap::~CUsedNamesMap()
{
}

// FUNCTION: SIMDATA 0x10006660
// CMEditorParams vector deleting destructor

// ---------------------------------------------------------------------------------------
// Default constructors of the trigger classes
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x100066e0
CTrigReach::CTrigReach()
    : CTrigger(0, (ETrigger)0)
{
    m_szZone = 0;
}

// FUNCTION: SIMDATA 0x10006710
CTrigTime::CTrigTime()
    : CTrigger(0, (ETrigger)1)
{
    m_nTime = 0;
    m_unused_28 = 0;
    m_unused_24 = 0;
}

// FUNCTION: SIMDATA 0x10006750
CTrigObjective::CTrigObjective()
    : CTrigger(0, (ETrigger)2)
{
    m_szObjective = 0;
    m_nObjState = 0;
}

// FUNCTION: SIMDATA 0x10006780
CTrigUnitDestroyed::CTrigUnitDestroyed()
    : CTrigger(0, (ETrigger)3)
{
    m_szUnit = 0;
}

// FUNCTION: SIMDATA 0x100067b0
CTrigClassDestroyed::CTrigClassDestroyed()
    : CTrigger(0, (ETrigger)4)
{
    m_szClass = 0;
    m_nCount = 1;
    m_nDestroyed = 0;
}

// FUNCTION: SIMDATA 0x100067f0
CTrigTonnage::CTrigTonnage()
    : CTrigger(0, (ETrigger)5)
{
    m_nTonnage = 1;
    m_nCurTonnage = 0;
    m_nTonnageType = 0;
}

// ---------------------------------------------------------------------------------------
// CEventMessage
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10006830
CEventMessage::CEventMessage()
    : CEvent(0, (EEvent)0)
{
    m_pszTarget = 0;
    m_bRepeated = false;
    m_bCritical = false;
}

// FUNCTION: SIMDATA 0x10006860
CEventMessage::CEventMessage(CEventMessage *o)
    : CEvent(o)
{
    m_pszTarget = StrDup(o->m_pszTarget);
    m_bRepeated = o->m_bRepeated;
    m_bCritical = o->m_bCritical;
}

// FUNCTION: SIMDATA 0x100068a0
CEventMessage::~CEventMessage()
{
    if (m_pszTarget)
        EngFree(m_pszTarget);
}

// FUNCTION: SIMDATA 0x100068d0
long CEventMessage::GetTypeID()
{
    return 0x20004001;
}

// FUNCTION: SIMDATA 0x100068e0
bool CEventMessage::IsType(long id)
{
    return id == 0x20004001 || id == 0x20004000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x10006910
// CEventMessage vector deleting destructor

// ---------------------------------------------------------------------------------------
// CEventUpdObj, CEventUpdInst
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x100069c0
CEventUpdObj::CEventUpdObj()
    : CEvent(0, (EEvent)1)
{
    m_pszTarget = 0;
    m_nCmd = 0;
}

// FUNCTION: SIMDATA 0x100069f0
CEventUpdObj::CEventUpdObj(CEventUpdObj *o)
    : CEvent(o)
{
    m_pszTarget = StrDup(o->m_pszTarget);
    m_nCmd = o->m_nCmd;
}

// FUNCTION: SIMDATA 0x10006a30
CEventUpdObj::~CEventUpdObj()
{
    if (m_pszTarget)
        EngFree(m_pszTarget);
}

// FUNCTION: SIMDATA 0x10006a60
long CEventUpdObj::GetTypeID()
{
    return 0x20004002;
}

// FUNCTION: SIMDATA 0x10006a70
bool CEventUpdObj::IsType(long id)
{
    return id == 0x20004002 || id == 0x20004000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x10006aa0
// CEventUpdObj vector deleting destructor

// FUNCTION: SIMDATA 0x10006b50
CEventUpdInst::CEventUpdInst()
    : CEvent(0, (EEvent)2)
{
    m_pszTarget = 0;
    m_nCmd = 0;
}

// FUNCTION: SIMDATA 0x10006b80
CEventUpdInst::CEventUpdInst(CEventUpdInst *o)
    : CEvent(o)
{
    m_pszTarget = StrDup(o->m_pszTarget);
    m_nCmd = o->m_nCmd;
}

// FUNCTION: SIMDATA 0x10006bc0
CEventUpdInst::~CEventUpdInst()
{
    if (m_pszTarget)
        EngFree(m_pszTarget);
}

// FUNCTION: SIMDATA 0x10006bf0
long CEventUpdInst::GetTypeID()
{
    return 0x20004003;
}

// FUNCTION: SIMDATA 0x10006c00
bool CEventUpdInst::IsType(long id)
{
    return id == 0x20004003 || id == 0x20004000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x10006c30
// CEventUpdInst vector deleting destructor

// FUNCTION: SIMDATA 0x10006ce0
// CEventUpdObj vector deleting destructor, adjustor {8}

// FUNCTION: SIMDATA 0x10006cf0
// CEventUpdInst vector deleting destructor, adjustor {8}

// FUNCTION: SIMDATA 0x10006d00
// CEventMessage vector deleting destructor, adjustor {8}

// ---------------------------------------------------------------------------------------
// CMission
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10006d10
CMission::CMission()
{
    Clear();
}

// FUNCTION: SIMDATA 0x10006f20
CMission::~CMission()
{
    Clear();
}

// BROKEN-FILES ([Stability] CheckBrokenFiles, docs/stability/GAMEPLAY_FIXES.md): a mission file the reader must not
// take.  Every mission file the game, the mission editor or the shipped data has (45 stock, 238 GWX, 22 OneAlex
// files checked) has a [Mission] section and ends with [EditorParams], which CMission::Serialize and every
// SerializeLayer write last (CMEditorParams::Save adds the section even when its values are 0).  A file cut short
// lacks [EditorParams]; random bytes or another kind of file lack [Mission]; a missing file has neither.
static bool StabMissionFileOk(CIniFile *ini, char const *file)
{
    FILE *f = fopen(file, "rb");
    if (!f) {
        StabBrokenFileLog(file, "the mission file is missing or cannot be read; read as an empty mission (header "
                          "defaults, no units), as the game reads a missing file");
        return false;
    }
    fclose(f);
    if (!ini->SectionExists("Mission")) {
        StabBrokenFileLog(file, "no [Mission] section: not a mission file or garbled; read as an empty mission "
                          "(header defaults, no units), as the game reads a missing file");
        return false;
    }
    if (!ini->SectionExists("EditorParams")) {
        StabBrokenFileLog(file, "no [EditorParams] section, the last section of every mission file: the file is "
                          "cut short; read as an empty mission (header defaults, no units), as the game reads a "
                          "missing file");
        return false;
    }
    return true;
}

// FUNCTION: SIMDATA 0x10006ff0
bool CMission::Deserialize(char const *file)
{
    if (!file)
        return false;
    CIniFile ini(file, false);
    bool ok = true;
    if (STAB_FIX(CheckBrokenFiles) && !StabMissionFileOk(&ini, file)) {   // BROKEN-FILES: nothing of a broken file
        CIniFile none;                                                     // is taken: the missing-file path
        Load(&none, "Mission");
        ok = false;                                                         // (no caller tests the result)
    } else
        Load(&ini, "Mission");
    for (int i = 0; i < m_groups.size(); i++)
        m_groups[i]->UpdateUnitsReferences();
    m_usedNames.FillFromMission(this);
    return ok;
}

// ---------------------------------------------------------------------------------------
// Save helpers: one "<Kind> <n>" section per object
// ---------------------------------------------------------------------------------------

#define SAVE_LIST(fmt)                                    \
    {                                                           \
        char sec[512] = "";                                     \
        for (int i = 0; i < v->size(); i++) {                   \
            sprintf(sec, fmt, i + 1);                           \
            ((CTypeID *)(*v)[i])->Save(ini, sec);               \
        }                                                       \
    }

// FUNCTION: SIMDATA 0x10007080
void CMission::SaveGroups(CIniFile *ini, TVector<void *> *v) SAVE_LIST("Group %d")
// FUNCTION: SIMDATA 0x100070f0
void CMission::SaveUnits(CIniFile *ini, TVector<void *> *v) SAVE_LIST("Unit %d")
// FUNCTION: SIMDATA 0x10007160
void CMission::SaveRandomGroups(CIniFile *ini, TVector<void *> *v) SAVE_LIST("RndGroup %d")
// FUNCTION: SIMDATA 0x100071d0
void CMission::SaveMapNotes(CIniFile *ini, TVector<void *> *v) SAVE_LIST("MapNote %d")
// FUNCTION: SIMDATA 0x10007240
void CMission::SaveMapZones(CIniFile *ini, TVector<void *> *v) SAVE_LIST("MapZone %d")
// FUNCTION: SIMDATA 0x100072b0
void CMission::SaveObjectives(CIniFile *ini, TVector<void *> *v) SAVE_LIST("Objective %d")
// FUNCTION: SIMDATA 0x10007320
void CMission::SaveTriggers(CIniFile *ini, TVector<void *> *v) SAVE_LIST("Trigger %d")
// FUNCTION: SIMDATA 0x10007390
void CMission::SaveEvents(CIniFile *ini, TVector<void *> *v) SAVE_LIST("Event %d")
// FUNCTION: SIMDATA 0x10007400
void CMission::SaveOrdnanceUnits(CIniFile *ini, TVector<void *> *v) SAVE_LIST("OrdnanceUnit %d")

// ---------------------------------------------------------------------------------------
// Units and groups
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10007470
void CMission::DeleteUnit(CUnitGroup *group, CUnit *unit)
{
    int i;
    if (!group) {
        for (i = 0; i < m_units.size(); i++) {
            if (m_units[i] == unit) {
                m_usedNames.RemoveUnit(unit->m_pszName);
                delete unit;
                m_units.erase(i);
                return;
            }
        }
    } else {
        for (i = 0; i < group->m_units.size(); i++) {
            if (group->m_units[i] == unit) {
                m_usedNames.RemoveUnit(unit->m_pszName);
                delete unit;
                group->m_units.erase(i);
                return;
            }
        }
    }
}

// FUNCTION: SIMDATA 0x100075a0
void CMission::RemoveUnit(CUnitGroup *group, CUnit *unit)
{
    int i;
    if (!group) {
        for (i = 0; i < m_units.size(); i++) {
            if (m_units[i] == unit) {
                m_units.erase(i);
                return;
            }
        }
    } else {
        for (i = 0; i < group->m_units.size(); i++) {
            if (group->m_units[i] == unit) {
                group->m_units.erase(i);
                unit->m_pGroup = 0;
                return;
            }
        }
    }
}

// FUNCTION: SIMDATA 0x10007690
void CMission::DeleteGroup(CUnitGroup *group)
{
    if (!group)
        return;
    for (int i = 0; i < m_groups.size(); i++) {
        if (m_groups[i] == group) {
            for (int j = 0; j < group->m_units.size(); j++)
                m_usedNames.RemoveUnit(group->m_units[j]->m_pszName);
            delete group;
            m_groups.erase(i);
            return;
        }
    }
}

// FUNCTION: SIMDATA 0x10007750
void CMission::DeleteRandomGroup(CRandomUnitGroup *group)
{
    if (!group)
        return;
    for (int i = 0; i < m_randomGroups.size(); i++) {
        if (m_randomGroups[i] == group) {
            delete group;
            m_randomGroups.erase(i);
            return;
        }
    }
}

// FUNCTION: SIMDATA 0x100077e0
CUnitGroup *CMission::FindGroupByName(char const *name)
{ STAB_RETV(!name, 0)   // MIS-07: FindGroupByName tested neither side
    for (int i = 0; i < m_groups.size(); i++) {
        if (STAB_SEL(m_groups[i]->m_szName && !strcmp(m_groups[i]->m_szName, name), !strcmp(m_groups[i]->m_szName, name)))   // MIS-07: a group made from a RndGroup without GroupName
            return m_groups[i];
    }
    return 0;
}

// FUNCTION: SIMDATA 0x10007860
CUnit *CMission::FindUnitByName(char const *name, char const *group)
{
    if (!name)
        return 0;
    if (group) {
        CUnitGroup *g = FindGroupByName(group);
        if (!g)
            return 0;
        return g->FindUnitByName(name);
    }
    for (int i = 0; i < m_units.size(); i++) {
        if (STAB_SEL(m_units[i]->m_pszName && !strcmp(m_units[i]->m_pszName, name), !strcmp(m_units[i]->m_pszName, name)))   // MIS-07
            return m_units[i];
    }
    return 0;
}

// FUNCTION: SIMDATA 0x10007910
CUnit *CMission::FindUnitByNameInMission(char const *name)
{
    if (!name)
        return 0;
    int i;
    for (i = 0; i < m_units.size(); i++) {
        if (STAB_SEL(m_units[i]->m_pszName && !strcmp(m_units[i]->m_pszName, name), !strcmp(m_units[i]->m_pszName, name)))   // MIS-07
            return m_units[i];
    }
    for (i = 0; i < m_groups.size(); i++) {
        CUnit *unit = m_groups[i]->FindUnitByName(name);
        if (unit)
            return unit;
    }
    return 0;
}

// ---------------------------------------------------------------------------------------
// Lookup by name
// ---------------------------------------------------------------------------------------

#define FIND_BY_NAME(Type, vec, name)                     \
    {                                                           \
        if (!n)                                                 \
            return 0;                                           \
        for (int i = 0; i < vec.size(); i++) {                  \
            if (STAB_SEL(((Type *)vec[i])->name && !strcmp(((Type *)vec[i])->name, n), !strcmp(((Type *)vec[i])->name, n)))   /* MIS-07: element without its name key */ \
                return (Type *)vec[i];                          \
        }                                                       \
        return 0;                                               \
    }

// FUNCTION: SIMDATA 0x100079d0
CMapZone *CMission::FindMapZoneByName(char const *n) FIND_BY_NAME(CMapZone, m_typeIDs27dc, m_szName)
// FUNCTION: SIMDATA 0x10007a60
CMapNote *CMission::FindMapNoteByName(char const *n) FIND_BY_NAME(CMapNote, m_typeIDs27cc, m_szTitle)
// FUNCTION: SIMDATA 0x10007af0
CRandomUnitGroup *CMission::FindRndGroupByName(char const *n) FIND_BY_NAME(CRandomUnitGroup, m_randomGroups, m_szName)
// FUNCTION: SIMDATA 0x10007b80
CTrigger *CMission::FindTriggerByName(char const *n) FIND_BY_NAME(CTrigger, m_triggers, m_szName)
// FUNCTION: SIMDATA 0x10007c10
CObjective *CMission::FindObjectiveByName(char const *n) FIND_BY_NAME(CObjective, m_objectives, m_szName)
// FUNCTION: SIMDATA 0x10007ca0
CEvent *CMission::FindEventByName(char const *n) FIND_BY_NAME(CEvent, m_events, m_szName)

// FUNCTION: SIMDATA 0x10007d30
CUnit *CMission::FindPlayerUnit()
{
    if (m_bMultiplayer == 1)
        return 0;
    for (int i = 0; i < m_units.size(); i++) {
        CUnit *unit = m_units[i];
        if (unit->m_nCommander == 1)
            return unit;
    }
    return 0;
}

// ---------------------------------------------------------------------------------------
// Delete (destroy and remove from the list)
// ---------------------------------------------------------------------------------------

#define DELETE_OBJ(vec)                             \
    {                                                           \
        for (int i = 0; i < vec.size(); i++) {                  \
            if (vec[i] == p) {                                  \
                delete p;                                       \
                vec.erase(i);                                   \
                return;                                         \
            }                                                   \
        }                                                       \
    }

// FUNCTION: SIMDATA 0x10007d70
void CMission::DeleteNote(CMapNote *p) DELETE_OBJ(m_typeIDs27cc)
// FUNCTION: SIMDATA 0x10007e00
void CMission::DeleteZone(CMapZone *p) DELETE_OBJ(m_typeIDs27dc)
// FUNCTION: SIMDATA 0x10007e90
void CMission::DeleteObjective(CObjective *p) DELETE_OBJ(m_objectives)
// FUNCTION: SIMDATA 0x10007f20
void CMission::DeleteTrigger(CTrigger *p) DELETE_OBJ(m_triggers)
// FUNCTION: SIMDATA 0x10007fb0
void CMission::DeleteEvent(CEvent *p) DELETE_OBJ(m_events)
// FUNCTION: SIMDATA 0x10008040
void CMission::DeleteOrdnanceUnit(COrdnanceUnit *p) DELETE_OBJ(m_ordnance)

// FUNCTION: SIMDATA 0x100080d0
int CMission::GetNumberOfHumanPlayers()
{
    int n = 0;
    int i;
    for (i = 0; i < m_groups.size(); i++) {
        CUnitGroup *g = m_groups[i];
        for (int j = 0; j < g->m_units.size(); j++) {
            if (g->m_units[j]->m_nCommander == 1)
                n++;
        }
    }
    for (i = 0; i < m_units.size(); i++) {
        if (m_units[i]->m_nCommander == 1)
            n++;
    }
    return n;
}

// ---------------------------------------------------------------------------------------
// Date-dependent updates
// ---------------------------------------------------------------------------------------

// On a side-change date (or when forced) every unit, group member and random-group template takes
// its country's default side for `date` (DefSide.cfg).
// FUNCTION: SIMDATA 0x10008140
void CMission::UpdateSides(long date, bool force)
{
    if (!force && !CSimData::ms_pstSimData->m_sides.SideChangedDate(date))
        return;
    int i;
    for (i = 0; i < m_units.size(); i++) {
        CUnit *unit = m_units[i];
        unit->m_nSide = CSimData::ms_pstSimData->m_sides.GetCountryDefSide(unit->m_pszCountry, date);
    }
    for (i = 0; i < m_groups.size(); i++) {
        for (int j = 0; j < m_groups[i]->m_units.size(); j++) {
            CUnit *unit = m_groups[i]->m_units[j];
            unit->m_nSide = CSimData::ms_pstSimData->m_sides.GetCountryDefSide(unit->m_pszCountry, date);
        }
    }
    for (i = 0; i < m_randomGroups.size(); i++) {
        CRandomUnitGroup *group = m_randomGroups[i];
        for (int j = 0; j < group->m_units.size(); j++) {
            CRandomUnit *unit = group->m_units[j];
            unit->m_nSide = CSimData::ms_pstSimData->m_sides.GetCountryDefSide(unit->m_szOrigin, date);
        }
    }
}

// Removes every unit, group, random group and ordnance unit that is not in the game at some time
// of [from, to] (yyyymmdd); human-commanded units always stay.  Used to cut a campaign layer
// down to the period being played.
// FUNCTION: SIMDATA 0x10008280
void CMission::FilterMissionByDates(long from, long to)
{
    int i = 0;
    while (i < m_units.size()) {
        CUnit *unit = m_units[i];
        if (unit->m_nCommander == 1 || unit->m_nCommander == 2 || FilterByDate(unit, from, to))
            i++;
        else
            DeleteUnit(0, unit);
    }
    i = 0;
    while (i < m_groups.size()) {
        if (STAB_SEL(!m_groups[i]->m_pLeader || !FilterByDate(m_groups[i]->m_pLeader, from, to), !FilterByDate(m_groups[i]->m_pLeader, from, to)))   // MIS-08: a leaderless group is filtered out
            DeleteGroup(m_groups[i]);
        else
            i++;
    }
    i = 0;
    while (i < m_randomGroups.size()) {
        CRandomUnitGroup *group = m_randomGroups[i];
        if (!FilterByDate(group, from, to))
            DeleteRandomGroup(group);
        else
            i++;
    }
    i = 0;
    while (i < m_ordnance.size()) {
        COrdnanceUnit *unit = m_ordnance[i];
        if (!FilterByDate(unit, from, to))
            DeleteOrdnanceUnit(unit);
        else
            i++;
    }
}

// A separate local keeps cl from folding 2^-32 into the scale factor (as in MissionObjects.cpp).
static inline long RandomMinutes(double range)
{
    double r = Random32() * (1.0 / 4294967296.0);
    return (long)(r * range);
}

// Units enter the mission up to 180 days before its start (never before 1938-01-01).
// FUNCTION: SIMDATA 0x100083c0
void CMission::UpdateUnitsConfiguration()
{
    long date = (m_nStartYear * 100 + m_nStartMonth) * 100 + m_nStartDay;
    long time = m_nStartHour * 100 + m_nStartMinute;
    long newDate = 0;
    long newTime = 0;
    unsigned int seed = Random32();
    RandomSeed(date);
    int i;
    for (i = 0; i < m_units.size(); i++) {
        CUnit *unit = m_units[i];
        long minutes = RandomMinutes(259200.0);
        SubstractMinutesFromDateAndTime(date, time, minutes, &newDate, &newTime);
        if (unit->m_nDate < newDate)
            unit->m_nDate = newDate;
        if (unit->m_nDate < 19380101)
            unit->m_nDate = 19380101;
    }
    for (i = 0; i < m_groups.size(); i++) {
        for (int j = 0; j < m_groups[i]->m_units.size(); j++) {
            CUnit *unit = m_groups[i]->m_units[j];
            long minutes = RandomMinutes(259200.0);
            SubstractMinutesFromDateAndTime(date, time, minutes, &newDate, &newTime);
            if (unit->m_nDate < newDate)
                unit->m_nDate = newDate;
            if (unit->m_nDate < 19380101)
                unit->m_nDate = 19380101;
        }
    }
    for (i = 0; i < m_randomGroups.size(); i++) {
        CRandomUnitGroup *group = m_randomGroups[i];
        for (int j = 0; j < group->m_units.size(); j++) {
            CRandomUnit *unit = group->m_units[j];
            if (!unit->m_szClass) {
                long minutes = RandomMinutes(259200.0);
            SubstractMinutesFromDateAndTime(date, time, minutes, &newDate, &newTime);
                if (unit->m_nCfgDate < newDate)
                    unit->m_nCfgDate = newDate;
                if (unit->m_nCfgDate < 19380101)
                    unit->m_nCfgDate = 19380101;
            }
        }
    }
    RandomSeed(seed);
}

// ---------------------------------------------------------------------------------------
// Copy constructor (deep copy of every object list; the used/destroyed names start empty)
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10008730
CMission::CMission(CMission *o)
{
    m_bMultiplayer = o->m_bMultiplayer;
    strncpy(m_szTitle, o->m_szTitle, sizeof(m_szTitle));
    strncpy(m_szBriefing, o->m_szBriefing, sizeof(m_szBriefing));
    m_nFog = o->m_nFog;
    m_nFogRand = o->m_nFogRand;
    m_nClouds = o->m_nClouds;
    m_nCloudsRand = o->m_nCloudsRand;
    m_nPrecipitation = o->m_nPrecipitation;
    m_nPrecipitationRand = o->m_nPrecipitationRand;
    m_nWindHeading = o->m_nWindHeading;
    m_fWindSpeed = o->m_fWindSpeed;
    m_nWindRand = o->m_nWindRand;
    m_nWeatherInterval = o->m_nWeatherInterval;
    m_bSeaType = o->m_bSeaType;
    m_nStartHour = o->m_nStartHour;
    m_nStartMinute = o->m_nStartMinute;
    m_nStartYear = o->m_nStartYear;
    m_nStartMonth = o->m_nStartMonth;
    m_nStartDay = o->m_nStartDay;
    for (int iGroup = 0; iGroup < o->m_groups.size(); iGroup++)
        m_groups.push_back(new CUnitGroup(o->m_groups[iGroup]));
    for (int iUnit = 0; iUnit < o->m_units.size(); iUnit++)
        m_units.push_back(new CUnit(o->m_units[iUnit]));
    for (int iRnd = 0; iRnd < o->m_randomGroups.size(); iRnd++)
        m_randomGroups.push_back(new CRandomUnitGroup(o->m_randomGroups[iRnd]));
    for (int iNote = 0; iNote < o->m_typeIDs27cc.size(); iNote++)
        m_typeIDs27cc.push_back(new CMapNote((CMapNote *)o->m_typeIDs27cc[iNote]));
    for (int iZone = 0; iZone < o->m_typeIDs27dc.size(); iZone++)
        m_typeIDs27dc.push_back(new CMapZone((CMapZone *)o->m_typeIDs27dc[iZone]));
    for (int iObj = 0; iObj < o->m_objectives.size(); iObj++) {
        CObjective *src = o->m_objectives[iObj];
        CObjective *p = 0;
        switch (src->GetTypeID()) {
        case 0x20002000:
            p = new CObjective(src);
            break;
        case 0x20002001:
            p = new CObjDestroyClass((CObjDestroyClass *)src);
            break;
        case 0x20002002:
            p = new CObjReach((CObjReach *)src);
            break;
        case 0x20002004:
            p = new CObjTonnage((CObjTonnage *)src);
            break;
        }
        m_objectives.push_back(p);
    }
    for (int iTrig = 0; iTrig < o->m_triggers.size(); iTrig++) {
        CTrigger *src = o->m_triggers[iTrig];
        CTrigger *p = 0;
        switch (src->GetTypeID()) {
        case 0x20003000:
            p = new CTrigger(src);
            break;
        case 0x20003002:
            p = new CTrigReach((CTrigReach *)src);
            break;
        case 0x20003003:
            p = new CTrigTime((CTrigTime *)src);
            break;
        case 0x20003004:
            p = new CTrigObjective((CTrigObjective *)src);
            break;
        case 0x20003006:
            p = new CTrigUnitDestroyed((CTrigUnitDestroyed *)src);
            break;
        case 0x20003007:
            p = new CTrigClassDestroyed((CTrigClassDestroyed *)src);
            break;
        case 0x20003008:
            p = new CTrigTonnage((CTrigTonnage *)src);
            break;
        }
        m_triggers.push_back(p);
    }
    for (int iEvent = 0; iEvent < o->m_events.size(); iEvent++) {
        CEvent *src = o->m_events[iEvent];
        CEvent *p = 0;
        switch (src->GetTypeID()) {
        case 0x20004000:
            p = new CEvent(src);
            break;
        case 0x20004001:
            p = new CEventMessage((CEventMessage *)src);
            break;
        case 0x20004002:
            p = new CEventUpdObj((CEventUpdObj *)src);
            break;
        case 0x20004003:
            p = new CEventUpdInst((CEventUpdInst *)src);
            break;
        }
        m_events.push_back(p);
    }
    for (int iOrd = 0; iOrd < o->m_ordnance.size(); iOrd++)
        m_ordnance.push_back(new COrdnanceUnit(o->m_ordnance[iOrd]));
}

// ---------------------------------------------------------------------------------------
// Load helpers: "<Kind> 1", "<Kind> 2", ... while the section exists
// ---------------------------------------------------------------------------------------

#define LOAD_LIST(Type, fmt)                              \
    {                                                           \
        char sec[512] = "";                                     \
        sprintf(sec, fmt, 1);                                   \
        if (ini->SectionExists(sec)) {                          \
            int n = 1;                                          \
            do {                                                \
                Type *p = new Type();                           \
                p->Load(ini, sec);                              \
                v->push_back(p);                                \
                sprintf(sec, fmt, ++n);                         \
            } while (ini->SectionExists(sec));                  \
        }                                                       \
    }

// FUNCTION: SIMDATA 0x10009680
void CMission::LoadGroups(CIniFile *ini, TVector<void *> *v) LOAD_LIST(CUnitGroup, "Group %d")
// FUNCTION: SIMDATA 0x10009770
void CMission::LoadUnits(CIniFile *ini, TVector<void *> *v) LOAD_LIST(CUnit, "Unit %d")
// FUNCTION: SIMDATA 0x10009860
void CMission::LoadRandomGroups(CIniFile *ini, TVector<void *> *v) LOAD_LIST(CRandomUnitGroup, "RndGroup %d")
// FUNCTION: SIMDATA 0x10009950
void CMission::LoadMapNotes(CIniFile *ini, TVector<void *> *v) LOAD_LIST(CMapNote, "MapNote %d")
// FUNCTION: SIMDATA 0x10009a40
void CMission::LoadMapZones(CIniFile *ini, TVector<void *> *v) LOAD_LIST(CMapZone, "MapZone %d")

// FUNCTION: SIMDATA 0x10009b30
void CMission::LoadObjectives(CIniFile *ini, TVector<void *> *v)
{
    char sec[512] = "";
    sprintf(sec, "Objective %d", 1);
    if (ini->SectionExists(sec)) {
        int n = 1;
        do {
            CObjective *p = 0;
            switch (ini->GetPrivateProfileInt(sec, "Obj", 2)) {
            case 0:
                p = new CObjDestroyClass();
                break;
            case 1:
                p = new CObjReach();
                break;
            case 2:
                p = new CObjTonnage();
                break;
            }
            if (p) {
                p->Load(ini, sec);
                v->push_back(p);
            }
            sprintf(sec, "Objective %d", ++n);
        } while (ini->SectionExists(sec));
    }
}

// FUNCTION: SIMDATA 0x10009c80
void CMission::LoadTriggers(CIniFile *ini, TVector<void *> *v)
{
    char sec[512] = "";
    sprintf(sec, "Trigger %d", 1);
    if (ini->SectionExists(sec)) {
        int n = 1;
        do {
            CTrigger *p = 0;
            switch (ini->GetPrivateProfileInt(sec, "Type", 1)) {
            case 0:
                p = new CTrigReach();
                break;
            case 1:
                p = new CTrigTime();
                break;
            case 2:
                p = new CTrigObjective();
                break;
            case 3:
                p = new CTrigUnitDestroyed();
                break;
            case 4:
                p = new CTrigClassDestroyed();
                break;
            case 5:
                p = new CTrigTonnage();
                break;
            }
            if (p) {
                p->Load(ini, sec);
                v->push_back(p);
            }
            sprintf(sec, "Trigger %d", ++n);
        } while (ini->SectionExists(sec));
    }
}

// FUNCTION: SIMDATA 0x10009e70
void CMission::LoadEvents(CIniFile *ini, TVector<void *> *v)
{
    char sec[512] = "";
    sprintf(sec, "Event %d", 1);
    if (ini->SectionExists(sec)) {
        int n = 1;
        do {
            CEvent *p = 0;
            switch (ini->GetPrivateProfileInt(sec, "Type", 0)) {
            case 0:
                p = new CEventMessage();
                break;
            case 1:
                p = new CEventUpdObj();
                break;
            case 2:
                p = new CEventUpdInst();
                break;
            }
            if (p) {
                p->Load(ini, sec);
                v->push_back(p);
            }
            sprintf(sec, "Event %d", ++n);
        } while (ini->SectionExists(sec));
    }
}

// FUNCTION: SIMDATA 0x1000a000
void CMission::LoadOrdnanceUnits(CIniFile *ini, TVector<void *> *v) LOAD_LIST(COrdnanceUnit, "OrdnanceUnit %d")

// ---------------------------------------------------------------------------------------
// Add
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x1000a0f0
void CMission::AddUnit(CUnit *unit)
{
    if (unit)
        m_units.push_back(unit);
}

// FUNCTION: SIMDATA 0x1000a130
void CMission::AddGroup(CUnitGroup *group)
{
    if (group)
        m_groups.push_back(group);
}

// FUNCTION: SIMDATA 0x1000a170
void CMission::AddRandomGroup(CRandomUnitGroup *group)
{
    if (group)
        m_randomGroups.push_back(group);
}

// ---------------------------------------------------------------------------------------
// Random groups: instantiation into a unit group
// ---------------------------------------------------------------------------------------

#include "RandomTimes.h"   // Random01, RandomTimes

// Adds the units of one random-group entry: between minCount and the entry's count (each
// with SpawnProbability), with classes picked at random among the matching rosters.
// FUNCTION: SIMDATA 0x1000a1b0
int CMission::AddUnitsToGroupFromRandomEntry(CRandomUnitGroup *rg, CRandomUnit *ru, CUnitGroup *group,
                                             long date, long minCount, CUnitNamesList *list1,
                                             CUnitNamesList *list2, bool first, bool)
{
    int count = 0;
    int added = 0;
    for (int i = 0; i < ru->m_nCount; i++) {
        if ((int)RandomTimes(100.0) < ru->m_nSpawnChance)
            count++;
    }
    if (count < minCount)
        count = minCount;
    if (count == 0)
        return 0;
    CCountry *country = CSimData::ms_pstSimData->m_roster.FindCountryByName(ru->m_szOrigin);
    if (!country)
        return -1;
    TVector<void *> rosters;
    rosters.clear();
    CClassRoster *roster;
    if (!ru->m_szClass) {
        roster = country->FindClassRosterByType((EUnitType)ru->m_eType, rosters);
    } else {
        roster = country->FindClassRosterByName(ru->m_szClass);
        if (!roster)
            return -1;
        rosters.push_back(roster);
    }
    if (!roster)
        return -1;
    TVector<void *> shuffled;
    shuffled.clear();
    void *r0 = rosters[0];
    shuffled.push_back(r0);
    int n = rosters.size();
    for (unsigned int k = 1; (int)k < n; k++) {
        void *r = rosters[k];
        shuffled.insert(Random32() % (k + 1), r);
    }
    int last = -1;
    for (; count > 0; count--) {
        while (shuffled.size() > 0) {
            int idx = ((Random32() & 1) ? last + 1 : (last < 0 ? 0 : last)) % shuffled.size();
            CClassRoster *r = (CClassRoster *)shuffled[idx];
            char *name = m_usedNames.GetNextAvailableName(r, date);
            if (!name) {
                shuffled.erase(idx);
                continue;
            }
            added++;
            last = idx;
            CUnit *unit = new CUnit((EUnitType)ru->m_eType, ru->m_szOrigin, r->m_szClassName, name,
                                    (EUnitSide)ru->m_nSide, (EUnitCommander)0, ru->m_nCargoExt,
                                    (ECargoType)ru->m_nCargoInt, rg->m_dX, rg->m_dZ, rg->m_fY, 0.0f,
                                    rg->m_fSpeed, 0, (ECrewRating)ru->m_nCrewRating);
            unit->m_nDate = ru->m_nCfgDate;
            if ((rg->m_nCategory == 0 && ru->m_eType >= 300 && ru->m_eType <= 306) || rg->m_nCategory == 1) {
                unit->m_fY = 500.0f;
                unit->m_fSpeed = 90.0f;
            }
            unit->m_pGroup = group;
            unit->m_pszLoadout = StrDup(ru->m_szLoadout);
            group->AddUnit(unit);
            m_usedNames.AddUnit(name, r->m_szClassName, r, (EUnitType)ru->m_eType, 0);
            if (rg->m_nCategory == 0 && ru->m_eType >= 300 && ru->m_eType <= 306)
                list1->AddUnit(name, r->m_szClassName, r, (EUnitType)ru->m_eType, unit);
            else if (!ru->m_bEscort || (first && added == 1))
                list2->AddUnit(name, r->m_szClassName, r, (EUnitType)ru->m_eType, unit);
            else
                list1->AddUnit(name, r->m_szClassName, r, (EUnitType)ru->m_eType, unit);
            break;
        }
    }
    return added;
}

// Builds a real unit group from a random group (index > 0 is appended to the group name): the
// command entry gives the leader (at least one unit, else no group), its class's service period
// clamps the leader's entry/exit dates, the other entries add 0..No units each, every unit gets a
// random class of its country and type and the free name "<class display name>#<n>" (types 300..306 in a convoy,
// and every unit of a category 1 group, get height 500 and speed 90),
// the formation is arranged and the leader gets a copy of the random group's waypoints.
// FUNCTION: SIMDATA 0x1000a610
CUnitGroup *CMission::CreateRndGroupInst(CRandomUnitGroup *rg, int index, bool flag)
{
    CUnitNamesList escorts;
    CUnitNamesList escorted;
    long date = (m_nStartYear * 100 + m_nStartMonth) * 100 + m_nStartDay;
    if (!rg || !rg->m_units.size() || !CSimData::ms_pstSimData)
        return 0;
    CUnitGroup *group = new CUnitGroup();
    group->m_nCategory = rg->m_nCategory;
    if (index > 0) {
        char name[512];
        sprintf(name, "%s%d", rg->m_szName, index);
        if (group->m_szName)
            EngFree(group->m_szName);
        group->m_szName = StrDup(name);
    } else {
        if (group->m_szName)
            EngFree(group->m_szName);
        group->m_szName = StrDup(rg->m_szName);
    }
    group->m_fRandomRadius = rg->m_fRandomRadius;
    if (AddUnitsToGroupFromRandomEntry(rg, rg->m_units[rg->m_nCommandEntry], group, date, 1,
                                       &escorts, &escorted, true, flag) <= 0) {
        delete group;
        return 0;
    }
    group->SetLeader(group->m_units[0]);
    CClassRoster *roster = CSimData::ms_pstSimData->m_roster.FindUnitRoster(group->m_pLeader);
    long from = STAB_SEL(roster ? roster->m_nAppearanceDate : group->m_pLeader->m_nEntryDate, roster->m_nAppearanceDate);   // MIS-16 (note): leader class without roster: dates kept
    long to = STAB_SEL(roster ? roster->m_nDisappearanceDate : group->m_pLeader->m_nExitDate, roster->m_nDisappearanceDate);   // MIS-16 (note)
    if (group->m_pLeader->m_nEntryDate < from || group->m_pLeader->m_nEntryDate > to)
        group->m_pLeader->m_nEntryDate = from;
    if (group->m_pLeader->m_nExitDate > to || group->m_pLeader->m_nExitDate < from)
        group->m_pLeader->m_nExitDate = to;
    int i;
    for (i = 0; i < rg->m_units.size(); i++) {
        if (i != rg->m_nCommandEntry)
            AddUnitsToGroupFromRandomEntry(rg, rg->m_units[i], group, date, 0, &escorts, &escorted,
                                           false, flag);
    }
    group->ArrangeGroupUnits(escorts, escorted, rg->m_nColumns, rg->m_nSpacing);
    for (i = 0; i < rg->m_waypoints.size(); i++)
        group->m_pLeader->m_waypoints.push_back(new CWaypoint((CWaypoint *)rg->m_waypoints[i]));
    group->m_bDeleteAtLastWP = rg->m_bDeleteAtLastWP;
    for (i = 0; i < group->m_units.size(); i++)
        group->m_units[i]->m_bDeleteOnLastWaypoint = rg->m_bDeleteAtLastWP;
    return group;
}

// Turns a spawned random-group instance (MissionEngine, e.g. from a saved game) into a permanent
// group at the instance's position, heading, speed, route progress and report settings; the
// instance is deleted.
// FUNCTION: SIMDATA 0x1000a8f0
CUnitGroup *CMission::CreateGroupFromRndGroupInst(CRandomUnitGroup *rg, CRandomUnitGroupInst *inst)
{
    CUnitGroup *group = CreateRndGroupInst(rg, inst->m_nSpawnIndex, true);
    if (group) {
        CUnit *leader = group->m_pLeader;
        group->OffsetGroupUnitsPos(inst->m_dX - leader->m_dX, inst->m_dZ - leader->m_dZ,
                                   inst->m_fY - leader->m_fY);
        group->PivotAroundLeader(inst->m_fHeading);
        group->m_pLeader->ClearWaypoints();
        group->m_pLeader->CopyWaypointsFromList(inst);
        group->SetSpeed(inst->m_fSpeed);
        group->m_pLeader->m_nCurWaypoint = inst->m_nCurWaypoint;
        for (int i = 0; i < group->m_units.size(); i++) {
            CUnit *unit = group->m_units[i];
            unit->m_nReportInterval = inst->m_nReportInterval;
            unit->m_nReportChance = inst->m_nReportChance;
            unit->m_dReportTimer = inst->m_nReportInterval;
        }
        group->SetEntryDateTime(rg->m_nEntryDate, rg->m_nEntryTime);
        group->SetExitDateTime(rg->m_nExitDate, rg->m_nExitTime);
        m_groups.push_back(group);
    }
    rg->DeleteRandomInst(inst);
    return group;
}

// ---------------------------------------------------------------------------------------
// Load / Save
// ---------------------------------------------------------------------------------------

// A mission file: the [Mission] section (Title, Briefing, MissionType, MissionDataType, the start
// Year/Month/Day/Hour/Minute, the weather keys Fog, Clouds, Precip with their *Rand variation,
// WindHeading, WindSpeed (default 5), WindRand, WeatherRndInterval, SeaType), then numbered
// sections per object kind: [Group n] (with [Group n.Unit m]), [Unit n], [RndGroup n], [MapNote
// n], [MapZone n], [Objective n], [Trigger n], [Event n], [OrdnanceUnit n], [DestroyedUnit n]
// and [EditorParams].  Each list is read until the first missing number.
// FUNCTION: SIMDATA 0x1000aa20
void CMission::Load(void *f, char *sec)
{
    CIniFile *ini = Ini(f);
    ini->GetPrivateProfileString(sec, "Title", " ", m_szTitle, 0x40);
    ini->GetPrivateProfileString(sec, "Briefing", " ", m_szBriefing, 10000);
    m_bMultiplayer = ini->GetPrivateProfileInt(sec, "MissionType", 0);
    m_nMissionDataType = ini->GetPrivateProfileInt(sec, "MissionDataType", 0);
    m_nStartYear = ini->GetPrivateProfileInt(sec, "Year", 1940);
    m_nStartMonth = ini->GetPrivateProfileInt(sec, "Month", 1);
    m_nStartDay = ini->GetPrivateProfileInt(sec, "Day", 1);
    m_nStartHour = ini->GetPrivateProfileInt(sec, "Hour", 12);
    m_nStartMinute = ini->GetPrivateProfileInt(sec, "Minute", 0);
    m_nFog = ini->GetPrivateProfileInt(sec, "Fog", 0);
    m_nFogRand = ini->GetPrivateProfileInt(sec, "FogRand", 0);
    m_nClouds = ini->GetPrivateProfileInt(sec, "Clouds", 0);
    m_nCloudsRand = ini->GetPrivateProfileInt(sec, "CloudsRand", 0);
    m_nPrecipitation = ini->GetPrivateProfileInt(sec, "Precip", 0);
    m_nPrecipitationRand = ini->GetPrivateProfileInt(sec, "PrecipRand", 0);
    m_nWindHeading = ini->GetPrivateProfileInt(sec, "WindHeading", 0);
    m_fWindSpeed = ini->GetPrivateProfileFloat(sec, "WindSpeed", 5.0f);
    m_nWindRand = ini->GetPrivateProfileInt(sec, "WindRand", 0);
    m_nWeatherInterval = ini->GetPrivateProfileInt(sec, "WeatherRndInterval", 5);
    m_bSeaType = ini->GetPrivateProfileInt(sec, "SeaType", 0);
    LoadGroups(ini, (TVector<void *> *)&m_groups);
    LoadUnits(ini, (TVector<void *> *)&m_units);
    LoadRandomGroups(ini, (TVector<void *> *)&m_randomGroups);
    LoadMapNotes(ini, &m_typeIDs27cc);
    LoadMapZones(ini, &m_typeIDs27dc);
    LoadObjectives(ini, (TVector<void *> *)&m_objectives);
    LoadTriggers(ini, (TVector<void *> *)&m_triggers);
    LoadEvents(ini, (TVector<void *> *)&m_events);
    LoadOrdnanceUnits(ini, (TVector<void *> *)&m_ordnance);
    LoadDestroyedNames(ini);
    m_editorParams.Load(ini, "EditorParams");
}

// FUNCTION: SIMDATA 0x1000ac90
void CMission::SaveDestroyedNames(CIniFile *ini)
{
    char sec[512] = "";
    TNamesMap::iterator it;
    int n;
    for (it = m_destroyedNames.m_pMap->begin(), n = 1; it != m_destroyedNames.m_pMap->end(); ++it, n++) {
        sNameInfo *info = (*it).second;
        sprintf(sec, "DestroyedUnit %d", n);
        ini->SetPrivateProfileString(sec, "Name", info->m_szName, 0);
        ini->SetPrivateProfileString(sec, "Class", info->m_szClass, 0);
        STAB_DO(if (info->m_pRoster && info->m_pRoster->m_pCountry) ini->SetPrivateProfileString(sec, "Country", info->m_pRoster->m_pCountry->m_szName, 0)) STAB_ORIG(ini->SetPrivateProfileString(sec, "Country", info->m_pRoster->m_pCountry->m_szName, 0))   // MIS-09: unknown class/country: no Country key
        ini->SetPrivateProfileInt(sec, "Type", info->m_eType, 0);
    }
}

// FUNCTION: SIMDATA 0x1000ad90
void CMission::Save(void *f, char *sec)
{
    CIniFile *ini = Ini(f);
    ini->SetPrivateProfileString(sec, "Title", m_szTitle, 0);
    ini->SetPrivateProfileInt(sec, "MissionType", m_bMultiplayer, 0);
    ini->SetPrivateProfileInt(sec, "MissionDataType", m_nMissionDataType, 0);
    ini->SetPrivateProfileInt(sec, "Year", m_nStartYear, 0);
    ini->SetPrivateProfileInt(sec, "Month", m_nStartMonth, 0);
    ini->SetPrivateProfileInt(sec, "Day", m_nStartDay, 0);
    ini->SetPrivateProfileInt(sec, "Hour", m_nStartHour, 0);
    ini->SetPrivateProfileInt(sec, "Minute", m_nStartMinute, 0);
    ini->SetPrivateProfileInt(sec, "Fog", m_nFog, 0);
    ini->SetPrivateProfileInt(sec, "FogRand", m_nFogRand, 0);
    ini->SetPrivateProfileInt(sec, "Clouds", m_nClouds, 0);
    ini->SetPrivateProfileInt(sec, "CloudsRand", m_nCloudsRand, 0);
    ini->SetPrivateProfileInt(sec, "Precip", m_nPrecipitation, 0);
    ini->SetPrivateProfileInt(sec, "PrecipRand", m_nPrecipitationRand, 0);
    ini->SetPrivateProfileInt(sec, "WindHeading", m_nWindHeading, 0);
    ini->SetPrivateProfileFloat(sec, "WindSpeed", m_fWindSpeed, 0);
    ini->SetPrivateProfileInt(sec, "WindRand", m_nWindRand, 0);
    ini->SetPrivateProfileInt(sec, "WeatherRndInterval", m_nWeatherInterval, 0);
    ini->SetPrivateProfileInt(sec, "SeaType", m_bSeaType, 0);
    ini->SetPrivateProfileString(sec, "Briefing", m_szBriefing, 0);
    SaveGroups(ini, (TVector<void *> *)&m_groups);
    SaveUnits(ini, (TVector<void *> *)&m_units);
    SaveRandomGroups(ini, (TVector<void *> *)&m_randomGroups);
    SaveMapNotes(ini, &m_typeIDs27cc);
    SaveMapZones(ini, &m_typeIDs27dc);
    SaveObjectives(ini, (TVector<void *> *)&m_objectives);
    SaveTriggers(ini, (TVector<void *> *)&m_triggers);
    SaveEvents(ini, (TVector<void *> *)&m_events);
    SaveOrdnanceUnits(ini, (TVector<void *> *)&m_ordnance);
    SaveDestroyedNames(ini);
    m_editorParams.Save(ini, "EditorParams");
}

// Saves only the objects of one editor layer (objects whose m_lTypeID is set).
#define SAVE_LAYER_LIST(vec, fmt)                               \
    {                                                           \
        int n = 1;                                              \
        for (int i = 0; i < vec.size(); i++) {                  \
            CTypeID *p = (CTypeID *)vec[i];                     \
            if (p->m_lTypeID) {                                 \
                sprintf(sec, fmt, n++);                         \
                p->Save(ini, sec);                              \
            }                                                   \
        }                                                       \
    }

// FUNCTION: SIMDATA 0x1000b000
void CMission::SaveLayer(void *f, char *s, EEditedLayer layer)
{
    CIniFile *ini = Ini(f);
    ini->SetPrivateProfileString(s, "Title", m_szTitle, 0);
    ini->SetPrivateProfileInt(s, "MissionType", m_bMultiplayer, 0);
    ini->SetPrivateProfileInt(s, "MissionDataType", m_nMissionDataType, 0);
    ini->SetPrivateProfileInt(s, "Year", m_nStartYear, 0);
    ini->SetPrivateProfileInt(s, "Month", m_nStartMonth, 0);
    ini->SetPrivateProfileInt(s, "Day", m_nStartDay, 0);
    ini->SetPrivateProfileInt(s, "Hour", m_nStartHour, 0);
    ini->SetPrivateProfileInt(s, "Minute", m_nStartMinute, 0);
    ini->SetPrivateProfileInt(s, "Fog", m_nFog, 0);
    ini->SetPrivateProfileInt(s, "FogRand", m_nFogRand, 0);
    ini->SetPrivateProfileInt(s, "Clouds", m_nClouds, 0);
    ini->SetPrivateProfileInt(s, "CloudsRand", m_nCloudsRand, 0);
    ini->SetPrivateProfileInt(s, "Precip", m_nPrecipitation, 0);
    ini->SetPrivateProfileInt(s, "PrecipRand", m_nPrecipitationRand, 0);
    ini->SetPrivateProfileInt(s, "WindHeading", m_nWindHeading, 0);
    ini->SetPrivateProfileFloat(s, "WindSpeed", m_fWindSpeed, 0);
    ini->SetPrivateProfileInt(s, "WindRand", m_nWindRand, 0);
    ini->SetPrivateProfileInt(s, "WeatherRndInterval", m_nWeatherInterval, 0);
    ini->SetPrivateProfileInt(s, "SeaType", m_bSeaType, 0);
    ini->SetPrivateProfileString(s, "Briefing", m_szBriefing, 0);
    char sec[512] = "";
    switch (layer) {
    case 1:
        SAVE_LAYER_LIST(m_randomGroups, "RndGroup %d")
        m_editorParams.Save(ini, "EditorParams");
        return;
    case 2: {
        char sec[512] = "";
        SAVE_LAYER_LIST(m_groups, "Group %d")
        SAVE_LAYER_LIST(m_units, "Unit %d")
        SAVE_LAYER_LIST(m_typeIDs27cc, "MapNote %d")
        SAVE_LAYER_LIST(m_typeIDs27dc, "MapZone %d")
        SaveObjectives(ini, (TVector<void *> *)&m_objectives);
        SaveTriggers(ini, (TVector<void *> *)&m_triggers);
        SaveEvents(ini, (TVector<void *> *)&m_events);
        SAVE_LAYER_LIST(m_ordnance, "OrdnanceUnit %d")
        break;
    }
    case 3:
        SAVE_LAYER_LIST(m_typeIDs27cc, "MapNote %d")
        m_editorParams.Save(ini, "EditorParams");
        return;
    case 4: {
        int n = 1;
        int i;
        for (i = 0; i < m_groups.size(); i++) {
            CUnitGroup *g = m_groups[i];
            if (g->m_lTypeID && STAB_SEL(g->m_pLeader && IsOrdnanceType(g->m_pLeader->m_eType), IsOrdnanceType(g->m_pLeader->m_eType))) {   // MIS-08: leaderless group
                sprintf(sec, "Group %d", n);
                g->Save(ini, sec);
                n++;
            }
        }
        n = 1;
        for (i = 0; i < m_units.size(); i++) {
            CUnit *u = m_units[i];
            if (u->m_lTypeID && IsOrdnanceType(u->m_eType)) {
                sprintf(sec, "Unit %d", n);
                u->Save(ini, sec);
                n++;
            }
        }
        break;
    }
    default: {
        char sec[512] = "";
        SAVE_LAYER_LIST(m_groups, "Group %d")
        SAVE_LAYER_LIST(m_units, "Unit %d")
        SAVE_LAYER_LIST(m_randomGroups, "RndGroup %d")
        SAVE_LAYER_LIST(m_typeIDs27cc, "MapNote %d")
        SAVE_LAYER_LIST(m_typeIDs27dc, "MapZone %d")
        SaveObjectives(ini, (TVector<void *> *)&m_objectives);
        SaveTriggers(ini, (TVector<void *> *)&m_triggers);
        SaveEvents(ini, (TVector<void *> *)&m_events);
        SAVE_LAYER_LIST(m_ordnance, "OrdnanceUnit %d")
        break;
    }
    }
    SaveDestroyedNames(ini);
    m_editorParams.Save(ini, "EditorParams");
}
