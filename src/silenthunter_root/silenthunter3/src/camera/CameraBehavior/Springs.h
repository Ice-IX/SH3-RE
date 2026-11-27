// Springs.h - CSpring (a damped spring) and CRotSpring (turns its object towards a target point)
// (original name and directory: __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\
// camera\camerabehavior\Springs.h"; EngAlloc lines 23, 37, 61 and 71 must stay).
#ifndef CAMERABEHAVIOR_SPRINGS_H
#define CAMERABEHAVIOR_SPRINGS_H
#include "CBCommon.h"
#define SPRING_CLASSID    0x9E84B727
#define ROTSPRING_CLASSID 0x3F99E797
// m_vPos is pulled towards m_vTarget; Action integrates in steps of at most 0.03 s.
class CSpring : public sController
{
public:
    float m_fElasticity;            // +0x40  "Elasticity" (20)
    float m_fFriction;              // +0x44  "Friction" (10)
    float m_vPos[3];                // +0x48
    float m_vTarget[3];             // +0x54
    float m_vOut[3];                // +0x60  the new position
    float m_vVel[3];                // +0x6C
    CSpring(sRuntimeInstance **list) : sController(list) { m_fElasticity = 20.0f; m_fFriction = 10.0f; m_vVel[0] = m_vVel[1] = m_vVel[2] = 0; }
    CSpring(CSpring &other) : sController(other) { m_fElasticity = other.m_fElasticity; m_fFriction = other.m_fFriction; float *v = m_vVel; v[0] = v[1] = v[2] = 0; }
    virtual unsigned int GetClassID() { return SPRING_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SPRING_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) CSpring(*this); }
    virtual void Action(float dt);
};

// No global object: CSpring::GetRuntimeClass is not overridden.
class CRuntimeSpring : public CRuntimeProps
{
public:
    CRuntimeSpring();
    virtual unsigned int GetClassID() { return SPRING_CLASSID; }
    // The runtime class "Spring" (category 1000): Elasticity (default 20) and Friction
    // (default 10), both >= 0.  The integration is described in Springs.cpp.
    //
    // (These comment lines keep the EngAlloc below on its original line, 37.)
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) { return new(__FILE__, __LINE__) CSpring(list); }
};

// Keeps the owner's Z axis pointing to a point given in the target object's frame.
class CRotSpring : public CSpring
{
public:
    sObject *m_pTarget;             // +0x78  message 0xCE48E007
    float    m_vPoint[3];           // +0x7C  "Target_point"
    sAutoPointer m_TargetRef;       // GD-24 (new, fixes on only): follows m_pTarget's lifetime (Get() == 0 once it is deleted)
    __forceinline CRotSpring(sRuntimeInstance **list) : CSpring(list) { m_pTarget = 0; float *v = m_vPoint; v[0] = v[1] = v[2] = 0; }
    CRotSpring(CRotSpring &other);
    virtual unsigned int GetClassID() { return ROTSPRING_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == ROTSPRING_CLASSID || CSpring::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    //
    //
    //
    //
    //
    //
    //
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CRotSpring(*this); }
};

class CRuntimeRotSpring : public CRuntimeSpring
{
public:
    CRuntimeRotSpring();
    virtual unsigned int GetClassID() { return ROTSPRING_CLASSID; }
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) CRotSpring(list); }
};

#endif // CAMERABEHAVIOR_SPRINGS_H
