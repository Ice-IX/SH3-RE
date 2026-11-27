unsigned int IcfFitCameraManager() { return 0x10001000; }  // FITTED: dead ICF node (re/docs/cameramanager.md "ICF survivors (FITTED)").  CameraManager.cpp - CCameraManager (CameraManager.act; EngAlloc lines 47, 154, 156, 157).
#include "CameraManager.h"
#include "GameCameras.h"
#include "../Utils/Utils.h"
#ifdef STAB_ENABLED     // (the include only in the fixed build: in the reference build any #include shifts this TU's codegen)
#include "../Stability/Stability.h"
#else
#define STAB_SEL(fixed, orig) orig
#endif
void __cdecl operator delete[](void *p);   /* defined at the end of the file */   struct sMessageSweep : public sVirtual {   // Sends a message to the objects of a hierarchy (utl::FullHSweep::Sweep); bAnswer: stop at the first answer.
    int m_nMsg; unsigned int m_p1, m_p2; bool m_bAnswer;
    sMessageSweep(int msg, unsigned int p1, unsigned int p2, bool answer) { m_nMsg = msg; m_p1 = p1; m_p2 = p2; m_bAnswer = answer; }
// FUNCTION: CAMERAMANAGER 0x10001180
    virtual int Message(int msg, unsigned int p1, unsigned int p2)
    {
        int r = p1 ? ((sVirtual *)p1)->Message(m_nMsg, m_p1, m_p2) : 0;
        return m_bAnswer ? r : 0;
    }
};
inline void __cdecl operator delete(void *p) { EngFree(p); }    // here: Kernel import load order

CCameraManager *CCameraManager::g_pCameraManager = 0;
sPtrList *CCameraManager::g_pDummiesList = 0;
CCameraManagerClass CameraManagerClass("CameraManager");

// FUNCTION: CAMERAMANAGER 0x100011c0
inline void SetLocalInline(Transform3D &local, Transform3D &world, Transform3D &parent)
    { VectorInverseTransform(local.t, parent, world.t); MatrixProductWithTranspose(local.m, world.m, parent.m); }

// FUNCTION: CAMERAMANAGER 0x100011f0
bool MoveToListEnd(sAutoList *node)
{
    if (!node->next) return false;
    sAutoList *last = node;
    do last = last->next; while (last);
    node->Remove();
    node->Link(&last);
    return true;
}
// FUNCTION: CAMERAMANAGER 0x10001c80
CCameraManager::CCameraManager(sRuntimeInstance **list, sObject *root, sObject *library) : sRenderController(0)
{
    if (g_pCameraManager)
        g_pCameraManager->DeleteMe();
    g_pCameraManager = this;
    m_nCameras = MAX_CAMERAS;
    m_pCameras = new(__FILE__, __LINE__) sCameraEntry[MAX_CAMERAS];
    m_nCurrent = -1;
    m_nSettings = -1;
    m_pRoot = root;
    m_nStatus = 0;
    if (library)
        Initialize(library);
    InitCameraBehaviors(library);
}

// FUNCTION: CAMERAMANAGER 0x10001d50
CCameraManager::~CCameraManager()
{
    if (m_pCameras) {
        for (int i = 0; i < m_nCameras; i++)
            if (m_pCameras[i].m_pBehavior)
                m_pCameras[i].m_pBehavior->DeleteMe();
        delete[] m_pCameras;
    }
    g_pCameraManager = 0;
}

// FUNCTION: CAMERAMANAGER 0x10001df0
void CCameraManager::Stop()
{
    DeactivateCamera();
    sController::Stop();
}

// FUNCTION: CAMERAMANAGER 0x10001230
sRuntimeClass *CCameraManager::GetRuntimeClass()
{
    return &CameraManagerClass;
}

// FUNCTION: CAMERAMANAGER 0x10001240
void CCameraManager::Action(float dt)   // per frame: copy the active behaviour's world transform onto the scene camera
{
    if (m_pRoot) {   // the root's float at +0x930 = what the behaviour answers to 0xCE48E01E: the optical zoom factor (COptical), 1.0 if nothing answers
        int r = Message(0xCE48E01E, 0, 0);
        float f = *(float *)&r;
        *(float *)((char *)m_pRoot + 0x930) = f != 0.0f ? f : 1.0f;
    }
    sObject *cam = (sObject *)m_Camera.Get();
    if (!cam || !target)
        return;
    if (m_pRoot && GetTimeCompr((E_TimeCompr)0x12) == GetTimeCompr((E_TimeCompr)0) && cam->parent &&
        Message(0xCE48E00D, 0, 0))
        cam->Action(dt);   // updated here only when the two time-compression values are equal and the behaviour asks for it (0xCE48E00D)
    while (cam->child)   // the deepest child of the behaviour object is the actual eye point
        cam = cam->child;
    sObject *obj = (sObject *)target;
    if (obj->parent)
        SetLocalInline(obj->local, cam->world, obj->parent->world);
    else
        obj->local = cam->world;
    obj->local.flag = true;
    obj->UpdateMatrix(0);
    obj->ComputeCurrentSector(m_pRoot);
    m_nStatus = obj->_unk_0xa4;
}

// FUNCTION: CAMERAMANAGER 0x10001370
void CCameraManager::Reset()
{
    ResetSettings();
    sController::Reset();
}

// FUNCTION: CAMERAMANAGER 0x10001390
bool CCameraManager::Render(sCamera *cam, Transform3D *tr, bool)
{
    return true;
}

// FUNCTION: CAMERAMANAGER 0x100013a0
sObject *CCameraManager::MakeVirtualCamera(sObject &obj)
{
    sObject *cam = &obj;
    while (cam->child)
        cam = cam->child;
    cam->UpdateMatrix(1);
    return cam;
}

// Initialize: the camera gets an (empty) geometry with one material.
// (The lines of this comment block are line-number padding: the EngAlloc calls below pass
// __LINE__ 154/156/157 to the engine allocator, as in the original object.)
// What it does: the scene camera (sCamera::camlist) gets a dummy geometry so it is part of
// the render traversal, a field at +0xA8 is set to -10000 (meaning unknown), the manager
// links itself into the scene camera's render-controller list (MoveToListEnd then tries to
// move it to the end of that list), and a "CCameraGlareEffect" controller (implemented
// elsewhere) is created on the camera.
//
// The camera behaviour objects themselves are prepared by InitCameraBehaviors: every child
// of the cameras.dat library that carries a CCamUserData sub-object with a camera index
// (0..27) is cloned once and kept as that camera type's behaviour; duplicates and missing
// types are logged.
//
//
// FUNCTION: CAMERAMANAGER 0x100013d0
void CCameraManager::Initialize(sObject *library)
{
    sCamera *cam = sCamera::camlist;
    if (!cam)
        return;
    if (!cam->geometry) {
        cam->geometry = new(__FILE__, __LINE__) sGeometry(0);
        cam->geometry->numMaterials = 1;
        cam->geometry->materials = new(__FILE__, __LINE__) sMaterial *[1];
        cam->geometry->materials[0] = new(__FILE__, __LINE__) sMaterial(0xFFFFFFFE, 0, 0, 0, 0, 0, 0, 0);
    }
    *(float *)&cam->_unk_0xa8 = -10000.0f;
    Assign(cam, 0, 0);
    Link((sAutoList **)&cam->_unk_0xa0);
    MoveToListEnd(this);
    sController *glare = (sController *)sRuntimeClass::Create("CCameraGlareEffect", (sRuntimeInstance **)&cam->controllers, (unsigned int)m_pRoot, 0);
    if (glare) {
        glare->Assign(cam, 0, 0);
        glare->Reset();
    }
}

// FUNCTION: CAMERAMANAGER 0x10001530
void CCameraManager::InitCameraBehaviors(sObject *library)
{
    if (!library) {
        Trace("CameraManager: No library available when initialize!");
        return;
    }
    for (sObject *obj = library->child; obj; obj = obj->sibling) {
        CCamUserData *data = (CCamUserData *)obj->subObjects->FindByID(0, CAMUSERDATA_CLASSID, 0);
        if (STAB_SEL(data && data->m_nCamera > -1 && data->m_nCamera < m_nCameras, data && data->m_nCamera > -1)) {     // UI-19: Camera index past the 28-entry table
            if (m_pCameras[data->m_nCamera].m_pBehavior)
                WriteLog("Camera Manager: When loading %s a camera of type %d already exists.\n", obj->name, data->m_nCamera);
            else {
                m_pCameras[data->m_nCamera].m_pBehavior = utl::CloneObject(obj, 0, 0);
                if (m_pCameras[data->m_nCamera].m_pBehavior)
                    m_pCameras[data->m_nCamera].m_pBehavior->refcount++;
            }
        }
    }
    for (int i = 0; i < m_nCameras; i++) {
        if (!m_pCameras[i].m_pBehavior)
            WriteLog("Camera Manager: No behavior defined for camera type %d\n", i);
        else
            MakeVirtualCamera(*m_pCameras[i].m_pBehavior);
    }
}

// FUNCTION: CAMERAMANAGER 0x10001640
int CCameraManager::DeactivateCamera()
{
    sObject *cam = (sObject *)m_Camera.Get();
    m_Previous.Assign(cam, 0, 0, 0);
    m_nCurrent = -1;
    if (cam) {
        for (sController *ctl = cam->controllers; ctl; ctl = (sController *)ctl->next)
            if (ctl->GetRuntimeClass() && ctl->GetRuntimeClass()->category == 1006)
                ctl->Stop();
        m_Camera.Assign(0, 0, 0, 0);
        sMessageSweep sweep(0xCE48E004, 0, 0, true);
        return (int)utl::FullHSweep::Sweep(cam, &sweep, 0, 0x1D);
    }
    return 0;
}

// Makes camera type `type` current: its behaviour object is re-parented to `target` (or the
// scene root; then it starts at the scene camera's present position) when the target changed,
// and becomes m_Camera.  Without a behaviour for the type, `target` itself is used as the camera
// object.  The behaviour's category-1006 controllers are reset and told about the activation
// (0xCE48E005, p1 = keepPosition, p2 = target).  DeactivateCamera is the reverse: it stops those
// controllers, remembers the object in m_Previous and broadcasts 0xCE48E004.
// FUNCTION: CAMERAMANAGER 0x10001710
int CCameraManager::ActivateCamera(int type, sObject *target, bool keepPosition)
{
    if (type >= m_nCameras)
        return 0;
    m_nCurrent = type;
    if (type > -1 && m_pCameras[type].m_pBehavior) {
        sCameraEntry *entry = &m_pCameras[type];
        sObject *t = target ? target : m_pRoot;
        if (!entry->m_Target.Get() || t != entry->m_Target.Get()) {
            entry->m_Target.Assign(t, 0, 0, 0);
            m_pCameras[m_nCurrent].m_pBehavior->ChangeParent((sObject *)entry->m_Target.Get(), false);
            m_pCameras[m_nCurrent].m_pBehavior->Action(0);
            if (!target) {
                m_pCameras[m_nCurrent].m_pBehavior->local = sCamera::camlist->local;
                m_pCameras[m_nCurrent].m_pBehavior->local.flag = true;
                m_pCameras[m_nCurrent].m_pBehavior->UpdateMatrix(1);
            }
        }
        m_Camera.Assign(m_pCameras[m_nCurrent].m_pBehavior, 0, 0, 0);
    }
    if (!m_Camera.Get() && target)
        m_Camera.Assign(target, 0, 0, 0);
    *((char *)m_pRoot + 0x940) = 1;
    sObject *cam = (sObject *)m_Camera.Get();
    if (cam) {
        for (sController *ctl = m_Camera.Get()->controllers; ctl; ctl = (sController *)ctl->next)
            if (ctl->GetRuntimeClass() && ctl->GetRuntimeClass()->category == 1006)
                ctl->Reset();
        if (m_nSettings != -1) {
            sMessageSweep sweep(0xCE48E027, m_nSettings, 0, true);
            utl::FullHSweep::Sweep(cam, &sweep, 0, 0x1D);
        }
        sMessageSweep sweep(0xCE48E005, keepPosition, (unsigned int)target, true);
        return (int)utl::FullHSweep::Sweep(cam, &sweep, 0, 0x1D);
    }
    return 0;
}

// FUNCTION: CAMERAMANAGER 0x10001960
void CCameraManager::MoveCamera(Transform3D &tr)
{
    sObject *cam = (sObject *)m_Camera.Get();
    if (!cam)
        return;
    if (cam->parent) {
        SetLocalInline(cam->local, tr, cam->parent->world);
    } else
        cam->local = tr;
    cam->local.flag = true;
    cam->UpdateMatrix(1);
}

// FUNCTION: CAMERAMANAGER 0x100019e0
void CCameraManager::SetSettings(int settings)
{
    m_nSettings = settings;
}

// FUNCTION: CAMERAMANAGER 0x100019f0
void CCameraManager::ResetSettings()
{
    m_nSettings = -1;
}

// p1 of 0xCE48E005: activate camera type `type` (index of the cameras.dat behaviour) on
// `target` (NULL: on the scene root, starting from the current camera position).
struct sActivateParams
{
    int      type;
    sObject *target;
    bool     keepPosition;
};

// The manager's message interface (used e.g. by sh3commands' CameraCmd and sh3.exe's pages):
//   0xCE48E005  activate a camera (p1 = sActivateParams *); ignored if that type is already
//               active on the same target
//   0xCE48E004  deactivate the active camera; with p1 != 0, re-activate the previous one
//   0xCE48E006  is camera type p1 the active one? (logs a hint if p1 is out of range)
//   0xCE48E008  behaviour object of type p1      0xCE48E009  active behaviour object
//   0xCE48E00A  active camera type (-1: none)    0xCE48E00B  previously active object
//   0xCE48E00C  parent of the active behaviour (the object it is attached to)
//   anything else is broadcast to the active behaviour's hierarchy and the first answer of
//   its controllers is returned (Action uses 0xCE48E01E and 0xCE48E00D this way; activation
//   sends 0xCE48E027 with the settings value and 0xCE48E005 to the behaviour's controllers).
// FUNCTION: CAMERAMANAGER 0x10001a00
int CCameraManager::Message(int msg, unsigned int p1, unsigned int p2)
{
    sObject *cam = (sObject *)m_Camera.Get();
    switch (msg) {
    case 0xCE48E008:
        if ((int)p1 < 0 || STAB_SEL((int)p1 >= m_nCameras, (int)p1 > m_nCameras))     // UI-19
            break;
        return (int)m_pCameras[p1].m_pBehavior;
    case 0xCE48E009:
        return (int)m_Camera.Get();
    case 0xCE48E00A:
        return m_nCurrent;
    case 0xCE48E00B:
        return (int)m_Previous.Get();
    case 0xCE48E006:
        if (p1 >= (unsigned int)m_nCameras && WriteMessage)
            WriteMessage("Camera not found or not loaded from cameras.dat!");
        return p1 == m_nCurrent;
    case 0xCE48E004: {
        sObject *prev = (sObject *)m_Previous.Get();
        DeactivateCamera();
        if (!p1)
            break;
        int i;
        if (prev) {
            for (i = STAB_SEL(m_nCameras - 1, m_nCameras); i > -1; i--)     // UI-19: the first test read entry 28
                if (m_pCameras[i].m_pBehavior == prev)
                    break;
        } else
            i = 0;
        if (i > -1)
            ActivateCamera(i, (sObject *)m_pCameras[i].m_Target.Get(), false);
        else
            ActivateCamera(-1, prev, false);
        return 0;
    }
    case 0xCE48E005: {
        sActivateParams *params = (sActivateParams *)p1;
        if (!params)
            break;
        if (params->type > 0 && params->type == m_nCurrent && params->target &&
            params->target == m_pCameras[m_nCurrent].m_Target.Get())
            break;
        DeactivateCamera();
        ActivateCamera(params->type, params->target, params->keepPosition);
        break;
    }
    case 0xCE48E00C:
        if (!m_Camera.Get())
            break;
        return (int)((sObject *)m_Camera.Get())->parent;
    default: {
        cam = (sObject *)m_Camera.Get();
        if (!cam)
            break;
        sMessageSweep sweep(msg, p1, p2, true);
        return (int)utl::FullHSweep::Sweep(cam, &sweep, 0, 0x1D);
    }
    }
    return 0;
}

// FUNCTION: CAMERAMANAGER 0x10001c50
void CCameraManager::DisplayCameraBehaviors(sCamera *cam)
{
}

inline void __cdecl operator delete[](void *p) { EngFree(p); }

// Header (CameraManager.h) and compiler-generated functions:
// FUNCTION: CAMERAMANAGER 0x10001000
// CCameraManager::GetClassID (folded with CCameraManagerClass::GetClassID)
// FUNCTION: CAMERAMANAGER 0x10001010
// CCameraManager::IsKindOf
// FUNCTION: CAMERAMANAGER 0x10001040
// CCameraManager::CCameraManager(CCameraManager &) (implicit, exported)
// FUNCTION: CAMERAMANAGER 0x100010d0
// CCameraManager::operator= (implicit, exported)
// FUNCTION: CAMERAMANAGER 0x10001150
// CCameraManagerClass::IsKindOf
// FUNCTION: CAMERAMANAGER 0x100014f0
// sMaterial::`scalar deleting destructor' (local)
// FUNCTION: CAMERAMANAGER 0x10001510
// sGeometry::`scalar deleting destructor' (local)
// FUNCTION: CAMERAMANAGER 0x10001c60
// CCameraManagerClass::`scalar deleting destructor'
// FUNCTION: CAMERAMANAGER 0x10001e10
// CCameraManager::`vector deleting destructor'
// FUNCTION: CAMERAMANAGER 0x10001e90
// CCameraManagerClass::CreateInstance
