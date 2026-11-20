// FollowPathMsgMonitor.h - forwards the follow-path events to the controllers of its object
// (original name and directory: __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\
// camera\camerabehavior\FollowPathMsgMonitor.h"; EngAlloc lines 22 and 30 must stay).
// FollowPath::Initialize puts one on the "CameraTarget#" object.
#ifndef CAMERABEHAVIOR_FOLLOWPATHMSGMONITOR_H
#define CAMERABEHAVIOR_FOLLOWPATHMSGMONITOR_H
#include "CBCommon.h"

#define FOLLOWPATHMSGMONITOR_CLASSID 0x357DE577

class CFollowPathMsgMonitor : public sController
{
public:
    CFollowPathMsgMonitor(sRuntimeInstance **list, sObject *root = 0);
    CFollowPathMsgMonitor(CFollowPathMsgMonitor &other) : sController(other) {}
    virtual unsigned int GetClassID() { return FOLLOWPATHMSGMONITOR_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == FOLLOWPATHMSGMONITOR_CLASSID || sController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    //
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CFollowPathMsgMonitor(*this); }
};

class CRuntimeFollowPathMsgMonitor : public CRuntimeProps
{   public:
    CRuntimeFollowPathMsgMonitor() { ExportClass("FollowPathMsgMonitor", "Follow path messages monitor.", (RuntimeCategory)0, 0); }
    virtual unsigned int GetClassID() { return FOLLOWPATHMSGMONITOR_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) CFollowPathMsgMonitor(list, (sObject *)id0); }
};

#endif // CAMERABEHAVIOR_FOLLOWPATHMSGMONITOR_H
