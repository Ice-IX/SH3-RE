// SM_WatchMan.cpp - the state machine actions of the watch man (SH3Controllers.act, __FILE__
// .\SM_WatchMan.cpp; EngAlloc lines 20-27 must stay).  Each action finds the unit's WatchMan
// controller and calls its watch interface (WatchMan.h).  Class names not attested.
#include "WatchMan.h"
#include "../StateMachine/StateMachine.h"

// the owner of a running state machine (CAction::Execute's first argument): slot 14 is the unit
class SMOwner { public: virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03(); virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07(); virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11(); virtual void _v12(); virtual void _v13(); virtual sRefTarget *GetUnit(); };
#define WATCH_ACTION(name) class SM_##name : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
WATCH_ACTION(SetSector) WATCH_ACTION(StartRotate) WATCH_ACTION(StopRotate) WATCH_ACTION(RotateToTarget)
WATCH_ACTION(RotateToRest) WATCH_ACTION(IsAtMargin) WATCH_ACTION(IsWatchNotActive) WATCH_ACTION(IsWatchActive)

// registers the actions (a global object; name not attested)
class WatchManActions : public SME::CActionRegister { public: WatchManActions(); };

// FUNCTION: SH3CONTROLLERS 0x100111c0
WatchManActions::WatchManActions()
{
    // script names (StateMachine.dll; type 1 = action, 0 = condition) -> IWatchMan slot
    SME::CAction::RegisterAction("SetSector", new(__FILE__, __LINE__) SM_SetSector, (SME::EActionType)1);
    SME::CAction::RegisterAction("StartRotate", new(__FILE__, __LINE__) SM_StartRotate, (SME::EActionType)1);
    SME::CAction::RegisterAction("StopRotate", new(__FILE__, __LINE__) SM_StopRotate, (SME::EActionType)1);
    SME::CAction::RegisterAction("RotateToTarget", new(__FILE__, __LINE__) SM_RotateToTarget, (SME::EActionType)1);
    SME::CAction::RegisterAction("RotateToRest", new(__FILE__, __LINE__) SM_RotateToRest, (SME::EActionType)1);
    SME::CAction::RegisterAction("IsAtMargin", new(__FILE__, __LINE__) SM_IsAtMargin, (SME::EActionType)0);
    SME::CAction::RegisterAction("IsWatchNotActive", new(__FILE__, __LINE__) SM_IsWatchNotActive, (SME::EActionType)0);
    SME::CAction::RegisterAction("IsWatchActive", new(__FILE__, __LINE__) SM_IsWatchActive, (SME::EActionType)0);
}
WatchManActions g_WatchManActions;   // 0x1001f8d4
SME::CArgsParser g_WatchArgs;   // 0x1001f830

static inline sRuntimeInstance *FindWatchMan(sRefTarget *unit)
{
    return unit->controllers->FindByID(0, WATCHMAN_CLASSID, 0);
}

// The crew watch scripts: the owner of the running state machine supplies the unit (slot 14);
// the actions forward to the unit's WatchMan controller:
//   SetSector <from> <to>          the watch sector, bearing limits (see WatchMan.cpp)
//   StartRotate <speed> <0|1>      start sweeping the sector; StopRotate stops
//   RotateToTarget / RotateToRest  turn to the current target / back to the rest position
//   IsAtMargin                     condition: the sweep reached an end of the sector
//   IsWatchActive / IsWatchNotActive  condition: the watch is (not) active
// All return false when the unit has no WatchMan.
// FUNCTION: SH3CONTROLLERS 0x10010f10
bool SM_SetSector::Execute(void *owner, char *args)
{
    sRefTarget *unit = ((SMOwner *)owner)->GetUnit();
    if (unit) {
        g_WatchArgs.Assign(args);
        float from = g_WatchArgs.GetFloatParam(1);
        float to = g_WatchArgs.GetFloatParam(2);
        sRuntimeInstance *wm = FindWatchMan(unit);
        if (wm) {
            WATCHMAN_IFACE(wm)->SetSector(from, to);
            return true;
        }
    }
    return false;
}

// FUNCTION: SH3CONTROLLERS 0x10010f90
bool SM_StartRotate::Execute(void *owner, char *args)
{
    sRefTarget *unit = ((SMOwner *)owner)->GetUnit();
    if (unit) {
        g_WatchArgs.Assign(args);
        float speed = g_WatchArgs.GetFloatParam(1);
        bool b = g_WatchArgs.GetIntParam(2) != 0;
        sRuntimeInstance *wm = FindWatchMan(unit);
        if (wm) {
            WATCHMAN_IFACE(wm)->StartRotate(speed, b);
            return true;
        }
    }
    return false;
}

// FUNCTION: SH3CONTROLLERS 0x10011010
bool SM_StopRotate::Execute(void *owner, char *args)
{
    sRefTarget *unit = ((SMOwner *)owner)->GetUnit();
    if (unit) {
        sRuntimeInstance *wm = FindWatchMan(unit);
        if (wm) {
            WATCHMAN_IFACE(wm)->StopRotate();
            return true;
        }
    }
    return false;
}

// FUNCTION: SH3CONTROLLERS 0x10011050
bool SM_IsAtMargin::Execute(void *owner, char *args)
{
    sRefTarget *unit = ((SMOwner *)owner)->GetUnit();
    if (unit) {
        sRuntimeInstance *wm = FindWatchMan(unit);
        if (wm)
            return WATCHMAN_IFACE(wm)->IsAtMargin();
    }
    return false;
}

// FUNCTION: SH3CONTROLLERS 0x10011090
bool SM_RotateToTarget::Execute(void *owner, char *args)
{
    sRefTarget *unit = ((SMOwner *)owner)->GetUnit();
    if (unit) {
        sRuntimeInstance *wm = FindWatchMan(unit);
        if (wm) {
            WATCHMAN_IFACE(wm)->RotateToTarget();
            return true;
        }
    }
    return false;
}

// FUNCTION: SH3CONTROLLERS 0x100110d0
bool SM_RotateToRest::Execute(void *owner, char *args)
{
    sRefTarget *unit = ((SMOwner *)owner)->GetUnit();
    if (unit) {
        sRuntimeInstance *wm = FindWatchMan(unit);
        if (wm) {
            WATCHMAN_IFACE(wm)->RotateToRest();
            return true;
        }
    }
    return false;
}

// FUNCTION: SH3CONTROLLERS 0x10011110
bool SM_IsWatchActive::Execute(void *owner, char *args)
{
    sRefTarget *unit = ((SMOwner *)owner)->GetUnit();
    if (unit) {
        sRuntimeInstance *wm = FindWatchMan(unit);
        if (wm)
            return WATCHMAN_IFACE(wm)->IsWatchActive();
    }
    return false;
}

// FUNCTION: SH3CONTROLLERS 0x10011150
bool SM_IsWatchNotActive::Execute(void *owner, char *args)
{
    sRefTarget *unit = ((SMOwner *)owner)->GetUnit();
    if (!unit)
        return false;
    sRuntimeInstance *wm = FindWatchMan(unit);
    return wm ? !WATCHMAN_IFACE(wm)->IsWatchActive() : false;
//
//
}

// Compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10011190
// SME::CAction::DeleteMe
// FUNCTION: SH3CONTROLLERS 0x100111a0
// SM_SetSector::`scalar deleting destructor' (shared by all the actions)
// FUNCTION: SH3CONTROLLERS 0x100145f0
//   dynamic initializer ($E4)
