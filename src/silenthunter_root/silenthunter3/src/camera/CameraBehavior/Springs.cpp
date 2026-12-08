// Springs.cpp - "Spring" and "RotSpring" (CameraBehavior.act, __FILE__ .\Springs.cpp; EngAlloc
// lines 29, 30 and 87 must stay).
#include <string.h>
#include <math.h>
#include "Springs.h"
#include "../../Utils/utlObject.h"
#include "../../Stability/Stability.h"
// Vector helpers (names are ours, as Spherical.cpp's SphSub)
inline void SprSub(float *o, float *a, float *b) { o[0] = a[0] - b[0]; o[1] = a[1] - b[1]; o[2] = a[2] - b[2]; }
inline void SprAdd(float *o, float *a, float *b) { o[0] = a[0] + b[0]; o[1] = a[1] + b[1]; o[2] = a[2] + b[2]; }
inline void SprMul(float *o, float *a, float s) { o[0] = a[0] * s; o[1] = a[1] * s; o[2] = a[2] * s; }
inline void SprMul2(float *o, float s, float *a) { o[0] = s * a[0]; o[1] = s * a[1]; o[2] = s * a[2]; }

// "Spring": a damped spring between m_vPos and m_vTarget (both set by the user of the
// controller; Spring itself is only used through RotSpring here).  One step (CSpring::Action):
//   a    = Elasticity * (target - pos) - Friction * vel
//   out  = pos + dt * (vel + dt * a)          (semi-implicit Euler)
//   vel  = (out - pos) / dt
// Steps longer than 0.03 s are split in halves recursively; dt == 0 stops the spring.
//
// (The "//" lines in this file are line-number padding for the EngAlloc calls on 29, 30, 87.)
//
//
//
// FUNCTION: CAMERABEHAVIOR 0x1000a870
CRuntimeSpring::CRuntimeSpring()
{
    ExportClass("Spring", "Spring controller.", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("Elasticity", "float", "The spring's elasticity factor (>= 0).", (void *)offsetof(CSpring, m_fElasticity), 4,
        new(__FILE__, __LINE__) CCopyProp("Friction", "float", "The spring's friction factor (>= 0).", (void *)offsetof(CSpring, m_fFriction), 4, 0)));
}
ENG_ASSERT_OFFSET(CSpring, m_fElasticity, 0x40);
ENG_ASSERT_OFFSET(CSpring, m_fFriction, 0x44);

// "RotSpring": keeps its object's Z (view) axis pointing at "Target_point", a point given in
// the coordinates of a target object.  The target object is set with message 0xCE48E007
// (p1 = object, 0 = none).  Each frame the spring pulls the current Z direction towards the
// direction of the point (both unit vectors, so Elasticity/Friction set how fast and how
// softly the view swings round); the result is applied as pitch (asin y) and yaw.
// Setting or clearing the target also sends 0xCE48E00E to the hierarchy of the camera's
// "_Dummy_Cam_..." root object: p1 = 1 (no target) restarts its manual rotation controllers,
// p1 = 0 stops them (see AxisRotation's message handler), so the player cannot turn the
// view while it is locked on a target.
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
// FUNCTION: CAMERABEHAVIOR 0x1000a920
CRuntimeRotSpring::CRuntimeRotSpring()
{
    ExportClass("RotSpring", "Keeps the owner's Z axe pointing to the target point.", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("Target_point", "struct {sfloat x; sfloat y; sfloat z;}", "The point the owner's Z axe points to. Its (x, y, z) coordinates are local into the target object's system.", (void *)offsetof(CRotSpring, m_vPoint), 12, 0));
}
ENG_ASSERT_OFFSET(CRotSpring, m_vPoint, 0x7c);
CRuntimeRotSpring g_RotSpringClass;

// FUNCTION: CAMERABEHAVIOR 0x1000a990
sRuntimeClass *CRotSpring::GetRuntimeClass() { return &g_RotSpringClass; }

// The topmost ancestor of obj reached through parents whose name starts with name.
// FUNCTION: CAMERABEHAVIOR 0x1000a9a0
sObject *FindNamedRoot(sObject *obj, char *name)
{
    for (; obj; obj = obj->parent) {
        if (!obj->parent || !obj->parent->name)
            break;
        if (strstr(obj->parent->name, name) != obj->parent->name)
            break;
    }
    return obj;
}

// FUNCTION: CAMERABEHAVIOR 0x1000a9f0
void SendToHierarchy(sObject *obj, int msg, unsigned int p1, unsigned int p2)
{
    if (obj) {
        sMessageSweep f(msg, p1, p2, true);
        utl::FullHSweep::Sweep(obj, &f, 0, 0x1D);
    }
}

// FUNCTION: CAMERABEHAVIOR 0x1000aa90
void CSpring::Action(float dt)
{
    if (dt == 0) {
        m_vVel[0] = m_vVel[1] = m_vVel[2] = 0;
        return;
    }
    if (dt > 0.03) {
        CSpring::Action(dt * 0.5f);
        CSpring::Action(dt * 0.5f);
        return;
    }
    float d[3], f[3];
    SprSub(d, m_vTarget, m_vPos);
    SprMul(d, d, m_fElasticity);
    SprMul2(f, m_fFriction, m_vVel);
    SprSub(m_vOut, d, f);
    SprMul2(m_vOut, dt, m_vOut);
    SprAdd(m_vOut, m_vOut, m_vVel);
    SprMul2(m_vOut, dt, m_vOut);
    SprMul2(m_vVel, 1.0f / dt, m_vOut);
    SprAdd(m_vOut, m_vOut, m_vPos);
}

// FUNCTION: CAMERABEHAVIOR 0x1000ac30
CRotSpring::CRotSpring(CRotSpring &other) : CSpring(other)
{
    m_pTarget = 0;
    m_vPoint[0] = other.m_vPoint[0];
    m_vPoint[1] = other.m_vPoint[1];
    m_vPoint[2] = other.m_vPoint[2];
}

// FUNCTION: CAMERABEHAVIOR 0x1000ac90
void CRotSpring::Action(float dt)
{
    if (dt == 0 || !m_pTarget)
        return;
    STAB_RET(!m_TargetRef.Get())     // GD-24: the target object was deleted while locked (no 0 was sent first): keep the last view, no read of the freed object
    sObject *obj = (sObject *)target;
    obj->world.GetColumn(m_vPos, 2);
    TransformPoint(m_vTarget, &m_pTarget->world, m_vPoint);
    SprSub(m_vTarget, m_vTarget, obj->world.t);
    Normalize(m_vTarget, m_vTarget);    // (GD-25, not a bug: Kernel Normalize 0x1000ac60 keeps a zero vector at (0,0,0), no NaN)
    CSpring::Action(dt);
    VectorInverseRotate(m_vOut, obj->parent->world.m, m_vOut);
    Normalize(m_vOut, m_vOut);
    obj->local.SetRotation((float)asin(m_vOut[1]), -(float)atan2(m_vOut[0], m_vOut[2]), 0, (AxisMode)3);
    obj->local.flag = true;
}

// FUNCTION: CAMERABEHAVIOR 0x1000ad70
int CRotSpring::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0xCE48E007) {
        m_pTarget = (sObject *)p1;
        STAB_DO(m_TargetRef.Assign(m_pTarget, 0, 0, 0))     // GD-24: follow the target's lifetime (0: unlinks)
        float *v = m_vVel;
        v[0] = v[1] = v[2] = 0;
        SendToHierarchy(FindNamedRoot((sObject *)target, "_Dummy_Cam_"), 0xCE48E00E, m_pTarget == 0, 0);
    }
    return 0;
}

// Header (Springs.h) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x1000aa50
// CSpring::GetClassID (folded with CRuntimeSpring::GetClassID)
// FUNCTION: CAMERABEHAVIOR 0x1000aa60
// CSpring::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x1000abf0
// CRotSpring::GetClassID (folded with CRuntimeRotSpring::GetClassID)
// FUNCTION: CAMERABEHAVIOR 0x1000ac00
// CRotSpring::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x1000adc0
// CSpring::Clone
// FUNCTION: CAMERABEHAVIOR 0x1000ae20
// CRuntimeSpring::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x1000ae80
// CRotSpring::Clone
// FUNCTION: CAMERABEHAVIOR 0x1000aeb0
// CRuntimeRotSpring::CreateInstance
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
