// MissionObjects.cpp -- the objects of a mission file: positions (CTypeID, CEarthCoords,
// CMapPos), map notes and zones, waypoints, triggers, events, objectives and the editor
// parameters; plus the exported TVector<void *> instantiation.
//
// Every class reads and writes itself from a section of a CIniFile (Load/Save(void *ini,
// char *section)); the Save methods come first in this file.
#include "StdAfx.h"
#include "../Stability/Stability.h"
// (TVector<void *> is instantiated for export in SimData.h: the PCH object emits its members)

// Not recovered source: the FITTED_VOLUME_PIN(k) markers below expand to unused inline
// functions that emit nothing (left over from the byte-matching build; MissionObjects_pins.inc).
#include "MissionObjects_pins.inc"

#include "SimDataIni.h"   // Ini

// 0x1001a128: 8 bytes of plain .rdata ahead of MissionObjects.obj's literals (1000.0f, -1000.0f:
// CMapZone's default MaxHeight/MinHeight).  Nothing references them; an unused table with external
// linkage (as Mission.cpp's g_afMissionDefaults), name unknown.
extern const float g_afZoneDepthDefaults[2] = { 1000.0f, -1000.0f };

// FUNCTION: SIMDATA 0x10001000
// operator delete (Kernel.h inline, emitted out of line: jmp [__imp_EngFree])

// ---------------------------------------------------------------------------------------
// Save
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10001010
void CMapPos::Load(void *f, char *sec)
{
    m_dX = Ini(f)->GetPrivateProfileDouble(sec, "Long", 0.0);
    m_dZ = Ini(f)->GetPrivateProfileDouble(sec, "Lat", 0.0);
    m_fY = Ini(f)->GetPrivateProfileFloat(sec, "Height", 0.0f);
}

// FUNCTION: SIMDATA 0x10001070
void CMapPos::Save(void *f, char *sec)
{
    Ini(f)->SetPrivateProfileDouble(sec, "Long", m_dX, 0);
    Ini(f)->SetPrivateProfileDouble(sec, "Lat", m_dZ, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "Height", m_fY, 0);
}

// FUNCTION: SIMDATA 0x100010d0
void CMapNote::Save(void *f, char *sec)
{
    Ini(f)->AddNewSection(sec);
    Ini(f)->SetPrivateProfileString(sec, "Title", m_szTitle, 0);
    Ini(f)->SetPrivateProfileString(sec, "Text", m_szText, 0);
    CMapPos::Save(f, sec);
}

// FUNCTION: SIMDATA 0x10001120
void CMapZone::Save(void *f, char *sec)
{
    Ini(f)->AddNewSection(sec);
    Ini(f)->SetPrivateProfileString(sec, "Name", m_szName, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "Radius", m_fRadius, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "MaxHeight", m_fMaxDepth, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "MinHeight", m_fMinDepth, 0);
    CMapPos::Save(f, sec);
}

#include "RandomTimes.h"   // Random01, RandomTimes

// FUNCTION: SIMDATA 0x10001190
void CWaypoint::Load(void *f, char *sec)
{
    m_fSpeed = Ini(f)->GetPrivateProfileFloat(sec, "Speed", 0.0f);
    m_fRadius = Ini(f)->GetPrivateProfileFloat(sec, "Radius", 0.0f);
    m_nJumpTo = Ini(f)->GetPrivateProfileInt(sec, "Loop", -1);
    m_nJumpChance = Ini(f)->GetPrivateProfileInt(sec, "LoopProbability", 100);
    CMapPos::Load(f, sec);
}

// FUNCTION: SIMDATA 0x10001200
void CWaypoint::Save(void *f, char *sec)
{
    Ini(f)->AddNewSection(sec);
    Ini(f)->SetPrivateProfileFloat(sec, "Speed", m_fSpeed, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "Radius", m_fRadius, 0);
    Ini(f)->SetPrivateProfileInt(sec, "Loop", m_nJumpTo, 0);
    Ini(f)->SetPrivateProfileInt(sec, "LoopProbability", m_nJumpChance, 0);
    CMapPos::Save(f, sec);
}

// FUNCTION: SIMDATA 0x10001270
void CWaypoint::CopyParams(CWaypoint *wp)
{
    m_fY = wp->m_fY;
    m_fSpeed = wp->m_fSpeed;
    m_fRadius = wp->m_fRadius;
}

// FUNCTION: SIMDATA 0x10001290
void CWaypoint::CopyParams(CUnit *unit)
{
    m_fY = unit->m_fY;
    m_fSpeed = unit->m_fSpeed;
}

// FUNCTION: SIMDATA 0x100012b0
void CWaypoint::CopyParams(CRandomUnitGroup *group)
{
    m_fY = group->m_fY;
    m_fSpeed = group->m_fSpeed;
}

// FUNCTION: SIMDATA 0x100012d0
void CWaypoint::CopyParams(COrdnanceUnit *unit)
{
    m_fY = unit->m_fY;
    m_fSpeed = 0.0f;
}

// FUNCTION: SIMDATA 0x100012f0
void CWaypointList::ClearWaypoints()
{
    ClearTypeIDVector((TVector<void *> *)&m_waypoints);
    m_nCurWaypoint = 0;
}

// FUNCTION: SIMDATA 0x10001310
void CTrigger::Save(void *f, char *sec)
{
    Ini(f)->SetPrivateProfileString(sec, "TrigName", m_szName, 0);
    Ini(f)->SetPrivateProfileInt(sec, "Type", m_nType, 0);
    if (m_bTriggered)
        Ini(f)->SetPrivateProfileBool(sec, "Completed", m_bTriggered, 0);
}

// FUNCTION: SIMDATA 0x10001370
void CTrigReach::Save(void *f, char *sec)
{
    CTrigger::Save(f, sec);
    Ini(f)->SetPrivateProfileString(sec, "ZoneName", m_szZone, 0);
}

// FUNCTION: SIMDATA 0x100013a0
void CTrigTime::Save(void *f, char *sec)
{
    CTrigger::Save(f, sec);
    Ini(f)->SetPrivateProfileInt(sec, "Time", m_nTime, 0);
}

// FUNCTION: SIMDATA 0x100013d0
void CTrigObjective::Save(void *f, char *sec)
{
    CTrigger::Save(f, sec);
    Ini(f)->SetPrivateProfileString(sec, "ObjName", m_szObjective, 0);
    Ini(f)->SetPrivateProfileInt(sec, "ObjState", m_nObjState, 0);
}

// FUNCTION: SIMDATA 0x10001410
void CTrigUnitDestroyed::Save(void *f, char *sec)
{
    CTrigger::Save(f, sec);
    Ini(f)->SetPrivateProfileString(sec, "UnitName", m_szUnit, 0);
}

// FUNCTION: SIMDATA 0x10001440
void CTrigClassDestroyed::Save(void *f, char *sec)
{
    CTrigger::Save(f, sec);
    Ini(f)->SetPrivateProfileString(sec, "ClassName", m_szClass, 0);
    Ini(f)->SetPrivateProfileInt(sec, "No", m_nCount, 0);
    if (m_nDestroyed)
        Ini(f)->SetPrivateProfileInt(sec, "Destroyed", m_nDestroyed, 0);
}

// FUNCTION: SIMDATA 0x100014a0
void CTrigTonnage::Save(void *f, char *sec)
{
    CTrigger::Save(f, sec);
    Ini(f)->SetPrivateProfileInt(sec, "Tonnage", m_nTonnage, 0);
    Ini(f)->SetPrivateProfileInt(sec, "TonnageType", m_nTonnageType, 0);
    if (m_nCurTonnage)
        Ini(f)->SetPrivateProfileInt(sec, "CurrentTonnage", m_nCurTonnage, 0);
}

// FUNCTION: SIMDATA 0x10001500
void CObjective::Save(void *f, char *sec)
{
    Ini(f)->SetPrivateProfileString(sec, "ObjName", m_szName, 0);
    Ini(f)->SetPrivateProfileInt(sec, "Obj", m_nObj, 0);
    Ini(f)->SetPrivateProfileInt(sec, "ObjType", m_nType, 0);
    if (m_nState)
        Ini(f)->SetPrivateProfileInt(sec, "ObjStatus", m_nState, 0);
    Ini(f)->SetPrivateProfileInt(sec, "RenownAwarded", m_nRenown, 0);
}

// FUNCTION: SIMDATA 0x10001580
void CObjDestroyClass::Save(void *f, char *sec)
{
    CObjective::Save(f, sec);
    Ini(f)->SetPrivateProfileString(sec, "ClassName", m_szClass, 0);
    Ini(f)->SetPrivateProfileInt(sec, "No", m_nCount, 0);
    if (m_nDestroyed)
        Ini(f)->SetPrivateProfileInt(sec, "Destroyed", m_nDestroyed, 0);
}

// FUNCTION: SIMDATA 0x100015e0
void CObjReach::Save(void *f, char *sec)
{
    CObjective::Save(f, sec);
    Ini(f)->SetPrivateProfileString(sec, "ZoneName", m_szZone, 0);
}

// FUNCTION: SIMDATA 0x10001610
void CObjTonnage::Save(void *f, char *sec)
{
    CObjective::Save(f, sec);
    Ini(f)->SetPrivateProfileInt(sec, "Tonnage", m_nTonnage, 0);
    Ini(f)->SetPrivateProfileInt(sec, "TonnageType", m_nTonnageType, 0);
    // (sic) the current tonnage is saved under its key only when non-zero, but the value
    // written is the target tonnage
    if (m_nCurTonnage)
        Ini(f)->SetPrivateProfileInt(sec, "CurrentTonnage", m_nTonnage, 0);
}

// FUNCTION: SIMDATA 0x10001670
void CMEditorParams::Load(void *f, char *sec)
{
    m_fInitLongOff = Ini(f)->GetPrivateProfileFloat(sec, "InitLongOff", 0.0f);
    m_fInitLatOff = Ini(f)->GetPrivateProfileFloat(sec, "InitLatOff", 0.0f);
    m_nZoomIndex = Ini(f)->GetPrivateProfileInt(sec, "ZoomIndex", 0);
}

// FUNCTION: SIMDATA 0x100016c0
void CMEditorParams::Save(void *f, char *sec)
{
    Ini(f)->AddNewSection(sec);
    Ini(f)->SetPrivateProfileFloat(sec, "InitLongOff", m_fInitLongOff, 0);
    Ini(f)->SetPrivateProfileFloat(sec, "InitLatOff", m_fInitLatOff, 0);
    Ini(f)->SetPrivateProfileInt(sec, "ZoomIndex", m_nZoomIndex, 0);
}

// SimExternalData.h after the Save block.  This TU defines the base classes' inline members
// itself.
#define SIMDATA_BASES_INLINE_IN_TU
#include "SimExternalData.h"

// FUNCTION: SIMDATA 0x10001720
// StrDup (SimExternalData.h:112, inline, emitted out of line)

// ---------------------------------------------------------------------------------------
// CTypeID / CEarthCoords / CMapPos
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10001770
inline CTypeID::CTypeID() { m_lTypeID = 0; }
// FUNCTION: SIMDATA 0x10001780
inline CTypeID::CTypeID(CTypeID *o) { m_lTypeID = o->m_lTypeID; }

// FUNCTION: SIMDATA 0x100017a0
long CTypeID::GetTypeID()
{
    return 0x10000000;
}

// FUNCTION: SIMDATA 0x100017b0
bool CTypeID::IsType(long id)
{
    return id == 0x10000000;
}

// FUNCTION: SIMDATA 0x100017d0
void CTypeID::Load(void *, char *)
{
}

void CTypeID::Save(void *, char *)
{
}

// FUNCTION: SIMDATA 0x10002940
inline CTypeID::~CTypeID() {}
inline CEarthCoords::~CEarthCoords() {}
inline CMapPos::~CMapPos() {}

// FUNCTION: SIMDATA 0x100017e0
inline CEarthCoords::CEarthCoords() { m_dX = 0.0; m_dZ = 0.0; m_fY = 0.0f; }

// FUNCTION: SIMDATA 0x10001810
inline CEarthCoords::CEarthCoords(CEarthCoords *o) : CTypeID(o) { m_dX = o->m_dX; m_dZ = o->m_dZ; m_fY = o->m_fY; }

// FUNCTION: SIMDATA 0x10001840
CEarthCoords::CEarthCoords(double x, double z, float y)
{
    m_dX = x;
    m_dZ = z;
    m_fY = y;
}

// FUNCTION: SIMDATA 0x10001870
long CEarthCoords::GetTypeID()
{
    return 0x20000000;
}

// FUNCTION: SIMDATA 0x10001880
bool CEarthCoords::IsType(long id)
{
    return id == 0x20000000 || id == 0x10000000;
}

// Wrap the coordinates into [-21600000, 21600000] x [-10800000, 10800000] (map units).
// The map units are metres of the game's flat world: 43,200 km around (360 degrees of 120 km,
// i.e. 2 km per arc minute) and 21,600 km pole to pole; a position past an edge wraps around.
// FUNCTION: SIMDATA 0x100018a0
void CEarthCoords::NormalizeCoords()
{
    if (m_dX > 21600000.0)
        m_dX -= 43200000.0;
    if (m_dX < -21600000.0)
        m_dX += 43200000.0;
    if (m_dZ > 10800000.0)
        m_dZ -= 21600000.0;
    if (m_dZ < -10800000.0)
        m_dZ += 21600000.0;
}

// FUNCTION: SIMDATA 0x10001920
void CEarthCoords::OffsetWithMeters(double dx, double dz, float dy)
{
    m_dX += dx;
    m_dZ += dz;
    m_fY += dy;
    NormalizeCoords();
}

FITTED_VOLUME_PIN(0)
// FUNCTION: SIMDATA 0x10001950
double CEarthCoords::DistanceTo(CEarthCoords &o)
{
    double dx = m_dX - o.m_dX;
    double dz = m_dZ - o.m_dZ;
    float dy = m_fY - o.m_fY;
    return sqrt(dy * dy + dz * dz + dx * dx);
}

// FUNCTION: SIMDATA 0x10001990
// CEarthCoords `vector deleting destructor'

// FUNCTION: SIMDATA 0x100019f0
inline CMapPos::CMapPos() {}

// FUNCTION: SIMDATA 0x10001a20
CMapPos::CMapPos(double x, double z, float y)
    : CEarthCoords(x, z, y)
{
}

// FUNCTION: SIMDATA 0x10001a50
inline CMapPos::CMapPos(CMapPos *o) : CEarthCoords(o) {}

// FUNCTION: SIMDATA 0x10001a90
long CMapPos::GetTypeID()
{
    return 0x20000001;
}

// FUNCTION: SIMDATA 0x10001aa0
bool CMapPos::IsType(long id)
{
    return id == 0x20000001 || id == 0x20000000 || id == 0x10000000;
}

// ---------------------------------------------------------------------------------------
// CTrigger and the trigger types (destructors / type ids)
// ---------------------------------------------------------------------------------------

FITTED_VOLUME_PIN(1)
// FUNCTION: SIMDATA 0x10001ad0
CTrigger::~CTrigger()
{
    if (m_szName)
        EngFree(m_szName);
}

// FUNCTION: SIMDATA 0x10001b10
long CTrigger::GetTypeID()
{
    return 0x20003000;
}

// FUNCTION: SIMDATA 0x10001b20
bool CTrigger::IsType(long id)
{
    return id == 0x20003000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x10001b40
// CTrigger `vector deleting destructor'

// FUNCTION: SIMDATA 0x10001c00
CTrigReach::~CTrigReach()
{
    if (m_szZone)
        EngFree(m_szZone);
}

// FUNCTION: SIMDATA 0x10001c60
long CTrigReach::GetTypeID()
{
    return 0x20003002;
}

// FUNCTION: SIMDATA 0x10001c70
bool CTrigReach::IsType(long id)
{
    return id == 0x20003002 || id == 0x20003000 || id == 0x10000000;
}

FITTED_VOLUME_PIN(2)
// FUNCTION: SIMDATA 0x10001ca0
// CTrigReach `vector deleting destructor'

// (folded with ~CTrigger at 0x10001ad0)
// (folded with ~CTrigger at 0x10001ad0)
CTrigTime::~CTrigTime()
{
}

CTrigTonnage::~CTrigTonnage()
{
}

FITTED_VOLUME_PIN(3)
// FUNCTION: SIMDATA 0x10001e20
CTrigObjective::~CTrigObjective()
{
    if (m_szObjective)
        EngFree(m_szObjective);
}

// FUNCTION: SIMDATA 0x10001e80
long CTrigObjective::GetTypeID()
{
    return 0x20003004;
}

// FUNCTION: SIMDATA 0x10001e90
bool CTrigObjective::IsType(long id)
{
    return id == 0x20003004 || id == 0x20003000 || id == 0x10000000;
}

FITTED_VOLUME_PIN(4)
// FUNCTION: SIMDATA 0x10001ec0
// CTrigObjective vector deleting destructor

// FUNCTION: SIMDATA 0x10001f80
CTrigUnitDestroyed::~CTrigUnitDestroyed()
{
    if (m_szUnit)
        EngFree(m_szUnit);
}

// FUNCTION: SIMDATA 0x10001fe0
long CTrigUnitDestroyed::GetTypeID()
{
    return 0x20003006;
}

// FUNCTION: SIMDATA 0x10001ff0
bool CTrigUnitDestroyed::IsType(long id)
{
    return id == 0x20003006 || id == 0x20003000 || id == 0x10000000;
}

FITTED_VOLUME_PIN(5)
// FUNCTION: SIMDATA 0x10002020
// CTrigUnitDestroyed vector deleting destructor

// FUNCTION: SIMDATA 0x100020e0
CTrigClassDestroyed::~CTrigClassDestroyed()
{
    if (m_szClass)
        EngFree(m_szClass);
}

// FUNCTION: SIMDATA 0x10002140
long CTrigClassDestroyed::GetTypeID()
{
    return 0x20003007;
}

// FUNCTION: SIMDATA 0x10002150
bool CTrigClassDestroyed::IsType(long id)
{
    return id == 0x20003007 || id == 0x20003000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x10002180
// CTrigClassDestroyed vector deleting destructor

// TVector<void *> (exported instantiation, ../../../LIB/Include\TVector.h):
// FUNCTION: SIMDATA 0x10002240
// TVector<void *>::TVector()
// FUNCTION: SIMDATA 0x10002280
// TVector<void *>::~TVector()
// FUNCTION: SIMDATA 0x10002290
// TVector<void *>::operator[]
// FUNCTION: SIMDATA 0x100022a0
// TVector<void *>::erase
// FUNCTION: SIMDATA 0x100022f0
// TVector<void *>::clear
// FUNCTION: SIMDATA 0x10002320
// TVector<void *>::resize

// vector deleting destructor adjustors (CMissObjID subobject at +8):
// FUNCTION: SIMDATA 0x10002390
// CTrigReach
// FUNCTION: SIMDATA 0x100023a0
// CTrigObjective
// FUNCTION: SIMDATA 0x100023b0
// CTrigUnitDestroyed
// FUNCTION: SIMDATA 0x100023c0
// CTrigger
// FUNCTION: SIMDATA 0x100023d0
// CTrigClassDestroyed

FITTED_VOLUME_PIN(6)
// Move the position by a random offset of up to `km` kilometres.
// FUNCTION: SIMDATA 0x100023e0
void CMapPos::RandomizeWithDistance(float km)
{
    double dist = (float)(0.0f >= km ? km : RandomTimes(km)) * 1000.0f;
    double angle = RandomTimes(6.283185f);
    m_dX += sin(angle) * dist;
    m_dZ += cos(angle) * dist;
    NormalizeCoords();
}

// ---------------------------------------------------------------------------------------
// CMapNote
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10002480
CMapNote::CMapNote(char *title, char *text, float x, float z)
{
    m_dX = x;
    m_lTypeID = 0;
    m_fY = 0.0f;
    m_dZ = z;
    m_szText = StrDup(text);
    m_szTitle = StrDup(title);
}

// FUNCTION: SIMDATA 0x100024d0
long CMapNote::GetTypeID()
{
    return 0x20000002;
}

// FUNCTION: SIMDATA 0x100024e0
bool CMapNote::IsType(long id)
{
    return id == 0x20000002 || id == 0x20000001 || id == 0x20000000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x10002510
CMapNote::CMapNote()
{
    m_szText = 0;
    m_szTitle = 0;
}

// FUNCTION: SIMDATA 0x10002540
CMapNote::CMapNote(CMapNote *o)
    : CMapPos(o)
{
    m_szText = StrDup(o->m_szText);
    m_szTitle = StrDup(o->m_szTitle);
}

// FUNCTION: SIMDATA 0x100025a0
CMapNote::~CMapNote()
{
    if (m_szText)
        EngFree(m_szText);
    if (m_szTitle)
        EngFree(m_szTitle);
}

// FUNCTION: SIMDATA 0x100025e0
void CMapNote::Load(void *f, char *sec)
{
    m_szTitle = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Title", 0));
    m_szText = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Text", 0));
    CMapPos::Load(f, sec);
}

// ---------------------------------------------------------------------------------------
// CMapZone
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10002640
CMapZone::CMapZone(char *name, float x, float z, float radius)
{
    m_dX = x;
    m_lTypeID = 0;
    m_fY = 0.0f;
    m_dZ = z;
    m_szName = StrDup(name);
    m_fRadius = radius;
    m_fMaxDepth = 1000.0f;
    m_fMinDepth = -1000.0f;
}

// FUNCTION: SIMDATA 0x10002690
long CMapZone::GetTypeID()
{
    return 0x20000004;
}

// FUNCTION: SIMDATA 0x100026a0
bool CMapZone::IsType(long id)
{
    return id == 0x20000004 || id == 0x20000001 || id == 0x20000000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x100026d0
CMapZone::CMapZone()
{
    m_szName = 0;
    m_fRadius = 1.0f;
    m_fMaxDepth = 1000.0f;
    m_fMinDepth = -1000.0f;
}

// FUNCTION: SIMDATA 0x10002710
CMapZone::CMapZone(CMapZone *o)
    : CMapPos(o)
{
    m_szName = StrDup(o->m_szName);
    m_fRadius = o->m_fRadius;
    m_fMaxDepth = o->m_fMaxDepth;
    m_fMinDepth = o->m_fMinDepth;
}

// FUNCTION: SIMDATA 0x10002770
CMapZone::~CMapZone()
{
    if (m_szName)
        EngFree(m_szName);
}

// FUNCTION: SIMDATA 0x100027a0
void CMapZone::Load(void *f, char *sec)
{
    m_szName = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Name", 0));
    m_fRadius = Ini(f)->GetPrivateProfileFloat(sec, "Radius", 1.0f);
    m_fMaxDepth = Ini(f)->GetPrivateProfileFloat(sec, "MaxHeight", 1000.0f);
    m_fMinDepth = Ini(f)->GetPrivateProfileFloat(sec, "MinHeight", -1000.0f);
    CMapPos::Load(f, sec);
}

// ---------------------------------------------------------------------------------------
// CWaypoint / CWaypointList
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10002820
CWaypoint::CWaypoint(double x, double z, float y)
    : CMapPos(x, z, y)
{
    m_pParent = 0;
    m_fSpeed = 0.0f;
    m_fRadius = 0.0f;
    m_nJumpTo = -1;
    m_nJumpChance = 100;
}

// FUNCTION: SIMDATA 0x10002860
long CWaypoint::GetTypeID()
{
    return 0x20000003;
}

// FUNCTION: SIMDATA 0x10002870
bool CWaypoint::IsType(long id)
{
    return id == 0x20000003 || id == 0x20000001 || id == 0x20000000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x100028a0
CWaypoint::CWaypoint()
{
    m_pParent = 0;
    m_fSpeed = 0.0f;
    m_fRadius = 0.0f;
    m_nJumpTo = -1;
    m_nJumpChance = 100;
}

// FUNCTION: SIMDATA 0x100028e0
CWaypoint::CWaypoint(CWaypoint *o)
    : CMapPos(o)
{
    m_pParent = o->m_pParent;
    m_fSpeed = o->m_fSpeed;
    m_fRadius = o->m_fRadius;
    m_nJumpTo = o->m_nJumpTo;
    m_nJumpChance = o->m_nJumpChance;
}

// (0x10002940: ~CTypeID, shared by the trivial ~CEarthCoords, ~CMapPos and ~CWaypoint)

CWaypoint::~CWaypoint()
{
}

// FUNCTION: SIMDATA 0x10002950
CWaypointList::CWaypointList()
{
    m_nCurWaypoint = 0;
}

// FUNCTION: SIMDATA 0x100029a0
CWaypointList::~CWaypointList()
{
    ClearWaypoints();
}

// FUNCTION: SIMDATA 0x100029e0
void CWaypointList::Save(void *f, char *sec)
{
    Ini(f)->SetPrivateProfileInt(sec, "NextWP", m_nCurWaypoint, 0);
    char name[512] = "";
    for (int i = 0; i < m_waypoints.size(); i++) {
        sprintf(name, "%s.Waypoint %d", sec, i + 1);
        ((CWaypoint *)m_waypoints[i])->Save(f, name);
    }
}

// FUNCTION: SIMDATA 0x10002a70
int CWaypointList::GetWaypointIndex(CWaypoint *wp)
{
    if (!wp)
        return -1;
    for (int i = 0; i < m_waypoints.size(); i++) {
        if (((CWaypoint *)m_waypoints[i]) == wp)
            return i;
    }
    return -1;
}

// FUNCTION: SIMDATA 0x10002ab0
void CWaypointList::DeleteWaypoint(CWaypoint *wp)
{
    if (!wp)
        return;
    int idx = GetWaypointIndex(wp);
    if (idx == -1)
        return;
    int i;
    for (i = 0; i < m_waypoints.size(); i++) {
        if (((CWaypoint *)m_waypoints[i])->m_nJumpTo == idx)
            ((CWaypoint *)m_waypoints[i])->m_nJumpTo = -1;
    }
    for (int j = 0; j < m_waypoints.size(); j++) {
        CWaypoint *wp = ((CWaypoint *)m_waypoints[j]);
        if (wp->m_nJumpTo > idx)
            wp->m_nJumpTo--;
    }
    m_waypoints.erase(idx);
}

// FUNCTION: SIMDATA 0x10002b70
void CWaypointList::SetWaypointsParent(CTypeID *parent)
{
    if (parent) {
        for (int i = 0; i < m_waypoints.size(); i++)
            ((CWaypoint *)m_waypoints[i])->m_pParent = parent;
    }
}

// Waypoints with a Radius are moved once to a random point within that radius (then the radius is
// cleared), so each play of a mission takes a slightly different route.
// FUNCTION: SIMDATA 0x10002ba0
void CWaypointList::UpdateRandomWaypoints()
{
    for (int i = 0; i < m_waypoints.size(); i++) {
        CWaypoint *wp = ((CWaypoint *)m_waypoints[i]);
        if (wp->m_fRadius > 0.0f) {
            wp->RandomizeWithDistance(wp->m_fRadius);
            wp->m_fRadius = 0.0f;
        }
    }
}

// Seconds needed to go from `from` through all waypoints; -1 if a leg has no speed.
// Speeds are knots (x 0.515 = m/s), distances metres; each leg uses the speed set at its start.
// FUNCTION: SIMDATA 0x10002bf0
double CWaypointList::ComputeTravelTimeToLastWP(CMapPos *from, float speed)
{
    if (speed == 0.0f || !m_waypoints.size())
        return -1.0;
    double total = 0.0;
    int n = m_waypoints.size();
    for (int i = 0; i < n; i++) {
        double d;
        float s;
        if (i == 0) {
            d = from->DistanceTo(*((CWaypoint *)m_waypoints[0]));
            s = speed;
        } else {
            d = ((CWaypoint *)m_waypoints[i - 1])->DistanceTo(*((CWaypoint *)m_waypoints[i]));
            s = ((CWaypoint *)m_waypoints[i - 1])->m_fSpeed;
        }
        if (s == 0.0f)
            return -1.0;
        total += d / (s * 0.51499933f);
    }
    return total;
}

// FUNCTION: SIMDATA 0x10002d00
void CWaypointList::SetWaypointsSpeed(float speed)
{
    for (int i = 0; i < m_waypoints.size(); i++)
        ((CWaypoint *)m_waypoints[i])->m_fSpeed = speed;
}

// ---------------------------------------------------------------------------------------
// CTrigger family: constructors, Load
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10002d30
CTrigger::CTrigger(char *name, ETrigger type)
    : CMissObjID(this)
{
    m_szName = StrDup(name);
    m_nType = type;
    m_bTriggered = false;
}

// FUNCTION: SIMDATA 0x10002d80
CTrigger::CTrigger(CTrigger *o)
    : CTypeID(o), CMissObjID(this)
{
    m_szName = StrDup(o->m_szName);
    m_nType = o->m_nType;
    m_bTriggered = o->m_bTriggered;
}

// FUNCTION: SIMDATA 0x10002dd0
void CTrigger::Load(void *f, char *sec)
{
    m_szName = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "TrigName", 0));
    m_nType = Ini(f)->GetPrivateProfileInt(sec, "Type", 1);
    m_bTriggered = Ini(f)->GetPrivateProfileBool(sec, "Completed", false);
}

// FUNCTION: SIMDATA 0x10002e30
void CTrigReach::Load(void *f, char *sec)
{
    CTrigger::Load(f, sec);
    m_szZone = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "ZoneName", 0));
}

// FUNCTION: SIMDATA 0x10002e70
CTrigReach::CTrigReach(CTrigReach *o)
    : CTrigger(o)
{
    m_szZone = StrDup(o->m_szZone);
}

// FUNCTION: SIMDATA 0x10002eb0
void CTrigTime::Load(void *f, char *sec)
{
    CTrigger::Load(f, sec);
    m_nTime = Ini(f)->GetPrivateProfileInt(sec, "Time", 0);
}

// FUNCTION: SIMDATA 0x10002ee0
CTrigTime::CTrigTime(CTrigTime *o)
    : CTrigger(o)
{
    m_nTime = o->m_nTime;
    m_n28 = o->m_n28;
    m_n24 = o->m_n24;
}

// FUNCTION: SIMDATA 0x10002f20
long CTrigTime::GetTypeID()
{
    return 0x20003003;
}

// FUNCTION: SIMDATA 0x10002f30
bool CTrigTime::IsType(long id)
{
    return id == 0x20003003 || id == 0x20003000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x10002f60
void CTrigObjective::Load(void *f, char *sec)
{
    CTrigger::Load(f, sec);
    m_szObjective = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "ObjName", 0));
    m_nObjState = Ini(f)->GetPrivateProfileInt(sec, "ObjState", 0);
}

// FUNCTION: SIMDATA 0x10002fb0
CTrigObjective::CTrigObjective(CTrigObjective *o)
    : CTrigger(o)
{
    m_szObjective = StrDup(o->m_szObjective);
}

// FUNCTION: SIMDATA 0x10002ff0
void CTrigUnitDestroyed::Load(void *f, char *sec)
{
    CTrigger::Load(f, sec);
    m_szUnit = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "UnitName", 0));
}

// FUNCTION: SIMDATA 0x10003030
CTrigUnitDestroyed::CTrigUnitDestroyed(CTrigUnitDestroyed *o)
    : CTrigger(o)
{
    m_szUnit = StrDup(o->m_szUnit);
}

// FUNCTION: SIMDATA 0x10003070
void CTrigClassDestroyed::Load(void *f, char *sec)
{
    CTrigger::Load(f, sec);
    m_szClass = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "ClassName", 0));
    m_nCount = Ini(f)->GetPrivateProfileInt(sec, "No", 0);
    m_nDestroyed = Ini(f)->GetPrivateProfileInt(sec, "Destroyed", 0);
}

// FUNCTION: SIMDATA 0x100030d0
CTrigClassDestroyed::CTrigClassDestroyed(CTrigClassDestroyed *o)
    : CTrigger(o)
{
    m_szClass = StrDup(o->m_szClass);
    m_nCount = o->m_nCount;
    m_nDestroyed = o->m_nDestroyed;
}

// FUNCTION: SIMDATA 0x10003110
void CTrigTonnage::Load(void *f, char *sec)
{
    CTrigger::Load(f, sec);
    m_nTonnage = Ini(f)->GetPrivateProfileInt(sec, "Tonnage", 1);
    m_nTonnageType = Ini(f)->GetPrivateProfileInt(sec, "TonnageType", 0);
    m_nCurTonnage = Ini(f)->GetPrivateProfileInt(sec, "CurrentTonnage", 0);
}

// FUNCTION: SIMDATA 0x10003160
CTrigTonnage::CTrigTonnage(CTrigTonnage *o)
    : CTrigger(o)
{
    m_nTonnage = o->m_nTonnage;
    m_nCurTonnage = o->m_nTonnage;
    m_nTonnageType = o->m_nTonnageType;
}

// FUNCTION: SIMDATA 0x100031a0
long CTrigTonnage::GetTypeID()
{
    return 0x20003008;
}

// FUNCTION: SIMDATA 0x100031b0
bool CTrigTonnage::IsType(long id)
{
    return id == 0x20003008 || id == 0x20003000 || id == 0x10000000;
}


// FUNCTION: SIMDATA 0x10001d60
// CTrigTime/CTrigTonnage vector deleting destructor (folded)
// FUNCTION: SIMDATA 0x100031e0
// vector deleting destructor adjustor (this-8) of 0x10001d60

// ---------------------------------------------------------------------------------------
// CEvent family
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x100031f0
CEvent::CEvent(char *name, EEvent type)
    : CMissObjID(this)
{
    m_szName = StrDup(name);
    m_bFired = false;
    m_bDone = false;
    m_nType = type;
}

// FUNCTION: SIMDATA 0x10003290
long CEvent::GetTypeID()
{
    return 0x20004000;
}

// FUNCTION: SIMDATA 0x100032a0
bool CEvent::IsType(long id)
{
    return id == 0x20004000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x100032c0
void CEvent::ClearTriggersNamesList()
{
    for (int i = 0; i < m_triggerNames.size(); i++) {
        if (m_triggerNames[i])
            EngFree(m_triggerNames[i]);
    }
    m_triggerNames.clear();
}

// FUNCTION: SIMDATA 0x10003320
void CEvent::DeleteTrigger(char *name)
{
    if (!name)
        return;
    for (int i = 0; i < m_triggerNames.size(); i++) {
        if (!strcmp((char *)m_triggerNames[i], name)) {
            EngFree(m_triggerNames[i]);
            m_triggerNames.erase(i);
            return;
        }
    }
}

// FUNCTION: SIMDATA 0x100033e0
void CEvent::Save(void *f, char *sec)
{
    Ini(f)->SetPrivateProfileString(sec, "EventName", m_szName, 0);
    Ini(f)->SetPrivateProfileInt(sec, "Type", m_nType, 0);
    Ini(f)->SetPrivateProfileInt(sec, "TriggersNo", m_triggerNames.size(), 0);
    for (int i = 0; i < m_triggerNames.size(); i++) {
        char key[256] = "";
        sprintf(key, "%s%d", "Trigger", i + 1);
        Ini(f)->SetPrivateProfileString(sec, key, (char *)m_triggerNames[i], 0);
    }
    if (m_bFired)
        Ini(f)->SetPrivateProfileBool(sec, "Generated", m_bFired, 0);
    if (m_bDone)
        Ini(f)->SetPrivateProfileBool(sec, "Processed", m_bDone, 0);
}

// FUNCTION: SIMDATA 0x100034e0
void CEventMessage::Save(void *f, char *sec)
{
    CEvent::Save(f, sec);
    Ini(f)->SetPrivateProfileString(sec, "Message", m_pszTarget, 0);
    Ini(f)->SetPrivateProfileBool(sec, "RepeatedUntilReceived", m_bRepeated, 0);
    Ini(f)->SetPrivateProfileBool(sec, "Critical", m_bCritical, 0);
}

// FUNCTION: SIMDATA 0x10003540
void CEventUpdObj::Save(void *f, char *sec)
{
    CEvent::Save(f, sec);
    Ini(f)->SetPrivateProfileString(sec, "Obj", m_pszTarget, 0);
    Ini(f)->SetPrivateProfileInt(sec, "Cmd", m_nCmd, 0);
}

// FUNCTION: SIMDATA 0x10003580
void CEventUpdInst::Save(void *f, char *sec)
{
    CEvent::Save(f, sec);
    Ini(f)->SetPrivateProfileString(sec, "Inst", m_pszTarget, 0);
    Ini(f)->SetPrivateProfileInt(sec, "Cmd", m_nCmd, 0);
}

// ---------------------------------------------------------------------------------------
// CObjective family
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x100035c0
CObjective::CObjective()
    : CMissObjID(this)
{
    m_szName = 0;
    m_nObj = 2;
    m_nType = 0;
    m_nState = 0;
    m_nRenown = 0;
}

// FUNCTION: SIMDATA 0x10003600
long CObjective::GetTypeID()
{
    return 0x20002000;
}

// FUNCTION: SIMDATA 0x10003610
bool CObjective::IsType(long id)
{
    return id == 0x20002000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x10003630
CObjective::CObjective(char *name, EObjective obj, EObjectiveType type)
    : CMissObjID(this)
{
    m_szName = StrDup(name);
    m_nObj = obj;
    m_nType = type;
    m_nState = 0;
    m_nRenown = 0;
}

// FUNCTION: SIMDATA 0x10003690
CObjective::CObjective(CObjective *o)
    : CTypeID(o), CMissObjID(this)
{
    m_szName = StrDup(o->m_szName);
    m_nObj = o->m_nObj;
    m_nType = o->m_nType;
    m_nState = o->m_nState;
    m_nRenown = o->m_nRenown;
}

// FUNCTION: SIMDATA 0x100036f0
void CObjective::Load(void *f, char *sec)
{
    m_szName = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "ObjName", 0));
    m_nObj = Ini(f)->GetPrivateProfileInt(sec, "Obj", 2);
    m_nType = Ini(f)->GetPrivateProfileInt(sec, "ObjType", 0);
    m_nState = Ini(f)->GetPrivateProfileInt(sec, "ObjStatus", 0);
    m_nRenown = Ini(f)->GetPrivateProfileInt(sec, "RenownAwarded", 0);
}

// FUNCTION: SIMDATA 0x10003770
CObjDestroyClass::CObjDestroyClass()
{
    m_nObj = 0;
    m_szClass = 0;
    m_nCount = 1;
    m_nDestroyed = 0;
}

// FUNCTION: SIMDATA 0x100037c0
long CObjDestroyClass::GetTypeID()
{
    return 0x20002001;
}

// FUNCTION: SIMDATA 0x100037d0
bool CObjDestroyClass::IsType(long id)
{
    return id == 0x20002001 || id == 0x20002000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x10003800
CObjDestroyClass::CObjDestroyClass(char *name, EObjectiveType type, char *cls, int count)
    : CObjective(name, (EObjective)0, type)
{
    m_szClass = StrDup(cls);
    m_nCount = count;
    m_nDestroyed = 0;
}

// FUNCTION: SIMDATA 0x10003850
CObjDestroyClass::CObjDestroyClass(CObjDestroyClass *o)
    : CObjective(o)
{
    m_szClass = StrDup(o->m_szClass);
    m_nCount = o->m_nCount;
    m_nDestroyed = o->m_nDestroyed;
}

// (folded with ~CObjTonnage.  0x10004160 is the implicit ~CObjTonnage: CObjTonnage has no
// user-declared destructor in the DLL's view (SimData.h).)
// FUNCTION: SIMDATA 0x10004160
inline CObjective::~CObjective()
{
    if (m_szName)
        EngFree(m_szName);
}

// FUNCTION: SIMDATA 0x10003890
CObjDestroyClass::~CObjDestroyClass()
{
    if (m_szClass)
        EngFree(m_szClass);
}

// FUNCTION: SIMDATA 0x100038f0
void CObjDestroyClass::Load(void *f, char *sec)
{
    CObjective::Load(f, sec);
    m_szClass = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "ClassName", 0));
    m_nCount = Ini(f)->GetPrivateProfileInt(sec, "No", 1);
    m_nDestroyed = Ini(f)->GetPrivateProfileInt(sec, "Destroyed", 0);
}

// FUNCTION: SIMDATA 0x10003950
CObjReach::CObjReach()
{
    m_szZone = 0;
    m_nObj = 1;
}

// FUNCTION: SIMDATA 0x100039a0
long CObjReach::GetTypeID()
{
    return 0x20002002;
}

// FUNCTION: SIMDATA 0x100039b0
bool CObjReach::IsType(long id)
{
    return id == 0x20002002 || id == 0x20002000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x100039e0
CObjReach::CObjReach(char *name, EObjectiveType type, char *zone)
    : CObjective(name, (EObjective)1, type)
{
    m_szZone = StrDup(zone);
}

// FUNCTION: SIMDATA 0x10003a20
CObjReach::CObjReach(CObjReach *o)
    : CObjective(o)
{
    m_szZone = StrDup(o->m_szZone);
}

// FUNCTION: SIMDATA 0x10003a60
CObjReach::~CObjReach()
{
    if (m_szZone)
        EngFree(m_szZone);
}

// FUNCTION: SIMDATA 0x10003ac0
void CObjReach::Load(void *f, char *sec)
{
    CObjective::Load(f, sec);
    m_szZone = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "ZoneName", 0));
}

// FUNCTION: SIMDATA 0x10003b00
CObjTonnage::CObjTonnage()
{
    m_nCurTonnage = 0;
    m_nTonnageType = 0;
    m_nObj = 2;
    m_nTonnage = 1;
}

// FUNCTION: SIMDATA 0x10003b50
long CObjTonnage::GetTypeID()
{
    return 0x20002004;
}

// FUNCTION: SIMDATA 0x10003b60
bool CObjTonnage::IsType(long id)
{
    return id == 0x20002004 || id == 0x20002000 || id == 0x10000000;
}

// FUNCTION: SIMDATA 0x10003b90
CObjTonnage::CObjTonnage(char *name, EObjectiveType type, int tonnage, ETonnageType tonnageType)
    : CObjective(name, (EObjective)2, type)
{
    m_nTonnage = tonnage;
    m_nTonnageType = tonnageType;
    m_nCurTonnage = 0;
}

// FUNCTION: SIMDATA 0x10003bd0
CObjTonnage::CObjTonnage(CObjTonnage *o)
    : CObjective(o)
{
    m_nTonnage = o->m_nTonnage;
    m_nCurTonnage = o->m_nCurTonnage;
    m_nTonnageType = o->m_nTonnageType;
}

// FUNCTION: SIMDATA 0x10003c10
void CObjTonnage::Load(void *f, char *sec)
{
    CObjective::Load(f, sec);
    m_nTonnage = Ini(f)->GetPrivateProfileInt(sec, "Tonnage", 1);
    m_nTonnageType = Ini(f)->GetPrivateProfileInt(sec, "TonnageType", 0);
    m_nCurTonnage = Ini(f)->GetPrivateProfileInt(sec, "CurrentTonnage", 0);
}

// FUNCTION: SIMDATA 0x10003c60
// CTypeID vector deleting destructor

// Deleting destructors and adjustor thunks emitted after the CObjective family:
// FUNCTION: SIMDATA 0x10003cc0
// vector deleting destructor (vtable 0x1001a3f8)
// FUNCTION: SIMDATA 0x10003d70
// vector deleting destructor (vtable 0x1001a40c)
// FUNCTION: SIMDATA 0x10003e00
// vector deleting destructor (CTypeID-only)
// FUNCTION: SIMDATA 0x10003e60
// CWaypointList vector deleting destructor
// FUNCTION: SIMDATA 0x10003f20
// CObjective vector deleting destructor
// FUNCTION: SIMDATA 0x10003fe0
// CObjDestroyClass vector deleting destructor
// FUNCTION: SIMDATA 0x100040a0
// CObjReach vector deleting destructor
// FUNCTION: SIMDATA 0x100041a0
// CObjTonnage vector deleting destructor
// FUNCTION: SIMDATA 0x10004260
// TVector<void *>::push_back
// FUNCTION: SIMDATA 0x10004290
// TVector<void *>::insert
// FUNCTION: SIMDATA 0x10004320
// adjustor (this-8) of 0x10003fe0
// FUNCTION: SIMDATA 0x10004330
// adjustor (this-8) of 0x100040a0
// FUNCTION: SIMDATA 0x10004340
// adjustor (this-8) of 0x100041a0
// FUNCTION: SIMDATA 0x10004350
// adjustor (this-8) of 0x10003f20

// ---------------------------------------------------------------------------------------
// CWaypointList (continued)
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x10004360
void CWaypointList::Load(void *f, char *sec)
{
    m_nCurWaypoint = Ini(f)->GetPrivateProfileInt(sec, "NextWP", 0); STAB_DO(if (m_nCurWaypoint < 0) m_nCurWaypoint = 0)   // MIS-12: m_waypoints[-1]
    char name[512] = "";
    sprintf(name, "%s.Waypoint %d", sec, 1);
    if (Ini(f)->SectionExists(name)) {
        int n = 1;
        do {
            CWaypoint *wp = new CWaypoint();
            wp->Load(f, name);
            m_waypoints.push_back(wp);
            sprintf(name, "%s.Waypoint %d", sec, ++n);
        } while (Ini(f)->SectionExists(name));
    }
}

// FUNCTION: SIMDATA 0x10004490
CWaypoint *CWaypointList::AddWaypoint(double x, double z, float y, int idx, CTypeID *parent)
{
    if (idx > m_waypoints.size()) {
        CWaypoint *wp = new CWaypoint(x, z, y);
        wp->m_pParent = parent;
        m_waypoints.push_back(wp);
        return ((CWaypoint *)m_waypoints[m_waypoints.size() - 1]);
    }
    CWaypoint *wp = new CWaypoint(x, z, y);
    wp->m_pParent = parent;
    m_waypoints.insert(idx, wp);
    for (int i = 0; i < m_waypoints.size(); i++) {
        CWaypoint *w = ((CWaypoint *)m_waypoints[i]);
        if (w->m_nJumpTo >= idx)
            w->m_nJumpTo++;
    }
    return wp;
}

// FUNCTION: SIMDATA 0x100045d0
void CWaypointList::CopyWaypointsFromList(CWaypointList *o)
{
    if (!o)
        return;
    ClearWaypoints();
    for (int i = 0; i < o->m_waypoints.size(); i++) {
        CWaypoint *src = ((CWaypoint *)o->m_waypoints[i]);
        CWaypoint *wp = new CWaypoint(src);
        m_waypoints.push_back(wp);
    }
}

// ---------------------------------------------------------------------------------------
// CEvent (continued)
// ---------------------------------------------------------------------------------------

// FUNCTION: SIMDATA 0x100046a0
CEvent::CEvent(CEvent *o)
    : CTypeID(o), CMissObjID(this)
{
    m_szName = StrDup(o->m_szName);
    m_nType = o->m_nType;
    for (int i = 0; i < o->m_triggerNames.size(); i++) {
        if (o->m_triggerNames[i])
            m_triggerNames.push_back(StrDup((char *)o->m_triggerNames[i]));
    }
    m_bFired = o->m_bFired;
    m_bDone = o->m_bDone;
    for (int j = 0; j < o->m_triggers.size(); j++)
        m_triggers[j] = o->m_triggers[j];
}

// FUNCTION: SIMDATA 0x10004800
CEvent::~CEvent()
{
    if (m_szName)
        EngFree(m_szName);
    ClearTriggersNamesList();
}

// FUNCTION: SIMDATA 0x10004860
void CEvent::AddTriggerName(char *name)
{
    if (!name)
        return;
    char *s = new char[strlen(name) + 1];
    strcpy(s, name);
    m_triggerNames.push_back(s);
}

// FUNCTION: SIMDATA 0x100048d0
void CEvent::Load(void *f, char *sec)
{
    m_szName = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "EventName", 0));
    m_nType = Ini(f)->GetPrivateProfileInt(sec, "Type", 0);
    int n = Ini(f)->GetPrivateProfileInt(sec, "TriggersNo", 0);
    for (int i = 0; i < n; i++) {
        char key[256] = "";
        sprintf(key, "%s%d", "Trigger", i + 1);
        m_triggerNames.push_back(StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, key, 0)));
    }
    m_bFired = Ini(f)->GetPrivateProfileBool(sec, "Generated", false);
    m_bDone = Ini(f)->GetPrivateProfileBool(sec, "Processed", false);
}

// FUNCTION: SIMDATA 0x10004a40
void CEventMessage::Load(void *f, char *sec)
{
    CEvent::Load(f, sec);
    m_pszTarget = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Message", 0));
    m_bRepeated = Ini(f)->GetPrivateProfileBool(sec, "RepeatedUntilReceived", false);
    m_bCritical = Ini(f)->GetPrivateProfileBool(sec, "Critical", false);
    m_bDone = Ini(f)->GetPrivateProfileBool(sec, "Processed", false);
}

// FUNCTION: SIMDATA 0x10004ab0
void CEventUpdObj::Load(void *f, char *sec)
{
    CEvent::Load(f, sec);
    m_pszTarget = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Obj", 0));
    m_nCmd = Ini(f)->GetPrivateProfileInt(sec, "Cmd", 0);
}

// FUNCTION: SIMDATA 0x10004b00
void CEventUpdInst::Load(void *f, char *sec)
{
    CEvent::Load(f, sec);
    m_pszTarget = StrDup(Ini(f)->GetPrivateProfileStringPtr(sec, "Inst", 0));
    m_nCmd = Ini(f)->GetPrivateProfileInt(sec, "Cmd", 0);
}

// FUNCTION: SIMDATA 0x10004b50
// CEvent vector deleting destructor
