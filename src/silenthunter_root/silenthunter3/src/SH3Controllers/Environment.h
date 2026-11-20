// Environment.h - the "Environment" render controller: scales its object so that its bounding
// sphere fits the camera's far distance (sky sphere) (__FILE__ "e:\ubi_projects\silenthunter_root\
// silenthunter3\src\sh3controllers\Environment.h"; EngAlloc lines 24 (Clone) and 33
// (CreateInstance) must stay).  Class names not attested except "Environment".
#ifndef SH3CONTROLLERS_ENVIRONMENT_H
#define SH3CONTROLLERS_ENVIRONMENT_H
#include "SH3CtlCommon.h"

#define ENVIRONMENT_CLASSID 0x360CEE50

class Environment : public sRenderController
{
public:
    Environment(sRuntimeInstance **list) : sRenderController(list) {}
    Environment(Environment &other) : sRenderController(other) {}
    virtual ~Environment() {}
    virtual unsigned int GetClassID() { return ENVIRONMENT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == ENVIRONMENT_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
//
//
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) Environment(*this); }
};

class EnvironmentClass : public CRuntimeProps
{
public:
    EnvironmentClass() { ExportClass("Environment", "Scale the object to make its bounding sphere to fit the camera max rendering distance (e.g. Sky sphere)", (RuntimeCategory)1001, 0); }
    virtual unsigned int GetClassID() { return ENVIRONMENT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) Environment(list); }
};

#endif // SH3CONTROLLERS_ENVIRONMENT_H
