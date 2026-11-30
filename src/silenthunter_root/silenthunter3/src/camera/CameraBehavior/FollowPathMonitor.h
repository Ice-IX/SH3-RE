// FollowPathMonitor.h - registers state machine actions that wait for the follow-path events and
// freeze or restart the path (original name and directory: __FILE__ "e:\ubi_projects\
// silenthunter_root\silenthunter3\src\camera\camerabehavior\FollowPathMonitor.h"; EngAlloc lines
// 39 and 60 must stay).
#ifndef CAMERABEHAVIOR_FOLLOWPATHMONITOR_H
#define CAMERABEHAVIOR_FOLLOWPATHMONITOR_H
#include "CBCommon.h"
#include "FollowPath.h"
#include "../../StateMachine/StateMachine.h"

#define FOLLOWPATHMONITOR_CLASSID 0x3ADE0A18

class CFollowPathMonitor : public sController
{
public:
    bool         m_bInit;           // +0x40
    int          m_nActions;        // +0x44  SME::CAction::RegisterManual
    char        *m_pEvent;          // +0x48  the last event received
    char        *m_szEventFunc;     // +0x4C  "EventFuncName"
    char        *m_szFreezeFunc;    // +0x50  "FreezeFuncName"
    char        *m_szGoNowFunc;     // +0x54  "GoNowFuncName"
    IFollowPath *m_pFP;             // +0x58  the sender of the last event

    __forceinline CFollowPathMonitor(sRuntimeInstance **list) : sController(list)
    { m_bInit = false; m_nActions = 0; m_pEvent = 0; m_szEventFunc = 0; m_szFreezeFunc = 0; m_szGoNowFunc = 0; m_pFP = 0; }
    __forceinline CFollowPathMonitor(CFollowPathMonitor &other) : sController(other)
    { m_bInit = false; m_nActions = 0; m_pEvent = 0; m_szEventFunc = 0; m_szFreezeFunc = 0; m_szGoNowFunc = 0; m_pFP = 0; }
    virtual ~CFollowPathMonitor();
    virtual unsigned int GetClassID() { return FOLLOWPATHMONITOR_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == FOLLOWPATHMONITOR_CLASSID || sController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Load(char *data, int size) { return sController::Load(data, size); }
    virtual void Action(float dt);
    virtual bool CheckEvent(char *name);           // 14
    sAutoPointer m_FPRef;           // +0x5C  GD-07 (new): the FollowPath behind m_pFP (Get() == 0 once it is deleted)
    //
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CFollowPathMonitor(*this); }
};

class CRuntimeFollowPathMonitor : public CRuntimeProps
{
public:
    CRuntimeFollowPathMonitor();
    virtual unsigned int GetClassID() { return FOLLOWPATHMONITOR_CLASSID; }
    // The runtime class "FollowPathMonitor" (category 1000).  Its three string properties
    // (EventFuncName, FreezeFuncName, GoNowFuncName) are the names under which the monitor
    // registers its state machine actions; an empty name registers nothing.  The mechanism
    // is described in FollowPathMonitor.cpp.
    //
    //
    //
    //
    //
    //
    //
    // (These comment lines keep CreateInstance's EngAlloc on its original line, 60.)
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) CFollowPathMonitor(list); }
};

#endif // CAMERABEHAVIOR_FOLLOWPATHMONITOR_H
