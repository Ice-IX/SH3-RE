// ClipPlane.h - the "ClipPlane" render controller: clips its target with a plane through a 1D
// alpha texture and texture coordinate generation (original name and directory: __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3controllers\ClipPlane.h"; EngAlloc lines
// 28 (Clone) and 39 (CreateInstance) must stay).  Member names not attested.
#ifndef SH3CONTROLLERS_CLIPPLANE_H
#define SH3CONTROLLERS_CLIPPLANE_H
#include "SH3CtlCommon.h"

#define CLIPPLANE_CLASSID 0x2E98EF9C

class ClipPlane : public sRenderController
{
public:
    Quat m_Plane;                   // +0x40  plane in the target's space (normal, distance)
    bool m_bFlag;                   // +0x50  texgen mode 4 (else 3)
    bool m_bInit;                   // +0x51  the texture is set on the materials

    __forceinline ClipPlane(sRuntimeInstance **list) : sRenderController(list)   // FITTED __forceinline
    { m_Plane.x = 0; m_Plane.y = 1.0f; m_Plane.z = 0; m_Plane.w = 0.1f; m_bInit = false; m_bFlag = true; }
    ClipPlane(ClipPlane &other) : sRenderController(other)
    { m_Plane = other.m_Plane; m_bInit = false; m_bFlag = other.m_bFlag; }
    virtual ~ClipPlane() {}
    virtual unsigned int GetClassID() { return CLIPPLANE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == CLIPPLANE_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
//
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) ClipPlane(*this); }
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool b);
};

class ClipPlaneClass : public sRuntimeClass
{
public:
    ClipPlaneClass() : sRuntimeClass("ClipPlane", 0, (RuntimeCategory)1001) {}
    virtual unsigned int GetClassID() { return CLIPPLANE_CLASSID; }
//
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) { return new(__FILE__, __LINE__) ClipPlane(list); }
};

#endif // SH3CONTROLLERS_CLIPPLANE_H
