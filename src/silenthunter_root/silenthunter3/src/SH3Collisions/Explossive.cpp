// Explossive.cpp - the "Explossive" user data (SH3Collisions.act, 0x10007fd0-0x100085f5; the image
// has no __FILE__ strings, so the file name is a reconstruction).  An ammunition damage that
// explodes its object when hit: Explosion_Effect is cloned at the hit point, Water_Effect at the
// water surface.  The class is attested by the export
// ?rtClass@?$TRuntime@VCExplossive@@$0FKKPCBMD@VsAmmoDamageInfo@@VsRuntimeAmmoDamageInfo@@@@2V...
#include "AmmoDamageInfo.h"
#include "../Utils/TRuntime.h"
#include "../Utils/Utils.h"
#include "../Stability/Stability.h"
#define EXPLOSSIVE_CLASSID   0x5AAF21C3
#define MSG_GET_EXPLOSIVE    0x24AF823C     // Message: returns the IExplosive interface

// The hit notifications of an explosive object (Message MSG_GET_EXPLOSIVE returns it).
class IExplosive
{
public:
    virtual ~IExplosive() {}
    virtual bool OnHit(char *hit) { return false; }
    virtual bool OnCollision(char *hit) { return false; }
    virtual bool OnImpact(char *hit) { return false; }
};

// Views of other TUs' classes (only the members used here).   // FITTED
struct CRigidBodyV : public sController         // the ship's rigid body (another DLL)
{
    char  _pad40[0x80 - 0x40];
    float m_vCenter[3];             // +0x80
    virtual void v14() = 0;
    virtual void v15() = 0;
    virtual void v16() = 0;
    virtual void v17() = 0;
    virtual void v18() = 0;
    virtual void v19() = 0;
    virtual void v20() = 0;
    virtual void v21() = 0;
    virtual void v22() = 0;
    virtual void v23() = 0;
    virtual void v24() = 0;
    virtual void v25() = 0;
    virtual void v26() = 0;
    virtual void v27() = 0;
    virtual void v28() = 0;
    virtual void ApplyImpulse(float *imp, float *p) = 0;        // 29
    virtual void v30() = 0;
    virtual void ApplyTorque(float *imp, float *p, float t) = 0;    // 31
};
struct SRayHitV
{
    float m_vPoint[3];              // +0x00
    float m_vLocal[3];              // +0x0C
    char  _pad18[0x58 - 0x18];
    CRigidBodyV *m_pBody;           // +0x58
};
struct CColMgrV : public sController            // SH3ColManager.cpp
{
    virtual SRayHitV *RayCollide(int, float *p, float radius, int) = 0;          // 14
    virtual void v15() = 0;
    virtual void Explode(float *p, float radius, sRuntimeInstance *ammo, void *hit) = 0;   // 16
};
struct CCellGrid { void RemoveObject(sObject *obj); };      // StaticObject.cpp (0x10013880)
sController *FindController(unsigned int id, sObject *obj, bool running);    // DamageEffects.cpp
float RandomRange(float min, float max);                    // AmmoDamageInfo.cpp

// An explosive object (e.g. a mine or an exploding barrel; the editor text says "a static object
// exploding when hit"): its own ammunition damage values (the sAmmoDamageInfo base) are dealt to
// everything within MaxRadius when it is hit.  m_n34 = 1 marks the damage as explosive.
class CExplossive : public TRuntime<CExplossive, EXPLOSSIVE_CLASSID, sAmmoDamageInfo, sRuntimeAmmoDamageInfo>, public IExplosive
{
public:
    typedef TRuntime<CExplossive, EXPLOSSIVE_CLASSID, sAmmoDamageInfo, sRuntimeAmmoDamageInfo> Base;

    sObject *m_pExplosionEffect;    // +0x44  "Explosion_Effect"
    sObject *m_pWaterEffect;        // +0x48  "Water_Effect"

    CExplossive(sRuntimeInstance **list, sObject *owner) : Base(list, owner)
    {
        m_pExplosionEffect = 0;
        m_pWaterEffect = 0;
        m_n34 = 1;
    }
    CExplossive(CExplossive &other);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual bool OnHit(char *hit);
    virtual bool OnImpact(char *hit);

    bool Explode(sObject *by);
};

// Other components find out that an object is explosive by sending it MSG_GET_EXPLOSIVE.
// FUNCTION: SH3COLLISIONS 0x10007fe0
int CExplossive::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == MSG_GET_EXPLOSIVE)
        return (int)(IExplosive *)this;
    return 0;
}

// Clamps v to [lo, hi] (note the argument order: bounds first).
// FUNCTION: SH3COLLISIONS 0x10008060
float Clamp(float lo, float hi, float v)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

// FUNCTION: SH3COLLISIONS 0x100080b0
template <>
CExplossive::Base::RuntimeClass::RuntimeClass()
{
    ExportClass("Explossive", "A static object exploding when hit", (RuntimeCategory)1002,
        new CInstanceProp("Explosion_Effect", "object", "The explosion effect", (void *)offsetof(CExplossive, m_pExplosionEffect),
                          (sRuntimeInstance **)sObject::globallist, 0, 0,
        new CInstanceProp("Water_Effect", "object", "The water column explosion effect", (void *)offsetof(CExplossive, m_pWaterEffect),
                          (sRuntimeInstance **)sObject::globallist, 0, 0, 0)));
}
ENG_ASSERT_OFFSET(CExplossive, m_pExplosionEffect, 0x44);
ENG_ASSERT_OFFSET(CExplossive, m_pWaterEffect, 0x48);
template <> CExplossive::Base::RuntimeClass CExplossive::Base::rtClass;
#if _MSC_VER >= 1900    // C++: without an initializer the line above only declares it (VC7.1 defined it)
template <> CExplossive::Base::RuntimeClass CExplossive::Base::rtClass{};
#endif

// FUNCTION: SH3COLLISIONS 0x10008240
CExplossive::CExplossive(CExplossive &other) : Base(other)
{
    m_pExplosionEffect = other.m_pExplosionEffect;
    m_pWaterEffect = other.m_pWaterEffect;
    m_n34 = other.m_n34;
}

// Pushes the rigid body nearest to the exploding object away from it, damages the objects in the
// radius (the collision manager's Explode), clones the explosion and water column effects and
// removes the object.
// The push: an impulse along the direction from the explosion to the hit point with magnitude
// 1000 * (1 - distance / MaxRadius), applied at the hit point relative to the body's centre (the
// lever arm scaled by 10), then two torques (1.5x the impulse, reversed and forward, with random
// strengths 0.3-0.5 and 0.6-0.8) to make the hit ship roll.  The water column is placed at the
// object's horizontal position at sea level (y = 0).  Each effect is spawned only once.
// FUNCTION: SH3COLLISIONS 0x10008290
bool CExplossive::Explode(sObject *obj)
{
    if (!m_pOwner)
        return false;
    CColMgrV *mgr = (CColMgrV *)utl::FindCtl(m_pOwner, 0x36261551, false);
    if (!mgr || !obj)
        return false;
    SRayHitV *hit = mgr->RayCollide(0, obj->world.t, m_fMaxRadius, 0);
    if (hit) {
        CRigidBodyV *body = hit->m_pBody;
        if (STAB_SEL(obj->parent ? body : 0, body)) {   // COL-19: no push without a parent (obj->parent->world read)
            float *pt = obj->parent->world.t;
            float d[3], p[3];
            d[0] = obj->local.t[0] + pt[0];
            d[1] = obj->local.t[1] + pt[1];
            float z = obj->local.t[2] + pt[2];
            d[0] = hit->m_vPoint[0] - d[0];
            d[1] = hit->m_vPoint[1] - d[1];
            d[2] = hit->m_vPoint[2] - z;
            float dist = Normalize(d, d);
            float f = (1.0f - Clamp(dist, 0, m_fMaxRadius) / m_fMaxRadius) * 1000.0f;
            d[0] *= f;
            d[1] *= f;
            d[2] *= f;
            p[0] = hit->m_vLocal[0] - body->m_vCenter[0];
            p[1] = hit->m_vLocal[1] - body->m_vCenter[1];
            p[2] = hit->m_vLocal[2] - body->m_vCenter[2];
            p[0] *= 10.0f;
            p[1] *= 10.0f;
            p[2] *= 10.0f;
            body->ApplyImpulse(d, p);
            d[0] *= -1.5f;
            d[1] *= -1.5f;
            d[2] *= -1.5f;
            body->ApplyTorque(d, p, RandomRange(0.3f, 0.5f));
            d[0] *= -1.0f;
            d[1] *= -1.0f;
            d[2] *= -1.0f;
            body->ApplyTorque(d, p, RandomRange(0.6f, 0.8f));
        }
    }
    mgr->Explode(obj->world.t, m_fMaxRadius, this, 0);     // (also without a ray hit, as the original)
    if (m_pExplosionEffect) {
        utl::CloneObject(m_pExplosionEffect, obj->parent, (float (*)[3])obj->local.t);
        m_pExplosionEffect = 0;
    }
    if (m_pWaterEffect) {
        float p[3];
        p[0] = obj->local.t[0];
        p[2] = obj->local.t[2];
        p[1] = 0;
        utl::CloneObject(m_pWaterEffect, obj->parent, &p);
        m_pWaterEffect = 0;
    }
    if (obj->parent) {
        sController *so = FindController(0xA4AD6896, obj, false);
        if (so)
            { STAB_DO(if (*(CCellGrid **)((char *)so + 0x4C)) (*(CCellGrid **)((char *)so + 0x4C))->RemoveObject(obj)) STAB_ORIG((*(CCellGrid **)((char *)so + 0x4C))->RemoveObject(obj)) }   // COL-19: no grid before the static object's first Action
        STAB_DO(m_pOwner = 0; obj->parent->RemoveChild(obj, true, true); return true) STAB_ORIG(obj->parent->RemoveChild(obj, false, true))   // COL-03: deferred removal (not inside the traversal); m_pOwner = 0 marks it spent (Explode returns false)
    }
    return true;
}

// The hit callbacks (hit records of the collision code): the struck object is at +0x40 of a
// projectile hit record and at +0x38 of an impact record; it is cleared once it has exploded.
// FUNCTION: SH3COLLISIONS 0x100085a0
bool CExplossive::OnHit(char *hit)
{
    if (Explode(*(sObject **)(hit + 0x40))) {
        *(sObject **)(hit + 0x40) = 0;
        return true;
    }
    return false;
}

// FUNCTION: SH3COLLISIONS 0x100085d0
bool CExplossive::OnImpact(char *hit)
{
    if (Explode(*(sObject **)(hit + 0x38))) {
        *(sObject **)(hit + 0x38) = 0;
        return true;
    }
    return false;
}

// In-class and template members emitted with the vftables (bound by sh3match):
// FUNCTION: SH3COLLISIONS 0x10007fd0
// IExplosive::OnHit (= OnCollision, OnImpact)
// FUNCTION: SH3COLLISIONS 0x10008000
// TRuntime::IsKindOf
// FUNCTION: SH3COLLISIONS 0x10008030
// TRuntime::GetRuntimeClass
// FUNCTION: SH3COLLISIONS 0x10008040
// ??_G TRuntime
// FUNCTION: SH3COLLISIONS 0x10008090
// ??_GIExplosive
// FUNCTION: SH3COLLISIONS 0x10008170
// TRuntime::GetClassID
// FUNCTION: SH3COLLISIONS 0x10008180
// CExplossive::CExplossive
// FUNCTION: SH3COLLISIONS 0x100081d0
// ??_ECExplossive (IExplosive adjustor thunk)
// FUNCTION: SH3COLLISIONS 0x100081e0
// ??_GCInstanceProp
// FUNCTION: SH3COLLISIONS 0x10008200
// ??_GCExplossive
// FUNCTION: SH3COLLISIONS 0x10008540
// TRuntime::Clone
// FUNCTION: SH3COLLISIONS 0x10008570
// TRuntime::RuntimeClass::CreateInstance
