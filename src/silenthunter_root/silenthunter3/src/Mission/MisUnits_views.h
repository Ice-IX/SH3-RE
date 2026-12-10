// MisUnits_views.h -- the views MisUnitsConfig.cpp / MisUnits.cpp (and the TUs that shared them) use beside
// CMisUnitsConfig: random groups, rosters, the boat's gun controllers and targeting.  Included right after
// MisUnitsConfig.h by those TUs; kept out of it so the class header does not carry them everywhere.
#ifndef MISUNITS_VIEWS_H
#define MISUNITS_VIEWS_H

#include "MisUnitsConfig.h"

// ---- helpers / views used by MisUnitsConfig.cpp
struct SRandomUnitDef {         // one unit definition of a random group
    char _d00[0x08];
    int m_nType;                // +08 EUnitType
    char* m_pszCountry;         // +0c
    char* m_pszClass;           // +10 0 = any class of the country
    int m_nSide;                // +14
};
struct SRandomInstView;
struct SRandomGroupView {       // CRandomUnitGroup
    char _r00[0x58];
    SRandomUnitDef** m_ppDefs;  // +58
    char _r5c[0x68 - 0x5c];
    SRandomInstView** m_ppInstances;    // +68 (CRandomUnitGroup::m_instances data)
    int m_nInstances;           // +6c
    char _r70[0x74 - 0x70];
    int m_nLeaderDef;           // +74
    char _r78[0xa8 - 0x78];
    long m_nEntryDate;          // +a8
    long m_nEntryTime;          // +ac
    long m_nExitDate;           // +b0
    long m_nExitTime;           // +b4
};
inline bool CMisUnitsConfig::IsInTimeWindow(SRandomGroupView* group)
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
struct SRandomInstView : public CEarthCoords {   // CRandomUnitGroupInst: position first
    char _i20[0x50 - 0x20];
    float m_fSpeed;             // +50
    float m_fHeading;           // +54
    long m_nReportInterval;     // +58 minutes between radio reports, <0 = never
    long m_nReportChance;       // +5c percent
    double m_dReportTimer;      // +60 seconds until the next report
};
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
struct SGunCtl {                // weapon controller returned by the stations' sAutoPointers
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void Fire(int stop, float arg);     // +40
    virtual void _v44();
    virtual float GetElevation();               // +48
    virtual void _v4c(); virtual void _v50(); virtual void _v54(); virtual void _v58();
    virtual void _v5c();
    virtual void Order(float cmd);              // +60
    virtual void SetMode(int mode);             // +64
    char _g04[0x48 - 0x04];
    unsigned int m_nFlags;      // +48 4: AA gun, 8: deck gun
    char _g4c[0x70 - 0x4c];
    float m_fRate;              // +70
    char _g74[0x98 - 0x74];
    unsigned char m_nState;     // +98 bit 0: busy
};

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

#endif // MISUNITS_VIEWS_H
