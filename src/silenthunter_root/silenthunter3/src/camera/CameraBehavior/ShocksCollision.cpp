// ShocksCollision.cpp - "ShocksCollision" and "MechShocksPendulum" (CameraBehavior.act, __FILE__
// .\ShocksCollision.cpp; EngAlloc lines 34 and 220 must stay).
#include <float.h>
#include "ShocksCollision.h"
#include "../../Utils/utlObject.h"
#include "../../Stability/Stability.h"
STAB_SWITCH(FixInteriorSwayInit, 0)     // GD-08

// The collision manager's interface (the answer to Message(COLLISIONMGR_INTERFACE)); FITTED. 
struct ICollisionMgr
{
    virtual void v0();
    virtual void Register(ICollisionListener *l);
    virtual void Unregister(ICollisionListener *l);
};
inline ICollisionMgr *CollisionMgr(sRuntimeInstance *mgr)
{ return (ICollisionMgr *)mgr->Message(COLLISIONMGR_INTERFACE, 0, 0); }

// As FreeMove.cpp (the vftable and Message are shared COMDATs).
struct sFindInterface : public sVirtual
{
    unsigned int m_nID;
    sFindInterface(unsigned int id) { m_nID = id; }
    virtual int Message(int msg, unsigned int p1, unsigned int p2)
    { return p1 ? ((sVirtual *)p1)->Message(m_nID, 0, 0) : 0; }
};
void ScaleVector(float *out, float *v, float s);
#define SC_MIN(a, b) ((a) > (b) ? (b) : (a))
#define SC_MAX(a, b) ((a) > (b) ? (a) : (b))
inline float FastSqrt(float x) { *(unsigned int *)&x = (*(unsigned int *)&x >> 1) + 0x1FBC4B00; return x; } inline float FastInvSqrt(float x) { *(int *)&x = 0x5F3485BD - (*(int *)&x >> 1); return x; }
CRuntimeShocksCollision g_ShocksCollisionClass;   // FITTED (cbo pass): defined before the ctor, so its implicit dtors are generated first and the ctor is compiled in place
// FUNCTION: CAMERABEHAVIOR 0x10009710
CRuntimeShocksCollision::CRuntimeShocksCollision()
{
    ExportClass("ShocksCollision", "Apply shocks on object when collision occured", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("Coef", "float", "The coeficient to apply on the shocks", (void *)offsetof(CShocksCollision, m_fCoef), 4, 0));
}
ENG_ASSERT_OFFSET(CShocksCollision, m_fCoef, 0x7c);


// FUNCTION: CAMERABEHAVIOR 0x100097c0
sRuntimeClass *CShocksCollision::GetRuntimeClass() { return &g_ShocksCollisionClass; }

// FUNCTION: CAMERABEHAVIOR 0x100099f0
CShocksCollision::CShocksCollision(sRuntimeInstance **list, sObject *owner) : CElasticPendulum(list, owner)
{
    m_pShocks = 0;
    m_pMgr = 0;
    m_pMechTarget = 0;
    m_fElasticity = 100.0f;
    m_fDumper = 0.9f;
    m_fMaxAngle = 90.0f;
    m_fCoef = 0.5f;
}

// FUNCTION: CAMERABEHAVIOR 0x10009a50
CShocksCollision::~CShocksCollision()
{
    if (StabOn()) {     // GD-09: unregister from the manager registered with, only while it lives (no re-find through m_pOwner)
        if (m_pMgr && m_MgrRef.Get()) {
            ICollisionMgr *mgr = CollisionMgr(m_pMgr);
            if (mgr)
                mgr->Unregister(this);
        }
        return;
    }
    m_pMgr = m_pOwner ? m_pOwner->subObjects->FindByID(0, COLLISIONMGR_CLASSID, 0) : 0;
    if (m_pMgr) {
        ICollisionMgr *mgr = CollisionMgr(m_pMgr);
        if (mgr)
            mgr->Unregister(this);
    }
}

// The interior's shock controller (class 0x3657B05F, another plugin): only what is used here.
struct CBShocks : public sController
{
    char     _pad[0x158 - 0x40];
    sObject *m_pSource;             // +0x158
    char     _pad2[0x168 - 0x15C];
    float    m_fShock;              // +0x168
    float    m_fShockMax;           // +0x16C
};

// FUNCTION: CAMERABEHAVIOR 0x10009ac0
void CShocksCollision::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj || !m_pOwner)
        return;
    if (!m_bInit) {
        m_pMgr = m_pOwner->subObjects->FindByID(0, COLLISIONMGR_CLASSID, 0);
        if (m_pMgr) {
            ICollisionMgr *mgr = CollisionMgr(m_pMgr);
            if (mgr) {
                mgr->Register(this);
                if (StabOn() && m_pMgr->IsKindOf(5))     // GD-09: follow the manager's lifetime (sRefTarget: a controller)
                    m_MgrRef.Assign((sRefTarget *)m_pMgr, 0, 0, 0);
            } else
                m_pMgr = 0;
        }
        sController *mech = FindController(MECHCONTROLLER_CLASSID, obj, false);
        m_pMechTarget = mech ? mech->target : 0;
        m_pShocks = FindController(0x3657B05F, obj, false);
        Init();
    }
    if (dt <= FLT_MIN)
        return;
    {
        float f[3];
        f[0] = 0;
        f[1] = 1.0f;
        f[2] = 0;
        CBShocks *s = (CBShocks *)m_pShocks;
        if (s && s->m_fShockMax == s->m_fShock && s->m_pSource) {
            float v[3];
            s->m_pSource->world.GetColumn(v, 2);
            VectorInverseRotate(v, obj->parent->world.m, v);
            ScaleVector(v, v, -(m_fCoef * s->m_fShock));
            f[0] = v[0];
            f[1] = v[1] + 1.0f;
            f[2] = v[2];
        }
        m_vForce[0] += f[0];
        m_vForce[1] += f[1];
        m_vForce[2] += f[2];
        CElasticPendulum::Action(dt);
    }
}

// FUNCTION: CAMERABEHAVIOR 0x10009c60
int CShocksCollision::Message(int msg, unsigned int, unsigned int)
{
    switch (msg) {
    case 0xCE48E005:
        Reset();
        if (m_pMgr && STAB_SEL(m_MgrRef.Get() != 0, true))     // GD-09: not through a deleted manager
            CollisionMgr(m_pMgr)->Register(this);
        break;
    case 0xCE48E004:
        Stop();
        if (m_pMgr && STAB_SEL(m_MgrRef.Get() != 0, true))     // GD-09: not through a deleted manager
            CollisionMgr(m_pMgr)->Unregister(this);
        break;
    }
    return 0;
}

// The hit object's damage controller (class 0x368B14FE, another plugin): slot 9 and +0x28.
struct CBImpact
{
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3(); virtual void v4();
    virtual void v5(); virtual void v6(); virtual void v7(); virtual void v8();
    virtual float Impact(float speed, int, int);    // slot 9
};

// The event data (FITTED layout): [0..2] the point, [9..11] the normal, +0x3C the object hit,
// +0x44 the other party (a controller), +0x4C the impulse.
// FUNCTION: CAMERABEHAVIOR 0x10009ce0
bool CShocksCollision::OnCollision(float *data)
{
    if (FLD(void *, data, 0x3C) != m_pMechTarget)
        return false;
    sObject *obj = (sObject *)target;
    if (!obj)
        return false;
    sController *other = FLD(sController *, data, 0x44);
    sRuntimeInstance *r = 0;
    if (other && other->target)
        r = ((sObject *)other->target)->subObjects->FindByID(0, 0x368B14FE, 0);
    if (!r)
        return false;
    float save = FLD(float, r, 0x28);
    FLD(float, r, 0x28) *= 2.0f;
    float v[3];
    VectorInverseTransform(v, obj->world, *(float (*)[3])data);
    float s = ((CBImpact *)r)->Impact(FastSqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]), 0, 0) * m_fCoef * 0.2f;
    if (50.0f < s)
        s = 50.0f;
    FLD(float, r, 0x28) = save;
    if (s != 0) {
        // sw2 pass: the force reuses v (the original's frame is 0x14: one array, the same slots for both)
        v[0] = obj->world.t[0] - data[0];
        v[1] = obj->world.t[1] - data[1];
        v[2] = obj->world.t[2] - data[2];
        float l = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
        if (l < 1e-9) {
            v[0] = data[9];
            v[1] = data[10];
            v[2] = data[11];
        } else
            l = FastInvSqrt(l);
        l *= s;
        v[0] *= l;
        v[1] *= l;
        v[2] *= l;
        m_vForce[0] += v[0];
        m_vForce[1] += v[1];
        m_vForce[2] += v[2];
    }
    return false;
}

// FUNCTION: CAMERABEHAVIOR 0x10009e90
CMechShocksPendulum::CMechShocksPendulum(sRuntimeInstance **list, sObject *owner) : CMechPendulum(list, owner)
{
    m_fCoef = 0.5f;
    float *v = m_vLocal;
    v[0] = v[1] = v[2] = 0;
    m_pReg = 0;     // GD-09
    m_bConvPending = false;     // GD-08
}

// FUNCTION: CAMERABEHAVIOR 0x10009860
CMechShocksPendulum::CMechShocksPendulum(CMechShocksPendulum &other) : CMechPendulum(other)
{
    m_fCoef = other.m_fCoef;
    m_vLocal[0] = m_vLocal[1] = m_vLocal[2] = 0;
    m_pReg = 0;     // GD-09 (the copy has registered nowhere)
    m_bConvPending = false;     // GD-08
}

// The collision events (OnCollision/OnExplosion) come from the boat's collision manager, a
// listener registered on the mechanical controller's object (found by an interface sweep,
// FindCollisionMgr).  Their data layout is only partly known (see the comment above
// CShocksCollision::OnCollision): [0..2] position, [3..5] explosion position, [9..11] normal,
// [0xB] explosion strength, [0x13] collision impulse, +0x30/+0x3C objects involved.
// None of the handlers consumes the event (all return false).
//
// (The comment lines here pad the EngAlloc call below to its original line, 220.)
//
CRuntimeMechShocksPendulum g_MechShocksPendulumClass;   // FITTED (cbo pass): as g_ShocksCollisionClass
// FUNCTION: CAMERABEHAVIOR 0x100097d0
CRuntimeMechShocksPendulum::CRuntimeMechShocksPendulum()
{
    ExportClass("MechShocksPendulum", "Apply shocks on interior camera when collision & hits occured", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("Coef", "float", "The coeficient to apply on the shocks", (void *)0x8C, 4, 0));
}


// FUNCTION: CAMERABEHAVIOR 0x100098f0
sRuntimeClass *CMechShocksPendulum::GetRuntimeClass() { return &g_MechShocksPendulumClass; }

// FUNCTION: CAMERABEHAVIOR 0x10009ef0
bool CMechShocksPendulum::OnCollision(float *data)
{
    if (!target)
        return false;
    if (data[0x13] > FLT_MIN) {
        float v[3];
        VectorInverseTransform(v, FLD(sObject *, data, 0x3C)->world, *(float (*)[3])data);
        v[0] -= m_vLocal[0];
        v[1] -= m_vLocal[1];
        v[2] -= m_vLocal[2];
        float inv = FastInvSqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        float k = inv * 0.1f;
        float s = SC_MIN(SC_MAX(k, 1.0f) * data[0x13], 7.0f);
        if (s == 0)
            return false;
        double t = s * inv;         // sw2 pass: a double (codegen-recipes item 32: the scale stays on the x87 stack, popped after v[2])
        v[0] *= t;
        v[1] *= t;
        v[2] *= t;
        m_vForce[0] += v[0];
        m_vForce[1] += v[1];
        m_vForce[2] += v[2];
    }
    return false;
}

// FUNCTION: CAMERABEHAVIOR 0x1000a030
bool CMechShocksPendulum::OnExplosion(float *data)
{
    sObject *o = FLD(sObject *, data, 0x30)->parent;
    if (data[0xB] > 10000.0f) {
        float s = 7.0f < data[0xB] * 1e-05f ? 7.0f : data[0xB] * 1e-05f;
        // FITTED spelling (sw2 pass): the product in both arms (a MIN macro's expansion); cl CSEs it and keeps it on the x87 stack across `fld 7 / fcomp st(1)`, as the original
        if (s != 0) {
            float v[3];
            VectorInverseTransform(v, o->world, *(float (*)[3])(data + 3));
            v[0] -= m_vLocal[0];
            v[1] -= m_vLocal[1];
            v[2] -= m_vLocal[2];
            float k = s * FastInvSqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            v[0] *= k;
            v[1] *= k;
            v[2] *= k;
            m_vForce[0] += v[0];
            m_vForce[1] += v[1];
            m_vForce[2] += v[2];
        }
    }
    return false;
}

// FUNCTION: CAMERABEHAVIOR 0x1000a130
sRuntimeInstance *FindCollisionMgr(sObject *obj, int depth)
{
    sFindInterface f(COLLISIONMGR_INTERFACE);
    return utl::FullHSweep::Sweep(obj, &f, 0, depth);
}

// GD-09 (new): FindCollisionMgr that also returns the instance that answered (the registry's owner).
struct sFindInterfaceOwner : public sVirtual
{
    unsigned int      m_nID;
    sRuntimeInstance *m_pFound;
    sFindInterfaceOwner(unsigned int id) { m_nID = id; m_pFound = 0; }
    virtual int Message(int msg, unsigned int p1, unsigned int p2)
    {
        int r = p1 ? ((sVirtual *)p1)->Message(m_nID, 0, 0) : 0;
        if (r)
            m_pFound = (sRuntimeInstance *)p1;
        return r;
    }
};
static ICollisionMgr *FindCollisionMgrOwner(sObject *obj, int depth, sRuntimeInstance **owner)
{
    sFindInterfaceOwner f(COLLISIONMGR_INTERFACE);
    ICollisionMgr *mgr = (ICollisionMgr *)utl::FullHSweep::Sweep(obj, &f, 0, depth);
    *owner = mgr ? f.m_pFound : 0;
    return mgr;
}

// FUNCTION: CAMERABEHAVIOR 0x1000a220
CMechShocksPendulum::~CMechShocksPendulum()
{
    if (StabOn() && m_pReg) {   // GD-09: registered through the tracked path: unregister from that registry while its owner lives
        if (m_RegRef.Get())
            ((ICollisionMgr *)m_pReg)->Unregister(this);
        return;
    }
    // (with the fixes on, m_pMech here is 0 once the mechanical controller is gone: m_MechRef, GD-09)
    if (m_pMech && m_pOwner && FLD(sObject *, m_pOwner, 0x7F8) && m_pMech->target) {
        ICollisionMgr *mgr = (ICollisionMgr *)FindCollisionMgr((sObject *)m_pMech->target, 0x19);
        if (mgr)
            mgr->Unregister(this);
    }
}

// FUNCTION: CAMERABEHAVIOR 0x1000a280
void CMechShocksPendulum::Action(float dt)
{
    if (m_bConvPending && m_bInit && m_pMech && STAB_FIX(FixInteriorSwayInit)) {
        // GD-08 (B, FixInteriorSwayInit): the first Init found the mechanical controller not started and returned
        // before CElasticPendulum::Init's unit conversion (spring * 9.81, damping, MaxAngle in radians), and the
        // block below set m_bInit anyway: retry the Init each frame until the controller runs (it returns early
        // again while it does not; m_bInit tells whether it got through).  Only while m_pMech lives (m_MechRef).
        m_bInit = false;
        CMechPendulum::Init();
        if (m_bInit)
            m_bConvPending = false;
        else
            m_bInit = true;
    }
    if (!m_bInit) {
        CMechPendulum::Init();
        m_bConvPending = !m_bInit;      // GD-08: m_bInit still false = the conversion was skipped
        if (!m_pOwner->IsKindOf(GAMECAMERA_CLASSID))
            return;
        m_pMech = utl::FindCtl(FLD(sObject *, m_pOwner, 0x7F8), MECHCONTROLLER_CLASSID, false);
        if (m_pMech) {
            ICollisionMgr *mgr;
            if (StabOn()) {     // GD-09: follow the mechanical controller and the registry's owner
                m_MechRef.Assign(m_pMech, 0, this, MECHSHOCKS_MECH_GONE);
                sRuntimeInstance *owner;
                mgr = FindCollisionMgrOwner((sObject *)m_pMech->target, 0x19, &owner);
                if (mgr && owner && owner->IsKindOf(5)) {
                    m_RegRef.Assign((sRefTarget *)owner, 0, 0, 0);
                    m_pReg = mgr;
                }
            } else
                mgr = (ICollisionMgr *)FindCollisionMgr((sObject *)m_pMech->target, 0x19);
            if (mgr)
                mgr->Register(this);
        }
        if (m_pMech) {
            sObject *o = (sObject *)target;
            float *loc = m_vLocal;
            TransformPoint(loc, &o->parent->world, o->local.t);
            do {
                if (o->IsKindOf(9)) {
                    VectorInverseTransform(*(float (*)[3])loc, o->world, *(float (*)[3])loc);
                    loc[0] = o->local.t[0] + loc[0];
                    m_vLocal[2] = o->local.t[2] + m_vLocal[2];
                    goto found;
                }
                o = o->parent;
            } while (o);
            loc[0] = loc[1] = loc[2] = 0;
        found:;
        }
        m_bInit = true;
    }
    sObject *obj = (sObject *)target;
    float t[3];
    t[0] = obj->local.t[0];
    t[1] = obj->local.t[1];
    t[2] = obj->local.t[2];
    obj->local.t[0] = m_vLocal[0];
    obj->local.t[1] = m_vLocal[1];
    obj->local.t[2] = m_vLocal[2];
    CMechPendulum::Action(dt);
    obj->local.t[0] = t[0];
    obj->local.t[1] = t[1];
    obj->local.t[2] = t[2];
}

// Header (ShocksCollision.h) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x10009700
// ICollisionListener::OnCollision (the ICF survivor of the three default slots)
// FUNCTION: CAMERABEHAVIOR 0x10009780
// CShocksCollision::GetClassID (folded with CRuntimeShocksCollision::GetClassID)
// FUNCTION: CAMERABEHAVIOR 0x10009790
// CShocksCollision::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10009850
// CMechShocksPendulum::GetClassID (folded with CRuntimeMechShocksPendulum::GetClassID)
// FUNCTION: CAMERABEHAVIOR 0x100098b0
// CMechShocksPendulum::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10009900
// CMechShocksPendulum::Message
// FUNCTION: CAMERABEHAVIOR 0x10009910
// [thunk]: CShocksCollision::`vector deleting destructor'`adjustor{120}'
// FUNCTION: CAMERABEHAVIOR 0x10009920
// [thunk]: CMechShocksPendulum::`vector deleting destructor'`adjustor{136}'
// FUNCTION: CAMERABEHAVIOR 0x10009930
// ICollisionListener::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10009950
// CShocksCollision::Clone
// FUNCTION: CAMERABEHAVIOR 0x100099c0
// CMechShocksPendulum::Clone
// FUNCTION: CAMERABEHAVIOR 0x1000a180
// CRuntimeShocksCollision::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x1000a1c0
// CRuntimeMechShocksPendulum::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x1000a200
// CShocksCollision::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x1000a3c0
// CMechShocksPendulum::`scalar deleting destructor'
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
