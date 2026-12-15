// EditObjPos.h - keeps (or sets) the local position of its object while it is edited, with a
// configurator (name not attested: no __FILE__; the Clone and CreateInstance allocations are
// TRuntime.h's).  re/archive/docs/camerabehavior.md.
#ifndef CAMERABEHAVIOR_EDITOBJPOS_H
#define CAMERABEHAVIOR_EDITOBJPOS_H
#include "CBCommon.h"
#include "TRuntime.h"

#define EDITOBJPOS_CLASSID     0x720FA966
#define EDITOBJPOS_CFG_CLASSID 0x5C26A7C4

class EditObjPos;
typedef TRuntime<EditObjPos, EDITOBJPOS_CLASSID, sRenderController, CRuntimeProps> EditObjPosBase;

class EditObjPos : public EditObjPosBase
{
public:
    static bool s_bEditing;         // cleared by the destructor (0x1001235c)

    bool        m_bUseInitial;      // +0x48  "UseInitialLocalPos"
    Transform3D m_Tr;               // +0x4C  the object's local transform at the first Action
    float       m_vInitial[3];      // +0x80  "InitialLocalPos"

    EditObjPos(sRuntimeInstance **list, sObject *owner = 0);
    EditObjPos(EditObjPos &other);
    virtual ~EditObjPos();
    virtual void Action(float dt);
    virtual bool Render(sCamera *cam, Transform3D *tr, bool b) { return true; }
};

typedef TConfiguratorCtl<EditObjPos, EDITOBJPOS_CFG_CLASSID, EditObjPosBase::RuntimeClass> EditObjPosCfg;

#endif // CAMERABEHAVIOR_EDITOBJPOS_H
