// LookAt.h - the "LookAt" render controller: the object is drawn without rotation (its render
// transform's rotation is reset to identity).  EngAlloc lines 24 and 33 must stay.
#ifndef SH3CONTROLLERS_LOOKAT_H
#define SH3CONTROLLERS_LOOKAT_H
#include "SH3CtlCommon.h"

#define LOOKAT_CLASSID 0x30425A52

class LookAt : public sRenderController
{
public:
    LookAt(sRuntimeInstance **list) : sRenderController(list) {}
    LookAt(LookAt &other) : sRenderController(other) {}
    virtual ~LookAt() {}
    virtual unsigned int GetClassID() { return LOOKAT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == LOOKAT_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b)
    {
        if (b)
            tr->Init(true, false);
        return true;
    }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) LookAt(*this); }
};

class LookAtClass : public CRuntimeProps
{
public:
    LookAtClass() { ExportClass("LookAt", "LookAt Render Controller.", (RuntimeCategory)1001, 0); }
    virtual unsigned int GetClassID() { return LOOKAT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) LookAt(list); }
};

#endif // SH3CONTROLLERS_LOOKAT_H
