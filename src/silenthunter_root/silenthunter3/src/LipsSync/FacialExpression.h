// FacialExpression.h - the FacialExpression controller (LipsSync.act; names reconstructed):
// selects one of its morph sets (ExpressionNames, one morph controller of the face per name) as
// the face's expression and blinks: a 7-key animation of the first set (neutral, closing,
// closed, opening) restarted at random intervals between LowTime and HighTime.
#ifndef LIPSSYNC_FACIALEXPRESSION_H
#define LIPSSYNC_FACIALEXPRESSION_H

#include "LipsSync.h"

#define FACIAL_CLASSID      0x3F9F5A74
#define FACIAL_INTERFACE    0xD4872CF4      // Message(FACIAL_INTERFACE) -> IFacial *

// The interface StateMachineCtl.act's actions use (FacialChangeSet, StopFacial).
class IFacial
{
public:
    IFacial() {}
    virtual void Disable() = 0;
    virtual bool ChangeSet(char *name) = 0;
    virtual void SetInterpTime(float t) = 0;
    virtual void SetLowTime(float t) = 0;
    virtual void SetHighTime(float t) = 0;
    virtual void SetSpeedDown(float t) = 0;
    virtual void SetSpeedUp(float t) = 0;
    virtual void SetStayDown(float t) = 0;
};

class FacialExpression : public sController, public IFacial
{
public:
    FacialExpression(sRuntimeInstance **list, sObject *owner);
    FacialExpression(FacialExpression &other);
    virtual ~FacialExpression();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Load(char *data, int size);
    virtual void Action(float dt);
    virtual void Disable();
    virtual bool ChangeSet(char *name);
    virtual void SetInterpTime(float t);
    virtual void SetLowTime(float t);
    virtual void SetHighTime(float t);
    virtual void SetSpeedDown(float t);
    virtual void SetSpeedUp(float t);
    virtual void SetStayDown(float t);
    bool SelectExpression(char *name);
    void Init();

    bool       m_bActive;           // +0x44
    float      m_fInterpTime;       // +0x48  "InterpTime"
    float      m_fLowTime;          // +0x4C  "LowTime"
    float      m_fHighTime;         // +0x50  "HighTime"
    float      m_fSpeedDown;        // +0x54  "SpeedDown"
    float      m_fSpeedUp;          // +0x58  "SpeedUp"
    float      m_fStayDown;         // +0x5C  "StayDown"
    bool       m_bBlink;            // +0x60
    char     **m_ppNames;           // +0x64  "ExpressionNames"
    int        m_nNames;            // +0x68
    CMorph   **m_ppMorphs;          // +0x6C  one per name
    sFloatArrayController  *m_pCurrent;          // +0x70  the played controller (the first set's clone)
    int        m_nNeutral;          // +0x74
};

class FacialExpressionClass : public CRuntimeProps
{
public:
    FacialExpressionClass();
    virtual unsigned int GetClassID() { return FACIAL_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t id1);
};

#endif // LIPSSYNC_FACIALEXPRESSION_H
