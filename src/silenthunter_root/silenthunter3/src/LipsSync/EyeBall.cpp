// EyeBall.cpp - LipsSync.act, first object (0x10001000-0x100018be; name not attested):
// FindMorphCtl and the EyeBall controller (EyeBall.h).
#define KERNEL_DEFER_OPERATORS      // operator delete (kept by link for the CRT) after FindMorphCtl
#include <string.h>
#include <math.h>
#include "../Kernel/Kernel.h"

// A named data block of the scene (class 2000): name\0, 4 bytes, the ID of the morph controller
// (8 bytes), then the name of the target set.
struct MorphSetData : public sRefTarget
{
    char *m_pData;              // +0x28
    int   m_nSize;              // +0x2C
};

// Scans every scene data block of class 2000 called `name` for the one whose target-set name
// equals the "<set>" part of obj's name (e.g. an object "Head<A>" uses set "A") and returns the
// controller its ID names (0: none).
// FUNCTION: LIPSSYNC 0x10001000
sRuntimeInstance *FindMorphCtl(char *name, sObject *obj)
{
    for (sRuntimeInstance *i = sRuntimeInstance::globallist; i; i = (sRuntimeInstance *)i->next) {
        if (!i->IsKindOf(2000))
            continue;
        MorphSetData *d = (MorphSetData *)i;
        if (strcmp(d->name, name))
            continue;
        char *p = d->m_pData + strlen(d->name) + 5;
        unsigned int id[2];
        memcpy(id, p, 8);
        p += 8;
        unsigned int len = strlen(p) + 1;   // a named length: p keeps ebx, lt is spilled (item 20)
        if (p + len > d->m_pData + d->m_nSize)
            continue;
        char *lt = strchr(obj->name, '<');
        if (!lt)
            continue;
        int n = strchr(obj->name, '>') - lt;
        if (n <= 1)
            continue;
        char set[100];
        memcpy(set, lt + 1, n - 1);
        set[n - 1] = 0;
        if (!strcmp(p, set))
            return d->controllers->FindBypID(id, 0);
    }
    return 0;
}

#include "../Kernel/EngOperators.h"
#include "EyeBall.h"

// FUNCTION: LIPSSYNC 0x100010f1
EyeBall::~EyeBall()
{
}

static EyeBallClass g_EyeBallClass;

// FUNCTION: LIPSSYNC 0x10001126
sRuntimeClass *EyeBall::GetRuntimeClass()
{
    return &g_EyeBallClass;
}

// FUNCTION: LIPSSYNC 0x1000112c
int EyeBall::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg != EYEBALL_INTERFACE)
        return 0;
    return (int)(IEyeball *)this;
}

// IEyeball::SetTarget: look at target (0: straight ahead); mode bit 0 = follow the mouse when the
// target is a camera.  The eye turns to it over TargetToTarget seconds.
// FUNCTION: LIPSSYNC 0x10001148
void EyeBall::SetTarget(sObject *target, int mode)
{
    m_pTarget = target;
    if (target)
        m_bMouse = mode & 1;
    m_fTimer = m_fTargetToTarget;
}

// asin clamped to [-1, 1]
// FUNCTION: LIPSSYNC 0x10001165
inline float ASin(float x)
{
    if (x >= 1.0f)
        return 1.5707963f;
    if (x <= -1.0f)
        return -1.5707963f;
    return (float)asin((double)x);
}

// out = t * v
// FUNCTION: LIPSSYNC 0x100011a6
inline void TransformPoint(float *out, Transform3D &t, float *v)
{
    float x = t.m[0][2] * v[2] + t.m[0][1] * v[1] + t.m[0][0] * v[0] + t.t[0];
    float y = t.m[1][2] * v[2] + t.m[1][0] * v[0] + t.m[1][1] * v[1] + t.t[1];
    out[2] = t.m[2][2] * v[2] + t.m[2][0] * v[0] + t.m[2][1] * v[1] + t.t[2];
    out[0] = x;
    out[1] = y;
}

// FUNCTION: LIPSSYNC 0x10001206
inline void SetWorld(Transform3D &world, Transform3D &local, Transform3D &parent)
{
    TransformPoint(world.t, parent, local.t);
    MatrixProduct(world.m, local.m, parent.m);
}

// FUNCTION: LIPSSYNC 0x10001233
inline void VectorSub(float (&r)[3], float (&a)[3], float (&b)[3])
{
    r[0] = a[0] - b[0];
    r[1] = a[1] - b[1];
    r[2] = a[2] - b[2];
}

// FUNCTION: LIPSSYNC 0x10001258
inline void VectorLerp(float (&r)[3], float (&a)[3], float (&b)[3], float t)
{
    r[0] = (b[0] - a[0]) * t + a[0];
    r[1] = (b[1] - a[1]) * t + a[1];
    r[2] = (b[2] - a[2]) * t + a[2];
}

// FUNCTION: LIPSSYNC 0x1000128f
EyeBallClass::EyeBallClass()
{
    ExportClass("EyeBall", "EyeBall Action Controller.", (RuntimeCategory)1000,
        new CCopyProp("UpLimit", "float", "Up limit eyeball angle.", &((EyeBall *)0)->m_fUpLimit, 4,
        new CCopyProp("DownLimit", "float", "Down limit eyeball angle.", &((EyeBall *)0)->m_fDownLimit, 4,
        new CCopyProp("RightLeftLimit", "float", "Right/left limit eyeball angle.", &((EyeBall *)0)->m_fRightLeftLimit, 4,
        new CCopyProp("TargetToTarget", "float", "Time to move the eyeball to next target.", &((EyeBall *)0)->m_fTargetToTarget, 4, 0)))));
}

inline void VectorSet(float (&v)[3], float x, float y, float z)
{
    v[0] = x;
    v[1] = y;
    v[2] = z;
}

// FUNCTION: LIPSSYNC 0x100013fe
EyeBall::EyeBall(EyeBall &other) : sController(other)
{
    m_bInit = false;
    m_bMouse = 0;
    m_fUpLimit = other.m_fUpLimit;
    m_fDownLimit = other.m_fDownLimit;
    m_fRightLeftLimit = other.m_fRightLeftLimit;
    m_fTargetToTarget = other.m_fTargetToTarget;
    m_fTimer = 0;
    m_pTarget = 0;
    VectorSet(m_vDir, 0, 0, 1.0f);
}

// defaults of a new controller: limits in degrees (up 7, down 18, right/left 20), instant moves
// FUNCTION: LIPSSYNC 0x10001486
void EyeBall::Init()
{
    m_fTargetToTarget = 0;
    m_bInit = false;
    m_fUpLimit = 7.0f;
    m_fTimer = 0;
    m_fDownLimit = 18.0f;
    m_fRightLeftLimit = 20.0f;
    m_bMouse = 0;
    m_pTarget = 0;
    VectorSet(m_vDir, 0, 0, 1.0f);
}

inline void VectorCopy(float (&d)[3], float (&s)[3])
{
    d[0] = s[0];
    d[1] = s[1];
    d[2] = s[2];
}

// approximate square root by halving the float's exponent bits (a few percent error)
inline float FastSqrt(float f)
{
    *(unsigned int *)&f = (*(unsigned int *)&f >> 1) + 0x1FBC4B00;
    return f;
}

// Per frame: the target position (or, for a camera in mouse mode, the point under the mouse at
// 0.4 x the camera distance) in the eye's rest frame; while a move is in progress the direction
// is blended from the previous one (m_vDir) by the elapsed share of TargetToTarget.  The result
// becomes yaw/pitch in degrees, clamped to the limits, and is applied on top of the rest
// transform (the eye's local transform when it first ran).
// FUNCTION: LIPSSYNC 0x100014cf
void EyeBall::Action(float dt)
{
    sObject *obj = (sObject *)target;
    sObject *parent = obj->parent;
    if (!parent)
        return;
    if (!m_bInit) {
        m_Rest = obj->local;
        SetTarget(sCamera::camlist, 0);
        m_bInit = true;
    }
    float dir[3];
    dir[0] = 0;
    dir[1] = 0;
    dir[2] = 1.0f;
    if (m_pTarget) {
        float pos[3];
        pos[0] = m_pTarget->world.t[0];
        pos[1] = m_pTarget->world.t[1];
        pos[2] = m_pTarget->world.t[2];
        sInput *in = sInput::Input;
        if (m_bMouse && m_pTarget->IsKindOf(12)) {
            float d[3];
            VectorSub(d, m_pTarget->world.t, obj->world.t);
            float dist = FastSqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            float vp[3];
            vp[0] = (float)in->mouseX;
            vp[1] = (float)in->mouseY;
            vp[2] = dist * 0.4f;
            ((sCamera *)m_pTarget)->ViewportTo3D(pos, vp);
            TransformPoint(pos, m_pTarget->world, pos);
        }
        Transform3D world;
        SetWorld(world, m_Rest, parent->world);
        VectorInverseTransform(dir, world, pos);
    }
    if (m_fTimer <= 0) {
        VectorCopy(m_vDir, dir);
        FastNormalize(m_vDir, m_vDir);
    }
    FastNormalize(dir, dir);
    float k = m_fTargetToTarget != 0 ? (m_fTargetToTarget - m_fTimer) / m_fTargetToTarget : 1.0f;
    m_fTimer -= dt;
    if (m_fTimer < 0)
        m_fTimer = 0;
    float v[3];
    VectorLerp(v, m_vDir, dir, k);
    float h = FastSqrt(v[0] * v[0] + v[2] * v[2]);
    float l = FastSqrt(v[1] * v[1] + v[0] * v[0] + v[2] * v[2]);
    if (h == 0 || l == 0)
        return;
    float yaw = -ASin(v[0] / h);
    float pitch = ASin(v[1] / l) * 57.295784f;
    yaw *= 57.295784f;
    if (pitch > m_fUpLimit)
        pitch = m_fUpLimit;
    else if (pitch < -m_fDownLimit)
        pitch = -m_fDownLimit;
    if (-yaw > m_fRightLeftLimit)
        yaw = -m_fRightLeftLimit;
    else if (yaw > m_fRightLeftLimit)
        yaw = m_fRightLeftLimit;
    Transform3D rot(true);
    rot.SetRotation(pitch * 0.017453292f, yaw * 0.017453292f, 0, (AxisMode)4);
    obj->local = m_Rest;
    MatrixProduct(obj->local.m, rot.m, obj->local.m);
    obj->local.flag = true;
}

// FUNCTION: LIPSSYNC 0x10001833
sRuntimeInstance *EyeBall::Clone()
{
    return new EyeBall(*this);
}

// FUNCTION: LIPSSYNC 0x1000185a
EyeBall::EyeBall(sRuntimeInstance **list, sObject *owner) : sController(list)
{
    Init();
}

// FUNCTION: LIPSSYNC 0x10001893
sRuntimeInstance *EyeBallClass::CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int id1)
{
    return new EyeBall(list, (sObject *)id0);
}

// In-class and compiler-generated members (EyeBall.h):
// FUNCTION: LIPSSYNC 0x10001104
//   EyeBall::IsKindOf
// FUNCTION: LIPSSYNC 0x100013bd
//   EyeBallClass::GetClassID (EyeBall::GetClassID folded into it)
// FUNCTION: LIPSSYNC 0x100013c3
//   CCopyProp::`scalar deleting destructor'
// FUNCTION: LIPSSYNC 0x100013e1
//   EyeBall::`scalar deleting destructor'
