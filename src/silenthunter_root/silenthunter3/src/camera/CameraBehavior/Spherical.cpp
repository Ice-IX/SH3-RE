// Spherical.cpp - "SphericalMove" (CameraBehavior.act 0x1000a3e0-0x1000a870; the .cpp has no
// __FILE__ of its own: only Spherical.h is attested, the file name is FITTED).
#include "Spherical.h"
#include "../../Utils/utlObject.h"
#include "../../Stability/Stability.h"
void RotatePoint(float *out, Transform3D *tr, float *v);       // AxisRotation.cpp 0x100018c0

CRuntimeSphericalMove g_SphericalMoveClass;

// FUNCTION: CAMERABEHAVIOR 0x1000a450
sRuntimeClass *CSphericalMove::GetRuntimeClass() { return &g_SphericalMoveClass; }

// FUNCTION: CAMERABEHAVIOR 0x1000a460
CSphericalMove::CSphericalMove(sRuntimeInstance **list, sObject *owner) : CFreeMove(list, owner)
{
    m_fMinRadius = 1.0f;
    m_fMaxRadius = 2.0f;
    float *c = m_vCenter; c[0] = c[1] = c[2] = 0;  // FITTED (rsw pass): zeros through a float * local
}

// FUNCTION: CAMERABEHAVIOR 0x1000a4e0
CSphericalMove::CSphericalMove(CSphericalMove &other) : CFreeMove(other)
{
    m_fMinRadius = other.m_fMinRadius;
    m_fMaxRadius = other.m_fMaxRadius;
    m_vCenter[0] = other.m_vCenter[0];
    m_vCenter[1] = other.m_vCenter[1];
    m_vCenter[2] = other.m_vCenter[2];
}

// SphericalMove is a FreeMove for orbiting an object (e.g. the external view of a unit): the
// nearest ancestor with geometry gives a bounding sphere (centre, radius r); the camera stays
// between r and 2r from the centre.  Init places the camera at distance 2r on the local X
// axis (at height r unless the geometry's top is below the water line) looking at the centre.
// Action applies the FreeMove input as a rotation about the sphere centre and then clamps the
// distance to [r, 2r].  On activation (0xCE48E005) the placement is redone.
// FUNCTION: CAMERABEHAVIOR 0x1000a540
void CSphericalMove::Init()
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    sObject *o = obj;
top:
    while (!o->geometry) {
        o = o->parent;
        if (!o)
            return;
        goto top;
    }
    o->UpdateMatrix(1);
    utl::ComputeBoundingSphere(o, m_vCenter, m_fMinRadius);
    float r2 = m_fMinRadius + m_fMinRadius;
    float up[3] = { 0, 1.0f, 0 };
    m_fMaxRadius = r2;
    float v[3];
    SetVector(v, 0, FLD(float, o->geometry, 0x80), 0);
    TransformPoint(v, &o->world, v);
    SetVector(obj->local.t, r2, v[1] < 0 ? 0 : m_fMinRadius, 0);
    v[0] = obj->local.t[0] * -1.0f;
    v[1] = obj->local.t[1] * -1.0f;
    v[2] = obj->local.t[2] * -1.0f;
    GetMatrix(obj->local.m, v, up, (GetMatrixMode)5);
    obj->local.flag = true;
}

// FUNCTION: CAMERABEHAVIOR 0x1000a660
int CSphericalMove::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg != 0xCE48E005)
        return CFreeMove::Message(msg, p1, p2);
    Reset();
    Init();
    m_bInit = false;
    return 0;
}

// o = a - b (helper name FITTED: Action matches only with the subtractions written through it)
inline void SphSub(float *o, float *a, float *b) { o[0] = a[0] - b[0]; o[1] = a[1] - b[1]; o[2] = a[2] - b[2]; }
// FUNCTION: CAMERABEHAVIOR 0x1000a6a0
void CSphericalMove::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj || STAB_SEL(!obj->parent, (!obj->parent && obj->parent->geometry)))     // GD-10: the guard read NULL->geometry
        return;
    float c[3], a[3];
    c[0] = m_vCenter[0];
    c[1] = m_vCenter[1];
    c[2] = m_vCenter[2];
    VectorInverseTransform(a, obj->local, c);
    obj->local.t[0] = c[0];
    obj->local.t[1] = c[1];
    obj->local.t[2] = c[2];
    CFreeMove::Action(dt);
    RotatePoint(a, &obj->local, a);
    SphSub(obj->local.t, obj->local.t, a);
    if (obj->local.flag) {
        SphSub(a, obj->local.t, c);
        float l = Normalize(a, a);
        if (l < m_fMinRadius)
            l = m_fMinRadius;
        else if (l > m_fMaxRadius)
            l = m_fMaxRadius;
        a[0] *= l;
        a[1] *= l;
        a[2] *= l;
        obj->local.t[0] = a[0] + c[0];
        obj->local.t[1] = a[1] + c[1];
        obj->local.t[2] = a[2] + c[2];
    }
}

// Header (Spherical.h) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x1000a3e0
// CRuntimeSphericalMove::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x1000a410
// CSphericalMove::GetClassID (folded with CRuntimeSphericalMove::GetClassID)
// FUNCTION: CAMERABEHAVIOR 0x1000a420
// CSphericalMove::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x1000a4b0
// CSphericalMove::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x1000a800
// CSphericalMove::Clone
// FUNCTION: CAMERABEHAVIOR 0x1000a830
// CRuntimeSphericalMove::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x1000bad0
// dynamic initializer (cbr pass, gap2_unannot)
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
