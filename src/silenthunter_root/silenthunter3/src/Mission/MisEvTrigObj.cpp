// MisEvTrigObj.cpp -- evaluation of mission events, triggers and objectives.
#include "MisContacts.h"   // (in front of MisEvTrigObj.h: the object's plain .rdata head 0x529e68 is kContactUnknown; g_pContactsMgr->ForgetUnit is the real class's) Reconstructed; function addresses refer to the vanilla 1.4b sh3.exe.
// TU: 0x4b54d0-0x4b604f, rdata 0x529e68-0x529e87.  The torpedo data computer (CTDC, 0x4b6050-0x4b793f) is MisTDC.cpp
// (pb26 split; its lines here are `//` pads: this TU has __LINE__ users, every line keeps its number).
#include "MisEvTrigObj.h"
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP7)
#include "../CommunityPatches/CPStieblerCmd.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_NULL_GRID_ORDER(grid)            grid
#endif
#include "../Stability/Stability.h"      // (before the #line: no __LINE__ below moves)
#line 6

inline void MT_L1(); inline void MT_L2(); inline void MT_L3(); inline void MT_L4(); inline void MT_L5(); inline void MT_L6(); inline void MT_L7(); inline CObjective* FindObjective(CMission* m, const char* name) { return m->FindObjectiveByName(name); }   // FindObjective: name is ours (import order, fableL18): sh3.exe loads CMission::FindObjectiveByName in front of FindMapZoneByName of CheckZoneTrigger, the first function of the object, so a dropped COMDAT at the head of the object names it: an inline around the call that both users expand (byte-identical).  MT_L1..7: FITTED (emission order, pb25): the late chain (no code), defined on the last line; codegen-recipes items 104/108
// How mission scripting works (sh3.exe; evaluated every 91 s of game time by
// CMisUnitsConfig::ApplyLogicUpdate, MisUnits.cpp).  The objects come from the mission file
// (SimData CMission): objectives, triggers and events, each identified by its SimData class id.
// - Triggers become "triggered" once and stay so: unit in zone (a player boat inside the map
//   zone: radius in km and a depth band; server only, replicated with CLocationReachedMsg), time
//   (minutes after the mission start), objective complete/failed, unit or group destroyed N
//   times, and tonnage sunk (the last three from kill events, ResolveKillEvent in MisUnits.cpp).
// - An event fires when all of its triggers are triggered (UpdateEventTriggers); a fired event
//   is executed until done: show a radio message (and drop time compression), change an
//   objective (flag 1 reveals it, 4 completes it, 2 fails it), or change units (flag 1: set the
//   entry date/time of a unit or group to now, flag 2: remove it).
// - Objectives: reach a zone, destroy a named unit/group N times, or sink a tonnage.  State
//   0 open, 1 complete, 2 failed.  Types 0 and 2 must be complete for AreObjectivesComplete;
//   2/3 are presumably hidden versions of 0/1 (an event turns 2 into 0 and 3 into 1, and
//   types 2/3 ignore kills and zones).
// - Tonnage counts skip types 300-306, 400-408, 105, 203, 500-501; the side filter (m_nArg2)
//   2 skips submarines, 1 skips types 0-13 and 200-203.
// - In a career patrol (CMission+0x08 set) none of this runs; UpdatePatrolOrders checks the
//   patrol order instead: reach the ordered grid square and stay 24 hours (86400 s) in it.
// (The remaining `//` lines are padding left by the CTDC code that moved to MisTDC.cpp; line
// numbers matter in this file because of the __LINE__ users on lines 58 and 124.)
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
// FUNCTION: SH3 0x004b5970
void CMisUnitsConfig::CheckZoneObjective(CZoneObjective* obj)
{ MT_L3();
    if (!m_bIsServer)
        return;
    if (obj->m_nType == 2 || obj->m_nType == 3)
        return;
    CMapZone* zone = (CMapZone*)obj->m_lTypeID;
    if (!zone) {
        zone = ((CMissionMgr*)g_pSim)->m_pMission->FindMapZoneByName(obj->m_pszZone);
        if (!zone)
            return;
    }
    if (obj->m_nState == 0 && IsInPlayerRange(zone)) {
        CLocationReachedMsg* msg = new(EngAlloc(sizeof(CLocationReachedMsg), __FILE__, __LINE__)) CLocationReachedMsg(false);
        msg->Init(*(MsgNet::SIDNet*)&m_nPlayerId,obj->m_ID);
        MsgNet::GetDefaultMessenger()->Post(msg ? (MsgNet::IMessage*)((char*)msg + 4) : 0, 0, 0);
        obj->m_nState = 1;
    }
}

// FUNCTION: SH3 0x004b5580
void CMisUnitsConfig::CheckNameTrigger(CCountTrigger* trig, SUnitKilledEvent* ev)
{ MT_L1();
    if (STAB_SEL(trig->m_nArg && ev->m_pszGroup && strcmp(ev->m_pszGroup, (const char*)trig->m_nArg) == 0, strcmp(ev->m_pszGroup, (const char*)trig->m_nArg) == 0))   // MIS-07: a nameless trigger/unit is no match
        trig->m_nCount++;
    if (!trig->m_bTriggered && trig->m_nCount >= trig->m_nArg2)
        trig->m_bTriggered = true;
}

// FUNCTION: SH3 0x004b55e0
void CMisUnitsConfig::CheckGroupTrigger(CCountTrigger* trig, SUnitKilledEvent* ev)
{ MT_L1();
    if (trig->m_bTriggered)
        return;
    if (STAB_SEL(trig->m_nArg && ev->m_pszName && strcmp(ev->m_pszName, (const char*)trig->m_nArg) == 0, strcmp(ev->m_pszName, (const char*)trig->m_nArg) == 0))   // MIS-07
        trig->m_bTriggered = true;
}

STAB_SWITCH(FixMissionTimeTrigger, 0)
// FUNCTION: SH3 0x004b5a30
void CMisUnitsConfig::CheckTimeTrigger(CTimeTrigger* trig)
{ MT_L3();
    long time = m_pTime->m_nTime;
    long date = m_pTime->m_nDate;
    if (trig->m_bTriggered)
        return;
    if (trig->m_nDate == 0) {
        CMission* m = ((CMissionMgr*)g_pSim)->m_pMission;
        SYSTEMTIME st;
        MinutesFromStartToSystemTime(&st,
            (m->m_nStartYear * 100 + m->m_nStartMonth) * 100 + m->m_nStartDay,
            m->m_nStartHour * 100 + m->m_nStartMinute, trig->m_nMinutes);
        trig->m_nDate = (st.wYear * 100 + st.wMonth) * 100 + st.wDay;
        trig->m_nTime = st.wHour * 100 + st.wMinute;
    }
    // MIS-18 (B, FixMissionTimeTrigger): fire once the current date is past the trigger's date (the original
    // compares the other way round, so a next-day trigger fired at once and one missed at midnight never)
    if (STAB_FIX(FixMissionTimeTrigger)) {
        if (date > trig->m_nDate || trig->m_nDate == date && time >= trig->m_nTime)
            trig->m_bTriggered = true;
    } else
    if (trig->m_nDate > date || trig->m_nDate == date && time >= trig->m_nTime)
        trig->m_bTriggered = true;
}

//
//
//
//
//
//
//
//
//
// FUNCTION: SH3 0x004b54d0
void CMisUnitsConfig::CheckZoneTrigger(CZoneTrigger* trig)
{
    if (!m_bIsServer || trig->m_bTriggered)
        return;
    CMapZone* zone = (CMapZone*)trig->m_lTypeID;
    if (!zone) {
        zone = ((CMissionMgr*)g_pSim)->m_pMission->FindMapZoneByName(trig->m_pszZone);
        if (!zone)
            return;
    }
    if (IsInPlayerRange(zone)) {
        CLocationReachedMsg* msg = new(EngAlloc(sizeof(CLocationReachedMsg), __FILE__, __LINE__)) CLocationReachedMsg(false);
        msg->Init(*(MsgNet::SIDNet*)&m_nPlayerId,trig->m_ID);
        MsgNet::GetDefaultMessenger()->Post(msg ? (MsgNet::IMessage*)((char*)msg + 4) : 0, 0, 0);
        trig->m_bTriggered = true;
    }
}

// FUNCTION: SH3 0x004b5bb0
void CMisUnitsConfig::DoUnitEntryEvent(CEvent* ev, CMissionMgr* mgr)
{ MT_L4();
    ev->m_bDone = true;
    if (*(unsigned int*)&((CEventUpdInst *)ev)->m_nFlags & 1) {
        CUnit* unit = mgr->m_pMission->FindUnitByName(((CEventUpdInst *)ev)->m_pszTarget, 0);
        if (unit) {
            unit->m_nEntryDate = m_nEntryDate;
            unit->m_nEntryTime = m_nEntryTime;
            return;
        }
        CUnitGroup* group = mgr->m_pMission->FindGroupByName(((CEventUpdInst *)ev)->m_pszTarget);
        if (group)
            group->SetEntryDateTime(m_nEntryDate, m_nEntryTime);
    } else if (*(unsigned int*)&((CEventUpdInst *)ev)->m_nFlags & 2) {
        CUnit* unit = mgr->m_pMission->FindUnitByName(((CEventUpdInst *)ev)->m_pszTarget, 0);
        if (unit) {
            if (unit->m_bPersistent) {
                g_pContactsMgr->ForgetUnit((SContactUnit*)unit);
                mgr->m_pRemover->RemoveUnit(unit);
            } else {
                g_pContactsMgr->ForgetUnit((SContactUnit*)unit);
                mgr->m_pMission->DeleteUnit(0, unit);
            }
            return;
        }
        CUnitGroup* group = mgr->m_pMission->FindGroupByName(((CEventUpdInst *)ev)->m_pszTarget);
        if (!group || !group->m_pLeader)
            return;
        g_pContactsMgr->ForgetUnit((SContactUnit*)group);
        for (int i = 0; i < group->m_units.m_size; i++)
            g_pContactsMgr->ForgetUnit((SContactUnit*)group->m_units.m_data[i]);
        if (group->m_pLeader->m_bPersistent == true) {
            STAB_DO(TVector<CUnit*> units; int k; for (k = 0; k < group->m_units.m_size; k++) units.push_back(group->m_units.m_data[k]); for (k = 0; k < units.m_size; k++) mgr->m_pRemover->RemoveUnit(units.m_data[k]); for (k = 0; k < mgr->m_pMission->m_groups.m_size; k++) if (mgr->m_pMission->m_groups.m_data[k] == group) { if (group->m_units.m_size) mgr->m_pMission->DeleteGroup(group); break; } return) while (group->m_units.m_size)   // MIS-10: each unit once, then the group if it is still there
                mgr->m_pRemover->RemoveUnit(group->m_units.m_data[0]);
        } else {
            mgr->m_pMission->DeleteGroup(group);
        }
    }
}

// FUNCTION: SH3 0x004b5d20
bool CMisUnitsConfig::AreObjectivesComplete()
{ MT_L4();
    CMission* m = ((CMissionMgr*)g_pSim)->m_pMission;
    int n = m->m_objectives.m_size;
    for (int i = 0; i < n; i++) {
        CObjective* obj = m->m_objectives.m_data[i];
        if (obj->m_nType == 0 && (obj->m_nState == 0 || obj->m_nState == 2))
            return false;
        if (obj->m_nType == 2 && (obj->m_nState == 0 || obj->m_nState == 2))
            return false;
    }
    return true;
}

// FUNCTION: SH3 0x004b5d80
void CMisUnitsConfig::UpdateTriggers()
{ MT_L4();
    for (int i = 0; i < ((CMissionMgr*)g_pSim)->m_pMission->m_triggers.m_size; i++) {
        CTrigger* trig = ((CMissionMgr*)g_pSim)->m_pMission->m_triggers.m_data[i];
        switch (trig->GetTypeID()) {
        case TRIGGER_UNIT_IN_ZONE:
            CheckZoneTrigger((CZoneTrigger*)trig);
            break;
        case TRIGGER_TIME:
            CheckTimeTrigger((CTimeTrigger*)trig);
            break;
        case TRIGGER_OBJECTIVE: {
            CObjectiveTrigger* t = (CObjectiveTrigger*)trig;
            if (t->m_bTriggered)
                break;
            CObjective* obj = (CObjective*)t->m_lTypeID;
            if (!obj) {
                obj = FindObjective(((CMissionMgr*)g_pSim)->m_pMission, t->m_pszObjective);
                if (!obj)
                    break;
            }
            if (t->m_nWanted == 0 && obj->m_nState == 1)
                t->m_bTriggered = true;
            else if (t->m_nWanted == 1 && obj->m_nState == 2)
                t->m_bTriggered = true;
            break;
        }
        }
    }
}

// FUNCTION: SH3 0x004b5e50
void CMisUnitsConfig::UpdateObjectives()
{ MT_L4();
    for (int i = 0; i < ((CMissionMgr*)g_pSim)->m_pMission->m_objectives.m_size; i++) {
        CObjective* obj = ((CMissionMgr*)g_pSim)->m_pMission->m_objectives.m_data[i];
        if (obj->IsType(OBJECTIVE_REACH_ZONE))
            CheckZoneObjective((CZoneObjective*)obj);
    }
}

// FUNCTION: SH3 0x004b5eb0
void CMisUnitsConfig::UpdateEvents()
{ MT_L4();
    for (int i = 0; i < ((CMissionMgr*)g_pSim)->m_pMission->m_events.m_size; i++) {
        CEvent* ev = ((CMissionMgr*)g_pSim)->m_pMission->m_events.m_data[i];
        if (!ev->m_bFired || ev->m_bDone)
            continue;
        switch (ev->GetTypeID()) {
        case EVENT_DISPLAY_MESSAGE:
            DoMessageEvent(ev, ((CMissionMgr*)g_pSim));
            break;
        case EVENT_SET_OBJECTIVE:
            DoObjectiveEvent(ev, ((CMissionMgr*)g_pSim));
            break;
        case EVENT_UNIT_ENTRY:
            DoUnitEntryEvent(ev, ((CMissionMgr*)g_pSim));
            break;
        }
    }
}

// FUNCTION: SH3 0x004b5f50
bool CMisUnitsConfig::UpdateEventTriggers(CEvent* ev)
{ MT_L4();
    if (ev->m_triggerNames.m_size != ev->m_triggers.m_size) { STAB_DO(ev->m_triggers.m_size = 0)   // MIS-20: re-resolve from scratch (no growth per logic step)
        for (int i = 0; i < ev->m_triggerNames.m_size; i++) {
            CTrigger* trig = ((CMissionMgr*)g_pSim)->m_pMission->FindTriggerByName(ev->m_triggerNames[i]);
            if (trig)
                ev->m_triggers.push_back(trig);
        }
    }
    if (ev->m_bFired)
        return false;
    for (int i = 0; i < ev->m_triggers.m_size; i++)
        if (!ev->m_triggers.m_data[i]->m_bTriggered)
            return false;
    ev->m_bFired = true;
    return true;
}

// FUNCTION: SH3 0x004b6000
void CMisUnitsConfig::ResolveEventTriggers()
{ MT_L4();
    for (int i = 0; i < ((CMissionMgr*)g_pSim)->m_pMission->m_events.m_size; i++)
        UpdateEventTriggers(((CMissionMgr*)g_pSim)->m_pMission->m_events.m_data[i]);
}

// FUNCTION: SH3 0x004b5640
void CMisUnitsConfig::DoMessageEvent(CEvent* ev, CMissionMgr* mgr)
{ MT_L1();
    if (g_pRadioReports->AreRadioReportsOn() || ((CEventMessage *)ev)->m_b45) {
        g_pRadioReports->ShowRadioMessage((CGameSim*)mgr, (CLogbook*)((char*)mgr->m_pRemover + 0x27d8), (char*)((CEventMessage *)ev)->m_pszTarget, ((CEventMessage *)ev)->m_b45, 0, 0);
        ev->m_bDone = true;
        GetTimeComprManager()->SetTimeCompr(1, 1.0f);
    }
    if (!((CEventMessage *)ev)->m_nFlags)
        ev->m_bDone = true;
}

// FUNCTION: SH3 0x004b56b0
void CMisUnitsConfig::DoObjectiveEvent(CEvent* ev, CMissionMgr* mgr)
{ MT_L1();
    CObjective* obj = FindObjective(mgr->m_pMission, ((CEventUpdObj *)ev)->m_pszTarget);
    if (!obj)
        return;
    ev->m_bDone = true;
    if (((CEventUpdObj *)ev)->m_nFlags & 1) {
        if (obj->m_nType == 2)
            obj->m_nType = 0;
        if (obj->m_nType == 3)
            obj->m_nType = 1;
    }
    if (obj->m_nState == 0 && (((CEventUpdObj *)ev)->m_nFlags & 4)) {
        obj->m_nState = 1;
        return;
    }
    if (obj->m_nState == 0 && (((CEventUpdObj *)ev)->m_nFlags & 2))
        obj->m_nState = 2;
}

// FUNCTION: SH3 0x004b5720
void CMisUnitsConfig::UpdatePatrolOrders()
{ MT_L1();
    if (!m_pPos || !CP_NULL_GRID_ORDER(m_pszGrid))   // (community-patch build: stiebler.null_grid_fix may install an order)
        return;
    if (!m_bReached && strcmp(m_pszGrid, GetGridName(m_pPos, false)) == 0)
        m_bReached = true;
    if (m_bReached && !m_bDone && strcmp(m_pszGrid, GetGridName(m_pPos, false)) == 0) {
        m_fTimeInGrid += 91.0f;
        if (m_fTimeInGrid >= 86400.0f)
            m_bDone = true;
    }
}

// FUNCTION: SH3 0x004b5800
bool IsStaticClass(int cls)
{ MT_L1();
    if (cls >= 500 && cls <= 501)
        return true;
    return false;
}

// FUNCTION: SH3 0x004b5900
void CMisUnitsConfig::UpdateNamedObjective(CDestroyObjective* obj, SUnitKilledEvent* ev)
{ MT_L2();
    if (obj->m_nType == 2 || obj->m_nType == 3)
        return;
    if (STAB_SEL(obj->m_nArg && ev->m_pszGroup && strcmp(ev->m_pszGroup, (const char*)obj->m_nArg) == 0, strcmp(ev->m_pszGroup, (const char*)obj->m_nArg) == 0))   // MIS-07
        obj->m_nCount++;
    if (obj->m_nState == 0 && obj->m_nCount >= obj->m_nArg2)
        obj->m_nState = 1;
}

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// FUNCTION: SH3 0x004b5af0 (side filter reads trig->m_nArg2 at each test: the side==1 re-test after IsSubmarineType() stays)
void CMisUnitsConfig::UpdateTonnageTrigger(CCountTrigger* trig, SUnitKilledEvent* ev)
{ MT_L3();
    int cls = ev->m_nClass;
    if (IsAircraftClass(cls) || IsLandClass(cls) || cls == 105 || cls == 203 || cls == 306 ||
        cls == 408 || cls >= 500 && cls <= 501)
        return;
    if (trig->m_nArg2 == 2 && IsSubmarineClass(cls)) return;
    if (trig->m_nArg2 == 1 && (IsWarshipClass(cls) || IsMerchantClass(cls))) return;
    trig->m_nCount += ev->m_nTonnage;
    if (!trig->m_bTriggered && trig->m_nCount >= trig->m_nArg)
        trig->m_bTriggered = true;
}

// FUNCTION: SH3 0x004b5820 (side filter reads obj->m_nArg2 at each test, no side local: the re-test stays)
void CMisUnitsConfig::UpdateTonnageObjective(CDestroyObjective* obj, SUnitKilledEvent* ev)
{ MT_L1();
    if (obj->m_nType == 2 || obj->m_nType == 3)
        return;
    int cls = ev->m_nClass;
    if (IsAircraftClass(cls) || IsLandClass(cls) || cls == 105 || cls == 203 || cls == 306 ||
        cls == 408 || cls >= 500 && cls <= 501)
        return;

    if (obj->m_nArg2 == 2 && IsSubmarineClass(cls))
        return;
    if (obj->m_nArg2 == 1) {
        if (IsWarshipClass(cls) || IsMerchantClass(cls))
            return;
    }
    obj->m_nCount += ev->m_nTonnage;
    if (obj->m_nState == 0 && obj->m_nCount >= obj->m_nArg)
        obj->m_nState = 1;
}

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

inline void MT_L7() { MT_L6(); } inline void MT_L6() { MT_L5(); } inline void MT_L5() { MT_L4(); } inline void MT_L4() { MT_L3(); } inline void MT_L3() { MT_L2(); } inline void MT_L2() { MT_L1(); } inline void MT_L1() {}   // All functions of 0x4b54d0-0x4b604f are annotated (CTDC: MisTDC.cpp).
