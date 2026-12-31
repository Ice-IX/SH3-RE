// Units.cpp -- mission units (CUnit) and unit groups (CUnitGroup): ini load/save, copies,
// group formations (ArrangeGroupUnits) and group-wide setters.
#include "StdAfx.h"
#define SIMDATA_MISSENGINEOBJ_INLINE   // CMissEngineObj's inline ctor/dtor (SimExternalData.h)
#include "SimExternalData.h"
#include "../Stability/Stability.h"
#include "SimDataIni.h"   // Ini
#include "../ModApi/ModFilterHooks.h"    // SH3F_GROUP_SPACING / _SLOT, SH3EV_GROUP_ARRANGED (the mod API; plain without it)
#include <float.h>                      // _finite
#include <stdlib.h>                     // malloc, free
#include <string.h>                     // memcmp

// ---------------------------------------------------------------------------------------
// CUnit
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10017670
void CUnit::Init()
{
    m_dReportTimer = -60.0;
    m_eType = -1;
    m_pszName = 0;
    m_pszClass = 0;
    m_pszCountry = 0;
    m_nSide = 0;
    m_nCommander = 0;
    m_nCargoExt = -1;
    m_nCargoInt = 0;
    m_nDate = 19380101;
    m_pszLoadout = 0;
    m_fHeading = 0.0f;
    m_fSpeed = 0.0f;
    m_nCrewRating = 2;
    m_pGroup = 0;
    m_nDelayMin = 0;
    m_nReportInterval = -1;
    m_nReportChance = 100;
    m_fRandomRadius = 0.0f;
    m_nEntryDate = 19380101;
    m_nEntryTime = 0;
    m_nExitDate = 19451231;
    m_nExitTime = 0;
    m_bEvolveFromEntryDate = false;
    m_bDockedShip = false;
    m_bPersistent = false;
    m_nPlayer = 0;
    m_pObject = 0;
    m_nFlags = 0;
}

// The keys of a [<group>.Unit n] section of a mission file (Load reads the same).  Only a group's
// leader (or a unit without a group) writes waypoints: the other units follow the leader.
// SecondsUntilReport is written only when a report timer is running.
// FUNCTION: SIMDATA 0x10017720
void CUnit::Save(void *f, char *sec)
{
    Ini(f)->AddNewSection(sec);
    Ini(f)->SetPrivateProfileString(sec, "Name", m_pszName, 0);
    Ini(f)->SetPrivateProfileString(sec, "Class", m_pszClass, 0);
    Ini(f)->SetPrivateProfileInt(sec, "Type", m_eType, 0);
    Ini(f)->SetPrivateProfileString(sec, "Origin", m_pszCountry, 0);
    Ini(f)->SetPrivateProfileInt(sec, "Side", m_nSide, 0);
    Ini(f)->SetPrivateProfileInt(sec, "Commander", m_nCommander, 0);
    Ini(f)->SetPrivateProfileInt(sec, "CargoExt", m_nCargoExt, 0);
    Ini(f)->SetPrivateProfileInt(sec, "CargoInt", m_nCargoInt, 0);
    Ini(f)->SetPrivateProfileInt(sec, "CfgDate", m_nDate, 0);
    Ini(f)->SetPrivateProfileBool(sec, "DeleteOnLastWaypoint", m_bDeleteOnLastWaypoint, 0);
    Ini(f)->SetPrivateProfileBool(sec, "DockedShip", m_bDockedShip, 0);
    if (m_pszLoadout)
        Ini(f)->SetPrivateProfileString(sec, "Loadout", m_pszLoadout, 0);
    Ini(f)->SetPrivateProfileInt(sec, "GameEntryDate", m_nEntryDate, 0);
    Ini(f)->SetPrivateProfileInt(sec, "GameEntryTime", m_nEntryTime, 0);
    Ini(f)->SetPrivateProfileInt(sec, "GameExitDate", m_nExitDate, 0);
    Ini(f)->SetPrivateProfileInt(sec, "GameExitTime", m_nExitTime, 0);
    Ini(f)->SetPrivateProfileBool(sec, "EvolveFromEntryDate", m_bEvolveFromEntryDate, 0);
    CMapPos::Save(f, sec);
    Ini(f)->SetPrivateProfileFloat(sec, "Heading", m_fHeading, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "Speed", m_fSpeed, 0);
    Ini(f)->SetPrivateProfileInt(sec, "CrewRating", m_nCrewRating, 0);
    Ini(f)->SetPrivateProfileInt(sec, "DelayMin", m_nDelayMin, 0);
    Ini(f)->SetPrivateProfileInt(sec, "ReportPosMin", m_nReportInterval, 0);
    Ini(f)->SetPrivateProfileInt(sec, "ReportPosProbability", m_nReportChance, 0);
    if (m_dReportTimer != m_nReportInterval * 60)
        Ini(f)->SetPrivateProfileDouble(sec, "SecondsUntilReport", m_dReportTimer, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "RandStartRadius", m_fRandomRadius, 0);
    if (m_bPersistent)
        Ini(f)->SetPrivateProfileBool(sec, "In3D", m_bPersistent, 0);
    if (!m_pGroup || m_pGroup->m_pLeader == this)
        CWaypointList::Save(f, sec);
}

// FUNCTION: SIMDATA 0x100179b0
bool CUnit::IsGroupCmdr()
{
    if (m_pGroup)
        return m_pGroup->m_pLeader == this;
    return false;
}

// FUNCTION: SIMDATA 0x100179d0
void CUnit::GetUnitEntryDateAndTime(long date, long time, long *outDate, long *outTime)
{
    if (m_nDelayMin == 0)
    {
        *outDate = date;
        *outTime = time;
    }
    else
        AddMinutesToDateAndTime(date, time, m_nDelayMin, outDate, outTime);
}

// FUNCTION: SIMDATA 0x10017a20
CUnit::CUnit()
    : CMissObjID(this)
{
    Init();
    m_pszCountry = StrDup("NULL");
    m_pszClass = StrDup("NULL");
    m_pszName = StrDup("NULL");
}

// FUNCTION: SIMDATA 0x10017ac0
CUnit::CUnit(EUnitType type, char *origin, char *cls, char *name, EUnitSide side,
             EUnitCommander commander, int cargoExt, ECargoType cargoInt, double x, double z,
             float y, float heading, float speed, long delay, ECrewRating crew)
    : CMissObjID(this)
{
    Init();
    m_eType = type;
    m_pszCountry = StrDup(origin);
    m_pszClass = StrDup(cls);
    m_pszName = StrDup(name);
    m_nSide = side;
    m_nCommander = commander;
    m_nCargoExt = cargoExt;
    m_nCargoInt = cargoInt;
    m_dX = x;
    m_dZ = z;
    m_fY = y;
    m_nDate = 19380101;
    m_pszLoadout = 0;
    m_fHeading = heading;
    m_fSpeed = speed;
    m_nDelayMin = delay;
    m_nReportInterval = -1;
    m_nReportChance = 100;
    m_dReportTimer = -60.0;
    m_nCrewRating = crew;
    m_fRandomRadius = 0.0f;
    m_bDeleteOnLastWaypoint = true;
    m_bDockedShip = false;
    m_bPersistent = false;
    m_nPlayer = 0;
    m_pObject = 0;
    m_nFlags = 0;
}

// FUNCTION: SIMDATA 0x10017c10
CUnit::~CUnit()
{
    if (m_pszCountry)
        EngFree(m_pszCountry);
    if (m_pszClass)
        EngFree(m_pszClass);
    if (m_pszName)
        EngFree(m_pszName);
    if (m_pszLoadout)
        EngFree(m_pszLoadout);
}

// FUNCTION: SIMDATA 0x10017c90
void CUnit::Load(void *f, char *sec)
{
    if (m_pszName)
    {
        EngFree(m_pszName);
        m_pszName = 0;
    }
    m_pszName = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Name", "NULL"));
    if (m_pszClass)
    {
        EngFree(m_pszClass);
        m_pszClass = 0;
    }
    m_pszClass = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Class", "NULL"));
    m_eType = Ini(f)->GetPrivateProfileInt(sec, "Type", -1);
    if (m_pszCountry)
    {
        EngFree(m_pszCountry);
        m_pszCountry = 0;
    }
    m_pszCountry = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Origin", "NULL"));
    m_nSide = Ini(f)->GetPrivateProfileInt(sec, "Side", 0);
    m_nCommander = Ini(f)->GetPrivateProfileInt(sec, "Commander", 0);
    m_nCargoExt = Ini(f)->GetPrivateProfileInt(sec, "CargoExt", -1);
    m_nCargoInt = Ini(f)->GetPrivateProfileInt(sec, "CargoInt", 0);
    m_nDate = Ini(f)->GetPrivateProfileInt(sec, "CfgDate", 19380101);
    m_bDeleteOnLastWaypoint = Ini(f)->GetPrivateProfileBool(sec, "DeleteOnLastWaypoint", true);
    m_bDockedShip = Ini(f)->GetPrivateProfileBool(sec, "DockedShip", false);
    m_pszLoadout = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Loadout", 0));
    m_nEntryDate = Ini(f)->GetPrivateProfileInt(sec, "GameEntryDate", 19380101);
    m_nEntryTime = Ini(f)->GetPrivateProfileInt(sec, "GameEntryTime", 0);
    m_nExitDate = Ini(f)->GetPrivateProfileInt(sec, "GameExitDate", 19451231);
    m_nExitTime = Ini(f)->GetPrivateProfileInt(sec, "GameExitTime", 0);
    m_bEvolveFromEntryDate = Ini(f)->GetPrivateProfileBool(sec, "EvolveFromEntryDate", false);
    CMapPos::Load(f, sec);
    m_fHeading = Ini(f)->GetPrivateProfileFloat(sec, "Heading", 0.0f);
    m_fSpeed = Ini(f)->GetPrivateProfileFloat(sec, "Speed", 0.0f);
    m_nCrewRating = Ini(f)->GetPrivateProfileInt(sec, "CrewRating", 2);
    m_nDelayMin = Ini(f)->GetPrivateProfileInt(sec, "DelayMin", 0);
    m_nReportInterval = Ini(f)->GetPrivateProfileInt(sec, "ReportPosMin", -1);
    m_nReportChance = Ini(f)->GetPrivateProfileInt(sec, "ReportPosProbability", 100);
    m_dReportTimer = Ini(f)->GetPrivateProfileDouble(sec, "SecondsUntilReport", m_nReportInterval * 60);
    m_fRandomRadius = Ini(f)->GetPrivateProfileFloat(sec, "RandStartRadius", 0.0f);
    m_bPersistent = Ini(f)->GetPrivateProfileBool(sec, "In3D", false);
    CWaypointList::Load(f, sec);
    SetWaypointsParent(this);
}

// FUNCTION: SIMDATA 0x10017f40
void CUnit::CopyWPFromUnit(CUnit *o)
{
    ClearWaypoints();
    for (int i = 0; i < o->m_waypoints.size(); i++)
    {
        CWaypoint *wp = new CWaypoint((CWaypoint *)o->m_waypoints[i]);
        wp->m_pParent = this;
        ((TVector<void *> &)m_waypoints).push_back((void *&)wp);
    }
    m_nCurWaypoint = o->m_nCurWaypoint;
}

// Same code as CUnit::CopyWPFromUnit (Units.cpp, 0x10017f40); /OPT:ICF keeps that copy
// (both names are exported at 0x10017f40), so this one has no address of its own.
void COrdnanceUnit::CopyWPFromUnit(COrdnanceUnit *o)
{
    ClearWaypoints();
    for (int i = 0; i < o->m_waypoints.size(); i++)
    {
        CWaypoint *wp = new CWaypoint((CWaypoint *)o->m_waypoints[i]);
        wp->m_pParent = this;
        ((TVector<void *> &)m_waypoints).push_back((void *&)wp);
    }
    m_nCurWaypoint = o->m_nCurWaypoint;
}

// FUNCTION: SIMDATA 0x10017fe0
CUnit::CUnit(CUnit *o)
    : CMapPos(o), CMissObjID(this)
{
    Init();
    m_eType = o->m_eType;
    m_pszCountry = StrDup(o->m_pszCountry);
    m_pszClass = StrDup(o->m_pszClass);
    m_pszName = StrDup(o->m_pszName);
    m_nSide = o->m_nSide;
    m_nCommander = o->m_nCommander;
    m_nCargoExt = o->m_nCargoExt;
    m_nCargoInt = o->m_nCargoInt;
    m_nDate = o->m_nDate;
    m_pszLoadout = StrDup(o->m_pszLoadout);
    m_fHeading = o->m_fHeading;
    m_fSpeed = o->m_fSpeed;
    m_nDelayMin = o->m_nDelayMin;
    m_nReportInterval = o->m_nReportInterval;
    m_nReportChance = o->m_nReportChance;
    m_dReportTimer = o->m_dReportTimer;
    m_nCrewRating = o->m_nCrewRating;
    m_fRandomRadius = o->m_fRandomRadius;
    m_bDeleteOnLastWaypoint = o->m_bDeleteOnLastWaypoint;
    m_bDockedShip = o->m_bDockedShip;
    m_nEntryDate = o->m_nEntryDate;
    m_nEntryTime = o->m_nEntryTime;
    m_nExitDate = o->m_nExitDate;
    m_nExitTime = o->m_nExitTime;
    m_bEvolveFromEntryDate = o->m_bEvolveFromEntryDate;
    CopyWPFromUnit(o);
}

// ---------------------------------------------------------------------------------------
// CUnitGroup
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10018170
void CUnitGroup::GetGroupEntryDateAndTime(long date, long time, long *outDate, long *outTime)
{
    if (m_pLeader && m_pLeader->m_nDelayMin)
        AddMinutesToDateAndTime(date, time, m_pLeader->m_nDelayMin, outDate, outTime);
    else
    {
        *outDate = date;
        *outTime = time;
    }
}

// sort keys of the formation lists (ArrangeGroupUnits): unit type -> rank, unlisted types last
// (the convoy ranks decide which merchant types sail at the head of the convoy grid)
struct sTypeRank
{
    long type;
    long rank;
};

static const sTypeRank s_SpecialRanks[] =
{
    {0, 4}, {1, 3}, {2, 2}, {3, 1}, {4, 0}, {5, 5}, {6, 7}, {7, 9}, {8, 13}, {9, 12},
    {10, 10}, {11, 11}, {12, 6}, {13, 8}, {200, 14}, {201, 16}, {202, 15},
    {300, 17}, {301, 18}, {302, 19}, {303, 20}, {304, 21}, {305, 22},
};

static const sTypeRank s_ConvoyRanks[] =
{
    {0, 20}, {1, 19}, {2, 18}, {3, 17}, {4, 16}, {5, 11}, {6, 7}, {7, 6}, {8, 3}, {9, 0},
    {10, 2}, {11, 1}, {12, 10}, {13, 15}, {100, 8}, {101, 5}, {102, 9}, {103, 4}, {104, 21},
    {200, 12}, {201, 13}, {202, 14},
};

static inline int GetSpecialRank(long type)
{
    for (int i = 0; i < 23; i++)
        if (s_SpecialRanks[i].type == type)
            return s_SpecialRanks[i].rank;
    return 99;
}

static inline int GetConvoyRank(long type)
{
    for (int i = 0; i < 22; i++)
        if (s_ConvoyRanks[i].type == type)
            return s_ConvoyRanks[i].rank;
    return 99;
}

// FUNCTION: SIMDATA 0x100181c0
static int __cdecl CompareSpecial(const void *a, const void *b)
{
    sNameInfo *pa = *(sNameInfo **)a;
    sNameInfo *pb = *(sNameInfo **)b;
    return GetSpecialRank(pa->m_eType) - GetSpecialRank(pb->m_eType);
}

// FUNCTION: SIMDATA 0x10018220
static int __cdecl CompareConvoy(const void *a, const void *b)
{
    sNameInfo *pa = *(sNameInfo **)a;
    sNameInfo *pb = *(sNameInfo **)b;
    return GetConvoyRank(pa->m_eType) - GetConvoyRank(pb->m_eType);
}

// FUNCTION: SIMDATA 0x10018280
inline float AddHeading(float heading, float delta)
{
    float h = heading + delta;
    while (h > 360.0f)
        h -= 360.0f;
    while (h < 0.0f)
        h += 360.0f;
    return h;
}

// FUNCTION: SIMDATA 0x100182e0
void CUnitGroup::Init()
{
    m_nCategory = -1;
    m_szName = 0;
    m_units.clear();
    m_pLeader = 0;
    m_pszLeaderName = 0;
    m_fRandomRadius = 0.0f;
    m_lTypeID = 0;
    m_bDeleteAtLastWP = true;
    m_bEvolve = false;
}

// FUNCTION: SIMDATA 0x10018320
CUnitGroup::~CUnitGroup()
{
    if (m_szName)
        EngFree(m_szName);
    if (m_pszLeaderName)
        EngFree(m_pszLeaderName);
    ClearTypeIDVector((TVector<void *> *)&m_units);
}

// FUNCTION: SIMDATA 0x10018390
void CUnitGroup::Save(void *f, char *sec)
{
    Ini(f)->AddNewSection(sec);
    Ini(f)->SetPrivateProfileString(sec, "GroupName", m_szName, 0);
    STAB_DO(if (m_pLeader) Ini(f)->SetPrivateProfileString(sec, "CommandUnitName", m_pLeader->m_pszName, 0)) STAB_ORIG(Ini(f)->SetPrivateProfileString(sec, "CommandUnitName", m_pLeader->m_pszName, 0))   // MIS-08: a leaderless group has no CommandUnitName
    Ini(f)->SetPrivateProfileInt(sec, "Category", m_nCategory, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "RandStartRadius", m_fRandomRadius, 0);
    Ini(f)->SetPrivateProfileBool(sec, "DeleteOnLastWaypoint", m_bDeleteAtLastWP, 0);
    Ini(f)->SetPrivateProfileBool(sec, "EvolveFromEntryDate", m_bEvolve, 0);

    char key[512] = "";
    for (int i = 0; i < m_units.size(); i++)
    {
        sprintf(key, "%s.Unit %d", sec, i + 1);
        m_units[i]->Save(f, key);
    }
}

// FUNCTION: SIMDATA 0x10018490
void CUnitGroup::RemoveUnit(CUnit *unit)
{
    for (int i = 0; i < m_units.size(); i++)
    {
        if (m_units[i] == unit)
        {
            delete unit;
            m_units.erase(i);
        }
    }
}

// FUNCTION: SIMDATA 0x10018510
bool CUnitGroup::Contains(CUnit *unit)
{
    for (int i = 0; i < m_units.size(); i++)
        if (m_units[i] == unit)
            return true;
    return false;
}

// FUNCTION: SIMDATA 0x10018540
CUnit *CUnitGroup::FindUnitByName(char const *name)
{
    if (!name)
        return 0;
    for (int i = 0; i < m_units.size(); i++)
        if (STAB_SEL(m_units[i]->m_pszName && !strcmp(m_units[i]->m_pszName, name), !strcmp(m_units[i]->m_pszName, name)))   // MIS-07: nameless unit
            return m_units[i];
    return 0;
}

// FUNCTION: SIMDATA 0x100185c0
int CUnitGroup::CountUnits()
{
    return m_units.size();
}

// FUNCTION: SIMDATA 0x100185d0
void CUnitGroup::UpdateUnitsReferences()
{
    m_pLeader = 0;
    int i;
    for (i = 0; i < m_units.size(); i++)
    {
        CUnit *u = m_units[i];
        if (STAB_SEL(m_pszLeaderName && u->m_pszName && !strcmp(u->m_pszName, m_pszLeaderName), !strcmp(u->m_pszName, m_pszLeaderName)))   // MIS-07: no CommandUnitName (the leader stays 0)
        {
            m_pLeader = u;
            break;
        }
    }
    for (i = 0; i < m_units.size(); i++)
        m_units[i]->m_pGroup = this;
}

// FUNCTION: SIMDATA 0x10018670
void CUnitGroup::CopyWPOnAllUnits()
{
    for (int i = 0; i < m_units.size(); i++)
        if (m_units[i] != m_pLeader)
            m_units[i]->CopyWPFromUnit(m_pLeader);
}

// FUNCTION: SIMDATA 0x100186a0
void CUnitGroup::SetLeader(CUnit *unit)
{
    if (unit)
    {
        m_pLeader = unit;
        if (m_pszLeaderName)
            EngFree(m_pszLeaderName);
        m_pszLeaderName = StrDup(unit->m_pszName);
    }
}

// FUNCTION: SIMDATA 0x100186e0
void CUnitGroup::PivotAroundLeader(float angle)
{
    float a = angle * 0.017453292f - 3.1415926f;
    float s = (float)sin(a);
    float c = (float)cos(a);
    for (int i = 0; i < m_units.size(); i++)
    {
        CUnit *u = m_units[i];
        u->m_fHeading = AddHeading(u->m_fHeading, angle);
        if (u != m_pLeader)
        {
            float dx = (float)(m_pLeader->m_dX - u->m_dX);
            float dz = (float)(m_pLeader->m_dZ - u->m_dZ);
            u->m_dX = dx * c + dz * s + m_pLeader->m_dX;
            u->m_dZ = dz * c - dx * s + m_pLeader->m_dZ;
        }
    }
}

// FUNCTION: SIMDATA 0x10018780
void CUnitGroup::OffsetGroupUnitsPos(double dx, double dz, float dy)
{
    for (int i = 0; i < m_units.size(); i++)
    {
        CUnit *u = m_units[i];
        u->m_dX = dx + u->m_dX;
        u->m_dZ = dz + u->m_dZ;
        u->m_fY = dy + u->m_fY;
        u->NormalizeCoords();
    }
}

// FUNCTION: SIMDATA 0x100187d0
void CUnitGroup::SetSpeed(float speed)
{
    for (int i = 0; i < m_units.size(); i++)
        m_units[i]->m_fSpeed = speed;
}

// FUNCTION: SIMDATA 0x10018800
void CUnitGroup::SetHeading(float heading)
{
    for (int i = 0; i < m_units.size(); i++)
        m_units[i]->m_fHeading = heading;
}

// FUNCTION: SIMDATA 0x10018830
void CUnitGroup::SetEntryDateTime(long date, long time)
{
    for (int i = 0; i < m_units.size(); i++)
    {
        CUnit *u = m_units[i];
        u->m_nEntryDate = date;
        u->m_nEntryTime = time;
    }
}

// FUNCTION: SIMDATA 0x10018870
void CUnitGroup::SetExitDateTime(long date, long time)
{
    for (int i = 0; i < m_units.size(); i++)
    {
        CUnit *u = m_units[i];
        u->m_nExitDate = date;
        u->m_nExitTime = time;
    }
}

// FUNCTION: SIMDATA 0x100188b0
void CUnitGroup::SetSecondsUntilReport(double seconds)
{
    for (int i = 0; i < m_units.size(); i++)
        m_units[i]->m_dReportTimer = seconds;
}

// FUNCTION: SIMDATA 0x100188e0
void CUnitGroup::ComputeCenterPoint(CEarthCoords &center, double &radius)
{
    double sx = 0.0;
    double sz = 0.0;
    float sy = 0.0f;
    int i;
    for (i = 0; i < m_units.size(); i++)
    {
        CUnit *u = m_units[i];
        sx += u->m_dX - m_pLeader->m_dX;
        sz += u->m_dZ - m_pLeader->m_dZ;
        sy += u->m_fY - m_pLeader->m_fY;
    }
    center.m_dX = sx / m_units.size() + m_pLeader->m_dX;
    center.m_dZ = sz / m_units.size() + m_pLeader->m_dZ;
    center.m_fY = sy / m_units.size() + m_pLeader->m_fY;
    center.NormalizeCoords();
    radius = 0.001;
    for (i = 0; i < m_units.size(); i++)
    {
        CUnit *u = m_units[i];
        double dx = center.m_dX - u->m_dX;
        double dz = center.m_dZ - u->m_dZ;
        float dy = center.m_fY - u->m_fY;
        double d = sqrt(dy * dy + dz * dz + dx * dx);
        if (d > radius)
            radius = d;
    }
}

// FUNCTION: SIMDATA 0x10018ad0
CUnitGroup::CUnitGroup()
    : CMissObjID(this)
{
    Init();
    m_szName = StrDup("NULL");
}

// FUNCTION: SIMDATA 0x10018b90
CUnitGroup::CUnitGroup(CUnitGroup *o)
    : CTypeID(o), CMissObjID(this)
{
    Init();
    m_szName = StrDup(o->m_szName);
    m_pszLeaderName = StrDup(o->m_pszLeaderName);
    m_fRandomRadius = o->m_fRandomRadius;
    m_bDeleteAtLastWP = o->m_bDeleteAtLastWP;
    m_bEvolve = o->m_bEvolve;
    for (int i = 0; i < o->m_units.size(); i++)
    {
        CUnit *u = new CUnit(o->m_units[i]);
        ((TVector<void *> &)m_units).push_back((void *&)u);
        u->m_pGroup = this;
    }
    m_pLeader = FindUnitByName(m_pszLeaderName);
}

// FUNCTION: SIMDATA 0x10018cf0
void CUnitGroup::Load(void *f, char *sec)
{
    if (m_szName)
    {
        EngFree(m_szName);
        m_szName = 0;
    }
    m_szName = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "GroupName", "NULL"));
    m_pszLeaderName = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "CommandUnitName", 0));
    m_nCategory = Ini(f)->GetPrivateProfileInt(sec, "Category", -1);
    m_fRandomRadius = Ini(f)->GetPrivateProfileFloat(sec, "RandStartRadius", 0.0f);
    m_bDeleteAtLastWP = Ini(f)->GetPrivateProfileBool(sec, "DeleteOnLastWaypoint", true);
    m_bEvolve = Ini(f)->GetPrivateProfileBool(sec, "EvolveFromEntryDate", false);

    char key[512] = "";
    sprintf(key, "%s.Unit %d", sec, 1);
    if (Ini(f)->SectionExists(key))
    {
        TVector<void *> &units = (TVector<void *> &)m_units;
        int i = 1;
        do
        {
            CUnit *u = new CUnit;
            u->Load(f, key);
            units.push_back((void *&)u);
            sprintf(key, "%s.Unit %d", sec, ++i);
        } while (Ini(f)->SectionExists(key));
    }
}

// FUNCTION: SIMDATA 0x10018e90
void CUnitGroup::AddUnit(CUnit *unit)
{
    if (unit)
        ((TVector<void *> &)m_units).push_back((void *&)unit);
    unit->m_pGroup = this;
}

// The formation of a group, built with the leader at the origin and heading north, then rotated
// back to the leader's heading (spacing in metres):
//   category 1/2 (columns): units in `cols` columns, rows `spacing` apart astern of the leader;
//   category 0 (convoy): the merchants (`convoy`, sorted by s_ConvoyRanks) fill a grid of `cols`
//     columns behind the leader, columns alternating right/left of the centre line; the escorts
//     and types 300..306 (`special`) are spread evenly on a circle around the grid's centre,
//     ship types 0..105 at the grid half-diagonal + 1000 m, types 300..306 at + 2000 m.  (This
//     code and Mission.cpp treat 300..306 like aircraft, while SimExternalData.h's ranges call
//     300..306 land units and 200..203 aircraft; the original's ranges disagree, see the "sic"
//     notes of CPlatformsLibrary in SimData.h.)
// The mod API's group hooks (step 2), called only while a mod has the filter or the event:
//  - ModGroupSpacing: SH3F_GROUP_SPACING, the formation's spacing (a changed value as whole metres, 1..100000);
//  - ModGroupSlot: SH3F_GROUP_SLOT, one placed unit's offset from the leader in the north-up formation; the unit is
//    moved only when a mod changed the offset (so a pass-through keeps every bit of its position);
//  - ModGroupArranged: SH3EV_GROUP_ARRANGED with every unit's role and final position.
//  - (0.13) gameDefault: set while AutoArrangeGroupUnits arranges (the game's default formation); only the API's
//    build has the variable.
#if defined(SH3MOD_DLL)
static int s_modGameDefault;
#define SH3MOD_GROUP_DEFAULT(v) s_modGameDefault = (v);
#else
static const int s_modGameDefault = 0;
#define SH3MOD_GROUP_DEFAULT(v)
#endif
static int ModGroupSpacing(CUnitGroup *g, int cols, int spacing)
{
    SH3CtxGroup ctx = { sizeof(ctx), SH3MOD_UNIT_HANDLE(g->m_pLeader), (sh3i32)g->m_nCategory, cols, (sh3i32)g->m_units.size(),
                        s_modGameDefault };
    float s = SH3MOD_FILTER_F32(SH3F_GROUP_SPACING, &ctx, (float)spacing);
    if (s == (float)spacing)
        return spacing;
    return s < 1.0f ? 1 : s > 100000.0f ? 100000 : (int)s;
}

static void ModGroupSlot(CUnitGroup *g, CUnit *u, int role, int col, int row, int cols, int rows, int spacing,
                         double lx, double lz, int listIndex, int listSize, int type)
{
    SH3CtxGroupSlot ctx = { sizeof(ctx), SH3MOD_UNIT_HANDLE(g->m_pLeader), SH3MOD_UNIT_HANDLE(u), (sh3i32)g->m_nCategory,
                            role, col, row, cols, rows, (float)spacing, listIndex, listSize, type, s_modGameDefault, u->m_pszName ? u->m_pszName : "" };
    SH3GroupSlot slot = { u->m_dX - lx, u->m_dZ - lz };
    SH3GroupSlot before = slot;
    SH3MOD_FILTER_VALUE(SH3F_GROUP_SLOT, &ctx, &slot, sizeof(slot));
    if (memcmp(&slot, &before, sizeof(slot)) != 0 && _finite(slot.x) && _finite(slot.z)) {
        u->m_dX = lx + slot.x;
        u->m_dZ = lz + slot.z;
    }
}

static int ModGroupRole(CUnitGroup *g, CUnit *u, CUnitNamesList &special, CUnitNamesList &convoy)
{
    int i;
    if (g->m_nCategory == 1 || g->m_nCategory == 2)
        return SH3GR_COLUMN;
    if (g->m_nCategory != 0)
        return 0;
    for (i = 0; i < convoy.m_names.size(); i++)
        if (convoy.m_names[i]->m_pData == u)
            return SH3GR_CONVOY;
    for (i = 0; i < special.m_names.size(); i++)
        if (special.m_names[i]->m_pData == u)
            return u->m_eType >= 300 && u->m_eType <= 306 ? SH3GR_AIR : u->m_eType >= 0 && u->m_eType <= 105 ? SH3GR_ESCORT : 0;
    return 0;
}

static void ModGroupArranged(CUnitGroup *g, CUnitNamesList &special, CUnitNamesList &convoy, int cols, int spacing)
{
    int n = g->m_units.size();
    SH3GroupMember *m = n > 0 ? (SH3GroupMember *)malloc(n * sizeof(SH3GroupMember)) : 0;
    if (!m)
        n = 0;
    for (int i = 0; i < n; i++) {
        CUnit *u = g->m_units[i];
        m[i].unit = SH3MOD_UNIT_HANDLE(u);
        m[i].role = ModGroupRole(g, u, special, convoy);
        m[i].x = u->m_dX;
        m[i].z = u->m_dZ;
    }
    SH3EvGroupArranged ev = { sizeof(ev), SH3MOD_UNIT_HANDLE(g->m_pLeader), (sh3i32)g->m_nCategory, cols, (float)spacing,
                              (sh3u32)n, m };
    SH3MOD_DLL_RAISE(SH3EV_GROUP_ARRANGED, &ev)
    free(m);
}

// FUNCTION: SIMDATA 0x10018ed0
void CUnitGroup::ArrangeGroupUnits(CUnitNamesList &special, CUnitNamesList &convoy, int cols, int spacing)
{ STAB_DO(if (cols == 0) cols = 1)   // MIS-02: ColumnsNo=0 divides by zero (negative values do not fault: kept)
    if (SH3MOD_FILTERING(SH3F_GROUP_SPACING))
        spacing = ModGroupSpacing(this, cols, spacing);
    double lx = m_pLeader->m_dX;
    double lz = m_pLeader->m_dZ;
    float heading = m_pLeader->m_fHeading;
    PivotAroundLeader(-heading);
    SetHeading(0.0f);

    int i;
    if ((m_nCategory == 1 || m_nCategory == 2))
    {
        for (i = 0; i < m_units.size(); i++)
        {
            CUnit *u = m_units[i];
            int col = i % cols;
            if (col <= cols / 2)
                u->m_dX = col * spacing + lx;
            else
                u->m_dX = lx - (col - cols / 2) * spacing;
            u->m_dZ = lz - (i / cols) * spacing;
            if (SH3MOD_FILTERING(SH3F_GROUP_SLOT))
                ModGroupSlot(this, u, SH3GR_COLUMN, col, i / cols, cols, cols > 0 ? (m_units.size() + cols - 1) / cols : 0,
                             spacing, lx, lz, i, m_units.size(), u->m_eType);
        }
    }

    if (m_nCategory == 0)
    {
        int rows = convoy.m_names.size() / cols;
        sNameInfo *leader = 0;
        for (i = 0; i < convoy.m_names.size(); i++)
        {
            if (convoy.m_names[i]->m_pData == m_pLeader)
            {
                leader = convoy.m_names[i];
                convoy.m_names.erase(i);
            }
        }
        qsort(special.m_names.m_data, special.m_names.size(), sizeof(sNameInfo *), CompareSpecial);
        qsort(convoy.m_names.m_data, convoy.m_names.size(), sizeof(sNameInfo *), CompareConvoy);
        if (leader)
        {
            void *p = leader;
            ((TVector<void *> &)convoy.m_names).insert(0, p);
        }

        for (i = 0; i < convoy.m_names.size(); i++)
        {
            CUnit *u = (CUnit *)convoy.m_names[i]->m_pData;
            if (u != m_pLeader)
            {
                int col = i / STAB_SEL(rows ? rows : 1, rows);   // MIS-02: fewer convoy ships than columns (rows 0 divides by zero)
                int row = i % STAB_SEL(rows ? rows : 1, rows);   // MIS-02
                if (i >= rows * cols)
                {
                    col = i - rows * cols;
                    row = rows;
                }
                u->m_dZ = lz - row * spacing;
                u->m_dX = lx;
                if (col != 0)
                {
                    if (col % 2 == 0)
                        u->m_dX = lx - (col / 2) * spacing;
                    else
                        u->m_dX = (col - col / 2) * spacing + lx;
                }
                if (SH3MOD_FILTERING(SH3F_GROUP_SLOT))
                    ModGroupSlot(this, u, SH3GR_CONVOY, col, row, cols, rows, spacing, lx, lz, i, convoy.m_names.size(), convoy.m_names[i]->m_eType);
            }
        }

        int nShips = 0;
        int nAir = 0;
        for (i = 0; i < special.m_names.size(); i++)
        {
            long type = special.m_names[i]->m_eType;
            if (type >= 0 && type <= 105)
                nShips++;
            if (type >= 300 && type <= 306)
                nAir++;
        }
        int kShip = 0;
        int kAir = 0;
        float shipStep = 0.0f;
        float airStep = 0.0f;
        if (nShips)
            shipStep = 6.283185f / nShips;
        if (nAir)
            airStep = 6.283185f / nAir;
        float fr = (float)rows;
        float fc = (float)cols;
        float radius = (float)(spacing * (sqrt(fr * fr + fc * fc) * 0.5f));
        for (i = 0; i < special.m_names.size(); i++)
        {
            CUnit *u = (CUnit *)special.m_names[i]->m_pData;
            long type = u->m_eType;
            if (type >= 300 && type <= 306)
            {
                u->m_dX = sin(kAir * airStep) * (radius + 2000.0f) + lx;
                u->m_dZ = lz - (rows / 2) * spacing + cos(kAir * airStep) * (radius + 2000.0f);
                if (SH3MOD_FILTERING(SH3F_GROUP_SLOT))
                    ModGroupSlot(this, u, SH3GR_AIR, kAir, -1, cols, rows, spacing, lx, lz, i, special.m_names.size(), special.m_names[i]->m_eType);
                kAir++;
            }
            if (type >= 0 && type <= 105)
            {
                u->m_dX = sin(kShip * shipStep) * (radius + 1000.0f) + lx;
                u->m_dZ = lz - (rows / 2) * spacing + cos(kShip * shipStep) * (radius + 1000.0f);
                if (SH3MOD_FILTERING(SH3F_GROUP_SLOT))
                    ModGroupSlot(this, u, SH3GR_ESCORT, kShip, -1, cols, rows, spacing, lx, lz, i, special.m_names.size(), special.m_names[i]->m_eType);
                kShip++;
            }
        }
    }
    PivotAroundLeader(heading);
    if (SH3MOD_DLL_LISTENING(SH3EV_GROUP_ARRANGED))
        ModGroupArranged(this, special, convoy, cols, spacing);
}

// Splits the units for the formation: unit types 0..4 (warships) are escorts unless they are
// alone, types 300..306 in a convoy are escorts too, everything else is convoy.  At least one
// column and 20 m spacing.
// FUNCTION: SIMDATA 0x10019290
void CUnitGroup::ArrangeGroupUnits(int cols, int spacing)
{
    CUnitNamesList special;
    CUnitNamesList convoy;
    cols = __max(cols, 1);
    spacing = __max(spacing, 20);
    for (int i = 0; i < m_units.size(); i++)
    {
        CUnit *u = m_units[i];
        CClassRoster *roster = CSimData::ms_pstSimData->m_roster.FindUnitRoster(u);
        bool escort = u->m_eType >= 0 && u->m_eType <= 4;
        if (m_nCategory == 0 && u->m_eType >= 300 && u->m_eType <= 306)
            special.AddUnit(u->m_pszName, u->m_pszClass, roster, (EUnitType)u->m_eType, u);
        else if (escort && m_units.size() != 1)
            special.AddUnit(u->m_pszName, u->m_pszClass, roster, (EUnitType)u->m_eType, u);
        else
            convoy.AddUnit(u->m_pszName, u->m_pszClass, roster, (EUnitType)u->m_eType, u);
    }
    ArrangeGroupUnits(special, convoy, cols, spacing);
}

// Default formations: a convoy gets about 1.5 * sqrt(merchants) columns 500 m apart, a column
// group two rows (size / 2 columns) 300 m apart.
// FUNCTION: SIMDATA 0x100193a0
void CUnitGroup::AutoArrangeGroupUnits()
{
    if (m_nCategory == 0)
    {
        int n = 0;
        for (int i = 0; i < m_units.size(); i++)
            if (m_units[i]->m_eType < 0 || m_units[i]->m_eType > 4)
                n++;
        if (n == 0)
            n = 1;
        SH3MOD_GROUP_DEFAULT(1) ArrangeGroupUnits((int)((int)sqrt((float)n) * 1.5f), 500); SH3MOD_GROUP_DEFAULT(0)
    }
    else if (m_nCategory == 1)
        { SH3MOD_GROUP_DEFAULT(1) ArrangeGroupUnits(m_units.size() / 2, 300); SH3MOD_GROUP_DEFAULT(0) }
}
