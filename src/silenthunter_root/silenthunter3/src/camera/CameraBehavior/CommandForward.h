// CommandForward.h - forwards the camera messages to the objects of another virtual camera and
// stops/restarts the following controllers with a key (original name and directory: __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\camera\camerabehavior\CommandForward.h";
// EngAlloc lines 24 (Clone) and 39 (CreateInstance) must stay).
#ifndef CAMERABEHAVIOR_COMMANDFORWARD_H
#define CAMERABEHAVIOR_COMMANDFORWARD_H
#include "CBCommon.h"

#define COMMANDFORWARD_CLASSID 0x3AFDAD3C

class CCommandForward : public sController
{
public:
    CCommandForward(sRuntimeInstance **list) : sController(list) { m_nToCamera = -1; m_bStopped = false; }
    CCommandForward(CCommandForward &other) : sController(other) { m_nToCamera = other.m_nToCamera; m_bStopped = false; }
    virtual ~CCommandForward() {}
    virtual unsigned int GetClassID() { return COMMANDFORWARD_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == COMMANDFORWARD_CLASSID || sController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void Stop();
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CCommandForward(*this); }

    int          m_nToCamera;       // +0x40  "ToCamera" (Cam_None = -1)
    sAutoPointer m_Camera;          // +0x44  that virtual camera (the camera manager's answer)
    bool         m_bStopped;        // +0x70  the following controllers are stopped
};

class CRuntimeCommandForward : public CRuntimeProps
{
public:
    CRuntimeCommandForward();
    virtual unsigned int GetClassID() { return COMMANDFORWARD_CLASSID; }
    // property: "ToCamera" (camera type enum, as CamUserData's "Camera")
    // (these two lines keep CreateInstance's EngAlloc on line 39)
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) CCommandForward(list); }
};

#endif // CAMERABEHAVIOR_COMMANDFORWARD_H
