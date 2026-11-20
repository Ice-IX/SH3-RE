// FollowPathMsgMonitor.cpp - "FollowPathMsgMonitor" (CameraBehavior.act).  No __FILE__ of its own:
// its allocations are FollowPathMsgMonitor.h's.  The TU is inferred from the Rich header (23 C++
// objects), the alphabetical link order (between FollowPathMonitor and FreeMove) and its out-of-line
// constructor, which FollowPath.cpp calls (re/docs/camerabehavior.md).
#include "FollowPathMsgMonitor.h"
#include "FollowPath.h"

CRuntimeFollowPathMsgMonitor g_FollowPathMsgMonitorClass;

// FUNCTION: CAMERABEHAVIOR 0x10006670
CFollowPathMsgMonitor::CFollowPathMsgMonitor(sRuntimeInstance **list, sObject *) : sController(list)
{
}

// FUNCTION: CAMERABEHAVIOR 0x100066c0
sRuntimeClass *CFollowPathMsgMonitor::GetRuntimeClass() { return &g_FollowPathMsgMonitorClass; }

// The monitor lives on the hidden "CameraTarget#" object but is assigned to the camera object
// that follows the main path: events fired by the target's path are relayed to all controllers
// of the camera object, so a FollowPathMonitor there sees them too.
// FUNCTION: CAMERABEHAVIOR 0x100066d0
int CFollowPathMsgMonitor::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == FOLLOWPATH_EVENT) {
        sController *c;
        for (c = ((sObject *)target)->controllers; c; c = (sController *)c->next)
            c->Message(FOLLOWPATH_EVENT, p1, p2);
        for (c = (sController *)((sObject *)target)->_unk_0xa0; c; c = (sController *)c->next)
            c->Message(FOLLOWPATH_EVENT, p1, p2);
    }
    return 0;
}

// Header (FollowPathMsgMonitor.h) functions:
// FUNCTION: CAMERABEHAVIOR 0x10006660
// CFollowPathMsgMonitor::GetClassID (folded with the runtime class's)
// FUNCTION: CAMERABEHAVIOR 0x10006690
// CFollowPathMsgMonitor::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10006740
// CFollowPathMsgMonitor::Clone
// FUNCTION: CAMERABEHAVIOR 0x10006780
// CRuntimeFollowPathMsgMonitor::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x1000b960
// dynamic initializer
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
