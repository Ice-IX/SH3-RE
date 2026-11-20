// ObjFind.cpp - hierarchy search used by SMActionInst::Init (StateMachineCtl.act, seventh object,
// 0x100050b0; name not attested).
#include "StdAfx.h"
#include "StateMachineCtl.h"
#include "../Kernel/EngOperators.h"

// Returns the first runtime instance (controller) of class `classID` attached to `obj`; if `obj`
// has none, searches its children recursively and, unless `local`, also its following siblings
// (and their subtrees).  0 if none is found.
// FUNCTION: STATEMACHINECTL 0x100050b0
sRuntimeInstance *FindInHierarchy(sObject *obj, unsigned int classID, bool local)
{
    if (!obj)
        return 0;
    sRuntimeInstance *found = obj->FindSubObjectByID(0, classID, 0);
    if (!found) {
        if (!local)
            found = FindInHierarchy(obj->sibling, classID, false);
        if (!found)
            found = FindInHierarchy(obj->child, classID, false);
    }
    return found;
}
