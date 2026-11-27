// FollowPathMonitor.cpp - "FollowPathMonitor" (CameraBehavior.act, __FILE__ .\FollowPathMonitor.cpp;
// EngAlloc lines 46-48, 102, 123, 130 and 136 must stay).
#include <string.h>
#include "FollowPathMonitor.h"
#include "../../Stability/Stability.h"
using namespace SME;

// The three state machine actions (class names not attested; vftables 0x1000dc9c, 0x1000dcb0,
// 0x1000dcc8: CGraphElem + Execute).
struct CFPMEventAction : public CGraphElem
{
    CFollowPathMonitor *m_pMon;     // +0x0C
    CFPMEventAction(CFollowPathMonitor *m) { m_pMon = m; } virtual ~CFPMEventAction() {}
    virtual bool Execute(void *owner, char *args) { return m_pMon && args ? m_pMon->CheckEvent(args) : false; }
};
struct CFPMFreezeAction : public CGraphElem
{
    CFollowPathMonitor *m_pMon;
    CFPMFreezeAction(CFollowPathMonitor *m) { m_pMon = m; } virtual ~CFPMFreezeAction() {}
    virtual bool Execute(void *owner, char *args)
    {
        if (STAB_SEL(!m_pMon || !m_pMon->m_pFP || !args || !(m_pMon->target && ((sObject *)m_pMon->target)->FindSubObjectByID(0, FOLLOWPATH_CLASSID, 0) && ((IFollowPath *)(CFollowPath *)((sObject *)m_pMon->target)->FindSubObjectByID(0, FOLLOWPATH_CLASSID, 0) == m_pMon->m_pFP || (IFollowPath *)((CFollowPath *)((sObject *)m_pMon->target)->FindSubObjectByID(0, FOLLOWPATH_CLASSID, 0))->GetTargetFP() == m_pMon->m_pFP)), !m_pMon || !m_pMon->m_pFP || !args))     // GD-07: the sender must still be this object's FollowPath or its target path
            return false;
        m_pMon->m_pFP->Freeze(!strcmp(args, "On"));
        return true;
    }
};
struct CFPMGoNowAction : public CGraphElem
{
    CFollowPathMonitor *m_pMon;
    CFPMGoNowAction(CFollowPathMonitor *m) { m_pMon = m; } virtual ~CFPMGoNowAction() {}
    virtual bool Execute(void *owner, char *args)
    {
        if (STAB_SEL(!m_pMon || !m_pMon->m_pFP || !args || !(m_pMon->target && ((sObject *)m_pMon->target)->FindSubObjectByID(0, FOLLOWPATH_CLASSID, 0) && ((IFollowPath *)(CFollowPath *)((sObject *)m_pMon->target)->FindSubObjectByID(0, FOLLOWPATH_CLASSID, 0) == m_pMon->m_pFP || (IFollowPath *)((CFollowPath *)((sObject *)m_pMon->target)->FindSubObjectByID(0, FOLLOWPATH_CLASSID, 0))->GetTargetFP() == m_pMon->m_pFP)), !m_pMon || !m_pMon->m_pFP || !args))     // GD-07: the sender must still be this object's FollowPath or its target path
            return false;
        m_pMon->m_pFP->GoNow();
        return true;
    }
};

//
// FUNCTION: CAMERABEHAVIOR 0x100060d0
CRuntimeFollowPathMonitor::CRuntimeFollowPathMonitor()
{
    ExportClass("FollowPathMonitor", "Follow path monitor.", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CAllocStrProp("EventFuncName", "Name of the function to get events from follow path controller.", (char **)0x4C,
        new(__FILE__, __LINE__) CAllocStrProp("FreezeFuncName", "Name of the function to freeze the follow path (on/off).", (char **)0x50,
        new(__FILE__, __LINE__) CAllocStrProp("GoNowFuncName", "Name of the function to call GoNow from the follow path controller.", (char **)0x54, 0))));
}
CRuntimeFollowPathMonitor g_FollowPathMonitorClass;

// FUNCTION: CAMERABEHAVIOR 0x100061f0
sRuntimeClass *CFollowPathMonitor::GetRuntimeClass() { return &g_FollowPathMonitorClass; }

// FUNCTION: CAMERABEHAVIOR 0x10006380
CFollowPathMonitor::~CFollowPathMonitor()
{
    if (m_pEvent)
        EngFree(m_pEvent);
    if (m_szEventFunc)
        EngFree(m_szEventFunc);
    if (m_szFreezeFunc)
        EngFree(m_szFreezeFunc);
    if (m_szGoNowFunc)
        EngFree(m_szGoNowFunc);
    if (m_nActions)
        CAction::UnRegisterActions(m_nActions);
}

// How a scripted camera path talks to a state machine:
//
//  * A FollowPath controller fires the events stored on its waypoints (at a curve position)
//    by sending FOLLOWPATH_EVENT (p1 = event name, p2 = its IFollowPath) to the controllers of
//    its object.  The FollowPathMonitor on that object keeps the last event name and sender.
//  * On its first Action the monitor registers three state machine actions under the names
//    given in its properties (in a manual registration scope, removed again by the destructor):
//      EventFuncName   condition (type 0): "<name> <event>" is true once when <event> was the
//                      last event received (the event is consumed);
//      FreezeFuncName  action (type 1): "<name> On" freezes the path, any other argument
//                      unfreezes it;
//      GoNowFuncName   action (type 1): ends the current waypoint wait and unfreezes.
//    The freeze and go actions go to the path that sent the last event (and to its target
//    path, see CFollowPath::Freeze/GoNow).
//  * A state machine graph (e.g. a cut-scene camera's) can thereby wait for path events and
//    hold or release the camera.
//
// Note that the actions are registered globally by name: two monitors with the same function
// names cannot both register (StateMachine.dll refuses duplicates).
//
// (The comment lines here are line-number padding: the EngAlloc calls on lines 46-48, 102,
// 123, 130 and 136 must keep their original __LINE__ values.)
//
//
//
// FUNCTION: CAMERABEHAVIOR 0x100063e0
int CFollowPathMonitor::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg != FOLLOWPATH_EVENT)
        return 0;
    if (m_pEvent)
        EngFree(m_pEvent);
    m_pEvent = (char *)EngAlloc(strlen((char *)p1) + 1, __FILE__, __LINE__);
    strcpy(m_pEvent, (char *)p1);
    m_pFP = (IFollowPath *)p2; return 1;
}

// FUNCTION: CAMERABEHAVIOR 0x10006450
bool CFollowPathMonitor::CheckEvent(char *name)
{
    if (!name || !m_pEvent) return false;
    bool r = !strcmp(m_pEvent, name);
    if (r) { EngFree(m_pEvent); m_pEvent = 0; }
    return r;
}

// FUNCTION: CAMERABEHAVIOR 0x10006570
void CFollowPathMonitor::Action(float dt)
{
    if (!m_bInit) {
        m_nActions = CAction::RegisterManual();
        if (m_szEventFunc)
            CAction::RegisterAction(m_szEventFunc,
                                    (CAction *)new(__FILE__, __LINE__) CFPMEventAction(this), (EActionType)0);
        //
        //
        //
        //
        if (m_szFreezeFunc)
            CAction::RegisterAction(m_szFreezeFunc,
                                    (CAction *)new(__FILE__, __LINE__) CFPMFreezeAction(this), (EActionType)1);
        //
        //
        //
        if (m_szGoNowFunc)
            CAction::RegisterAction(m_szGoNowFunc,
                                    (CAction *)new(__FILE__, __LINE__) CFPMGoNowAction(this), (EActionType)1);
        m_bInit = true;
    }
}

// Header (FollowPathMonitor.h, property.h) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x100061b0
// CFollowPathMonitor::GetClassID (folded with the runtime class's)
// FUNCTION: CAMERABEHAVIOR 0x100061c0
// CFollowPathMonitor::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10006200
// CFollowPathMonitor::Load
// FUNCTION: CAMERABEHAVIOR 0x10006210
// CFPMEventAction::Execute
// FUNCTION: CAMERABEHAVIOR 0x10006230
// CFPMFreezeAction::Execute
// FUNCTION: CAMERABEHAVIOR 0x10006280
// CFPMGoNowAction::Execute
// FUNCTION: CAMERABEHAVIOR 0x100062b0
// CAllocStrProp::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x100062d0
// CFollowPathMonitor::Clone
// FUNCTION: CAMERABEHAVIOR 0x10006320
// CRuntimeFollowPathMonitor::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x100064c0
// CFPMEventAction::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x100064f0
// CFPMFreezeAction::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10006520
// CFPMGoNowAction::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10006550
// CFollowPathMonitor::`scalar deleting destructor'
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
