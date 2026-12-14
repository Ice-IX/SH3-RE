// RuntimeCtl.cpp - a translation unit of Utils.dll whose code /OPT:REF discarded entirely
// (docs/utils.md, "The discarded early object").  Nothing of it is in the image: its name and
// contents are a reconstruction from link-level evidence only (import order, Rich header
// import count, string literals, between DatStream.obj and GameplaySettings.obj).  None of
// the code below is used.
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../Kernel/Kernel.h"
#include <string>
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

// The original object's first literals: the image has "", "MiscSettings", "AlwaysAutotargeting"
// and the AlwaysAutotargeting comment in front of GameplaySettings.obj's strings (0x1000925c).
// What used them is unknown (a dead copy of GameplaySettings' misc-settings code?).
void LookAtMiscKeys(char const **keys)
{
    keys[2] = "for warships, merchants, uboats, air and, respectively, land targets";
    keys[1] = "AlwaysAutotargeting";
    keys[0] = "MiscSettings";
    keys[3] = "";
}

// A minimal runtime-controller base (class ID, IsKindOf); unlike TRuntime.h's TRuntime it
// does not override Clone and GetRuntimeClass.
template <class T, unsigned int CLASSID, class BASE>
class TRuntimeCtl : public BASE
{
public:
    TRuntimeCtl(sRuntimeInstance **list) : BASE(list) {}
    TRuntimeCtl(TRuntimeCtl &other) : BASE(other) {}

    virtual unsigned int GetClassID() { return CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == CLASSID || BASE::IsKindOf(id); }
};

// A look-at controller: turns the object it is assigned to towards a named sub-object.
class CLookAtCtl : public TRuntimeCtl<CLookAtCtl, 0x4c4f4f4b, sController>
{
public:
    std::string  m_target; SH3_STL_PAD
    sAutoPointer m_object;
    float        m_speed;
    float        m_dir[3];
    float        m_angles[3];
    Quat         m_rot;

    CLookAtCtl(sRuntimeInstance **list) : TRuntimeCtl<CLookAtCtl, 0x4c4f4f4b, sController>(list)
    {
        m_speed = 1.0f;
        m_dir[0] = m_dir[1] = 0.0f;
        m_dir[2] = 1.0f;
    }
    CLookAtCtl(CLookAtCtl &other) : TRuntimeCtl<CLookAtCtl, 0x4c4f4f4b, sController>(other), m_target(other.m_target),
        m_object(other.m_object)
    {
        m_speed = other.m_speed;
    }
    virtual sRuntimeInstance *Clone() { return new CLookAtCtl(*this); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual void Reset();
    virtual void Assign(void *target, bool *a, bool *b);
    virtual void Action(float dt);

    void SetParams(char const *target, char const *speed);
    void Smooth(float t, Quat &out);
    float GetTurnRate(float dt);
    int MakeKey(int index);
    void AlignDir();
    void Pause();
};

void CLookAtCtl::Action(float dt)
{
    sObject *obj = (sObject *)target;
    sRefTarget *dst = m_object.Get();
    if (!obj || !dst)
        return;
    float d[3], n[3], m[3][3];
    Transform3D inv;
    d[0] = ((sObject *)dst)->world.t[0] - obj->world.t[0];
    d[1] = ((sObject *)dst)->world.t[1] - obj->world.t[1];
    d[2] = ((sObject *)dst)->world.t[2] - obj->world.t[2];
    FastNormalize(d, n);
    VectorialProduct(m_dir, n, d);
    GetNormalVector(d, n);
    VectorInverseRotate(n, obj->world.m, d);
    obj->world.Inverse(inv);
    MatrixProductWithTranspose(obj->local.m, inv.m, m);
    MatrixProduct(m, obj->world.m, obj->local.m);
    MatrixTranspose(m);
    MatrixToQuat(m, m_rot);
    QuatToMatrix(m_rot, m);
    obj->local.Init(true, false);
    obj->local.SetRotation(m_angles[0], m_angles[1] + m_speed * dt, m_angles[2], AxisMode_0);
    obj->local.Rotate(1, m_speed * dt, 0);
    obj->UpdateMatrix(0);
    sController::Action(dt);
}

void CLookAtCtl::Pause()
{
}

float CLookAtCtl::GetTurnRate(float dt)
{
    return dt * 10.500f + 4.500f;
}

sRuntimeInstance *NewLookAtCtl(sRuntimeInstance **list)
{
    return new CLookAtCtl(list);
}

int CLookAtCtl::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0x4c4f4f4b && p1 && !_stricmp((char *)p1, m_target.c_str()))
        return 1;
    return sController::Message(msg, p1, p2);
}

void CLookAtCtl::Reset()
{
    m_speed = (float)(Random32() & 0xff) / 256.0f;
    m_dir[0] = m_dir[1] = 0.0f;
    m_dir[2] = 1.0f;
    sController::Reset();
}

void CLookAtCtl::AlignDir()
{
    m_dir[0] = m_angles[0];
    m_dir[1] = m_angles[1];
    m_dir[2] = m_angles[2];
}

void CLookAtCtl::Assign(void *t, bool *a, bool *b)
{
    sController::Assign(t, a, b);
    sObject *obj = (sObject *)t;
    if (!obj)
        return;
    sRefTarget *dst = obj->FindByName((char *)m_target.c_str());
    if (!dst)
        dst = (sRefTarget *)obj->FindSubObjectByID(0, 0x4c4f4f4b, 0);
    m_object.Assign(dst, 0, 0, 0);
    obj->local.ToRadAngles(m_angles, AxisMode_0);
}

void CLookAtCtl::Smooth(float t, Quat &out)
{
    Quat va, vb, c;
    float p[3], l[3], r[3];
    Transform3D refl;
    QuatToVersorAngle(m_rot, va);
    GetBezierCoefs(c, t, 0.0f, 1.0f, 1.0f);
    va.w *= c.x;
    VersorAngleToQuat(va, vb);
    QuatProduct(vb, m_rot, out);
    GetMatrix(refl.m, m_dir, m_angles, GetMatrixMode_0);
    GetLineFrom2Points(m_dir, m_angles, l);
    PointProjectionOnLine(m_dir, l, p, false);
    GetReflexionTransform(out, refl);
    Reflect(p, l, r);
    RandomSeed((unsigned int)r[0]);
}

void CLookAtCtl::SetParams(char const *target, char const *speed)
{
    if (target && m_target.compare(target))
        m_target.assign(target);
    if (speed)
        m_speed = (float)floor(atof(speed) * 100.0) / 100.0f;
}

int CLookAtCtl::MakeKey(int index)
{
    return index * 198 + 51883;
}
