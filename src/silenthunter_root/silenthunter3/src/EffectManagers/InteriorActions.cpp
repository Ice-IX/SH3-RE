// InteriorActions.cpp - the construction of InteriorEffectsManager and its state machine actions
// (EffectManagers.act, third object, 0x10002a70-0x10003a3f; name not attested).  A separate object
// from InteriorEffectsManager.cpp: the original emits these functions after the whole end phase of
// the manager's object (its destructor and erase(first, last), 0x100029a0/0x100028e0), with the
// CInteriorTimers vftable and so CTimers::IsElapsed/Start (inline in EffectManagers.h) and the
// std::map<std::string, float> members only they use; see docs/effectmanagers.md.
#include "StdAfx.h"
#include "EffectManagers.h"
#include "../Kernel/EngOperators.h"

// ---------------------------------------------------------------------------
// The actions (owner: the state machine; its user data is the object whose controllers hold the
// manager)
// ---------------------------------------------------------------------------
static inline InteriorEffectsManager *GetManager(void *owner)
{
    sRefTarget *obj = (sRefTarget *)((SME::IStateMachine *)owner)->GetUserData();
    if (!obj)
        return 0;
    return (InteriorEffectsManager *)obj->controllers->FindByID(0, INTERIOREFFECTSMANAGER_CLASSID, 0);
}

// "StartEffect name"
class StartEffectAction : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x100036b0
bool StartEffectAction::Execute(void *owner, char *args)
{
    InteriorEffectsManager *mgr = GetManager(owner);
    if (!mgr)
        return false;
    return mgr->StartEffect(args);
}

// "StopEffect name"
class StopEffectAction : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x100036f0
bool StopEffectAction::Execute(void *owner, char *args)
{
    InteriorEffectsManager *mgr = GetManager(owner);
    if (!mgr)
        return false;
    return mgr->StopEffect(args);
}

// "PlayRandomEffects category, count"
class PlayRandomEffectsAction : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x10003730
bool PlayRandomEffectsAction::Execute(void *owner, char *args)
{
    InteriorEffectsManager *mgr = GetManager(owner);
    if (!mgr)
        return false;
    SME::CArgsParser parser(0);
    parser.Assign(args);
    int category = parser.GetIntParam(1);
    return mgr->PlayRandomEffects(category, parser.GetIntParam(2));
}

// "StopEffects"
class StopEffectsAction : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x100037c0
bool StopEffectsAction::Execute(void *owner, char *args)
{
    InteriorEffectsManager *mgr = GetManager(owner);
    if (!mgr)
        return false;
    return mgr->StopEffects();
}

// "StartTimer name, time"
class StartTimerAction : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x10003800
bool StartTimerAction::Execute(void *owner, char *args)
{
    SME::CArgsParser parser(0);
    parser.Assign(args);
    char *name = parser.GetStringParam(1);
    float time = parser.GetFloatParam(2);
    if (!name || !*name) {
        Trace("ERROR: A timer name must be specified in StartTimer");
        return false;
    }
    if (time == 0.0f) {
        Trace("ERROR: Invalid timer value specified in StartTimer");
        return false;
    }
    InteriorEffectsManager *mgr = GetManager(owner);
    if (!mgr)
        return false;
    mgr->m_Timers.Start(name, time);
    return true;
}

// "TimerElapsed name"
class TimerElapsedAction : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x100038d0
bool TimerElapsedAction::Execute(void *owner, char *args)
{
    InteriorEffectsManager *mgr = GetManager(owner);
    if (!mgr)
        return false;
    return mgr->m_Timers.IsElapsed(args);
}

// Registers the actions for the lifetime of the DLL (EActionType 1: a command the state machine
// executes, 0: a condition it tests).
class CInteriorActions : public SME::CActionRegister
{
public:
    CInteriorActions();
};

// FUNCTION: EFFECTMANAGERS 0x10003910
CInteriorActions::CInteriorActions()
{
    SME::CAction::RegisterAction("StartEffect", new StartEffectAction, (SME::EActionType)1);
    SME::CAction::RegisterAction("StopEffect", new StopEffectAction, (SME::EActionType)1);
    SME::CAction::RegisterAction("PlayRandomEffects", new PlayRandomEffectsAction, (SME::EActionType)1);
    SME::CAction::RegisterAction("StopEffects", new StopEffectsAction, (SME::EActionType)1);
    SME::CAction::RegisterAction("StartTimer", new StartTimerAction, (SME::EActionType)1);
    SME::CAction::RegisterAction("TimerElapsed", new TimerElapsedAction, (SME::EActionType)0);
}
CInteriorActions g_InteriorActions;


// Compiler-generated and STL members of this object (bound by sh3match):
