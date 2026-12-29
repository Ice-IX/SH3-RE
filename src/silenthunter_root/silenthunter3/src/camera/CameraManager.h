// CameraManager.h - the camera manager of CameraManager.act (name attested by __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\camera\CameraManager.h").
// CCameraManager is a render controller (one instance, CCameraManager::g_pCameraManager) that owns the camera behaviours of the game: one cloned
// object per camera type ("cameras.dat" library objects tagged with a CCamUserData controller, GameCameras.h), activates one of them on request
// (Message) and moves the scene camera with it every frame (Action).  (This block and the next keep the line numbering of CreateInstance below.)
#ifndef CAMERA_CAMERAMANAGER_H
#define CAMERA_CAMERAMANAGER_H

// sRenderController's pure slot 14 is called Render: CCameraManager::Render overrides it (its export ?Render@CCameraManager@@UAE_NPAUsCamera@@
// PAUTransform3D@@_N@Z is that slot).  Kernel.h calls it BeforeRender (a reconstruction); renamed for this project only.
#define BeforeRender Render
#include "../Kernel/Kernel.h"
#undef BeforeRender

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
    intptr_t      m_nStatus;        // +0xAC  the camera's current sector (a pointer; written only)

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

    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void Reset();
    virtual void Stop();
#ifdef CAMERAMANAGER_EXPORTS
    virtual bool Render(sCamera *cam, Transform3D *tr, bool);
#else
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool);   // slot 14, the export's Render (top): a client that included Kernel.h first
#endif
    virtual void Initialize(sObject *library);
    virtual void InitCameraBehaviors(sObject *library);
    virtual sObject *MakeVirtualCamera(sObject &obj);
    virtual void SetSettings(int settings);
    virtual void ResetSettings();
    virtual void DisplayCameraBehaviors(sCamera *cam);

    intptr_t ActivateCamera(int type, sObject *target, bool keepPosition);   // X3: the sweep's answer (may be a pointer)
    intptr_t DeactivateCamera();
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
class CCameraManagerClass : public sRuntimeClass
{
public:
    CCameraManagerClass(char *name) : sRuntimeClass(name, 0x51EF, (RuntimeCategory)1001) {}
    virtual unsigned int GetClassID() { return CAMERAMANAGER_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == CAMERAMANAGER_CLASSID || sRuntimeClass::IsKindOf(classID); }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t id1)
    {
        return new(__FILE__, __LINE__) CCameraManager(list, (sObject *)id0, (sObject *)id1);
    }
};
#endif

// p1 of Message(0xCE48E005): activate camera type `type` (index of the cameras.dat behaviour) on `target` (NULL: on
// the scene root, starting from the current camera position).  sh3commands' CameraCmd builds it.
struct sActivateParams
{
    int      type;                  // +0x00  -1: none
    sObject *target;                // +0x04
    bool     keepPosition;          // +0x08
    bool     m_unused_9;            // +0x09  CameraCmd clears the two pad bytes; the manager never reads them
    bool     m_unused_a;            // +0x0A
    void Set(int t, sRefTarget *o, bool keep) { type = t; target = (sObject *)o; keepPosition = keep; }   // CameraCmd
};

#endif // CAMERA_CAMERAMANAGER_H
