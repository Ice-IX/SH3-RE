// EnvMap.h - the "EnvMap" render controller: sphere-map texture coordinate generation on stage
// 1 when the object's first material has a second texture (__FILE__ "e:\ubi_projects\
// silenthunter_root\silenthunter3\src\sh3controllers\EnvMap.h"; EngAlloc lines 24 (Clone) and 35
// (CreateInstance) must stay).  Class names not attested except "EnvMap".
#ifndef SH3CONTROLLERS_ENVMAP_H
#define SH3CONTROLLERS_ENVMAP_H
#include "SH3CtlCommon.h"

#define ENVMAP_CLASSID 0x373C6054

class EnvMap : public sRenderController
{
public:
    EnvMap(sRuntimeInstance **list) : sRenderController(list) {}
    EnvMap(EnvMap &other) : sRenderController(other) {}
    virtual ~EnvMap() {}
    virtual unsigned int GetClassID() { return ENVMAP_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == ENVMAP_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt) {}
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool b);
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) EnvMap(*this); }

    static bool s_bTexGen;          // 0x1001f380: BeforeRender enabled the texgen
};

class EnvMapClass : public CRuntimeProps
{
public:
    EnvMapClass() { ExportClass("EnvMap", "EnvMap Render Controller.", (RuntimeCategory)1001, 0); }
    virtual unsigned int GetClassID() { return ENVMAP_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) EnvMap(list); }
};

#endif // SH3CONTROLLERS_ENVMAP_H
