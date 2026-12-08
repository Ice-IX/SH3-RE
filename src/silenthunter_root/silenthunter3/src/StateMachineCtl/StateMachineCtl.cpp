// StateMachineCtl.cpp - the StateMachineCtl controller (StateMachineCtl.act, second object,
// 0x10002360-0x100028df; name not attested).  On its first Action it finds or creates the
// object's StateMachineWrapper, hands it the graph name, moves itself below the wrapper and
// creates the object's SMActionInst sub-object.
#include "StdAfx.h"
#include <stdio.h>
#include <string.h>
#include "StateMachineCtl.h"
#include "../Kernel/EngOperators.h"
#include "../Stability/Stability.h"
class StateMachineCtl : public sController
{
public:
    char  m_szGraph[0x40];              // +0x40 "GraphName"
    int   m_nDebugKey;                  // +0x80 "ShowDebug"
    bool  m_bDebugDefault;              // +0x84 "DebugDefault"
    bool  m_bInit;                      // +0x85
    StateMachineWrapper *m_pWrapper;    // +0x88
    sObject *m_pObj;                    // +0x8C
    sObject *m_pChild;                  // +0x90 the object's first child when last checked
    SMActionInst *m_pInst;              // +0x94

    __forceinline StateMachineCtl(sRuntimeInstance **list) : sController(list)
    {
        m_nDebugKey = 0; m_bDebugDefault = false; m_bInit = false; m_pWrapper = 0; m_pObj = 0; m_pInst = 0;
        m_szGraph[0] = 0;
    }
    StateMachineCtl(StateMachineCtl &other);
    virtual ~StateMachineCtl() {}
    virtual unsigned int GetClassID() { return STATEMACHINECTL_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == STATEMACHINECTL_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void OnChildChanged();      // 14
};

class StateMachineCtlClass : public CRuntimeProps
{
public:
    StateMachineCtlClass();
    virtual unsigned int GetClassID() { return STATEMACHINECTL_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) { return new StateMachineCtl(list); }
};

// Speaks a number digit by digit: for 123 with prefix "P" the phrases "P1", "P2", "P3_end" are
// played in turn (the voice files supply one phrase per digit plus a closing variant of each).
// FUNCTION: STATEMACHINECTL 0x10002360
bool SayNumber(sObject *obj, SMActionInst *inst, unsigned int number, char *prefix)
{
    char name[64] = "";
    char digits[32] = "";
    int len = 0;
    sprintf(digits, "%u", number);
    if (prefix) {
        STAB_DO(strncpy(name, prefix, 0x40 - 6); name[0x40 - 6] = 0) STAB_ORIG(strncpy(name, prefix, 0x40))   // MIS-49: room for a digit and "_end"; prefixes up to 58 characters unchanged
        len = strlen(name);
    }
    char *p = digits + 1;
    for (char c = digits[0]; c; c = *p++) {
        name[len] = c;
        name[len + 1] = 0;
        if (!*p)
            strcat(name, "_end");
        inst->PlayPhrase(name);
    }
    return true;
}

// FUNCTION: STATEMACHINECTL 0x100024a0
StateMachineCtl::StateMachineCtl(StateMachineCtl &other) : sController(other)
{
    m_nDebugKey = 0; m_bDebugDefault = false; m_bInit = false; m_pWrapper = 0; m_pObj = 0; m_pInst = 0;
    strcpy(m_szGraph, other.m_szGraph);
}

// First call: set up wrapper + SMActionInst (see the file header); the controller re-links
// itself into the wrapper's controller list so the wrapper drives it.  Later calls watch the
// object's first child (the character's body/model): without one the state machine is paused,
// and when it changes the action state and the machine are reset.
// FUNCTION: STATEMACHINECTL 0x10002510
void StateMachineCtl::Action(float dt)
{
    if (!m_bInit) {
        m_pObj = (sObject *)target;
        m_pWrapper = (StateMachineWrapper *)m_pObj->controllers->FindByID(0, STATEMACHINEWRAPPER_CLASSID, 0);
        if (!m_pWrapper) {
            m_pWrapper = (StateMachineWrapper *)sRuntimeClass::Create("StateMachineWrapper", (sRuntimeInstance **)&m_pObj->_unk_0xa0, 0, 0);
            m_pWrapper->Assign(m_pObj, 0, 0);
        }
        if (m_pWrapper) {
            m_pWrapper->SetParams(m_szGraph, m_nDebugKey, m_bDebugDefault);
            Remove();
            Link((sAutoList **)&m_pWrapper->controllers);
            Assign(m_pWrapper, 0, 0);
            m_pWrapper->Load();
            m_pWrapper->Reset();
            m_pChild = m_pObj->child;
            if (!m_pChild)
                m_pWrapper->Pause();
            m_pInst = (SMActionInst *)m_pObj->subObjects->FindByID(0, SMACTIONINST_CLASSID, 0);
            if (!m_pInst)
                m_pInst = (SMActionInst *)sRuntimeClass::Create("SMActionInst", &m_pObj->subObjects, 0, 0);
            if (m_pInst) {
                m_pInst->Set(m_pObj, m_pWrapper->GetMachine());
                m_pInst->Init();
            }
            m_bInit = true;
        }
        return;
    }
    STAB_DO(if (!m_pInst->m_pMachine && m_pWrapper->GetMachine()) m_pInst->Set(m_pObj, m_pWrapper->GetMachine())) if (!m_pInst->IsValid())   // MIS-48: bind a graph that loaded after the first frame
        m_pInst->Init();
    if (!m_pObj->child) {
        m_pWrapper->Pause();
        m_pChild = 0;
        return;
    }
    if (m_pChild != m_pObj->child)
        OnChildChanged();
}

// FUNCTION: STATEMACHINECTL 0x100026e0
void StateMachineCtl::OnChildChanged()
{
    m_pChild = m_pObj->child;
    if (m_pInst) {
        m_pInst->Reset();
        m_pInst->Init();
    }
    if (m_pWrapper)
        m_pWrapper->Reset();
}

// FUNCTION: STATEMACHINECTL 0x10002720
sRuntimeInstance *StateMachineCtl::Clone() { return new StateMachineCtl(*this); }

// FUNCTION: STATEMACHINECTL 0x10002750
StateMachineCtlClass::StateMachineCtlClass()
{
    ExportClass("StateMachineCtl", "State machine manager for characters", (RuntimeCategory)1001,
        new CStrProp("GraphName", "Name of the graph used by the state machine", (void *)offsetof(StateMachineCtl, m_szGraph), 0x40,
        new CCopyProp("ShowDebug", "input", "Key code", (void *)offsetof(StateMachineCtl, m_nDebugKey), 4,
        new CCopyProp("DebugDefault", "bool", "Initially show debug", (void *)offsetof(StateMachineCtl, m_bDebugDefault), 1, 0))));
}
ENG_ASSERT_OFFSET(StateMachineCtl, m_szGraph, 0x40);
ENG_ASSERT_OFFSET(StateMachineCtl, m_nDebugKey, 0x80);
ENG_ASSERT_OFFSET(StateMachineCtl, m_bDebugDefault, 0x84);
StateMachineCtlClass g_StateMachineCtlClass;

sRuntimeClass *StateMachineCtl::GetRuntimeClass() { return &g_StateMachineCtlClass; }

// Compiler-generated and inline members of this object (bound by sh3match):
// FUNCTION: STATEMACHINECTL 0x10002460
// ?GetClassID@StateMachineCtl
// FUNCTION: STATEMACHINECTL 0x10002470
// ?IsKindOf@StateMachineCtl
// FUNCTION: STATEMACHINECTL 0x10002500
// ?GetRuntimeClass@StateMachineCtl
// FUNCTION: STATEMACHINECTL 0x10002840
// ?CreateInstance@StateMachineCtlClass
// FUNCTION: STATEMACHINECTL 0x100028b0
// ??_GStateMachineCtl
