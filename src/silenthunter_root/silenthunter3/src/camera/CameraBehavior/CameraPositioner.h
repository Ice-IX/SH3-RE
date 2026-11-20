// CameraPositioner.h - places a virtual camera at the position of one of a list of objects
// (original name and directory: __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\
// camera\camerabehavior\CameraPositioner.h"; EngAlloc lines 22 (Clone) and 47 (CreateInstance)
// must stay).
#ifndef CAMERABEHAVIOR_CAMERAPOSITIONER_H
#define CAMERABEHAVIOR_CAMERAPOSITIONER_H
#include "CBCommon.h"

#define CAMERAPOSITIONER_CLASSID 0x3B3A4931
struct CPosEntry { sObject *obj; bool trans[3]; bool rot[3]; bool always; CPosEntry() { obj = 0; trans[0] = trans[1] = trans[2] = true; rot[0] = rot[1] = rot[2] = true; always = true; } };

class CCameraPositioner : public sController
{
public:
    static sController *s_pCameraCtl;   // the camera manager's controller (class 0x2E3DDBB1)
    CCameraPositioner(sRuntimeInstance **list, sObject *owner) : sController(list) { m_pEntries = 0; m_nEntries = 0; m_pOwner = owner; m_bSaved = false; }
    CCameraPositioner(CCameraPositioner &other);
    virtual ~CCameraPositioner() { if (m_pEntries) delete[] m_pEntries; s_pCameraCtl = 0; }
    virtual unsigned int GetClassID() { return CAMERAPOSITIONER_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == CAMERAPOSITIONER_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CCameraPositioner(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    void Apply(bool restore);

    CPosEntry  *m_pEntries;         // +0x40  "VirtualCameras" (CListProp, 12-byte entries)
    int         m_nEntries;         // +0x44
    Transform3D m_Saved;            // +0x48  the object's local transform before the first Apply
    bool        m_bSaved;           // +0x7C
    sObject    *m_pOwner;           // +0x80
};

class CRuntimeCameraPositioner : public CRuntimeProps
{
public:
    CRuntimeCameraPositioner();
    virtual unsigned int GetClassID() { return CAMERAPOSITIONER_CLASSID; }
    // The runtime class "CameraPositioner" (category 1000) with the one list property
    // "VirtualCameras" (CameraPositioner.cpp).  s_pCameraCtl is found on the first message
    // (the camera manager on the scene camera); without a camera manager the controller
    // deletes itself.
    // (These comment lines keep CreateInstance's EngAlloc on its original line, 47.)
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) CCameraPositioner(list, (sObject *)id0); }
};

#endif // CAMERABEHAVIOR_CAMERAPOSITIONER_H
