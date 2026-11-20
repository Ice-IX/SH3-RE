// AnimActions.cpp - the animation and talk actions of the state machine scripts
// (StateMachineCtl.act, fifth object, 0x10003700-0x10003d9f; name not attested).  Each action
// forwards to the SMActionInst below the state machine's object (its user data).
#include "StdAfx.h"
#include <stdlib.h>
#include <string.h>
#include "StateMachineCtl.h"
#include "../Kernel/EngOperators.h"

inline SMActionInst *GetInst(void *owner)
{
    sRefTarget *obj = (sRefTarget *)((SME::IStateMachine *)owner)->GetUserData();
    if (!obj)
        return 0;
    return (SMActionInst *)obj->subObjects->FindByID(0, SMACTIONINST_CLASSID, 0);
}

#define ANIM_ACTION(name) class name : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };

ANIM_ACTION(TrueAction)
// FUNCTION: STATEMACHINECTL 0x10003700
bool TrueAction::Execute(void *owner, char *args) { return true; }

ANIM_ACTION(FalseAction)
// FUNCTION: STATEMACHINECTL 0x10003710
bool FalseAction::Execute(void *owner, char *args) { return false; }

ANIM_ACTION(WaitForAnimAction)
// FUNCTION: STATEMACHINECTL 0x10003720
bool WaitForAnimAction::Execute(void *owner, char *args)
{
    SMActionInst *inst = GetInst(owner);
    if (inst)
        return inst->WaitForAnim();
    return false;
}

ANIM_ACTION(PlayAnimAction)
// FUNCTION: STATEMACHINECTL 0x10003760
bool PlayAnimAction::Execute(void *owner, char *args)
{
    SMActionInst *inst = GetInst(owner);
    if (inst)
        return inst->PlayAnim(args, 1.0f, true);
    return false;
}

ANIM_ACTION(ChangeAnimSpeedAction)
// FUNCTION: STATEMACHINECTL 0x100037a0
bool ChangeAnimSpeedAction::Execute(void *owner, char *args)
{
    sRefTarget *obj = (sRefTarget *)((SME::IStateMachine *)owner)->GetUserData();
    if (!obj)
        return false;
    SMActionInst *inst = (SMActionInst *)obj->subObjects->FindByID(0, SMACTIONINST_CLASSID, 0);
    if (args && *args) {
        char *name = strchr(args, ',');
        if (name)
            name++;
        float speed = (float)atof(args);
        if (inst)
            return inst->ChangeAnimSpeed(name, speed);
        return false;
    }
    return false;
}

ANIM_ACTION(PlayAnimIntrAction)
// FUNCTION: STATEMACHINECTL 0x10003820
bool PlayAnimIntrAction::Execute(void *owner, char *args)
{
    SMActionInst *inst = GetInst(owner);
    if (inst)
        return inst->PlayAnimIntr(args);
    return false;
}

ANIM_ACTION(StopAnimAction)
// FUNCTION: STATEMACHINECTL 0x10003860
bool StopAnimAction::Execute(void *owner, char *args)
{
    SMActionInst *inst = GetInst(owner);
    if (inst)
        return inst->StopAnim(0);
    return false;
}

ANIM_ACTION(PlayPhraseAction)
// FUNCTION: STATEMACHINECTL 0x100038a0
bool PlayPhraseAction::Execute(void *owner, char *args)
{
    SMActionInst *inst = GetInst(owner);
    if (inst)
        return inst->PlayPhrase(args);
    return false;
}

ANIM_ACTION(IsTalkingAction)
// FUNCTION: STATEMACHINECTL 0x100038e0
bool IsTalkingAction::Execute(void *owner, char *args)
{
    SMActionInst *inst = GetInst(owner);
    if (inst)
        return inst->IsTalking();
    return false;
}

ANIM_ACTION(IsNotTalkingAction)
// FUNCTION: STATEMACHINECTL 0x10003920
bool IsNotTalkingAction::Execute(void *owner, char *args)
{
    sRefTarget *obj = (sRefTarget *)((SME::IStateMachine *)owner)->GetUserData();
    if (!obj)
        return false;
    SMActionInst *inst = (SMActionInst *)obj->subObjects->FindByID(0, SMACTIONINST_CLASSID, 0);
    return inst ? !inst->IsTalking() : 0;
}

ANIM_ACTION(LipsChangeSetAction)
// FUNCTION: STATEMACHINECTL 0x10003960
bool LipsChangeSetAction::Execute(void *owner, char *args)
{
    SMActionInst *inst = GetInst(owner);
    if (inst)
        return inst->LipsChangeSet(args);
    return false;
}

ANIM_ACTION(FacialChangeSetAction)
// FUNCTION: STATEMACHINECTL 0x100039a0
bool FacialChangeSetAction::Execute(void *owner, char *args)
{
    SMActionInst *inst = GetInst(owner);
    if (inst)
        return inst->FacialChangeSet(args);
    return false;
}

ANIM_ACTION(WaitUntilElapsedAction)
// FUNCTION: STATEMACHINECTL 0x100039e0
bool WaitUntilElapsedAction::Execute(void *owner, char *args)
{
    SMActionInst *inst = GetInst(owner);
    if (inst)
        return inst->WaitUntilElapsed(args);
    return false;
}

ANIM_ACTION(EyeballSetTargetAction)
// FUNCTION: STATEMACHINECTL 0x10003a20
bool EyeballSetTargetAction::Execute(void *owner, char *args)
{
    SMActionInst *inst = GetInst(owner);
    if (inst)
        return inst->EyeballSetTarget(args);
    return false;
}

inline float Random01() { return (float)(Random32() * (1.0 / 4294967296.0)); }

ANIM_ACTION(RandomAction)
// FUNCTION: STATEMACHINECTL 0x10003a80
bool RandomAction::Execute(void *owner, char *args)
{
    float p;
    if (args && *args)
        p = (float)atof(args);
    else
        p = 0.5f;
    int r = (int)(Random01() * 32767.0);
    return r * (1.0f / 32767.0f) < p;
}

// Registers the actions for the lifetime of the DLL.  Script names and arguments:
//   conditions (type 0):
//     true / false                   always / never
//     WaitForAnim                    an animation is playing (starts the next queued one when not)
//     random [p]                     true with probability p (default 0.5), 1/32767 resolution
//     IsTalking / IsNotTalking       the LipsSync controller is (not) speaking
//   actions (type 1):
//     PlayAnim <anim>                play or queue an animation at normal speed
//     PlayAnimIntr <anim>            interrupt the current animation and play <anim>
//     StopAnim                       stop the animation, clear the queue
//     PlayPhrase <phrase>            speak a phrase (LipsSync)
//     LipsChangeSet / FacialChangeSet <set>
//     EyeballSetTarget <name>        CrtCamera, Cursor, Neutral or an object name
//     WaitUntilElapsed <seconds>     registered as an action; its result is ignored there
//     ChangeAnimSpeed <speed>[,<anim>]  without <anim>: all queued animations too
class CAnimActions : public SME::CActionRegister
{
public:
    CAnimActions();
};

// FUNCTION: STATEMACHINECTL 0x10003b00
CAnimActions::CAnimActions()
{
    SME::CAction::RegisterAction("true", new TrueAction, (SME::EActionType)0);
    SME::CAction::RegisterAction("false", new FalseAction, (SME::EActionType)0);
    SME::CAction::RegisterAction("WaitForAnim", new WaitForAnimAction, (SME::EActionType)0);
    SME::CAction::RegisterAction("random", new RandomAction, (SME::EActionType)0);
    SME::CAction::RegisterAction("IsTalking", new IsTalkingAction, (SME::EActionType)0);
    SME::CAction::RegisterAction("IsNotTalking", new IsNotTalkingAction, (SME::EActionType)0);
    SME::CAction::RegisterAction("PlayAnim", new PlayAnimAction, (SME::EActionType)1);
    SME::CAction::RegisterAction("PlayAnimIntr", new PlayAnimIntrAction, (SME::EActionType)1);
    SME::CAction::RegisterAction("StopAnim", new StopAnimAction, (SME::EActionType)1);
    SME::CAction::RegisterAction("PlayPhrase", new PlayPhraseAction, (SME::EActionType)1);
    SME::CAction::RegisterAction("LipsChangeSet", new LipsChangeSetAction, (SME::EActionType)1);
    SME::CAction::RegisterAction("FacialChangeSet", new FacialChangeSetAction, (SME::EActionType)1);
    SME::CAction::RegisterAction("EyeballSetTarget", new EyeballSetTargetAction, (SME::EActionType)1);
    SME::CAction::RegisterAction("WaitUntilElapsed", new WaitUntilElapsedAction, (SME::EActionType)1);
    SME::CAction::RegisterAction("ChangeAnimSpeed", new ChangeAnimSpeedAction, (SME::EActionType)1);
}
CAnimActions g_AnimActions;

// FUNCTION: STATEMACHINECTL 0x10003a60
// ??_G of the actions (one survivor after /OPT:ICF)
