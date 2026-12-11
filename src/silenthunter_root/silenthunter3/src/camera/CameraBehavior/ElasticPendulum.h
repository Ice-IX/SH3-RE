// ElasticPendulum.h - an elastic pendulum render controller and its mechanical variant (original
// name and directory: __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\camera\
// camerabehavior\ElasticPendulum.h"; EngAlloc lines 25, 58, 77 and 92 must stay).
#ifndef CAMERABEHAVIOR_ELASTICPENDULUM_H
#define CAMERABEHAVIOR_ELASTICPENDULUM_H
#include "CBCommon.h"

#define ELASTICPENDULUM_CLASSID 0xD256EC23
#define MECHPENDULUM_CLASSID    0x3833CB1F
#define MECHCONTROLLER_CLASSID  0x2DD74AF8

class CElasticPendulum : public sController
{
public:
    CElasticPendulum(sRuntimeInstance **list, sObject *owner = 0);
    CElasticPendulum(CElasticPendulum &other);
    virtual unsigned int GetClassID() { return ELASTICPENDULUM_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == ELASTICPENDULUM_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void Reset();
    //
    //
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CElasticPendulum(*this); }
    void Init();

    float    m_fElasticity;         // +0x40  "Elasticity" (k/mass, 10)
    float    m_fDumper;             // +0x44  "Dumper" (C/mass, 0.8)
    float    m_fMaxAngle;           // +0x48  "MaxAngle" [deg] (180)
    sObject *m_pOwner;              // +0x4C  the instance's owner (CreateInstance id0)
    float    m_vVel[3];             // +0x50  angular velocity
    float    m_vForce[3];           // +0x5C  accumulated force, cleared by every Action
    float    m_vAngles[3];          // +0x68
    bool     m_bInit;               // +0x74
    bool     m_bAlign;              // +0x75  align the object with the force instead
};

class CRuntimeElasticPendulum : public CRuntimeProps
{
public:
    CRuntimeElasticPendulum();
    virtual unsigned int GetClassID() { return ELASTICPENDULUM_CLASSID; }
    // The pendulum model (ElasticPendulum.cpp, Action): the object's local Y axis is pulled
    // towards the accumulated force vector F like a damped spring:
    //   angular acceleration = Elasticity * 9.81 * (Y x F) - c * angular velocity,
    //   c = 2 * sqrt(Elasticity) * Dumper   (Dumper acts as the damping ratio, 1 = critical),
    // integrated in sub-steps of at most 1/30 s.  The twist about Y is suppressed (its
    // velocity is zeroed) and the X/Z angles are limited to +-MaxAngle (deg, converted to
    // radians on the first Action).  F is accumulated by subclasses/other controllers each
    // frame and cleared afterwards; CMechPendulum adds the up vector plus the motion of its
    // mechanical parent (so a camera hanging from a ship sways with the ship's motion).
    // With m_bAlign set (first frame of CMechPendulum) the object is simply aligned with F.
    //
    // (These comment lines keep the EngAlloc below on its original line, 58.)
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) CElasticPendulum(list, (sObject *)id0); }
};

// The mechanical pendulum: the force is the acceleration of the object relative to its
// mechanical controller (class 0x2DD74AF8, found on the object, its parents or the camera's).
class CMechPendulum : public CElasticPendulum
{
public:
    CMechPendulum(sRuntimeInstance **list, sObject *owner = 0);
    CMechPendulum(CMechPendulum &other);
    //
    //
    virtual unsigned int GetClassID() { return MECHPENDULUM_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == MECHPENDULUM_CLASSID || CElasticPendulum::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    //
    //
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CMechPendulum(*this); }
    void Init();

    sController *m_pMech;           // +0x78
    float        m_vPos[3];         // +0x7C  the object's position [0.1 m] in the mechanics' frame
};

class CRuntimeMechPendulum : public CRuntimeElasticPendulum
{
public:
    CRuntimeMechPendulum();
    virtual unsigned int GetClassID() { return MECHPENDULUM_CLASSID; }
    //
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) CMechPendulum(list, (sObject *)id0); }
};

// Searches the controllers (render controllers first) of obj and its parents for one of class id
// (running ones only if bRunning).  Called by RestrictedRotation and ShocksCollision too.
sController *FindController(unsigned int id, sObject *obj, bool bRunning);

#include "CBScene.h"   // CamScene (ours, after the __LINE__ users)

#endif // CAMERABEHAVIOR_ELASTICPENDULUM_H
