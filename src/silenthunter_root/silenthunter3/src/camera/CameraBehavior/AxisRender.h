// AxisRender.h - draws the X/Y/Z axes of its object (original name and directory: __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\camera\camerabehavior\AxisRender.h";
// EngAlloc lines 24 (Clone) and 37 (CreateInstance) must stay).
#ifndef CAMERABEHAVIOR_AXISRENDER_H
#define CAMERABEHAVIOR_AXISRENDER_H
#include "CBCommon.h"

#define AXISRENDER_CLASSID 0x3AFF490F

class AxisRender : public sRenderController
{
public:
    float m_fLength;                // +0x40  "Length" (0.1)
    bool  m_bInit;                  // +0x44

    AxisRender(sRuntimeInstance **list) : sRenderController(list) { m_fLength = 0.1f; m_bInit = false; }
    AxisRender(AxisRender &other) : sRenderController(other) { m_fLength = other.m_fLength; m_bInit = false; }    virtual ~AxisRender() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool Render(sCamera *cam, Transform3D *tr, bool b);
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) AxisRender(*this); }
};

struct AxisRenderGeom : public sGeometry
{   // the geometry put on an object without one (bounding volume only)
    AxisRenderGeom() : sGeometry(0) {}
};
class AxisRenderClass : public CRuntimeProps
{
public:
    AxisRenderClass();
    virtual unsigned int GetClassID() { return AXISRENDER_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) AxisRender(list); }
};

#endif // CAMERABEHAVIOR_AXISRENDER_H
