// MoveCannon.h - the "MoveCannon" controller: moves a cannon's gun controller (class 0x3657B05F,
// SH3CtlCommon.h) with the mouse, ranging with the wheel (name attested by __FILE__).  Names not
// attested except the class and property names.
#ifndef SH3CONTROLLERS_MOVECANNON_H
#define SH3CONTROLLERS_MOVECANNON_H
#include "SH3CtlCommon.h"
#define MOVECANNON_CLASSID 0xFE163CA7

class MoveCannon : public sController
{
public:
    bool         m_bFound;          // +0x40
    sAutoPointer m_Gun;             // +0x44
    sController *m_pSight; float m_fTravRate, m_fElevation;  // +0x70  the sight controller (0xC0253AB7), traverse rate (bearing offset), elevation
    bool         m_bLookAtHorizon, m_bRangeChanged;   // +0x7C  "LookAtHorizon", the range was changed this frame
    float        m_fRange;                          // +0x80  current range
    float        m_fMinRange, m_fMaxRange;          // +0x84  "MinRange", "MaxRange"
    float        m_fRangeStep, m_fTravInert;        // +0x8C  "RangeStep", "TravInert"

    MoveCannon(sRuntimeInstance **list, unsigned int id);
    MoveCannon(MoveCannon &other);
    virtual unsigned int GetClassID() { return MOVECANNON_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == MOVECANNON_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) MoveCannon(*this); }
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
};

class MoveCannonClass : public CRuntimeProps
{
public:
    MoveCannonClass();
    virtual unsigned int GetClassID() { return MOVECANNON_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id, unsigned int)
// The runtime class "MoveCannon" (category 1000); properties and input are described in
// MoveCannon.cpp.  m_fTravRate is the current traverse rate (rad per frame), m_fElevation the elevation
// for the current range (rad), m_bRangeChanged "range already changed this frame".
    { return new(__FILE__, __LINE__) MoveCannon(list, id); }
};

#endif // SH3CONTROLLERS_MOVECANNON_H
