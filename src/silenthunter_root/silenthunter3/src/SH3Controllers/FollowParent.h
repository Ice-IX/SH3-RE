// FollowParent.h - the "FollowParent" controller: its target follows the parent's global
// translation/rotation per axis (original name and directory: __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3controllers\FollowParent.h"; EngAlloc
// lines 30 (Clone) and 39 (CreateInstance) must stay).  Member names not attested.
#ifndef SH3CONTROLLERS_FOLLOWPARENT_H
#define SH3CONTROLLERS_FOLLOWPARENT_H
#include "SH3CtlCommon.h"

#define FOLLOWPARENT_CLASSID 0x2FCFB6F4

class FollowParent : public sController
{
public:
    bool  m_bTranslation[3];        // +0x40  "Translation"
    bool  m_bRotation[3];           // +0x43  "Rotation"
    float m_fDefault[6];            // +0x48  "Default" (x, y, z, rotX, rotY, rotZ)
    Transform3D m_Default;          // +0x60
    int   m_nRotMask;               // +0x94  axes not following the parent's rotation
    int   m_nTransMask;             // +0x98  axes not following the parent's translation
    bool  m_bInit;                  // +0x9C
    float m_fRad[3];                // COL-88: Default's rotation in radians (the original converts m_fDefault[3..5] in place)

    FollowParent(sRuntimeInstance **list, sObject *obj);
    FollowParent(FollowParent &other);
    virtual ~FollowParent() {}
    virtual unsigned int GetClassID() { return FOLLOWPARENT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == FOLLOWPARENT_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) FollowParent(*this); }
};

class FollowParentClass : public CRuntimeProps
{
public:
    FollowParentClass();
    virtual unsigned int GetClassID() { return FOLLOWPARENT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) FollowParent(list, (sObject *)id0); }
};

#endif // SH3CONTROLLERS_FOLLOWPARENT_H
