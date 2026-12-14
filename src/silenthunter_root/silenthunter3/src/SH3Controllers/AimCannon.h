// AimCannon.h - the "AimCannon" controller: points a cannon's gun controller (class 0x3657B05F,
// found in the target's parents) along the target's z axis (name attested by __FILE__).  Class and
// member names not attested.
#ifndef SH3CONTROLLERS_AIMCANNON_H
#define SH3CONTROLLERS_AIMCANNON_H
#include "SH3CtlCommon.h"

#define AIMCANNON_CLASSID 0xC0253AB7

class AimCannon : public sController
{
public:
    bool         m_bFound;          // +0x40
    sAutoPointer m_Cannon;          // +0x44  the gun controller

    AimCannon(sRuntimeInstance **list) : sController(list) { m_bFound = false; }
    AimCannon(AimCannon &other) : sController(other) { m_bFound = false; }
    virtual unsigned int GetClassID() { return AIMCANNON_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == AIMCANNON_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) AimCannon(*this); }
};

class AimCannonClass : public CRuntimeProps
{
public:
    AimCannonClass() { ExportClass("AimCannon", "Aim cannon controller.", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return AIMCANNON_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
// The runtime class "AimCannon" (category 1000) has no properties: the controller is placed
// on an aiming object below the gun (e.g. a sight the camera looks through) and turns the
// gun to follow that object's view direction.
    { return new(__FILE__, __LINE__) AimCannon(list); }
};

#endif // SH3CONTROLLERS_AIMCANNON_H
