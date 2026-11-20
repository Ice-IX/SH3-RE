// CameraManager.h - the camera manager of CameraManager.act (original name and directory:
// __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\camera\CameraManager.h";
// the EngAlloc line 99 of the runtime class's CreateInstance must stay).
//
// CCameraManager is a render controller (one instance, CCameraManager::g_pCameraManager) that
// owns the camera behaviours of the game: one cloned object per camera type ("cameras.dat"
// library objects tagged with a CCamUserData controller, GameCameras.h), activates one of
// them on request (Message) and moves the scene camera with it every frame (Action).
#ifndef CAMERA_CAMERAMANAGER_H
#define CAMERA_CAMERAMANAGER_H

// sRenderController's pure slot 14 is called Render: CCameraManager::Render overrides it (its
// export ?Render@CCameraManager@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z is that slot).  Kernel.h
// calls it BeforeRender (a reconstruction); renamed for this project only.
#define BeforeRender Render
#include "../Kernel/Kernel.h"
#undef BeforeRender
// exported by Kernel.dll; clients only inline them (BezierWaypoint.h)
KERNEL_API inline void *__cdecl operator new(unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }
KERNEL_API inline void *__cdecl operator new[](unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }

#ifdef CAMERAMANAGER_EXPORTS
#define CAMERAMANAGER_API __declspec(dllexport)
#else
#define CAMERAMANAGER_API __declspec(dllimport)
#endif

#define CAMERAMANAGER_CLASSID   0x2E3DDBB1
#define MAX_CAMERAS             28

struct sPtrList;

class CAMERAMANAGER_API CCameraManager : public sRenderController
{
public:
    struct sCameraEntry;
    sObject      *m_pRoot;          // +0x40  id0 of the runtime class's Create
    int           m_nCameras;       // +0x44  MAX_CAMERAS
    sCameraEntry *m_pCameras;       // +0x48
    int           m_nCurrent;       // +0x4C  active camera type, -1
    sAutoPointer  m_Camera;         // +0x50  active behaviour object
    sAutoPointer  m_Previous;       // +0x7C  the one active before it
    int           m_nSettings;      // +0xA8  -1
    int           m_nStatus;        // +0xAC

    CCameraManager(sRuntimeInstance **list, sObject *root, sObject *library);
    virtual ~CCameraManager();

    virtual unsigned int GetClassID() { return CAMERAMANAGER_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == CAMERAMANAGER_CLASSID || sRenderController::IsKindOf(classID); }
    // One camera type: the behaviour object (a clone of the library object) and the object it
    // is attached to.
    struct sCameraEntry
    {
        sAutoPointer m_Target;      // +0x00  object the behaviour follows
        sObject     *m_pBehavior;   // +0x2C  cloned behaviour object (refcounted)
        sCameraEntry() { m_pBehavior = 0; }
    };

    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void Reset();
    virtual void Stop();
    virtual bool Render(sCamera *cam, Transform3D *tr, bool);
    virtual void Initialize(sObject *library);
    virtual void InitCameraBehaviors(sObject *library);
    virtual sObject *MakeVirtualCamera(sObject &obj);
    virtual void SetSettings(int settings);
    virtual void ResetSettings();
    virtual void DisplayCameraBehaviors(sCamera *cam);

    int ActivateCamera(int type, sObject *target, bool keepPosition);
    int DeactivateCamera();
    void MoveCamera(Transform3D &tr);

    static CCameraManager *g_pCameraManager;
    static sPtrList *g_pDummiesList;
};
ENG_ASSERT_SIZE(CCameraManager, 0xB0);

#ifdef CAMERAMANAGER_EXPORTS
// The runtime class "CameraManager" (version 0x51EF, category 1001).
// Its instance (CameraManager.cpp) is what CCameraManager::GetRuntimeClass returns;
// sRuntimeClass::Create("CameraManager", list, root, library) makes the manager.
// (root: the scene root object; library: the loaded cameras.dat object whose children are
// the camera behaviours.  Creating a second manager deletes the first: there is only ever
// one, CCameraManager::g_pCameraManager.)
//
// These comment lines also pad the EngAlloc call below to its original line, 99.
class CCameraManagerClass : public sRuntimeClass
{
public:
    CCameraManagerClass(char *name) : sRuntimeClass(name, 0x51EF, (RuntimeCategory)1001) {}
    virtual unsigned int GetClassID() { return CAMERAMANAGER_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == CAMERAMANAGER_CLASSID || sRuntimeClass::IsKindOf(classID); }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int id1)
    {
        return new(__FILE__, __LINE__) CCameraManager(list, (sObject *)id0, (sObject *)id1);
    }
};
#endif

#endif // CAMERA_CAMERAMANAGER_H
