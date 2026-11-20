// Blend.h - the "Blend" render controller: draws its object with blend function (2, 2) (__FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3controllers\Blend.h"; EngAlloc lines
// 24 (Clone) and 34 (CreateInstance) must stay).  Class names not attested.
#ifndef SH3CONTROLLERS_BLEND_H
#define SH3CONTROLLERS_BLEND_H
#include "SH3CtlCommon.h"

#define BLEND_CLASSID 0x2DD811EE

class Blend : public sRenderController
{
public:
    Blend(sRuntimeInstance **list) : sRenderController(list) {}
    Blend(Blend &other) : sRenderController(other) {}
    virtual ~Blend() {}
    virtual unsigned int GetClassID() { return BLEND_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == BLEND_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b)
    { sCamera::SetBlendFunction((BlendFunc)2, (BlendFunc)2); return true; }
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool b)
    { sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0); }
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) Blend(*this); }
};

class BlendClass : public CRuntimeProps
{
public:
    BlendClass() { ExportClass("Blend", "Blend Render Controller.", (RuntimeCategory)1001, 0); }
    virtual unsigned int GetClassID() { return BLEND_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
// "Blend" (no properties): additive-style blending (blend function 2, 2) while the object draws
    { return new(__FILE__, __LINE__) Blend(list); }
};

#endif // SH3CONTROLLERS_BLEND_H
