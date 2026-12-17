// FakeActionCtl.cpp - keyboard-driven condition actions (StateMachineCtl.act, first object,
// 0x10001000-0x1000235f; name not attested).  FakeActionCtl registers, once, one condition action
// per distinct InputName; the action is true while (KeyStill), when (KeyDown) or after (KeyUp) its
// key is pressed, optionally only for the argument ParamName.
#include "StdAfx.h"
#include <string.h>
#include <map>
#include <string>
#include "StateMachineCtl.h"
#include "../Stability/Stability.h"
// One "Inputs" entry (CListProp element, 0x88 bytes).
struct SFakeInput
{
    int  m_nKey;                // +0x00 "Key"
    char m_szName[0x40];        // +0x04 "InputName"
    char m_szParam[0x40];       // +0x44 "ParamName"
    int  m_nEventType;          // +0x84 "EventType": 0 KeyStill, 1 KeyDown, 2 KeyUp
};

// One condition of an action (linked into the action's list).
class CFakeCond : public sAutoList
{
public:
    int  m_nKey;                // +0x0C
    char m_szParam[0x40];       // +0x10
    int  m_nEventType;          // +0x50

    CFakeCond(int key, int type, char *param, sAutoList **list);
    inline bool IsActive()
    {
        STAB_RETV((unsigned)m_nKey >= 256, false) if (m_nEventType == 0 && sInput::Input->keys[m_nKey] == 1.0f)   // MIS-50: keys[256]
            return true;
        if (m_nEventType == 1 && sInput::Input->keys[m_nKey] == 1.0f && sInput::Input->prevKeys[m_nKey] == 0.0f)
            return true;
        if (m_nEventType == 2 && sInput::Input->keys[m_nKey] == 0.0f && sInput::Input->prevKeys[m_nKey] == 1.0f)
            return true;
        return false;
    }
    inline bool IsParam(char *args)
    {
        if (!args)
            return true;
        if (!m_szParam)
            return false;
        return !strcmp(m_szParam, args);
    }
};

// The registered condition action: true if one of its conditions holds.  Not derived from
// SME::CAction (whose inline DeleteMe it does not have: its slot 1 is CGraphElem::DeleteMe);
// it only has the same vtable shape.
class CFakeAction : public SME::CGraphElem
{
public:
    sAutoList *m_pConds;        // +0x0C

    CFakeAction() { m_pConds = 0; }
    virtual inline ~CFakeAction()
    {
        while (m_pConds)
            delete m_pConds;
    }
    virtual bool Execute(void *owner, char *args);
};

class FakeActionCtl : public sController
{
public:
    bool        m_bRegistered;  // +0x40
    int         m_nManual;      // +0x44 CAction::RegisterManual() handle
    int         m_nInputs;      // +0x48 "Inputs" count
    SFakeInput *m_pInputs;      // +0x4C

    FakeActionCtl(sRuntimeInstance **list) : sController(list) { m_bRegistered = false; m_nManual = 0; m_nInputs = 0; m_pInputs = 0; }
    FakeActionCtl(FakeActionCtl &other) : sController(other) { m_bRegistered = false; m_nManual = 0; m_nInputs = 0; m_pInputs = 0; }
    virtual inline ~FakeActionCtl()
    {
        if (m_nManual)
            SME::CAction::UnRegisterActions(m_nManual);
        if (m_pInputs)
            delete m_pInputs;
    }
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
};

class FakeActionCtlClass : public CRuntimeProps
{
public:
    FakeActionCtlClass();
    virtual unsigned int GetClassID() { return FAKEACTIONCTL_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) { return new FakeActionCtl(list); }
};

extern FakeActionCtlClass g_FakeActionCtlClass;

// FUNCTION: STATEMACHINECTL 0x10001000
unsigned int FakeActionCtl::GetClassID() { return FAKEACTIONCTL_CLASSID; }
// FUNCTION: STATEMACHINECTL 0x10001010
bool FakeActionCtl::IsKindOf(unsigned int id) { return id == FAKEACTIONCTL_CLASSID || sController::IsKindOf(id); }
// FUNCTION: STATEMACHINECTL 0x10001040
sRuntimeClass *FakeActionCtl::GetRuntimeClass() { return &g_FakeActionCtlClass; }

// FUNCTION: STATEMACHINECTL 0x10001050
CFakeCond::CFakeCond(int key, int type, char *param, sAutoList **list) : sAutoList(list)
{
    m_nKey = key;
    m_nEventType = type;
    if (param)
        strcpy(m_szParam, param);
    else
        m_szParam[0] = 0;
}

// Condition test called by the state machine with the transition's argument string: the first
// condition whose key event holds decides (true if it has no ParamName filter or the filter
// equals the arguments); later conditions are not looked at.  An empty ParamName only matches
// an empty argument string (NULL arguments always match).
// FUNCTION: STATEMACHINECTL 0x100010a0
bool CFakeAction::Execute(void *owner, char *args)
{
    for (CFakeCond *c = (CFakeCond *)m_pConds; c; c = (CFakeCond *)c->next) {
        if (c->IsActive())
            return c->IsParam(args);
    }
    return false;
}


// FUNCTION: STATEMACHINECTL 0x10001340
sRuntimeInstance *FakeActionCtl::Clone() { return new FakeActionCtl(*this); }

// FUNCTION: STATEMACHINECTL 0x10001390
FakeActionCtlClass::FakeActionCtlClass()
{
    ExportClass("FakeActionCtl", "FakeActionCtl Action Controller.", (RuntimeCategory)1000,
        new CListProp("Inputs", "The arc's input conditions.", (void *)offsetof(FakeActionCtl, m_pInputs), (void *)offsetof(FakeActionCtl, m_nInputs), sizeof(SFakeInput),
            new CGroupProp("", "", (void *)0,
                new CCopyProp("Key", "input", "Keyboard code to activate input", (void *)offsetof(SFakeInput, m_nKey), 4,
                new CCopyProp("EventType", "enum {KeyStill, KeyDown, KeyUp}", "<Still> means condition is true when key is pressed. <KeyDown> is true only once at key down.", (void *)offsetof(SFakeInput, m_nEventType), 4,
                new CStrProp("InputName", "Name of the arc's condition input", (void *)offsetof(SFakeInput, m_szName), 0x40,
                new CStrProp("ParamName", "Param of the arc's condition input", (void *)offsetof(SFakeInput, m_szParam), 0x40, 0)))),
                0),
            0));
}
ENG_ASSERT_SIZE(SFakeInput, 0x88);
ENG_ASSERT_OFFSET(SFakeInput, m_nKey, 0x0);
ENG_ASSERT_OFFSET(SFakeInput, m_nEventType, 0x84);
ENG_ASSERT_OFFSET(SFakeInput, m_szName, 0x4);
ENG_ASSERT_OFFSET(SFakeInput, m_szParam, 0x44);
ENG_ASSERT_OFFSET(FakeActionCtl, m_pInputs, 0x4c);
ENG_ASSERT_OFFSET(FakeActionCtl, m_nInputs, 0x48);
FakeActionCtlClass g_FakeActionCtlClass;

// Runs once: opens a manual registration scope (released again by the destructor) and registers
// one CFakeAction per distinct InputName, adding one key condition per "Inputs" entry.  If the
// name is already taken by another registered condition action, RegisterAction deletes the new
// action and that entry is dropped; a later entry with the same name would still find the
// (deleted) action in the local map and add to it -- a latent bug of the original code.
// FUNCTION: STATEMACHINECTL 0x100021a0
void FakeActionCtl::Action(float dt)
{
    if (m_bRegistered)
        return;
    m_nManual = SME::CAction::RegisterManual();
    std::map<std::string, CFakeAction *> actions;
    for (int i = 0; i < m_nInputs; i++) {
        if (!m_pInputs[i].m_szName[0])
            continue;
        CFakeAction *action;
        std::map<std::string, CFakeAction *>::iterator it = actions.find(m_pInputs[i].m_szName);
        bool ok = true;
        if (it != actions.end())
            action = it->second;
        else {
            action = new CFakeAction;
            actions[m_pInputs[i].m_szName] = action;
            ok = SME::CAction::RegisterAction(m_pInputs[i].m_szName, (SME::CAction *)action, (SME::EActionType)0); STAB_DO(if (!ok) actions[m_pInputs[i].m_szName] = NULL)   // MIS-45: the refused action was deleted
        }
        if (STAB_SEL(ok && action, ok))   // MIS-45: no condition on a refused (deleted) action
            new CFakeCond(m_pInputs[i].m_nKey, m_pInputs[i].m_nEventType, m_pInputs[i].m_szParam, &action->m_pConds);
    }
    m_bRegistered = true;
}

// Compiler-generated and STL members of this object:
// FUNCTION: STATEMACHINECTL 0x100011a0
// ??3@YAXPAX@Z (operator delete)
// FUNCTION: STATEMACHINECTL 0x100011b0
// less<string>::operator()
// FUNCTION: STATEMACHINECTL 0x100011d0
// _Tree iterator _Inc
// FUNCTION: STATEMACHINECTL 0x10001230
// _Tree iterator _Dec
// FUNCTION: STATEMACHINECTL 0x10001290
// ?what@logic_error@std
// FUNCTION: STATEMACHINECTL 0x100012a0
// ??_Glogic_error@std
// FUNCTION: STATEMACHINECTL 0x100012e0
// ??_Glength_error@std
// FUNCTION: STATEMACHINECTL 0x10001310
// ??_Gout_of_range@std
// FUNCTION: STATEMACHINECTL 0x10001540
// ??_GCGroupProp
// FUNCTION: STATEMACHINECTL 0x10001560
// ??_GCListProp
// FUNCTION: STATEMACHINECTL 0x10001580
// ??_GCCopyProp
// FUNCTION: STATEMACHINECTL 0x100015a0
// ??_GCStrProp
// FUNCTION: STATEMACHINECTL 0x100015c0
// ?CreateInstance@FakeActionCtlClass
// FUNCTION: STATEMACHINECTL 0x10001610
// ??_GCFakeAction
// FUNCTION: STATEMACHINECTL 0x10001660
// _Tree::_Lbound
// FUNCTION: STATEMACHINECTL 0x100016b0
// ??0_Node
// FUNCTION: STATEMACHINECTL 0x10001700
// ??_GFakeActionCtl
// FUNCTION: STATEMACHINECTL 0x10001750
// _Buynode(value)
// FUNCTION: STATEMACHINECTL 0x100017f0
// _Tree::_Insert
// FUNCTION: STATEMACHINECTL 0x10001980
// ??0logic_error@std@@QAE@ABV01@@Z
// FUNCTION: STATEMACHINECTL 0x100019b0
// ??1logic_error@std
// FUNCTION: STATEMACHINECTL 0x100019d0
// ??0length_error@std@@QAE@ABV01@@Z
// FUNCTION: STATEMACHINECTL 0x10001a00
// _Buynode() (head)
// FUNCTION: STATEMACHINECTL 0x10001ab0
// _Tree::insert(value)
// FUNCTION: STATEMACHINECTL 0x10001b90
// _Tree::erase(iterator)
// FUNCTION: STATEMACHINECTL 0x10001e30
// ??0out_of_range@std@@QAE@ABV01@@Z
// FUNCTION: STATEMACHINECTL 0x10001e60
// _Tree::_Erase
// FUNCTION: STATEMACHINECTL 0x10001eb0
// _Tree::insert(where, value)
// FUNCTION: STATEMACHINECTL 0x10002070
// map::operator[]
// FUNCTION: STATEMACHINECTL 0x100020e0
// _Tree::erase(first, last)
