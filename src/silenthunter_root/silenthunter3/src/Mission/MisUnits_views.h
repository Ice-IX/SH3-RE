// MisUnits_views.h -- the views MisUnitsConfig.cpp / MisUnits.cpp (and the TUs that shared them) use beside
// CMisUnitsConfig: random groups, rosters, the boat's gun controllers and targeting.  Included right after
// MisUnitsConfig.h by those TUs; kept out of it so the class header does not carry them everywhere.
#ifndef MISUNITS_VIEWS_H
#define MISUNITS_VIEWS_H

#include "MisUnitsConfig.h"

// ---- helpers / views used by MisUnitsConfig.cpp
// The random groups are SimData's CRandomUnitGroup (its unit templates CRandomUnit, its instances
// CRandomUnitGroupInst).
inline bool CMisUnitsConfig::IsInTimeWindow(CRandomUnitGroup* group)
{
    long date = m_nDate, time = m_nTime;
    long first = group->m_nEntryDate, last = group->m_nExitDate;
    if (date < first || date > last)
        return false;
    if (date == first && time < group->m_nEntryTime)
        return false;
    if (date == last && time > group->m_nExitTime)
        return false;
    return true;
} inline bool CMisUnitsConfig::IsInTimeWindow(CUnitGroup* group) { long date = m_nDate, time = m_nTime; long last = group->m_pLeader->m_nExitDate, first = group->m_pLeader->m_nEntryDate; if (date < first || date > last) return false; if (date == first && time < group->m_pLeader->m_nEntryTime) return false; if (date == last && time > group->m_pLeader->m_nExitTime) return false; return true; }
struct SNameEntry {             // names of one class of a nation roster
    char _n00[0x08];
    char* m_pszCountry;         // +08
    char* m_pszClass;           // +0c
    char* m_pszNames;           // +10
};
struct SRosterUnit {
    char _r00[0x0c];
    int m_nType;                // +0c EUnitType
    char _r10[0x1c - 0x10];
    SNameEntry* m_pNames;       // +1c
};
struct SNationRoster {
    char _a00[0x08];
    char* m_pszName;                    // +08 country name
    char _a0c[0x10 - 0x0c];
    TVector<SRosterUnit*> m_lists[4];   // +10 ships, subs, aircraft, land
};

// Number of waypoints of a unit (CWaypointList::m_waypoints, CUnit+0x2c).
inline int GetWaypointCount(CUnit* unit) { return unit->m_waypoints.m_size; }
struct SRadioContact;
// StrDup (0x403e00): SimExternalData.h's inline, called out of line (Game.cpp's copy is the one kept)
#include "MisContacts.h"     // sUnitContact, CContactsManager, g_pContactsMgr
struct SLogTarget { char _l00[0x28]; void* m_pObject; };
sRuntimeInstance* __cdecl FindDamageController(sObject* r);   // 0x4b82a0 (Logging.cpp)

#include "../SH3/MPMaster.h"   // IMultiplayerSession, GetMultiplayerMaster (the "Multiplayer.Master" session; GetMode slot 31: 2 server, 3 client)



// ---- deck gun / AA targeting of the player's boat (0x30 bytes, created by CSubTargeting)
#include "MisFight.h"            // CWeaponCtl: the weapon controller the stations hold

struct SGunSight {              // the sub-object answering 0x387fddf8
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40();
    virtual void SetElevation(float e, int a);  // +44
    virtual sAutoList* GetTargets();            // +48
    char _s04[0x74 - 0x04];
    struct SGunTarget* m_pLocked;               // +74
    bool m_bManned;                             // +78
};
struct SGunTarget { char _t00[0x2c]; void* m_pObject; };   // +2c compared with CUnit::m_pObject


#include "GunTargeting.h"        // CGunTargeting (MisUnits.cpp)

// The killer's controller (0x3420f55b): its network ID.
struct SKillerCtl { char _k00[0x174]; unsigned short m_nNetID; };   // controller 0x3420f55b

#endif // MISUNITS_VIEWS_H
