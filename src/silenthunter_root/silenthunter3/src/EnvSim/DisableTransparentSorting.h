// DisableTransparentSorting.h - render controller that turns off the transparency sorting of its
// object's materials (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\DisableTransparentSorting.h").
// EngAlloc lines 24 (Clone) and 39 (CreateInstance) are attested: keep them in place.
#ifndef ENVSIM_DISABLETRANSPARENTSORTING_H
#define ENVSIM_DISABLETRANSPARENTSORTING_H
#include "EnvSim.h"

#define DISABLETRANSPARENTSORTING_CLASSID 0x38CB6446

class DisableTransparentSorting : public sRenderController
{
public:
    bool m_bDone;                   // +0x40  the materials were patched (first Action)

    DisableTransparentSorting(sRuntimeInstance **list) : sRenderController(list) { m_bDone = false; }
    DisableTransparentSorting(DisableTransparentSorting &other) : sRenderController(other) {}
    virtual ~DisableTransparentSorting() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render); virtual void AfterRender(sCamera *cam, Transform3D *tr, bool render);
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) DisableTransparentSorting(*this); }
};

class DisableTransparentSortingClass : public sRuntimeClass
{
public:
    DisableTransparentSortingClass() : sRuntimeClass("DisableTransparentSorting", 0, (RuntimeCategory)1001) {}
    virtual unsigned int GetClassID() { return DISABLETRANSPARENTSORTING_CLASSID; }
    //
    //
    //
    //
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    {
        return new(__FILE__, __LINE__) DisableTransparentSorting(list);
    }
};

#endif
