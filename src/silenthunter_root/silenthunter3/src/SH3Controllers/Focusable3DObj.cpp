// Focusable3DObj.cpp - "Focusable3DObj" (SH3Controllers.act). HitTest (slot 16): the click on the
// object's bounding box face (our names).
#include <ctype.h>
#include "Focusable3DObj.h"
#include "../Stability/Stability.h"
// FUNCTION: SH3CONTROLLERS 0x10007fe0
Focusable3DObjClass::Focusable3DObjClass()
{
    ExportClass("Focusable3DObj", "Focusable3DObj User Data.", (RuntimeCategory)1001,
// A clickable item of the 3D interior (a valve wheel, a telegraph, a chart...).  Properties:
//   Tooltip         tooltip number (index into the game's tooltip texts)
//   Command         game command run when the item is clicked (up to 31 characters)
//   Param           the command's parameter
//   Hide            do not draw the object (an invisible click zone)
//   AllowSelection  the item may be selected/highlighted
//   Link            object the command is sent to
//   CamerasList     the item is interactive only while one of these cameras is active
// The game's interior code does the picking: HitTest projects the mouse position onto the
// largest face of the object's bounding box (the face towards the camera) and returns the hit
// position on that face (0..1, in pt) and the distance (10 x ray parameter), drawing the face
// outline when asked (debug).  MSG_FIND_COMMAND finds other items with the same command (names
// compared ignoring case, blanks and underscores alike).
        new(__FILE__, __LINE__) CCopyProp("Tooltip", "int", "Focusable object tooltip", (void *)offsetof(Focusable3DObj, m_nTooltip), 4,
        new(__FILE__, __LINE__) CCopyProp("Command", "string", "Command executed on object click (max 31 chars)", (void *)offsetof(Focusable3DObj, m_Command), 0x20,
        new(__FILE__, __LINE__) CCopyProp("Param", "int", "command param", (void *)offsetof(Focusable3DObj, m_nParam), 4,
        new(__FILE__, __LINE__) CCopyProp("Hide", "bool", "Hide object", (void *)offsetof(Focusable3DObj, m_bHide), 1,
        new(__FILE__, __LINE__) CCopyProp("AllowSelection", "bool", "Allow object selection", (void *)offsetof(Focusable3DObj, m_bAllowSelection), 1,
        new(__FILE__, __LINE__) EffInstanceProp("Link", "object", "Command will be send to this object", (void *)offsetof(Focusable3DObj, m_pLink), (sRuntimeInstance **)&sObject::globallist, 0, 0,
        new(__FILE__, __LINE__) CListProp("CamerasList", "List of cameras (right click to add)!", (void *)offsetof(Focusable3DObj, m_pCameras), (void *)offsetof(Focusable3DObj, m_nCameras), 4,
        new(__FILE__, __LINE__) CCopyProp("Camera", "enum{Cam_None=-1, Cam_CommandRoomFree, Cam_Free, Cam_Periscope, Cam_InteriorFore, Cam_InteriorAft, Cam_ConningDeck, Cam_Binocular, Cam_DeckGun, Cam_RadioSonarRoom, Cam_FlakGun, Cam_A01Gun, Cam_A02Gun, Cam_NavigatorView, Cam_WeaponsOffView, Cam_ObjectView, Cam_ConningTower, Cam_ConningPeriscope, Cam_DeckGunZoom, Cam_UZO, Cam_RadioRoomFree, Cam_ConningTowerFree, Cam_HelmsmanView, Cam_HydrophoneView, Cam_RadioView, Cam_CaptainsBed, Cam_WatchView, Cam_Museum, Cam_ObsPeriscope}", "This item becomes interactive only when this camera is active", (void *)0, 4, 0), 0))))))));
}
ENG_ASSERT_OFFSET(Focusable3DObj, m_pLink, 0x6c);
ENG_ASSERT_OFFSET(Focusable3DObj, m_pCameras, 0x74);
ENG_ASSERT_OFFSET(Focusable3DObj, m_nCameras, 0x70);
ENG_ASSERT_OFFSET(Focusable3DObj, m_nTooltip, 0x40);
ENG_ASSERT_OFFSET(Focusable3DObj, m_Command, 0x44);
ENG_ASSERT_OFFSET(Focusable3DObj, m_nParam, 0x64);
ENG_ASSERT_OFFSET(Focusable3DObj, m_bHide, 0x69);
ENG_ASSERT_OFFSET(Focusable3DObj, m_bAllowSelection, 0x68);
Focusable3DObjClass g_Focusable3DObjClass;

// FUNCTION: SH3CONTROLLERS 0x10008290
Focusable3DObj::Focusable3DObj(Focusable3DObj &other) : sRenderController(other)
{
    m_nTooltip = other.m_nTooltip;
    strcpy(m_Command, other.m_Command);
    m_nParam = other.m_nParam;
    m_bAllowSelection = other.m_bAllowSelection;
    m_bHide = other.m_bHide;
    m_pLink = other.m_pLink;
    m_nCameras = other.m_nCameras;
    m_pCameras = 0;
    if (m_nCameras) {
        m_pCameras = (int *)EngAlloc(m_nCameras * 4, __FILE__, __LINE__);
        if (m_pCameras)
            memcpy(m_pCameras, other.m_pCameras, m_nCameras * 4);
    }
}

// FUNCTION: SH3CONTROLLERS 0x10008330
sRuntimeClass *Focusable3DObj::GetRuntimeClass() { return &g_Focusable3DObjClass; }

// command names compare case-insensitively, blank and underscore alike (cdecl; name not attested)
// FUNCTION: SH3CONTROLLERS 0x10008340
bool CmdMatch(char *a, char *b)
{
    while (*a) {
        if (!*b)
            break;
        if (tolower(*a) != tolower(*b)) {
            int sa = *a == ' ' || *a == '_';
            int sb = *b == ' ' || *b == '_';
            if (STAB_SEL(!(sa && sb), sa != sb))   // COL-82: two different letters do not match (only blank vs underscore)
                return false;
        }
        a++;
        b++;
    }
    return !*a && !*b;
}

// FUNCTION: SH3CONTROLLERS 0x100083d0
intptr_t Focusable3DObj::Message(int msg, uintptr_t a, uintptr_t b)
{
    if (msg != MSG_FIND_COMMAND)
        return 0;
    sRuntimeInstance *obj = (sRuntimeInstance *)a;
    if (obj) {
        Focusable3DObj *f = (Focusable3DObj *)obj->FindSubObjectByID(0, FOCUSABLE3DOBJ_CLASSID, 0);
        if (f && CmdMatch(f->m_Command, m_Command))
            return (intptr_t)obj;
    }
    return 0;
}

// FUNCTION: SH3CONTROLLERS 0x10008430
bool Focusable3DObj::BeforeRender(sCamera *cam, Transform3D *tr, bool b) { return !m_bHide; }

// out = the transform b expressed in the frame of a (cdecl; name not attested)
// FUNCTION: SH3CONTROLLERS 0x10008440
void RelTransform(Transform3D *out, Transform3D *a, Transform3D *b)
{
    VectorInverseTransform(out->t, *b, a->t);
    MatrixProductWithTranspose(out->m, a->m, b->m);
}

// out = the intersection of the line p + t * dir with the plane pl (n, d); returns t (cdecl; name
// not attested)
// FUNCTION: SH3CONTROLLERS 0x10008520
float RayPlane(float *p, float *dir, float *pl, float *out)
{
    float d = p[0] * pl[0] + p[1] * pl[1] + p[2] * pl[2] + pl[3];
    float dn = dir[0] * pl[0] + dir[1] * pl[1] + dir[2] * pl[2];
    if (dn != 0) {
        float t = -(d / dn);
        out[0] = t * dir[0] + p[0];
        out[1] = t * dir[1] + p[1];
        out[2] = t * dir[2] + p[2];
        return t;
    }
    float r;
    if (d == 0)
        r = 0;
    else
        r = 3.4028235e+38f;
    out[0] = p[0]; out[1] = p[1]; out[2] = p[2];
    return r;
}

void RotatePoint(float *out, Transform3D *tr, float *v);    // BumpMap.cpp

// FUNCTION: SH3CONTROLLERS 0x100085e0
x87float Focusable3DObj::HitTest(sCamera *cam, float *pt, bool draw)
{
    sObject *obj = (sObject *)target;
    float *box = obj && obj->geometry ? obj->geometry->bboxMin : 0;
    if (!cam || !pt || !box)
        return 0.0f;
    float size[3];
    size[0] = box[3] - box[0];
    size[1] = box[4] - box[1];
    size[2] = box[5] - box[2];
    if (size[0] == 0.0f || size[1] == 0.0f || size[2] == 0.0f)
        return 0.0f;
    int i0 = 0, i1 = 1, i2 = 2;
    if (size[2] > size[0]) {
        i0 = 2;
        i2 = 0;
    } else if (size[2] > size[1]) {
        i1 = 2;
        i2 = 1;
    }
    Transform3D *w = &obj->world;
    float lp[3];
    VectorInverseTransform(lp, *w, cam->world.t);
    float d[3];
    d[0] = (pt[0] + pt[0] - cam->viewportRight - cam->viewportLeft) * cam->scaleX / (cam->viewportRight - cam->viewportLeft);
    d[1] = (pt[1] + pt[1] - cam->viewportBottom - cam->viewportTop) * cam->aspect / (cam->viewportBottom - cam->viewportTop);
    d[2] = 1.0f;
    RotatePoint(d, &cam->world, d);
    VectorInverseRotate(d, w->m, d);
    float c = (box[i2 + 3] + box[i2]) * 0.5f;
    int pat[4];
    pat[0] = 0;
    pat[1] = 0;
    pat[2] = 1;
    pat[3] = 1;
    int k = (c < lp[i2] ? 0 : 2) + i0;
    float q[4][3];
    q[0][i0] = box[i0 + pat[k & 3] * 3];
    q[0][i1] = box[i1 + 3];
    q[0][i2] = c;
    q[1][i0] = box[i0 + pat[(k + 1) & 3] * 3];
    q[1][i1] = box[i1];
    q[1][i2] = c;
    q[2][i0] = box[i0 + pat[(k + 2) & 3] * 3];
    q[2][i1] = box[i1];
    q[2][i2] = c;
    q[3][i0] = box[i0 + pat[(k + 3) & 3] * 3];
    q[3][i1] = box[i1 + 3];
    q[3][i2] = c;
    Quat plane;
    ComputeFaceNormal(plane, q[2], q[1], q[0], true);
    float hit[3];
    float t = RayPlane(lp, d, (float *)&plane, hit);
    if (t < 0.0f)
        return 0.0f;
    pt[0] = (hit[i0] - q[2][i0]) / (q[0][i0] - q[2][i0]);
    pt[1] = (hit[i1] - q[2][i1]) / (q[0][i1] - q[2][i1]);
    if (draw) {
        cam->BeginLines(true);
        Transform3D rel(false);
        RelTransform(&rel, w, &cam->world);
        int i;
        for (i = 0; i < 4; i++)
            TransformPoint(q[i], &rel, q[i]);
        cam->MoveTo3D(q[3], 0xFF00FF);
        for (i = 0; i < 4; i++)
            cam->LineTo3D(q[i], 0xFF7700FF);
        float m[3];
        m[0] = q[0][0] + q[2][0];
        m[1] = q[0][1] + q[2][1];
        m[2] = q[0][2] + q[2][2];
        m[0] *= 0.5f;
        m[1] *= 0.5f;
        m[2] *= 0.5f;
        TransformPoint(hit, &rel, hit);
        cam->MoveTo3D(m, 0x777700FF);
        cam->LineTo3D(hit, 0xFFFF);
        cam->EndLines();
    }
    return (x87float)t * 10.0f;     // unrounded on x86 (x87float)
}

// Header (Focusable3DObj.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10008250
// Focusable3DObj::GetClassID (folded with Focusable3DObjClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10008260
// Focusable3DObj::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10008470
// CListProp::`scalar deleting destructor' (local vtable copy)
// FUNCTION: SH3CONTROLLERS 0x10008490
// Focusable3DObj::Clone
// FUNCTION: SH3CONTROLLERS 0x100084c0
// Focusable3DObjClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10008a60
// Focusable3DObj::`scalar deleting destructor'
