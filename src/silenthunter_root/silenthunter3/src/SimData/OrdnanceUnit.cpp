// OrdnanceUnit.cpp -- COrdnanceUnit: a static ordnance object of a mission (mine field, net,
// ...: "OrdnanceUnit n" sections) with its position, density/height interval and waypoints.
// (SIMDATA-A; the first TU of the upper half, 0x1000ce70-0x1000d59f.)
#include "StdAfx.h"
#include "../Kernel/EngOperators.h"
#include "SimExternalData.h"

static inline CIniFile *Ini(void *f) { return (CIniFile *)f; }

// FUNCTION: SIMDATA 0x1000ce70
void COrdnanceUnit::Init()
{
    m_eType = -1;
    m_pszName = 0;
    m_pszClass = 0;
    m_pszCountry = 0;
    m_nSide = 0;
    m_fHeading = 0;
    m_fRandomRadius = 0;
    m_nEntryDate = 19380101;
    m_nEntryTime = 0;
    m_nExitDate = 19451231;
    m_nExitTime = 0;
    m_n70 = 0;
    m_bIn3D = false;
    m_fDensity = 0;
    m_fHeightMin = 0;
    m_fHeightMax = 0;
}

// FUNCTION: SIMDATA 0x1000ceb0
void COrdnanceUnit::Save(void *f, char *sec)
{
    CIniFile *ini = Ini(f);
    ini->AddNewSection(sec);
    ini->SetPrivateProfileString(sec, "Name", m_pszName, 0);
    ini->SetPrivateProfileString(sec, "Class", m_pszClass, 0);
    ini->SetPrivateProfileInt(sec, "Type", m_eType, 0);
    ini->SetPrivateProfileString(sec, "Origin", m_pszCountry, 0);
    ini->SetPrivateProfileInt(sec, "Side", m_nSide, 0);
    ini->SetPrivateProfileInt(sec, "GameEntryDate", m_nEntryDate, 0);
    ini->SetPrivateProfileInt(sec, "GameEntryTime", m_nEntryTime, 0);
    ini->SetPrivateProfileInt(sec, "GameExitDate", m_nExitDate, 0);
    ini->SetPrivateProfileInt(sec, "GameExitTime", m_nExitTime, 0);
    CMapPos::Save(f, sec);
    ini->SetPrivateProfileFloat(sec, "Heading", m_fHeading, 0);
    ini->SetPrivateProfileFloat(sec, "RandStartRadius", m_fRandomRadius, 0);
    ini->SetPrivateProfileFloat(sec, "Density", m_fDensity, 0);
    ini->SetPrivateProfileFloat(sec, "HeightIntervalMin", m_fHeightMin, 0);
    ini->SetPrivateProfileFloat(sec, "HeightIntervalMax", m_fHeightMax, 0);
    if (m_bIn3D)
        ini->SetPrivateProfileBool(sec, "In3D", m_bIn3D, 0);
    CWaypointList::Save(f, sec);
}

// FUNCTION: SIMDATA 0x1000d010
void COrdnanceUnit::GetUnitEntryDateAndTime(long date, long time, long *outDate, long *outTime)
{
    *outDate = date;
    *outTime = time;
}

// FUNCTION: SIMDATA 0x1000d030
COrdnanceUnit::COrdnanceUnit()
{
    Init();
}

// FUNCTION: SIMDATA 0x1000d0b0
long COrdnanceUnit::GetTypeID()
{
    return 0x20005000;
}

// FUNCTION: SIMDATA 0x1000d0c0
bool COrdnanceUnit::IsType(long id)
{
    return id == 0x20005000 || id == 0x20000001 || id == 0x20000000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x1000d0f0
// COrdnanceUnit::Save, adjustor {32}

// FUNCTION: SIMDATA 0x1000d100
COrdnanceUnit::COrdnanceUnit(EUnitType type, char *country, char *cls, char *name, EUnitSide side,
                             double x, double z, float y, float heading, float density,
                             float hmin, float hmax)
{
    Init();
    m_eType = type;
    m_pszCountry = StrDup(country);
    m_pszClass = StrDup(cls);
    m_pszName = StrDup(name);
    m_nSide = side;
    m_dX = x;
    m_dZ = z;
    m_fY = y;
    m_fHeading = heading;
    m_fRandomRadius = 0;
    m_n70 = 0;
    m_bIn3D = false;
    m_fDensity = density;
    m_fHeightMin = hmin;
    m_fHeightMax = hmax;
}

// FUNCTION: SIMDATA 0x1000d1f0
COrdnanceUnit::~COrdnanceUnit()
{
    if (m_pszCountry)
        EngFree(m_pszCountry);
    if (m_pszClass)
        EngFree(m_pszClass);
    if (m_pszName)
        EngFree(m_pszName);
}

// FUNCTION: SIMDATA 0x1000d250
void COrdnanceUnit::Load(void *f, char *sec)
{
    CIniFile *ini = Ini(f);
    m_pszName = StrDup(ini->GetPrivateProfileStringPtr(sec, "Name", 0));
    m_pszClass = SIMDATA_INI_NAME(StrDup(ini->GetPrivateProfileStringPtr(sec, "Class", 0)));   // IniParserFix (SimData.h)
    m_eType = ini->GetPrivateProfileInt(sec, "Type", -1);
    m_pszCountry = StrDup(ini->GetPrivateProfileStringPtr(sec, "Origin", 0));
    m_nSide = ini->GetPrivateProfileInt(sec, "Side", 0);
    m_nEntryDate = ini->GetPrivateProfileInt(sec, "GameEntryDate", 19380101);
    m_nEntryTime = ini->GetPrivateProfileInt(sec, "GameEntryTime", 0);
    m_nExitDate = ini->GetPrivateProfileInt(sec, "GameExitDate", 19451231);
    m_nExitTime = ini->GetPrivateProfileInt(sec, "GameExitTime", 0);
    CMapPos::Load(f, sec);
    m_fHeading = ini->GetPrivateProfileFloat(sec, "Heading", 0);
    m_fRandomRadius = ini->GetPrivateProfileFloat(sec, "RandStartRadius", 0);
    m_fDensity = ini->GetPrivateProfileFloat(sec, "Density", 0);
    m_fHeightMin = ini->GetPrivateProfileFloat(sec, "HeightIntervalMin", 0);
    m_fHeightMax = ini->GetPrivateProfileFloat(sec, "HeightIntervalMax", 0);
    m_bIn3D = ini->GetPrivateProfileBool(sec, "In3D", false);
    CWaypointList::Load(f, sec);
    SetWaypointsParent(this);
}

// FUNCTION: SIMDATA 0x1000d3c0
// COrdnanceUnit vector deleting destructor

// FUNCTION: SIMDATA 0x1000d480
// COrdnanceUnit vector deleting destructor, adjustor {32}

// FUNCTION: SIMDATA 0x1000d490
// COrdnanceUnit::Load, adjustor {32}

// FUNCTION: SIMDATA 0x1000d4a0
COrdnanceUnit::COrdnanceUnit(COrdnanceUnit *o)
    : CMapPos(o)
{
    Init();
    m_eType = o->m_eType;
    m_pszCountry = StrDup(o->m_pszCountry);
    m_pszClass = StrDup(o->m_pszClass);
    m_pszName = StrDup(o->m_pszName);
    m_nSide = o->m_nSide;
    m_fHeading = o->m_fHeading;
    m_fRandomRadius = o->m_fRandomRadius;
    m_nEntryDate = o->m_nEntryDate;
    m_nEntryTime = o->m_nEntryTime;
    m_nExitDate = o->m_nExitDate;
    m_nExitTime = o->m_nExitTime;
    m_fDensity = o->m_fDensity;
    m_fHeightMin = o->m_fHeightMin;
    m_fHeightMax = o->m_fHeightMax;
    CopyWPFromUnit(o);
}
