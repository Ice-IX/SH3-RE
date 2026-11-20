// MeshAnimation.h - the "MeshAnimation" render controller (vertex animation of its object's
// geometry; normals are recomputed when the geometry asks for it) (__FILE__ "e:\ubi_projects\
// silenthunter_root\silenthunter3\src\sh3controllers\MeshAnimation.h"; EngAlloc lines 26 (Clone)
// and 38 (CreateInstance) must stay).  Names not attested except the class name.
#ifndef SH3CONTROLLERS_MESHANIMATION_H
#define SH3CONTROLLERS_MESHANIMATION_H
#include "SH3CtlCommon.h"

#define MESHANIMATION_CLASSID 0x3032EB5A

class MeshAnimation : public sRenderController
{
public:
    void *m_pAnim;                  // +0x40  the animation (set by Action); owns the draw list

    MeshAnimation(sRuntimeInstance **list) : sRenderController(list) { m_pAnim = 0; }
    MeshAnimation(MeshAnimation &other) : sRenderController(other) { m_pAnim = 0; }
    virtual ~MeshAnimation() { if (m_pAnim) ((sObject *)target)->geometry->DeleteDrawList(); }
    virtual unsigned int GetClassID() { return MESHANIMATION_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == MESHANIMATION_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    void ComputeNormals(sGeometry *geo);
//
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) MeshAnimation(*this); }
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b) { if (b) sCamera::AutoNormalizeNormals(true); return true; }
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool b) { if (b) sCamera::AutoNormalizeNormals(false); }
};

// the class object
class MeshAnimationClass : public CRuntimeProps
{
public:
    MeshAnimationClass() { ExportClass("MeshAnimation", "MeshAnimation Action Controller.", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return MESHANIMATION_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) MeshAnimation(list); }
};

#endif // SH3CONTROLLERS_MESHANIMATION_H
