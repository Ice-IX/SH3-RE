// MisUnitsHelpers.h -- what MisUnitsConfig.cpp / MisUnits.cpp (and the TUs split from them) use beside
// CMisUnitsConfig: its inline time-window tests, the contacts, the multiplayer session, the gun targeting and
// the units' collision controllers.  Our file (name and contents); kept out of MisUnitsConfig.h so the class
// header does not carry these includes everywhere.
#ifndef MISUNITS_HELPERS_H
#define MISUNITS_HELPERS_H

#include "MisUnitsConfig.h"

// ---- helpers used by MisUnitsConfig.cpp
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

// Number of waypoints of a unit (CWaypointList::m_waypoints, CUnit+0x2c).
inline int GetWaypointCount(CUnit* unit) { return unit->m_waypoints.m_size; }
struct SRadioContact;
// StrDup (0x403e00): SimExternalData.h's inline, called out of line (Game.cpp's copy is the one kept)
#include "MisContacts.h"     // sUnitContact, CContactsManager, g_pContactsMgr
#include "../game/UnitInstance.h"   // CUnitInstance (FindDamageController's result)
sRuntimeInstance* __cdecl FindDamageController(sObject* r);   // 0x4b82a0 (Logging.cpp)

#include "../SH3/MPMaster.h"   // IMultiplayerSession, GetMultiplayerMaster (the "Multiplayer.Master" session; GetMode slot 31: 2 server, 3 client)



// ---- deck gun / AA targeting of the player's boat (0x30 bytes, created by CSubTargeting)
#include "MisFight.h"            // CSensorData / CSensorsCtl: the sensors the stations work



#include "GunTargeting.h"        // CGunTargeting (MisUnits.cpp)

#include "../SH3Collisions/ColisionableObject.h"   // ColisionableObject (COLOBJECT_CLASSID): the last attacker's network ID

#endif // MISUNITS_HELPERS_H
