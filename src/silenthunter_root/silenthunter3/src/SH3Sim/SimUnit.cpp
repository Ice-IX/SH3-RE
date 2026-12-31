// SimUnit.cpp - the unit base controllers CSimUnitBase and CSimUnit and the delayed impulse
// CSimImpulse (our file, class and member names).  TU 38 of the map in re/archive/docs/sh3sim.md,
// the last /GL object: 0x10030030-0x1003168e (code only: no runtime class, no initializer).
#include <math.h>
#include "SimUnit.h"
#include "SimUnitNet.h"

// A controller of a unit that applies an impulse after a delay, then deletes itself.
// (AddDelayedImpulse: j world-frame impulse, r body-frame arm, delay in seconds.)
class CSimImpulse : public sController
{
public:
    float m_fDelay;                         // +0x40
    float m_fJx, m_fJy, m_fJz;              // +0x44
    float m_fRx, m_fRy, m_fRz;              // +0x50

    CSimImpulse(CSimUnitBase *unit, float *j, float delay, float *r);
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id) { return id == SIMIMPULSE_CLASSID || id == 0x11 || sRefTarget::IsKindOf(id); }
    virtual sRuntimeInstance *Clone();
    virtual void Action(float dt);
};

// FUNCTION: SH3SIM 0x10030030
unsigned int CSimImpulse::GetClassID()
{
    return SIMIMPULSE_CLASSID;
}

// FUNCTION: SH3SIM 0x10030040 CSimImpulse::IsKindOf

// FUNCTION: SH3SIM 0x10030070
sRuntimeInstance *CSimImpulse::Clone()
{
    return new CSimImpulse(*this);
}

// FUNCTION: SH3SIM 0x100300d0
unsigned int CSimUnitBase::GetClassID()
{
    return SIMUNITBASE_CLASSID;
}

// FUNCTION: SH3SIM 0x100300e0
sRuntimeInstance *CSimUnitBase::Clone()
{
    return new CSimUnitBase(*this);
}

// FUNCTION: SH3SIM 0x10030110
unsigned int CSimUnit::GetClassID()
{
    return SIMUNIT_CLASSID;
}

// FUNCTION: SH3SIM 0x10030120
sRuntimeInstance *CSimUnit::Clone()
{
    return new CSimUnit(*this);
}

// FUNCTION: SH3SIM 0x10030150
CSimImpulse::CSimImpulse(CSimUnitBase *unit, float *j, float delay, float *r)
    : sController(unit ? (sRuntimeInstance **)&unit->controllers : 0)
{
    target = unit;
    m_fDelay = delay;
    if (j)
        SimCopy(&m_fJx, j);
    else
        SimZero(&m_fJx);
    if (r)
        SimCopy(&m_fRx, r);
    else
        SimZero(&m_fRx);
    running = true;
}

// FUNCTION: SH3SIM 0x100301d0
void CSimImpulse::Action(float dt)
{
    if ((m_fDelay -= dt) <= 0) {
        ((CSimUnitBase *)target)->ApplyImpulse(&m_fJx, &m_fRx);
        running = false;
        sAutoList::Remove();
        DeleteMe();
    }
}

// FUNCTION: SH3SIM 0x10030220
CSimUnitBase::CSimUnitBase(sRuntimeInstance **list, sObject *owner) : CSimController(list, owner)
{
    m_Frame.T().Init(true, true);
    m_I.Zero();
    m_fMass = m_I.m[1][1] = m_I.m[2][2] = m_I.m[0][0] = 1.0f;
    SimZero(m_vV);
    SimZero(m_vW);
    SimZero(m_vP);
    SimZero(m_vL);
    SimZero(m_vF);
    SimZero(m_vT);
    SimZero(m_vCenter);
    m_nLastDt = 0;
}

// FUNCTION: SH3SIM 0x10030340
CSimUnitBase::CSimUnitBase(CSimUnitBase &o) : CSimController(o)
{
    m_Frame = o.m_Frame;
    m_I = o.m_I;
    m_fMass = o.m_fMass;
    SimCopy(m_vV, o.m_vV);
    SimCopy(m_vW, o.m_vW);
    SimCopy(m_vP, o.m_vP);
    SimCopy(m_vL, o.m_vL);
    SimCopy(m_vF, o.m_vF);
    SimCopy(m_vT, o.m_vT);
    SimCopy(m_vCenter, o.m_vCenter);
    m_nLastDt = 0;
}

// FUNCTION: SH3SIM 0x10030490
void CSimUnitBase::CreateNet()
{
    new CSimUnitNet(this);
}

// FUNCTION: SH3SIM 0x100304f0
void CSimUnitBase::SetState(float *pos, SSimMat3 &rot, bool resetMotion, bool resetForces)
{
    SimCopy(m_Frame.t, pos);
    m_Frame.r = rot;
    if (resetMotion) {
        SimZero(m_vV);
        SimZero(m_vW);
        SimZero(m_vP);
        SimZero(m_vL);
    }
    if (resetForces) {
        SimZero(m_vF);
        SimZero(m_vT);
    }
}

// Kinetic energy: (v . p + w . L) / 2.
// FUNCTION: SH3SIM 0x100305b0
float CSimUnitBase::GetEnergy()
{
    return 0.5f * (((((m_vW[2] * m_vL[2] + m_vW[1] * m_vL[1]) + m_vV[2] * m_vP[2]) + m_vV[1] * m_vP[1])
                 + m_vV[0] * m_vP[0]) + m_vW[0] * m_vL[0]);
}

// Velocity of the body point at arm r (body frame): v + w x (R r).
// FUNCTION: SH3SIM 0x10030610
void CSimUnitBase::GetPointVelocity(float *out, float *r)
{
    SimMul(out, m_Frame.r, r);
    VectorialProduct(*(float (*)[3])out, m_vW, *(float (*)[3])out);
    SimAdd(out, m_vV);
}

// The effective mass of the body at arm r along the normal n (the impulse per unit velocity
// change): 1 / ((1 + ((I^-1 (r x n)) x r) . n) * inverse mass).
// FUNCTION: SH3SIM 0x100306c0
float CSimUnitBase::GetImpulseFactor(float *n, float *r)
{
    float t[3];
    VectorialProduct(t, *(float (*)[3])r, *(float (*)[3])n);
    float (&m)[3][3] = m_I.m;
    float a = t[0] * m[0][0] + (t[1] * m[0][1] + t[2] * m[0][2]);
    float b = t[0] * m[1][0] + (t[1] * m[1][1] + t[2] * m[1][2]);
    t[2] = t[0] * m[2][0] + (t[1] * m[2][1] + t[2] * m[2][2]);
    t[0] = a;
    t[1] = b;
    VectorialProduct(t, t, *(float (*)[3])r);
    return 1.0f / ((t[0] * n[0] + (t[1] * n[1] + t[2] * n[2]) + 1.0f) * m_fMass);
}

// The impulse denominator of a contact between this body and the body o (third argument; the
// slot's declared float * is kept), along the normal n at the arms r (this) and ro (o):
// 1 / (m + mo + (R^T n . (I^-1 (r x R^T n)) x r) m + (the same for o) mo), each body's terms in
// its own frame.   // our reading and parameter names
// FUNCTION: SH3SIM 0x10030780
float CSimUnitBase::GetPairImpulseFactor(float *n, float *r, float *other, float *ro)
{
    float k = m_fMass + ((CSimUnitBase *)other)->m_fMass;
    CSimUnitBase *o = (CSimUnitBase *)other;
    float a[3], b[3];
    VectorInverseRotate(a, m_Frame.r.m, *(float (*)[3])n);
    VectorialProduct(b, *(float (*)[3])r, a);
    float x = b[0] * m_I.m[0][0] + (b[2] * m_I.m[0][2] + b[1] * m_I.m[0][1]);
    float y = b[0] * m_I.m[1][0] + (b[2] * m_I.m[1][2] + b[1] * m_I.m[1][1]);
    b[2] = b[0] * m_I.m[2][0] + (b[2] * m_I.m[2][2] + b[1] * m_I.m[2][1]);
    b[0] = x;
    b[1] = y;
    VectorialProduct(b, b, *(float (*)[3])r);
    k += (a[0] * b[0] + (a[2] * b[2] + a[1] * b[1])) * m_fMass;
    VectorInverseRotate(a, o->m_Frame.r.m, *(float (*)[3])n);
    VectorialProduct(b, *(float (*)[3])ro, a);
    x = b[0] * o->m_I.m[0][0] + (b[2] * o->m_I.m[0][2] + b[1] * o->m_I.m[0][1]);
    y = b[0] * o->m_I.m[1][0] + (b[2] * o->m_I.m[1][2] + b[1] * o->m_I.m[1][1]);
    b[2] = b[0] * o->m_I.m[2][0] + (b[2] * o->m_I.m[2][2] + b[1] * o->m_I.m[2][1]);
    b[0] = x;
    b[1] = y;
    VectorialProduct(b, b, *(float (*)[3])ro);
    return 1.0f / (k + (a[0] * b[0] + (a[2] * b[2] + a[1] * b[1])) * o->m_fMass);
}

// An instantaneous impulse j (world frame) at arm r (body frame): p += j, L += (R r) x j.
// FUNCTION: SH3SIM 0x10030920
void CSimUnitBase::ApplyImpulse(float *j, float *r)
{
    float t[3];
    float (&m)[3][3] = m_Frame.r.m;
    SimAdd(m_vP, j);
    t[2] = (m[2][2] * r[2] + m[2][0] * r[0]) + m[2][1] * r[1];
    t[0] = (m[0][2] * r[2] + m[0][1] * r[1]) + r[0] * m[0][0];
    t[1] = (m[1][2] * r[2] + m[1][0] * r[0]) + m[1][1] * r[1];
    VectorialProduct(t, t, *(float (*)[3])j);
    SimAdd(m_vL, t);
}

// Accumulates a force f at arm r for this frame (both in the body frame): F += f, T += r x f.
// FUNCTION: SH3SIM 0x10030a10
void CSimUnitBase::AddForce(float *f, float *r)
{
    float t[3];
    SimAdd(m_vF, f);
    VectorialProduct(t, *(float (*)[3])r, *(float (*)[3])f);
    SimAdd(m_vT, t);
}

// FUNCTION: SH3SIM 0x10030aa0
sController *CSimUnitBase::AddDelayedImpulse(float *j, float *r, float delay)
{
    return new CSimImpulse(this, j, delay, r);
}

// Takes the start position (scene x 10 = metres) and rotation from the target object, at rest.
// FUNCTION: SH3SIM 0x10030ae0
int CSimUnitBase::Init()
{
    int r = CSimController::Init();
    if (r)
        return r;
    sObject *obj = (sObject *)target;
    SimScale(m_Frame.t, obj->local.t, 10.0f);
    CSimUnitBase::SetState(m_Frame.t, *(SSimMat3 *)&obj->local, true, true);
    SimZero(m_vCenter);
    m_nLastDt = 0;
    return 0;
}

// The rigid-body integrator: in steps of at most 1/30 s, the forces (ComputeForces), the momenta from the
// body-frame force and torque, the velocities (m_fMass is the inverse mass, m_I the inverse
// inertia), the position and the re-orthonormalised rotation; then the target (ToTarget).
// Explicit (semi-implicit) Euler: p += F dt, v = p m^-1, L += T dt, w = R I^-1 R^T L m^-1,
// x += v dt, R += (w dt) x R (rows y and x, then z = y x x, all renormalised).  A remainder
// below 0.5 ms is dropped.
// SH3F_UNIT_STEP (the mod API, MOD_API_STEP8_WORKPLAN.md WP5): the position step of a unit with a mission record.
// obj_Hydro::Update names the record around its call (g_modStepUnit); other bodies have none.  API build only.
#if defined(SH3MOD_DLL)
#include "../ModApi/ModFilterHooks.h"
#include <string.h>
#include "AICmdr.h"      // CUnit
CUnit *g_modStepUnit;
static __declspec(noinline) void ModUnitStep(float *r, float dt)
{
    CUnit *u = g_modStepUnit;
    SH3CtxUnitStep ctx = { sizeof(ctx), SH3MOD_UNIT_HANDLE(u), dt, u->m_fSpeed, u->m_nCommander == 1 ? 1 : 0, u->m_dX, u->m_dZ };
    SH3UnitStep v = { r[0], r[1], r[2] }, game = v;
    SH3MOD_FILTER_VALUE(SH3F_UNIT_STEP, &ctx, &v, sizeof(v));
    if (!memcmp(&v, &game, sizeof(v)) || !(v.x + v.y + v.z - (v.x + v.y + v.z) == 0.0f))
        return;
    r[0] = v.x;
    r[1] = v.y;
    r[2] = v.z;
}
#define SH3MOD_UNIT_STEP(r, dt) if (g_modStepUnit && SH3MOD_FILTERING(SH3F_UNIT_STEP)) ModUnitStep(r, dt);
#else
#define SH3MOD_UNIT_STEP(r, dt)
#endif
// FUNCTION: SH3SIM 0x10030b50
void CSimUnitBase::Update(float dt)
{
    *(float *)&m_nLastDt = dt;                  // the last frame time (Extensible reads it as a float)
    for (float rem = dt; rem > 0.0005f; rem -= dt) {
        float (&m)[3][3] = m_Frame.r.m;
        dt = rem < 0.033333335f ? rem : 0.033333335f;
        ComputeForces(dt);
        float f[3];
        f[0] = dt * m_vF[0];
        f[1] = dt * m_vF[1];
        f[2] = dt * m_vF[2];
        SimMul(f, m_Frame.r, f);
        SimAdd(m_vP, f);
        SimScale(m_vV, m_vP, m_fMass);
        float w[3];
        w[0] = dt * m_vT[0];
        w[1] = dt * m_vT[1];
        w[2] = dt * m_vT[2];
        SimMul(w, m_Frame.r, w);
        SimAdd(m_vL, w);
        VectorInverseRotate(w, m, m_vL);
        float u[3];
        {   // u = I^-1 (w m^-1), rows summed (z + y) + x as in 1.4b
            float u0 = w[0] * m_fMass, u1 = w[1] * m_fMass, u2 = w[2] * m_fMass;
            float (&I)[3][3] = m_I.m;
            u[0] = (u2 * I[0][2] + u1 * I[0][1]) + u0 * I[0][0];
            u[1] = (u2 * I[1][2] + u1 * I[1][1]) + u0 * I[1][0];
            u[2] = (u2 * I[2][2] + u1 * I[2][1]) + u0 * I[2][0];
        }
        SimMul(m_vW, m_Frame.r, u);
        float r[3], c[3];
        r[0] = dt * m_vV[0];
        r[1] = dt * m_vV[1];
        r[2] = dt * m_vV[2];
        SH3MOD_UNIT_STEP(r, dt)
        SimAdd(m_Frame.t, r);
        MatrixTranspose(m);
        r[0] = dt * m_vW[0];
        r[1] = dt * m_vW[1];
        r[2] = dt * m_vW[2];
        VectorialProduct(c, r, m[1]);
        SimAdd(m[1], c);
        Normalize(m[1], m[1]);
        VectorialProduct(c, r, m[0]);
        SimAdd(m[0], c);
        VectorialProduct(m[2], m[1], m[0]);
        Normalize(m[2], m[2]);
        VectorialProduct(m[0], m[2], m[1]);
        Normalize(m[0], m[0]);
        MatrixTranspose(m);
        SimZero(m_vF);
        SimZero(m_vT);
    }
    ToTarget(false);
}

// Writes the body state back to the scene object: rotation, and position / 10 minus the rotated
// centre-of-mass offset (the object's origin need not be its centre of mass).
// FUNCTION: SH3SIM 0x10030f50
void CSimUnitBase::ToTarget(bool refresh)
{
    sObject *obj = (sObject *)target;
    float (&m)[3][3] = obj->local.m;
    *(SSimMat3 *)&obj->local = m_Frame.r;
    obj->local.t[0] = m_Frame.t[0] * 0.1f;
    obj->local.t[1] = m_Frame.t[1] * 0.1f;
    obj->local.t[2] = m_Frame.t[2] * 0.1f;
    float c = (m[2][2] * m_vCenter[2] + m[2][0] * m_vCenter[0]) + m[2][1] * m_vCenter[1];
    float a = (m[0][2] * m_vCenter[2] + m[0][1] * m_vCenter[1]) + m_vCenter[0] * m[0][0];
    float b = (m[1][2] * m_vCenter[2] + m[1][0] * m_vCenter[0]) + m[1][1] * m_vCenter[1];
    obj->local.t[0] -= a;
    obj->local.t[1] -= b;
    obj->local.t[2] -= c;
    obj->local.flag = true;
    if (refresh)
        SimRefresh(obj);
}

// Teleports the object to the world point pos (scene units) and resyncs the body position.
// FUNCTION: SH3SIM 0x10031060
void CSimUnitBase::MoveTo(float *pos, int)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    VectorInverseTransform(obj->local.t, obj->parent->world, *(float (*)[3])pos);
    obj->local.flag = true;
    SimRefresh(obj);
    float (&m)[3][3] = obj->local.m;
    m_Frame.t[0] = ((m[0][2] * m_vCenter[2] + m[0][1] * m_vCenter[1]) + m_vCenter[0] * m[0][0]) + obj->local.t[0];
    m_Frame.t[1] = ((m[1][0] * m_vCenter[0] + m[1][2] * m_vCenter[2]) + m[1][1] * m_vCenter[1]) + obj->local.t[1];
    m_Frame.t[2] = ((m[2][0] * m_vCenter[0] + m[2][2] * m_vCenter[2]) + m[2][1] * m_vCenter[1]) + obj->local.t[2];
    m_Frame.t[0] *= 10.0f;
    m_Frame.t[1] *= 10.0f;
    m_Frame.t[2] *= 10.0f;
}

// SIMMSG_MOVEBY: the scene's floating origin moved by v (scene units); shift the body back so
// it keeps its world position.
// FUNCTION: SH3SIM 0x10031170
intptr_t CSimUnitBase::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    if (msg == (int)SIMMSG_MOVEBY) {
        float *v = (float *)p2;
        m_Frame.t[0] -= v[0] * 10.0f;
        m_Frame.t[1] -= v[1] * 10.0f;
        m_Frame.t[2] -= v[2] * 10.0f;
        return 0;
    }
    return CSimController::Message(msg, p1, p2);
}

// FUNCTION: SH3SIM 0x100311d0 ??_GCSimUnitBase@@UAEPAXI@Z

// FUNCTION: SH3SIM 0x100311f0
CSimUnit::CSimUnit(CSimUnit &o) : CSimUnitBase(o)
{
    SimCopy(m_vBoxMin, o.m_vBoxMin);
    SimCopy(m_vBoxMax, o.m_vBoxMax);
    SimCopy(m_vBoxSize, o.m_vBoxSize);
}

// The box comes from the target geometry's bounding box (scene units x 10 = metres).
// FUNCTION: SH3SIM 0x10031270
int CSimUnit::Init()
{
    int r = CSimUnitBase::Init();
    if (r)
        return r;
    sObject *obj = (sObject *)target;
    SimScale(m_vBoxMin, obj->geometry->bboxMin, 10.0f);
    SimScale(m_vBoxMax, obj->geometry->bboxMax, 10.0f);
    SetBox(m_vBoxMin);
    return 0;
}

// The inverse inertia of a unit-mass box about the axis normal to its sides a and b.
inline float SimBoxInertia(float a, float b)
{
    return 12.0f / (b * b + a * a);
}

// Sets the box (min[3], max[3]) and the diagonal inverse inertia of a solid box of unit mass:
// I^-1 = 12 / (b^2 + c^2) about each axis, b and c the other two edge lengths.
// FUNCTION: SH3SIM 0x100312f0
void CSimUnit::SetBox(float *box)
{
    SimCopy(m_vBoxMin, box);
    SimCopy(m_vBoxMax, box + 3);
    m_vBoxSize[0] = m_vBoxMax[0] - m_vBoxMin[0];
    m_vBoxSize[1] = m_vBoxMax[1] - m_vBoxMin[1];
    m_vBoxSize[2] = m_vBoxMax[2] - m_vBoxMin[2];
    m_I.Zero();
    m_I.m[0][0] = SimBoxInertia(m_vBoxSize[2], m_vBoxSize[1]);
    m_I.m[1][1] = SimBoxInertia(m_vBoxSize[2], m_vBoxSize[0]);
    m_I.m[2][2] = SimBoxInertia(m_vBoxSize[1], m_vBoxSize[0]);
}

// The area of the box seen along the unit vector dir, counting only the part between the
// heights lo and hi (world y, metres): the sensors' height band in cmdr_AIFight::Detect, so the
// target area a lookout or radar can see.  Each face area is weighted by (1 - |dir component|), a cheap
// approximation, not an exact projection.
// FUNCTION: SH3SIM 0x100313f0
x87float CSimUnit::GetWetArea(float *dir, float lo, float hi)
{
    float y0 = m_vBoxMin[1] + m_Frame.t[1];
    float y1 = SimClamp(y0 + m_vBoxSize[1], lo, hi);
    y0 = SimClamp(y0, lo, hi);
    float h = y1 - y0;
    if (h <= 0)
        return 0;
    float a = (1.0f - (float)fabs(dir[0])) * m_vBoxSize[0];
    float b = (1.0f - (float)fabs(dir[1])) * h;
    float c = (1.0f - (float)fabs(dir[2])) * m_vBoxSize[2];
    return (a + b) * c + a * b;
}

// The light the unit receives from the scene's lights (luminance x intensity): ambient lights (class
// 0xD) in full; the parallel (0xE), point and spot (0x10) lights weighted by the side facing them
// (dir: the unit's side normal); point and spot lights by distance within their range (+0xE4),
// spot lights within their cone (+0xE8, degrees).  Raw offsets: Kernel's client view of sLight keeps
// these fields opaque.
// FUNCTION: SH3SIM 0x100314c0
x87float CSimUnit::GetLight(float *dir)
{
    float sum = 0;
    for (int i = 0; i < s_pSimMan->m_nLights; i++) {
        sObject *l = (sObject *)s_pSimMan->m_aLights[i].m_pTarget;
        if (!l)
            continue;
        float *col = ((sLight *)l)->color;
        float in = (col[2] * 0.11f + col[1] * 0.59f + col[0] * 0.3f) * ((sLight *)l)->intensity;
        unsigned int id = l->GetClassID();
        float v;
        if (id != 0xD) {
            if (id != 0xE) {
                float *p = ((sObject *)target)->world.t;
                float d[3];
                d[0] = p[0] - l->world.t[0];
                d[1] = p[1] - l->world.t[1];
                d[2] = p[2] - l->world.t[2];
                float q = d[2] * d[2] + d[1] * d[1] + d[0] * d[0];
                float inv;
                *(int *)&inv = 0x5f3485bd - (*(int *)&q >> 1);  // the engine's fast 1/sqrt (no Newton step)
                if (inv * ((sSphericalLight *)l)->range <= 1.0f)
                    v = 0;
                else {
                    v = in / (inv + inv + 1.0f);
                    if (id == 0x10) {
                        float n[3];
                        SimScale(n, d, inv);
                        float c = n[0] * l->world.m[0][1] + n[1] * l->world.m[1][1] + n[2] * l->world.m[2][1];
                        if (c > (float)cos(((sConicLight *)l)->angle * 0.017453292f))
                            v = 0;
                    }
                }
            } else
                v = in;
            v = (1.0f - (l->world.m[2][1] * dir[2] + l->world.m[1][1] * dir[1] + l->world.m[0][1] * dir[0])) * v * 0.5f;
        } else
            v = in;
        sum += v;
    }
    return sum;
}
