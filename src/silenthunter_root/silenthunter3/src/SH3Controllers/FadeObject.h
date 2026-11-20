// FadeObject.h - the "FadeObject" render controller: fades its object out and deletes it
// (original name and directory: __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3controllers\FadeObject.h"; EngAlloc
// lines 40 (Clone) and 57 (CreateInstance) must stay).  Member names not attested.
#ifndef SH3CONTROLLERS_FADEOBJECT_H
#define SH3CONTROLLERS_FADEOBJECT_H
#include "SH3CtlCommon.h"

#define FADEOBJECT_CLASSID 0x6D330209

class FadeObject : public sRenderController
{
public:
    float m_fTime;                  // +0x40  "Time" (0.5)
    bool  m_bDeleteMe;              // +0x44  "DeleteMe" (1)
    float m_fLeft;                  // +0x48  -1
    bool  m_bStarted;               // +0x4C

    FadeObject(sRuntimeInstance **list) : sRenderController(list)
    {
        m_fTime = 0.5f;
        m_bDeleteMe = true;
        m_fLeft = -1.0f;
        m_bStarted = false;
    }
    FadeObject(FadeObject &o) : sRenderController(o)
    {
        m_fTime = o.m_fTime;
        m_bDeleteMe = o.m_bDeleteMe;
        m_fLeft = -1.0f;
        m_bStarted = false;
    }
    virtual unsigned int GetClassID() { return FADEOBJECT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == FADEOBJECT_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
    virtual sRuntimeInstance *Clone()
//
    { return new(__FILE__, __LINE__) FadeObject(*this); }
};

class FadeObjectClass : public CRuntimeProps
{
public:
    FadeObjectClass();
    virtual unsigned int GetClassID() { return FADEOBJECT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
//
//
//
//
//
//
//
//
    { return new(__FILE__, __LINE__) FadeObject(list); }
};

#endif // SH3CONTROLLERS_FADEOBJECT_H
