// WaterInteraction.h - the "WaterInteraction" controller: when its object enters the water, creates
// an object (splash), stops the particles and/or deletes the object (__FILE__ "e:\ubi_projects\
// silenthunter_root\silenthunter3\src\sh3controllers\WaterInteraction.h"; EngAlloc lines 30
// (Clone) and 39 (CreateInstance) must stay).  Member names follow the property names.
#ifndef SH3CONTROLLERS_WATERINTERACTION_H
#define SH3CONTROLLERS_WATERINTERACTION_H
#include "SH3CtlCommon.h"

#define WATERINTERACTION_CLASSID 0x2FEAA0CF

class WaterInteraction : public sController
{
public:
    sRuntimeInstance *m_pCreateObject;  // +0x40  "CreateObject"
    float m_fLastY;                     // +0x44  height of the previous frame
    float m_fDepth;                     // +0x48  "Depth"
    bool  m_bStopAllParticles;          // +0x4C  "StopAllParticles"
    bool  m_bWorldLink;                 // +0x4D  "WorldLink"
    bool  m_bDeleteMe;                  // +0x4E  "DeleteMe"

    __forceinline WaterInteraction(sRuntimeInstance **list) : sController(list)   // FITTED __forceinline
    { m_fLastY = 0; m_fDepth = 0; m_pCreateObject = 0; m_bWorldLink = false; m_bDeleteMe = false; m_bStopAllParticles = true; }
    __forceinline WaterInteraction(WaterInteraction &other) : sController(other)   // FITTED __forceinline
    { m_bStopAllParticles = other.m_bStopAllParticles; m_fLastY = 0; m_fDepth = other.m_fDepth; m_pCreateObject = other.m_pCreateObject; m_bWorldLink = other.m_bWorldLink; m_bDeleteMe = other.m_bDeleteMe; }
    virtual unsigned int GetClassID() { return WATERINTERACTION_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == WATERINTERACTION_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) WaterInteraction(*this); }
};

class WaterInteractionClass : public CRuntimeProps
{
public:
    WaterInteractionClass();
    virtual unsigned int GetClassID() { return WATERINTERACTION_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) WaterInteraction(list); }
};

#endif // SH3CONTROLLERS_WATERINTERACTION_H
