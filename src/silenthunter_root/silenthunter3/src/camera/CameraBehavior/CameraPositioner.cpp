// CameraPositioner.cpp - "CameraPositioner" (CameraBehavior.act, __FILE__ .\CameraPositioner.cpp;
// EngAlloc lines 26-31 and 55 must stay).
#include "CameraPositioner.h"
#include "../../Utils/utlObject.h"

// CPosEntry (CameraPositioner.h): one "VirtualCameras" entry, 12 bytes: the object to follow,
// the axes of its world translation and rotation to copy, and "Always" (apply even when the
// camera is deactivated).  Its constructor's copy at 0x100036e0 lies in CameraParams' range
// (the first object that emitted the COMDAT).
//
// What it is for: when a camera is switched to (0xCE48E005), the new camera can start where
// the previous one was.  The camera manager is asked for the previously active camera object
// (0xCE48E00B); the first VirtualCameras entry whose object name exists below that object
// is used, and the selected axes of that sub-object's world translation and rotation are
// copied to this controller's object.  With keepPosition set (p1 of 0xCE48E005) and the
// entry not marked Always, the object's original local transform (saved on the first
// message) is restored instead.  The rotation copy keeps the unselected Euler angles; the
// angle convention depends on the axis set (s_RotModes).
//
//
// (Comment lines in this block are line-number padding for the EngAlloc calls on 26-31.)
// FUNCTION: CAMERABEHAVIOR 0x10003700
CRuntimeCameraPositioner::CRuntimeCameraPositioner()
{
    ExportClass("CameraPositioner", "CameraPositioner allows one to specify the position of a virtual camera when activate", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CListProp("VirtualCameras", "List of objects belonging to virtual cameras to get pos from", (void *)offsetof(CCameraPositioner, m_pEntries), (void *)offsetof(CCameraPositioner, m_nEntries), 0xC,
        new(__FILE__, __LINE__) CGroupProp("Instance", "One object to follow", 0,
        new(__FILE__, __LINE__) CInstanceProp("Object", "object", "Object to get coordinates from", (void *)0, (sRuntimeInstance **)sObject::globallist, 0, 0,
        new(__FILE__, __LINE__) CCopyProp("Translation", "struct {bool X; bool Y; bool Z;}", "Follow object's global translation", (void *)4, 3,
        new(__FILE__, __LINE__) CCopyProp("Rotation", "struct {bool X; bool Y; bool Z;}", "Follow object's global rotation", (void *)7, 3,
        new(__FILE__, __LINE__) CCopyProp("Always", "bool", "Always apply this positon", (void *)0xA, 1, 0)))), 0), 0));
}
ENG_ASSERT_OFFSET(CCameraPositioner, m_pEntries, 0x40);
ENG_ASSERT_OFFSET(CCameraPositioner, m_nEntries, 0x44);
CRuntimeCameraPositioner g_CameraPositionerClass;
sController *CCameraPositioner::s_pCameraCtl;
// FUNCTION: CAMERABEHAVIOR 0x10003940
sRuntimeClass *CCameraPositioner::GetRuntimeClass() { return &g_CameraPositionerClass; }
// FUNCTION: CAMERABEHAVIOR 0x10003950
void CCameraPositioner::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (obj) {
        if (!m_bSaved) { m_Saved = obj->local; m_bSaved = true; }
        Remove(); Link((sAutoList **)&obj->subObjects);
    }
}
// FUNCTION: CAMERABEHAVIOR 0x10003990
void LocalFromWorld(Transform3D &local, Transform3D &world, Transform3D &parent)  // SubFolow calls it
{ WorldToLocal(local, world, parent); }
static AxisMode s_RotModes[] = { (AxisMode)0, (AxisMode)5, (AxisMode)2, (AxisMode)5, (AxisMode)4, (AxisMode)1, (AxisMode)0 };  // per followed axis set (X 1, Y 2, Z 4)
// FUNCTION: CAMERABEHAVIOR 0x10003a70
CCameraPositioner::CCameraPositioner(CCameraPositioner &other) : sController(other)
{
    m_nEntries = other.m_nEntries;
    m_pEntries = 0; if (other.m_pEntries) {
        m_pEntries = new(__FILE__, __LINE__) CPosEntry[m_nEntries];
        memcpy(m_pEntries, other.m_pEntries, m_nEntries * sizeof(CPosEntry));
    }
    m_pOwner = other.m_pOwner;
    m_bSaved = false;
}

// FUNCTION: CAMERABEHAVIOR 0x10003b10
void CCameraPositioner::Apply(bool restore)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    sObject *root = (sObject *)s_pCameraCtl->Message(0xCE48E00B, 0, 0);
    sObject *src = 0;
    CPosEntry *e = 0;
    if (root) {
        for (int i = 0; i < m_nEntries; i++) {
            if (m_pEntries[i].obj && m_pEntries[i].obj->name
                && (src = utl::FindSubObjectByName(root, m_pEntries[i].obj->name)) != 0) {
                e = &m_pEntries[i];
                restore &= !e->always;
                break;
            }
        }
    }
    if (restore) {
        obj->local = m_Saved;
        obj->local.flag = true;
        return;
    }
    if (!src)
        return;
    obj->world.flag = false;
    if (e->trans[0]) {
        obj->world.t[0] = src->world.t[0];
        obj->world.flag = true;
    }
    if (e->trans[1]) {
        obj->world.t[1] = src->world.t[1];
        obj->world.flag = true;
    }
    if (e->trans[2]) {
        obj->world.t[2] = src->world.t[2];
        obj->world.flag = true;
    }
    int axes = ((e->rot[2] & 1) << 1 | (e->rot[1] & 1)) << 1 | (e->rot[0] & 1);
    if (axes > 0) {
        if (axes < 7) {
            float a[3], b[3];
            src->world.ToRadAngles(a, s_RotModes[axes]);
            obj->world.ToRadAngles(b, s_RotModes[axes]);
            obj->world.SetRotation((axes & 1) ? a[0] : b[0], (axes & 2) ? a[1] : b[1], (axes & 4) ? a[2] : b[2],
                                   s_RotModes[axes]);
        } else
            memcpy(obj->world.m, src->world.m, sizeof(obj->world.m));
        obj->world.flag = true;
    }
    if (obj->world.flag && obj->parent) {
        WorldToLocal(obj->local, obj->world, obj->parent->world);
        obj->world.flag = false;
        obj->local.flag = true;
    }
}

// FUNCTION: CAMERABEHAVIOR 0x10003d50
int CCameraPositioner::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (!s_pCameraCtl) {
        s_pCameraCtl = utl::FindCtl(sCamera::camlist, 0x2E3DDBB1, false);
        if (!s_pCameraCtl) {
            Remove();
            DeleteMe();
            return 0;
        }
    }
    sObject *obj = (sObject *)target;
    if (!m_bSaved && obj) {
        m_Saved = obj->local;
        m_bSaved = true;
    }
    if (msg == 0xCE48E005)
        Apply(p1 != 0);
    return 0;
}

// Header (CameraPositioner.h) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x100038d0
// CCameraPositioner::GetClassID (folded with CRuntimeCameraPositioner::GetClassID)
// FUNCTION: CAMERABEHAVIOR 0x100038e0
// CCameraPositioner::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10003910
// `vector constructor iterator'
// FUNCTION: CAMERABEHAVIOR 0x100039c0
// CListProp::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x100039e0
// CRuntimeCameraPositioner::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x10003a50
// CInstanceProp::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10003de0
// CCameraPositioner::Clone
// FUNCTION: CAMERABEHAVIOR 0x10003e10
// CCameraPositioner::`scalar deleting destructor'
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
