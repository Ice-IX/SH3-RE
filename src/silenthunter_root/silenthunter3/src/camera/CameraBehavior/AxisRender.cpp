// AxisRender.cpp - "AxisRender": draws the axes of its object (CameraBehavior.act, __FILE__
// .\AxisRender.cpp; EngAlloc lines 25 and 64 must stay).
#include "AxisRender.h"

struct AxisLabel { unsigned int color; char name[4]; };
AxisLabel g_AxisLabels[3] = { { 0xFF0000FF, "X" }, { 0x00FF00FF, "Y" }, { 0x0000FFFF, "Z" } };

// A debugging aid for camera/object setups: the controller draws three lines from its
// object's origin along the local X, Y and Z axes (red, green, blue) and writes the axis
// letter next to each line's end on screen.  Its one property, "Length", is the length of
// the lines (documented as [0.1m]; default 0.1).
//
// The "//" lines in this file are line-number padding: the EngAlloc calls on lines 25 and 64
// must keep their original __LINE__ values.
//
//
//
//
//
//
// FUNCTION: CAMERABEHAVIOR 0x10001000
AxisRenderClass::AxisRenderClass()
{
    ExportClass("AxisRender", "AxisRender Render Controller.", (RuntimeCategory)1001,
        new(__FILE__, __LINE__) CCopyProp("Length", "float", "The length of axis [0.1m]", (void *)offsetof(AxisRender, m_fLength), 4, 0));
}
ENG_ASSERT_OFFSET(AxisRender, m_fLength, 0x40);
AxisRenderClass g_AxisRenderClass;

// FUNCTION: CAMERABEHAVIOR 0x10001070
unsigned int AxisRender::GetClassID() { return AXISRENDER_CLASSID; }
// FUNCTION: CAMERABEHAVIOR 0x10001080
bool AxisRender::IsKindOf(unsigned int id) { return id == AXISRENDER_CLASSID || sRenderController::IsKindOf(id); }
// FUNCTION: CAMERABEHAVIOR 0x100010b0
sRuntimeClass *AxisRender::GetRuntimeClass() { return &g_AxisRenderClass; }

// FUNCTION: CAMERABEHAVIOR 0x100010c0
void TransformPoint(float *out, Transform3D *tr, float *v)
{
    float x = tr->m[0][0] * v[0] + tr->m[0][1] * v[1] + tr->m[0][2] * v[2] + tr->t[0];
    float y = tr->m[1][0] * v[0] + tr->m[1][1] * v[1] + tr->m[1][2] * v[2] + tr->t[1];
    float z = tr->m[2][0] * v[0] + tr->m[2][1] * v[1] + tr->m[2][2] * v[2] + tr->t[2];
    out[2] = z; out[0] = x; out[1] = y;
}

inline void AxTransform(float *out, Transform3D *tr, float *v) { float x = tr->m[0][0] * v[0] + tr->m[0][1] * v[1] + tr->m[0][2] * v[2] + tr->t[0]; float y = tr->m[1][0] * v[0] + tr->m[1][1] * v[1] + tr->m[1][2] * v[2] + tr->t[1]; float z = tr->m[2][0] * v[0] + (tr->m[2][1] * v[1] + tr->m[2][2] * v[2]) + tr->t[2]; out[2] = z; out[0] = x; out[1] = y; }   // FITTED (rsw pass): Render's inlined transform sums z's last two terms first
// Action runs once: an object without geometry gets an AxisRenderGeom, a geometry that is
// only a bounding volume (radius 2 x Length, box +-Length), so that the renderer visits the
// object and calls Render.
//
// Render (b: the object is being drawn): the lines are drawn in the object's model space;
// then each axis end is transformed to world space, projected to the viewport and labelled
// 3 pixels further out from the origin.
//
//
//
//
// FUNCTION: CAMERABEHAVIOR 0x10001200
void AxisRender::Action(float)
{
    sObject *obj = (sObject *)target;
    if (!obj || m_bInit)
        return;
    if (!obj->geometry) {
        if (obj->geometry = new(__FILE__, __LINE__) AxisRenderGeom) {
            obj->geometry->radius = m_fLength * 2.0f;
            SetVector(obj->geometry->bboxMin, -m_fLength, -m_fLength, -m_fLength);
            SetVector(obj->geometry->bboxMax, m_fLength, m_fLength, m_fLength);
        }
    }
    m_bInit = true;
}

// FUNCTION: CAMERABEHAVIOR 0x100012d0
bool AxisRender::Render(sCamera *cam, Transform3D *tr, bool b)
{
    if (!cam || !b)
        return false;
    sCamera::LoadModelViewMatrix(tr);
    cam->BeginLines(false);
    int i;
    float v[3];                     // FITTED (rsw pass): one v for both loops, scr[3]
    for (i = 0; i < 3; i++) {
        for (int j = 2; j >= 0; j--) v[j] = 0;   // FITTED (sw2 pass): descending zero loops, the original stores v[2], v[1], v[0]
        cam->MoveTo3D(v, g_AxisLabels[i].color);
        v[i] = m_fLength;
        cam->LineTo3D(v, g_AxisLabels[i].color);
    }
    cam->EndLines();
    sCamera::LoadModelViewMatrix(0);
    for (i = 0; i < 3; i++) {
        float scr[3];
        for (int j = 2; j >= 0; j--) v[j] = 0;
        v[i] = m_fLength;
        AxTransform(v, tr, v);
        if (cam->ProjectToViewport(scr, v)) {
            scr[0] += (v[0] - tr->t[0] < 0 ? -1 : 1) * 3;
            scr[1] += (v[1] - tr->t[1] < 0 ? -1 : 1) * 3;
            cam->WriteText((int)scr[0], (int)scr[1], -1, g_AxisLabels[i].name, g_AxisLabels[i].color, -1);
        }
    }
    return true;
}

// Compiler-generated and header functions:
// FUNCTION: CAMERABEHAVIOR 0x10001120
// CCopyProp::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10001140
// AxisRender::Clone
// FUNCTION: CAMERABEHAVIOR 0x10001180
// AxisRenderClass::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x100011d0
// AxisRender::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x100012b0
// AxisRenderGeom::`scalar deleting destructor'
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
