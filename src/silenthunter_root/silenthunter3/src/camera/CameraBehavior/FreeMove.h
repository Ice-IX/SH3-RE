// FreeMove.h - CFreeMove, the exported free camera controller (original name and directory:
// __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\camera\camerabehavior\FreeMove.h";
// EngAlloc lines 26 and 54 must stay).  IsKindOf and the implicit operator= are emitted with the
// class definition, at the start of FreeMove.obj (0x100067c0); Clone is defined after the class.
#ifndef CAMERABEHAVIOR_FREEMOVE_H
#define CAMERABEHAVIOR_FREEMOVE_H
#include "CBCommon.h"
#define FREEMOVE_CLASSID 0xBC001FEA
class CAMERABEHAVIOR_API CFreeMove : public sController
{
public:
    float m_fMoveSpeed, m_fMoveInertia, m_fMoveRun;             // +0x40 "MoveSpeed" 3, "MoveInertia" 0.05, "MoveRun" 7
    float m_fRotSpeed, m_fRotInertia, m_fRotRun;                // +0x4C "RotationSpeed" 120, "RotationInertia" 0.2, "RotationRun" 2
    float m_fInclAngle, m_fInclInertia, m_fMaxAngle;            // +0x58 "InclAngle", "InclInertia", "MaxAngle" 90
    bool  m_b64, m_bInit;                                       // +0x64, +0x65
    float m_fMaxHeight;                                         // +0x68 "MaxHeight" 10000
    float m_vVel[3], m_vRotVel[3], m_vPos[3], m_vAngles[3];     // +0x6C, +0x78, +0x84, +0x90
    sObject *m_pRef;                                            // +0x9C  message 0xCE48E007
    float m_vMove[3], m_vRot[3];                                // +0xA0, +0xAC  input of this frame
    float m_fSpeedCoef;                                         // +0xB8  1, or MoveRun while running
    CFreeMove(sRuntimeInstance **list, sObject *owner); CFreeMove(CFreeMove &other); virtual ~CFreeMove();
    virtual unsigned int GetClassID(); virtual bool IsKindOf(unsigned int id) { return id == FREEMOVE_CLASSID || sController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2); virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass(); virtual void Action(float dt); void Initialize();
};
inline sRuntimeInstance *CFreeMove::Clone() { return new(__FILE__, __LINE__) CFreeMove(*this); }

class CRuntimeFreeMove : public CRuntimeProps
{
public:
    CRuntimeFreeMove();
    virtual unsigned int GetClassID() { return FREEMOVE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == FREEMOVE_CLASSID || sRuntimeClass::IsKindOf(id); }
    // The free camera ("FreeMove", FreeMove.cpp).  The camera commands send per-frame input
    // through the camera manager (move forward/back, left/right, up/down, turn, look up/down;
    // p1 is the amount as a float, p2 != 0 means "run": the move speed is multiplied by
    // MoveRun).  Each frame:
    //   velocity  += (input direction * MoveSpeed - velocity) * min(dt / MoveInertia, 1)
    //   position  += velocity * dt, in the object's own frame (so "forward" is the view
    //                direction)
    //   turn rate += (input * RotationSpeed [deg/s] - turn rate) * min(dt / RotationInertia, 1)
    // The camera banks (rolls) by up to InclAngle degrees in proportion to the yaw rate
    // relative to RotationRun times the rotation speed, smoothed by InclInertia; the pitch is
    // limited to +-MaxAngle degrees.  Above MaxHeight (0.1 m units) the position is pulled
    // back down, through a height-limit interface (message 0x1651784D) of the hierarchy when
    // one answers.  Message 0xCE48E007 (p1 = object) sets a reference object and
    // re-initializes.  SphericalMove (Spherical.cpp) derives from this class.
    //
    // (The comment lines here keep CreateInstance's EngAlloc on its original line, 54.)
    //
    //
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) CFreeMove(list, (sObject *)id0); }
};

#endif // CAMERABEHAVIOR_FREEMOVE_H
