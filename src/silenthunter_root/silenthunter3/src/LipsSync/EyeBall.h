// EyeBall.h - the EyeBall controller (LipsSync.act; names reconstructed): turns its object (an
// eye) towards a target object, within UpLimit/DownLimit/RightLeftLimit degrees, moving to a new
// target in TargetToTarget seconds.  The first time it looks at the active camera; a camera
// target in "mouse" mode is followed at the mouse position.
#ifndef LIPSSYNC_EYEBALL_H
#define LIPSSYNC_EYEBALL_H

#include "LipsSync.h"

#define EYEBALL_CLASSID     0x39A27CA1
#define EYEBALL_INTERFACE   0xC7E9CE64      // Message(EYEBALL_INTERFACE) -> IEyeball *

// The interface StateMachineCtl.act's actions use (EyeballSetTarget).
class IEyeball
{
public:
    IEyeball() {}
    virtual void SetTarget(sObject *target, int mode) = 0;
};

class EyeBall : public sController, public IEyeball
{
public:
    EyeBall(sRuntimeInstance **list, sObject *owner);
    EyeBall(EyeBall &other);
    virtual ~EyeBall();
    virtual unsigned int GetClassID() { return EYEBALL_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == EYEBALL_CLASSID || sController::IsKindOf(classID); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void SetTarget(sObject *target, int mode);
    void Init();

    sObject    *m_pTarget;          // +0x44
    float       m_vDir[3];          // +0x48  current look direction (local)
    float       m_fTimer;           // +0x54  time left to reach the new target
    bool        m_bInit;            // +0x58
    Transform3D m_Rest;             // +0x5C  the eye's local transform at the first Action
    char        m_bMouse;           // +0x90  camera target: look at the mouse position
    float       m_fUpLimit;         // +0x94  "UpLimit"
    float       m_fDownLimit;       // +0x98  "DownLimit"
    float       m_fRightLeftLimit;  // +0x9C  "RightLeftLimit"
    float       m_fTargetToTarget;  // +0xA0  "TargetToTarget"
};

class EyeBallClass : public CRuntimeProps
{
public:
    EyeBallClass();
    virtual unsigned int GetClassID() { return EYEBALL_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int id1);
};

#endif // LIPSSYNC_EYEBALL_H
