// RangeFog.h - render controller that switches to range-based fog while its object is rendered
// (EnvSim.act; __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\RangeFog.h").
// EngAlloc lines 24 (Clone) and 34 (CreateInstance) are attested: keep them in place.
#ifndef ENVSIM_RANGEFOG_H
#define ENVSIM_RANGEFOG_H
#include "EnvSim.h"

#define RANGEFOG_CLASSID 0x38A8528A

class RangeFog : public sRenderController
{
public:
    RangeFog(sRuntimeInstance **list) : sRenderController(list) {}
    RangeFog(RangeFog &other) : sRenderController(other) {}
    virtual ~RangeFog() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool render);
    //
    //
    //
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) RangeFog(*this); }
};

class RangeFogClass : public sRuntimeClass
{
public:
    RangeFogClass() : sRuntimeClass("RangeFog", 0, (RuntimeCategory)1001) {}
    virtual unsigned int GetClassID() { return RANGEFOG_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    {
        return new(__FILE__, __LINE__) RangeFog(list);
    }
};

#endif
