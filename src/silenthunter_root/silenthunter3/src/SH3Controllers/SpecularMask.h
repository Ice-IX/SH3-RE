// SpecularMask.h - the "SpecularMask" controller: once, gives its material a pixel shader that
// masks the specular light where alpha < 1, then removes itself (__FILE__ "e:\ubi_projects\
// silenthunter_root\silenthunter3\src\sh3controllers\SpecularMask.h"; EngAlloc lines 25 (Clone)
// and 34 (CreateInstance) must stay).  Names not attested except the class name.
#ifndef SH3CONTROLLERS_SPECULARMASK_H
#define SH3CONTROLLERS_SPECULARMASK_H
#include "SH3CtlCommon.h"

#define SPECULARMASK_CLASSID 0x37130516

class SpecularMask : public sController
{
public:
    SpecularMask(sRuntimeInstance **list) : sController(list) {}
    SpecularMask(SpecularMask &other) : sController(other) {}
    virtual unsigned int GetClassID() { return SPECULARMASK_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SPECULARMASK_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
//
//
//
//
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) SpecularMask(*this); }
};

class SpecularMaskClass : public CRuntimeProps
{
public:
    SpecularMaskClass() { ExportClass("SpecularMask", "SpecularMask Action Controller.Use pixel shader to mask specular when alpha < 1", (RuntimeCategory)1004, 0); }
    virtual unsigned int GetClassID() { return SPECULARMASK_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) SpecularMask(list); }
};

#endif // SH3CONTROLLERS_SPECULARMASK_H
