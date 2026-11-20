// VisibleUnderWater.h - the "VisibleUnderWater" render controller: stops the render controllers
// after it unless the camera is under (or above) water (original name and directory: __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3controllers\VisibleUnderWater.h";
// EngAlloc lines 27 (Clone) and 37 (CreateInstance) must stay).  Member names not attested.
#ifndef SH3CONTROLLERS_VISIBLEUNDERWATER_H
#define SH3CONTROLLERS_VISIBLEUNDERWATER_H
#include "SH3CtlCommon.h"

#define VISIBLEUNDERWATER_CLASSID 0x3032A77E

class VisibleUnderWater : public sRenderController
{
public:
    bool     m_bUnder;              // +0x40  "Under" (1)
    sVirtual *m_pOwner;             // +0x44  Message(10) = under water

    VisibleUnderWater(sRuntimeInstance **list, sVirtual *owner) : sRenderController(list) { m_bUnder = true; m_pOwner = owner; }
    VisibleUnderWater(VisibleUnderWater &o) : sRenderController(o) { m_bUnder = o.m_bUnder; m_pOwner = o.m_pOwner; }
    virtual ~VisibleUnderWater() {}
    virtual unsigned int GetClassID() { return VISIBLEUNDERWATER_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == VISIBLEUNDERWATER_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool b);
    virtual sRuntimeInstance *Clone()
//
    { return new(__FILE__, __LINE__) VisibleUnderWater(*this); }
};

class VisibleUnderWaterClass : public CRuntimeProps
{
public:
    VisibleUnderWaterClass();
    virtual unsigned int GetClassID() { return VISIBLEUNDERWATER_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
//
    { return new(__FILE__, __LINE__) VisibleUnderWater(list, (sVirtual *)id0); }
};

#endif // SH3CONTROLLERS_VISIBLEUNDERWATER_H
