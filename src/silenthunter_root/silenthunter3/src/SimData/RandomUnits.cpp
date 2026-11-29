// RandomUnits.cpp -- random unit groups: the unit templates (CRandomUnit), the group
// definition with its spawn schedule (CRandomUnitGroup), the spawned instances
// (CRandomUnitGroupInst), and the mission-engine flag base CMissEngineObj.
#include "StdAfx.h"
#include "../Kernel/EngOperators.h"
#define SIMDATA_MISSENGINEOBJ_INLINE_IN_TU   // CMissEngineObj's inline members are defined below
#include "SimExternalData.h"
#include "../Stability/Stability.h"
static inline CIniFile *Ini(void *f) { return (CIniFile *)f; }

// ---------------------------------------------------------------------------------------
// CRandomUnit
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x1000fd50
void CRandomUnit::Init()
{
    m_eType = -1;
    m_szClass = 0;
    m_szOrigin = 0;
    m_nSide = 0;
    m_nCargoExt = -1;
    m_nCargoInt = 0;
    m_nCfgDate = 19380101;
    m_szLoadout = 0;
    m_nCount = 0;
    m_bEscort = false;
    m_nCrewRating = 2;
    m_nSpawnChance = 100;
}

// FUNCTION: SIMDATA 0x1000fd90
void CRandomUnit::Save(void *f, char *sec)
{
    Ini(f)->AddNewSection(sec);
    Ini(f)->SetPrivateProfileString(sec, "Class", m_szClass, 0);
    Ini(f)->SetPrivateProfileInt(sec, "Type", m_eType, 0);
    Ini(f)->SetPrivateProfileString(sec, "Origin", m_szOrigin, 0);
    Ini(f)->SetPrivateProfileInt(sec, "Side", m_nSide, 0);
    Ini(f)->SetPrivateProfileInt(sec, "CargoExt", m_nCargoExt, 0);
    Ini(f)->SetPrivateProfileInt(sec, "CargoInt", m_nCargoInt, 0);
    Ini(f)->SetPrivateProfileInt(sec, "CfgDate", m_nCfgDate, 0);
    if (m_szLoadout)
        Ini(f)->SetPrivateProfileString(sec, "Loadout", m_szLoadout, 0);
    Ini(f)->SetPrivateProfileInt(sec, "No", m_nCount, 0);
    Ini(f)->SetPrivateProfileBool(sec, "Escort", m_bEscort, 0);
    Ini(f)->SetPrivateProfileInt(sec, "SpawnProbability", m_nSpawnChance, 0);
    Ini(f)->SetPrivateProfileInt(sec, "CrewRating", m_nCrewRating, 0);
}

// FITTED: __declspec(noinline).  CRandomUnitGroup::Load calls this ctor out of line in the original
// (cl inlines it otherwise); why cl did not inline it there is not known (simdata.md, sixth pass).
// FUNCTION: SIMDATA 0x1000fea0
__declspec(noinline) CRandomUnit::CRandomUnit()
{
    Init();
}

// FUNCTION: SIMDATA 0x1000fef0
long CRandomUnit::GetTypeID()
{
    return 0x20001100;
}

// FUNCTION: SIMDATA 0x1000ff00
bool CRandomUnit::IsType(long id)
{
    return id == 0x20001100 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x1000ff20
CRandomUnit::CRandomUnit(EUnitType type, char *origin, char *cls, EUnitSide side, int cargoExt,
                         ECargoType cargoInt, ECrewRating crew, long cfgDate, char *loadout,
                         int count, long spawnChance)
{
    Init();
    m_eType = type;
    m_szOrigin = StrDup(origin);
    m_szClass = StrDup(cls);
    m_nSide = side;
    m_nCargoExt = cargoExt;
    m_nCargoInt = cargoInt;
    m_nCrewRating = crew;
    m_nCfgDate = cfgDate;
    m_szLoadout = StrDup(loadout);
    m_nCount = count;
    m_nSpawnChance = spawnChance;
    m_bEscort = false;
}

// FUNCTION: SIMDATA 0x1000ffd0
CRandomUnit::CRandomUnit(CRandomUnit *o)
    : CTypeID(o)
{
    Init();
    m_eType = o->m_eType;
    m_szOrigin = StrDup(o->m_szOrigin);
    m_szClass = StrDup(o->m_szClass);
    m_nSide = o->m_nSide;
    m_nCargoExt = o->m_nCargoExt;
    m_nCargoInt = o->m_nCargoInt;
    m_nCrewRating = o->m_nCrewRating;
    m_nCfgDate = o->m_nCfgDate;
    m_szLoadout = StrDup(o->m_szLoadout);
    m_nCount = o->m_nCount;
    m_bEscort = o->m_bEscort;
    m_nSpawnChance = o->m_nSpawnChance;
}

// FUNCTION: SIMDATA 0x10010090
CRandomUnit::~CRandomUnit()
{
    if (m_szOrigin)
        EngFree(m_szOrigin);
    if (m_szClass)
        EngFree(m_szClass);
    if (m_szLoadout)
        EngFree(m_szLoadout);
}

// FUNCTION: SIMDATA 0x100100d0
void CRandomUnit::Load(void *f, char *sec)
{
    m_szClass = SIMDATA_INI_NAME(StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Class", 0)));   // IniParserFix (SimData.h)
    m_eType = Ini(f)->GetPrivateProfileInt(sec, "Type", -1);
    m_szOrigin = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Origin", 0));
    m_nSide = Ini(f)->GetPrivateProfileInt(sec, "Side", 0);
    m_nCargoExt = Ini(f)->GetPrivateProfileInt(sec, "CargoExt", -1);
    m_nCargoInt = Ini(f)->GetPrivateProfileInt(sec, "CargoInt", 0);
    m_nCfgDate = Ini(f)->GetPrivateProfileInt(sec, "CfgDate", 19380101);
    m_szLoadout = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Loadout", 0));
    m_nCount = Ini(f)->GetPrivateProfileInt(sec, "No", 0);
    m_nSpawnChance = Ini(f)->GetPrivateProfileInt(sec, "SpawnProbability", 100);
    m_bEscort = Ini(f)->GetPrivateProfileBool(sec, "Escort", false);
    m_nCrewRating = Ini(f)->GetPrivateProfileInt(sec, "CrewRating", 2);
}

// FUNCTION: SIMDATA 0x100101e0
// CRandomUnit `vector deleting destructor'

// ---------------------------------------------------------------------------------------
// CRandomUnitGroup (Init) / CMissEngineObj
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x100102b0
void CRandomUnitGroup::Init()
{
    m_szName = 0;
    m_nCategory = -1;
    m_nCommandEntry = -1;
    m_nDelayMin = 60;
    m_nSpawnInterval = 1440;
    m_nSpawnChance = 100;
    m_fRandomRadius = 0.0f;
    m_nReportInterval = -1;
    m_nReportChance = 100;
    m_fHeading = 0.0f;
    m_fSpeed = 0.0f;
    m_nColumns = 1;
    m_nSpacing = 500;
    m_bDeleteAtLastWP = true;
    m_nLastSpawn = 0;
    m_nEntryDate = 19380101;
    m_nEntryTime = 0;
    m_nExitDate = 19451231;
    m_nExitTime = 0;
    ClearTypeIDVector((TVector<void *> *)&m_units);
    ClearTypeIDVector((TVector<void *> *)&m_instances);
    ClearTypeIDVector((TVector<void *> *)&m_waypoints);
}

// FUNCTION: SIMDATA 0x10010360
inline CMissEngineObj::CMissEngineObj() { m_bSpawned = true; }

// FUNCTION: SIMDATA 0x10010370
CMissEngineObj::CMissEngineObj(CMissEngineObj *)
{
    m_bSpawned = true;
}

// FUNCTION: SIMDATA 0x10010380
inline CMissEngineObj::~CMissEngineObj() {}

// FUNCTION: SIMDATA 0x10010390
// CMissEngineObj `vector deleting destructor'

// ---------------------------------------------------------------------------------------
// CRandomUnitGroup
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x100103f0
CRandomUnitGroup::CRandomUnitGroup()
    : CMissObjID(this)
{
    Init();
}

// FUNCTION: SIMDATA 0x100104b0
long CRandomUnitGroup::GetTypeID()
{
    return 0x20001101;
}

// FUNCTION: SIMDATA 0x100104c0
bool CRandomUnitGroup::IsType(long id)
{
    return id == 0x20001101 || id == 0x20000001 || id == 0x20000000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x100104f0
CRandomUnitGroup::~CRandomUnitGroup()
{
    if (m_szName)
        EngFree(m_szName);
    ClearTypeIDVector((TVector<void *> *)&m_units);
    ClearTypeIDVector((TVector<void *> *)&m_instances);
}

// FUNCTION: SIMDATA 0x10010580
void CRandomUnitGroup::Save(void *f, char *sec)
{
    Ini(f)->AddNewSection(sec);
    Ini(f)->SetPrivateProfileString(sec, "GroupName", m_szName, 0);
    Ini(f)->SetPrivateProfileInt(sec, "Category", m_nCategory, 0);
    Ini(f)->SetPrivateProfileInt(sec, "CommandEntry", m_nCommandEntry, 0);
    CMapPos::Save(f, sec);
    Ini(f)->SetPrivateProfileInt(sec, "DelayMin", m_nDelayMin, 0);
    Ini(f)->SetPrivateProfileInt(sec, "DelayMinInterv", m_nSpawnInterval, 0);
    Ini(f)->SetPrivateProfileInt(sec, "SpawnProbability", m_nSpawnChance, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "RandStartRadius", m_fRandomRadius, 0);
    Ini(f)->SetPrivateProfileInt(sec, "ReportPosMin", m_nReportInterval, 0);
    Ini(f)->SetPrivateProfileInt(sec, "ReportPosProbability", m_nReportChance, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "Heading", m_fHeading, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "Speed", m_fSpeed, 0);
    Ini(f)->SetPrivateProfileInt(sec, "ColumnsNo", m_nColumns, 0);
    Ini(f)->SetPrivateProfileInt(sec, "Spacing", m_nSpacing, 0);
    Ini(f)->SetPrivateProfileBool(sec, "DeleteOnLastWaypoint", m_bDeleteAtLastWP, 0);
    Ini(f)->SetPrivateProfileInt(sec, "CurrentInstanceID", m_nLastSpawn, 0);
    Ini(f)->SetPrivateProfileInt(sec, "GameEntryDate", m_nEntryDate, 0);
    Ini(f)->SetPrivateProfileInt(sec, "GameEntryTime", m_nEntryTime, 0);
    Ini(f)->SetPrivateProfileInt(sec, "GameExitDate", m_nExitDate, 0);
    Ini(f)->SetPrivateProfileInt(sec, "GameExitTime", m_nExitTime, 0);

    char key[512] = "";
    int i;
    for (i = 0; i < m_units.size(); i++)
    {
        sprintf(key, "%s.RndUnit %d", sec, i + 1);
        m_units[i]->Save(f, key);
    }
    for (i = 0; i < m_instances.size(); i++)
    {
        sprintf(key, "%s.RndInst %d", sec, i + 1);
        m_instances[i]->Save(f, key);
    }
    CWaypointList::Save(f, sec);
}

// FUNCTION: SIMDATA 0x10010800
void CRandomUnitGroup::DeleteRandomInst(CRandomUnitGroupInst *inst)
{
    for (int i = 0; i < m_instances.size(); i++)
    {
        if (m_instances[i] == inst)
        {
            delete inst;
            m_instances.erase(i);
        }
    }
}

// FUNCTION: SIMDATA 0x10010880
int CRandomUnitGroup::GetAverageUnitsNo()
{
    int n = 0;
    for (int i = 0; i < m_units.size(); i++)
        n += m_units[i]->m_nSpawnChance * m_units[i]->m_nCount / 100;
    return n;
}

// FUNCTION: SIMDATA 0x100108c0
// CRandomUnitGroup `vector deleting destructor'

// FUNCTION: SIMDATA 0x10010940
// CRandomUnitGroup `vector deleting destructor' adjustor (CWaypointList, -0x20)
// FUNCTION: SIMDATA 0x10010950
// CRandomUnitGroup::Save adjustor (CWaypointList, -0x20)
// FUNCTION: SIMDATA 0x10010960
// CRandomUnitGroup `vector deleting destructor' adjustor (CMissObjID, -0x38)
// FUNCTION: SIMDATA 0x10010970
// CRandomUnitGroup `vector deleting destructor' adjustor (CMissEngineObj, -0x44)

// FUNCTION: SIMDATA 0x10010980
CRandomUnitGroup::CRandomUnitGroup(CRandomUnitGroup *o)
    : CMapPos(o), CMissObjID(this)
{
    Init();
    m_nCategory = o->m_nCategory;
    m_szName = StrDup(o->m_szName);
    m_nCommandEntry = o->m_nCommandEntry;
    m_nDelayMin = o->m_nDelayMin;
    m_nSpawnInterval = o->m_nSpawnInterval;
    m_nSpawnChance = o->m_nSpawnChance;
    m_fRandomRadius = o->m_fRandomRadius;
    m_nReportInterval = o->m_nReportInterval;
    m_nReportChance = o->m_nReportChance;
    m_fHeading = o->m_fHeading;
    m_fSpeed = o->m_fSpeed;
    m_nColumns = o->m_nColumns;
    m_nSpacing = o->m_nSpacing;
    m_bDeleteAtLastWP = o->m_bDeleteAtLastWP;
    m_nLastSpawn = o->m_nLastSpawn;
    m_nEntryDate = o->m_nEntryDate;
    m_nEntryTime = o->m_nEntryTime;
    m_nExitDate = o->m_nExitDate;
    m_nExitTime = o->m_nExitTime;

    int i;
    for (i = 0; i < o->m_units.size(); i++)
    {
        CRandomUnit *u = new CRandomUnit(o->m_units[i]);
        ((TVector<void *> &)m_units).push_back((void *&)u);
    }
    for (i = 0; i < o->m_instances.size(); i++)
    {
        CRandomUnitGroupInst *inst = new CRandomUnitGroupInst(o->m_instances[i]);
        m_instances.push_back(inst);
    }
    for (i = 0; i < o->m_waypoints.size(); i++)
    {
        CWaypoint *wp = new CWaypoint((CWaypoint *)o->m_waypoints[i]);
        wp->m_pParent = this;
        m_waypoints.push_back(wp);
    }
}

// [RndGroup n] of a mission: GroupName, Category, CommandEntry (which RndUnit entry gives the
// leader), position, DelayMin, DelayMinInterv (minutes between spawn attempts, default 1440 =
// one a day), SpawnProbability (percent), RandStartRadius, ReportPosMin/ReportPosProbability,
// Heading, Speed, ColumnsNo, Spacing (m), DeleteOnLastWaypoint, CurrentInstanceID, the entry and
// exit dates; then [RndGroup n.RndUnit m] templates, [RndGroup n.RndInst m] spawned instances (in
// saved games) and the waypoints.
// FUNCTION: SIMDATA 0x10010d40
void CRandomUnitGroup::Load(void *f, char *sec)
{
    m_szName = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "GroupName", 0));
    m_nCategory = Ini(f)->GetPrivateProfileInt(sec, "Category", -1);
    m_nCommandEntry = Ini(f)->GetPrivateProfileInt(sec, "CommandEntry", 0);
    CMapPos::Load(f, sec);
    m_nDelayMin = Ini(f)->GetPrivateProfileInt(sec, "DelayMin", 60);
    m_nSpawnInterval = Ini(f)->GetPrivateProfileInt(sec, "DelayMinInterv", 1440);
    m_nSpawnChance = Ini(f)->GetPrivateProfileInt(sec, "SpawnProbability", 100);
    m_fRandomRadius = Ini(f)->GetPrivateProfileFloat(sec, "RandStartRadius", 0.0f);
    m_nReportInterval = Ini(f)->GetPrivateProfileInt(sec, "ReportPosMin", -1);
    m_nReportChance = Ini(f)->GetPrivateProfileInt(sec, "ReportPosProbability", 100);
    m_fHeading = Ini(f)->GetPrivateProfileFloat(sec, "Heading", 0.0f);
    m_fSpeed = Ini(f)->GetPrivateProfileFloat(sec, "Speed", 0.0f);
    m_nColumns = Ini(f)->GetPrivateProfileInt(sec, "ColumnsNo", 1);
    m_nSpacing = Ini(f)->GetPrivateProfileInt(sec, "Spacing", 500);
    m_bDeleteAtLastWP = Ini(f)->GetPrivateProfileBool(sec, "DeleteOnLastWaypoint", true);
    m_nLastSpawn = Ini(f)->GetPrivateProfileInt(sec, "CurrentInstanceID", 0);
    m_nEntryDate = Ini(f)->GetPrivateProfileInt(sec, "GameEntryDate", 19380101);
    m_nEntryTime = Ini(f)->GetPrivateProfileInt(sec, "GameEntryTime", 0);
    m_nExitDate = Ini(f)->GetPrivateProfileInt(sec, "GameExitDate", 19451231);
    m_nExitTime = Ini(f)->GetPrivateProfileInt(sec, "GameExitTime", 0);

    char key[512] = "";
    sprintf(key, "%s.RndUnit %d", sec, 1);
    if (Ini(f)->SectionExists(key))
    {
        TVector<void *> *v = (TVector<void *> *)&m_units;
        int i = 1;
        do
        {
            CRandomUnit *u = new CRandomUnit;
            u->Load(f, key);
            v->push_back((void *&)u);
            sprintf(key, "%s.RndUnit %d", sec, ++i);
        } while (Ini(f)->SectionExists(key));
    }
    // Inline pin (emits no code), as in CPlatform::Load: the original inlines TVector::resize for
    // m_instances below but not for m_units above, so a `for (init; cond; incr)` statement ended
    // here (re/docs/codegen-recipes.md #12); any side-effect-free loop is removed by cl.
    for (int k = 0; k < 0; k++) ;
    sprintf(key, "%s.RndInst %d", sec, 1);
    if (Ini(f)->SectionExists(key))
    {
        int i = 1;
        do
        {
            CRandomUnitGroupInst *inst = new CRandomUnitGroupInst;
            inst->Load(f, key);
            m_instances.push_back(inst);
            sprintf(key, "%s.RndInst %d", sec, ++i);
        } while (Ini(f)->SectionExists(key));
    }
    STAB_DO(if (m_nCommandEntry < 0 || m_nCommandEntry >= m_units.size()) m_nCommandEntry = 0) CWaypointList::Load(f, sec);   // MIS-03: CommandEntry indexes m_units
    SetWaypointsParent(this);
}

// FUNCTION: SIMDATA 0x10011130
void CRandomUnitGroup::AddRandomInst(CRandomUnitGroupInst *inst)
{
    if (inst)
        ((TVector<void *> &)m_instances).push_back((void *&)inst);
}

// FUNCTION: SIMDATA 0x10011170
// CRandomUnitGroup::Load adjustor (CWaypointList, -0x20)

// ---------------------------------------------------------------------------------------
// CRandomUnitGroupInst
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10011180
void CRandomUnitGroupInst::Init()
{
    m_dReportTimer = -60.0;
    m_nSpawnIndex = 0;
    m_fHeading = 0.0f;
    m_fSpeed = 0.0f;
    m_nReportInterval = -1;
    m_nReportChance = 100;
}

// FUNCTION: SIMDATA 0x100111b0
void CRandomUnitGroupInst::Load(void *f, char *sec)
{
    CMapPos::Load(f, sec);
    m_fHeading = Ini(f)->GetPrivateProfileFloat(sec, "Heading", 0.0f);
    m_fSpeed = Ini(f)->GetPrivateProfileFloat(sec, "Speed", 0.0f);
    m_nSpawnIndex = Ini(f)->GetPrivateProfileInt(sec, "InstanceNo", 0);
    m_nReportInterval = Ini(f)->GetPrivateProfileInt(sec, "ReportPosMin", -1);
    m_nReportChance = Ini(f)->GetPrivateProfileInt(sec, "ReportPosProbability", 100);
    m_dReportTimer = Ini(f)->GetPrivateProfileDouble(sec, "SecondsUntilReport", m_nReportInterval * 60);
    CWaypointList::Load(f, sec);
    SetWaypointsParent(this);
}

// FUNCTION: SIMDATA 0x10011260
void CRandomUnitGroupInst::Save(void *f, char *sec)
{
    Ini(f)->AddNewSection(sec);
    CMapPos::Save(f, sec);
    Ini(f)->SetPrivateProfileFloat(sec, "Heading", m_fHeading, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "Speed", m_fSpeed, 0);
    Ini(f)->SetPrivateProfileInt(sec, "InstanceNo", m_nSpawnIndex, 0);
    Ini(f)->SetPrivateProfileInt(sec, "ReportPosMin", m_nReportInterval, 0);
    Ini(f)->SetPrivateProfileInt(sec, "ReportPosProbability", m_nReportChance, 0);
    if (m_dReportTimer != m_nReportInterval * 60)
        Ini(f)->SetPrivateProfileDouble(sec, "SecondsUntilReport", m_dReportTimer, 0);
    CWaypointList::Save(f, sec);
}

// FUNCTION: SIMDATA 0x10011320
CRandomUnitGroupInst::CRandomUnitGroupInst()
    : CMissObjID(this)
{
    Init();
}

// FUNCTION: SIMDATA 0x100113b0
long CRandomUnitGroupInst::GetTypeID()
{
    return 0x20001102;
}

// FUNCTION: SIMDATA 0x100113c0
bool CRandomUnitGroupInst::IsType(long id)
{
    return id == 0x20001102 || id == 0x20000001 || id == 0x20000000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x100113f0
// CRandomUnitGroupInst::Load adjustor (CWaypointList, -0x20)
// FUNCTION: SIMDATA 0x10011400
// CRandomUnitGroupInst::Save adjustor (CWaypointList, -0x20)

// FUNCTION: SIMDATA 0x10011410
CRandomUnitGroupInst::~CRandomUnitGroupInst()
{
}

// FUNCTION: SIMDATA 0x10011450
// CRandomUnitGroupInst `vector deleting destructor'
// FUNCTION: SIMDATA 0x10011530
// CRandomUnitGroupInst `vector deleting destructor' adjustor (CWaypointList, -0x20)
// FUNCTION: SIMDATA 0x10011540
// CRandomUnitGroupInst `vector deleting destructor' adjustor (CMissObjID, -0x38)
// FUNCTION: SIMDATA 0x10011550
// CRandomUnitGroupInst `vector deleting destructor' adjustor (CMissEngineObj, -0x44)

// FUNCTION: SIMDATA 0x10011560
CRandomUnitGroupInst::CRandomUnitGroupInst(CRandomUnitGroupInst *o)
    : CMapPos(o), CMissObjID(this)
{
    Init();
    m_nSpawnIndex = o->m_nSpawnIndex;
    m_fHeading = o->m_fHeading;
    m_fSpeed = o->m_fSpeed;
    m_nReportInterval = o->m_nReportInterval;
    m_nReportChance = o->m_nReportChance;
    m_dReportTimer = o->m_dReportTimer;
    for (int i = 0; i < o->m_waypoints.size(); i++)
    {
        CWaypoint *wp = new CWaypoint((CWaypoint *)o->m_waypoints[i]);
        wp->m_pParent = this;
        ((TVector<void *> &)m_waypoints).push_back((void *&)wp);
    }
}
