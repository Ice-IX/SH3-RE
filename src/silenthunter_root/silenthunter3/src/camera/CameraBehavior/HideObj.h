// HideObj.h - hides its object (with its subhierarchy) while one of the listed cameras is active,
// with a configurator (original name and directory: __FILE__ "e:\ubi_projects\silenthunter_root\
// silenthunter3\src\camera\camerabehavior\HideObj.h"; EngAlloc lines 25 and 39 must stay).
#ifndef CAMERABEHAVIOR_HIDEOBJ_H
#define CAMERABEHAVIOR_HIDEOBJ_H
#include "CBCommon.h"

#define HIDEOBJ_CLASSID     0x6EDA2F97
#define HIDEOBJ_CFG_CLASSID 0x79FE80A7
#define CAMERACTL_CLASSID   0x2E3DDBB1      // CameraManager.act's camera controller
#define CAMMSG_GETCAMERA    0xCE48E00A      // -> the active camera (Cam_* index)

class CHideObj : public sController
{
public:
    CHideObj(sRuntimeInstance **list, sObject *owner = 0) : sController(list) { m_nCams = 0; m_pCams = 0; m_pCamCtl = 0; }
    CHideObj(CHideObj &other);
    virtual ~CHideObj();
    virtual unsigned int GetClassID() { return HIDEOBJ_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == HIDEOBJ_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    //
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CHideObj(*this); }

    int          m_nCams;           // +0x40  "CamerasList" count
    int         *m_pCams;           // +0x44  "CamerasList" (Cam_* indices)
    sController *m_pCamCtl;         // +0x48  the camera controller of the camera list
};

class CRuntimeHideObj : public CRuntimeProps
{
public:
    CRuntimeHideObj();
    virtual unsigned int GetClassID() { return HIDEOBJ_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == HIDEOBJ_CLASSID || sRuntimeClass::IsKindOf(id); }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) CHideObj(list, (sObject *)id0); }
};

typedef TConfiguratorCtl<CHideObj, (int)HIDEOBJ_CFG_CLASSID, CRuntimeHideObj> HideObjCfg;

#endif // CAMERABEHAVIOR_HIDEOBJ_H
