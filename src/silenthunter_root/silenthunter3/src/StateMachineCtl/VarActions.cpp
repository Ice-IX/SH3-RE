// VarActions.cpp - the variable actions of the state machine scripts (StateMachineCtl.act, third
// object, 0x100028e0-0x10002cef; name not attested).  Global variables live in Utils.dll's default
// variable set, local ones in the set of the state machine's object (its user data).
// Values are floats; arguments are split by SME::CArgsParser (spaces or commas).  Set/Remove are
// execution actions, IsEqual/IsBetween conditions (the range test itself is IVariables::Test).
#include "StdAfx.h"
#include "StateMachineCtl.h"
#include "../Kernel/EngOperators.h"

IVariables *g_pGlobalVars = GetDefaultSet();
SME::CArgsParser g_VarArgs;

inline IVariables *LocalVars(void *owner) { return GetLocalVarsFrom((sRefTarget *)((SME::IStateMachine *)owner)->GetUserData()); }

// "SetGlobalVar name, value"
class SetGlobalVar : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: STATEMACHINECTL 0x100028e0
bool SetGlobalVar::Execute(void *owner, char *args)
{
    g_VarArgs.Assign(args);
    char *name = g_VarArgs.GetStringParam(1);
    float value = g_VarArgs.GetFloatParam(2);
    g_pGlobalVars->SetFloat(name, value);
    return true;
}

// "RemoveGlobalVar name"
class RemoveGlobalVar : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: STATEMACHINECTL 0x10002930
bool RemoveGlobalVar::Execute(void *owner, char *args) { return g_pGlobalVars->Remove(args); }

// "IsGlobalVarEqual name, value"
class IsGlobalVarEqual : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: STATEMACHINECTL 0x10002950
bool IsGlobalVarEqual::Execute(void *owner, char *args)
{
    g_VarArgs.Assign(args);
    char *name = g_VarArgs.GetStringParam(1);
    float value = g_VarArgs.GetFloatParam(2);
    return g_pGlobalVars->IsEqual(name, value);
}

// "IsGlobalVarBetween name, lo, hi"
class IsGlobalVarBetween : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: STATEMACHINECTL 0x100029a0
bool IsGlobalVarBetween::Execute(void *owner, char *args)
{
    g_VarArgs.Assign(args);
    char *name = g_VarArgs.GetStringParam(1);
    float lo = g_VarArgs.GetFloatParam(2);
    float hi = g_VarArgs.GetFloatParam(3);
    return g_pGlobalVars->Test(name, lo, hi);
}

// "SetLocalVar name, value"
class SetLocalVar : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: STATEMACHINECTL 0x10002a00
bool SetLocalVar::Execute(void *owner, char *args)
{
    IVariables *vars = LocalVars(owner);
    g_VarArgs.Assign(args);
    char *name = g_VarArgs.GetStringParam(1);
    float value = g_VarArgs.GetFloatParam(2);
    vars->SetFloat(name, value);
    return true;
}

// "RemoveLocalVar name"
class RemoveLocalVar : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: STATEMACHINECTL 0x10002a60
bool RemoveLocalVar::Execute(void *owner, char *args) { return LocalVars(owner)->Remove(args); }

// "IsLocalVarEqual name, value"
class IsLocalVarEqual : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: STATEMACHINECTL 0x10002a90
bool IsLocalVarEqual::Execute(void *owner, char *args)
{
    IVariables *vars = LocalVars(owner);
    g_VarArgs.Assign(args);
    char *name = g_VarArgs.GetStringParam(1);
    float value = g_VarArgs.GetFloatParam(2);
    return vars->IsEqual(name, value);
}

// "IsLocalVarBetween name, lo, hi"
class IsLocalVarBetween : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: STATEMACHINECTL 0x10002af0
bool IsLocalVarBetween::Execute(void *owner, char *args)
{
    IVariables *vars = LocalVars(owner);
    g_VarArgs.Assign(args);
    char *name = g_VarArgs.GetStringParam(1);
    float lo = g_VarArgs.GetFloatParam(2);
    float hi = g_VarArgs.GetFloatParam(3);
    return vars->Test(name, lo, hi);
}

// Registers the actions for the lifetime of the DLL.
class CVarActions : public SME::CActionRegister
{
public:
    CVarActions();
};

// FUNCTION: STATEMACHINECTL 0x10002b70
CVarActions::CVarActions()
{
    SME::CAction::RegisterAction("SetGlobalVar", new SetGlobalVar, (SME::EActionType)1);
    SME::CAction::RegisterAction("RemoveGlobalVar", new RemoveGlobalVar, (SME::EActionType)1);
    SME::CAction::RegisterAction("IsGlobalVarEqual", new IsGlobalVarEqual, (SME::EActionType)0);
    SME::CAction::RegisterAction("IsGlobalVarBetween", new IsGlobalVarBetween, (SME::EActionType)0);
    SME::CAction::RegisterAction("SetLocalVar", new SetLocalVar, (SME::EActionType)1);
    SME::CAction::RegisterAction("RemoveLocalVar", new RemoveLocalVar, (SME::EActionType)1);
    SME::CAction::RegisterAction("IsLocalVarEqual", new IsLocalVarEqual, (SME::EActionType)0);
    SME::CAction::RegisterAction("IsLocalVarBetween", new IsLocalVarBetween, (SME::EActionType)0);
}
CVarActions g_VarActions;

// FUNCTION: STATEMACHINECTL 0x10002b60
// ?DeleteMe@CAction@SME (the inline `delete this` of StateMachine.h)
