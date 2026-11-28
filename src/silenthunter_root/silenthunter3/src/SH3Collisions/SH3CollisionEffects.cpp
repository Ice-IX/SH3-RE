// SH3CollisionEffects.cpp - the "SH3CollisionEffects" runtime instance (SH3Collisions.act,
// 0x100098f0-0x1000a0cc; the image has no __FILE__ strings, so the file name is a reconstruction;
// the class name is attested by its runtime class).  It listens to the hits of its object (the
// game's event source, class 0x36261551 / message 0x95BC8D4) and launches the collision effects
// ("#Ship_Collision", "#Dust_underwater_ship", "#Dust_underwater") at the contact points.
// The effect slots of a colliding object (CCollisionFx, 0x100098f0-0x100099df) come first.
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/Utils.h"
#include "AmmoDamageInfo.h"
#include "../Stability/Stability.h"
#define SH3COLLISIONEFFECTS_CLASSID 0x3881EB39
#define EVENTSOURCE_CLASSID         0x36261551
#define MSG_GET_EVENTSOURCE         0x095BC8D4
#define EFFECTCTL_CLASSID           0xB056FA34      // the effect controller of an effect object
// HitDamage's second argument from OnCollision (HitDamage never reads it): the original passes 0; with the
// community-patch collision damage factor on, this SH3CollisionEffects (CPCollisions.cpp).
#ifdef SH3COLLISIONS_CP
#define CPCOL_SOURCE (g_cpColFactor ? (sRuntimeInstance *)this : 0)
#else
#define CPCOL_SOURCE 0
#endif

// The hit notifications of an object (as in Explossive.cpp).
class IExplosive
{
public:
    virtual ~IExplosive() {}
    virtual bool OnHit(char *hit) { return false; }
    virtual bool OnCollision(char *hit) { return false; }
    virtual bool OnImpact(char *hit) { return false; }
};

// What the controller of class 0x36261551 answers to message 0x95BC8D4.  // FITTED names
struct IEventSource
{
    virtual void vf0();
    virtual void AddListener(IExplosive *l);
    virtual void RemoveListener(IExplosive *l);
};

// The effect controller of an effect object (only the member used here).  // FITTED
struct CEffectCtl : public sController
{
    char  _pad40[0x60 - 0x40];
    float m_fDuration;              // +0x60
};

// The collision effect slots of a colliding object (at +0x74 of its owner).  // FITTED name
struct CCollisionFx
{
    sObject     *m_pObject;         // +0x00
    sAutoPointer m_pEffect;         // +0x04
    float        m_fTimer[3];       // +0x30  per effect: time until it may be launched again

    void Update(float dt);
    sObject *Launch(int effect, float (*pos)[3]);

    static sObject *s_pEffects[3];
    static sRuntimeClass *s_pLauncherClass;
};

// Views of ColisionableObject.h's records and controller (only the members used here).   // FITTED
struct CZoneState;
struct SRayHit
{
    float       m_vPoint[3];        // +0x00
    float       m_vLocal[3];        // +0x0C
    float       m_vNormal[3];       // +0x18
    float       m_vDir[3];          // +0x24
    float       m_vFrom[3];         // +0x30
    sObject    *m_pObject;          // +0x3C
    sObject    *m_pHit;             // +0x40
    void       *m_pSource;          // +0x44
    void       *m_pAmmo;            // +0x48
    float       m_fDamage;          // +0x4C
    CZoneState *m_pZone;            // +0x50
    void       *m_pZoneType;        // +0x54
    void       *m_pBody;            // +0x58
    void       *m_pColObj;          // +0x5C
};
class ColisionableObject
{
public:
    float HitDamage(sRuntimeInstance *ammo, sRuntimeInstance *source, SRayHit *hit, int type);   // 0x10003600
    void NotifyImpact(char *hit);                                       // 0x10004fa0
};
#define COL_OBJECT(c)   (*(sObject **)((char *)(c) + 0x2C))
#define COL_FX(c)       ((CCollisionFx *)((char *)(c) + 0x74))
#define COL_EFFECT(c)   ((sAutoPointer *)((char *)(c) + 0x78))
#define COL_BODY(c)     (*(char **)((char *)(c) + 0xC8))
#define COL_MASS(c)     (*(float *)(COL_BODY(c) + 0x58))
struct SColPairV
{
    ColisionableObject *m_pA, *m_pB;
    sObject *m_pObjA, *m_pObjB;
    float m_vNormal[3], m_vPointA[3], m_vPointB[3], m_vImpulse[3];
    float m_fEnergyA, m_fEnergyB;
};
struct STerrainHitV
{
    float m_vLocal[3], m_vPoint[3], m_vNormal[3];
    int   m_nCellX, m_nCellZ;
    float m_fEnergy;                // +0x2C
    void *m_pBody;                  // +0x30
    ColisionableObject *m_pObject;  // +0x34
};
class CZonesProps;
extern CZonesProps *g_pZonesProps;                  // SH3ZonesProps.cpp
void TransformPoint(float *r, float *tr, float *v); // ColisionableObject.cpp

class SH3CollisionEffects : public sRuntimeInstance, public IExplosive
{
public:
    sAutoPointer m_pObject;         // +0x1C

    SH3CollisionEffects(sRuntimeInstance **list, sObject *obj);
    SH3CollisionEffects(SH3CollisionEffects &other);
    virtual ~SH3CollisionEffects();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual bool OnHit(char *hit);
    virtual bool OnCollision(char *hit);
    virtual bool OnImpact(char *hit);
};

class SH3CollisionEffectsClass : public sRuntimeClass
{
public:
    SH3CollisionEffectsClass() : sRuntimeClass("SH3CollisionEffects", 0, (RuntimeCategory)1002) {}
    virtual unsigned int GetClassID() { return SH3COLLISIONEFFECTS_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new SH3CollisionEffects(list, (sObject *)id0);
    }
};

static char *s_szEffectNames[3] = { "#Ship_Collision", "#Dust_underwater_ship", "#Dust_underwater" };
sObject *CCollisionFx::s_pEffects[3] = { 0, 0, 0 };
sRuntimeClass *CCollisionFx::s_pLauncherClass = 0;
SH3CollisionEffectsClass g_SH3CollisionEffectsClass;

// Per-tick cool-down of the three effect slots (dt in seconds).
// FUNCTION: SH3COLLISIONS 0x100098f0
void CCollisionFx::Update(float dt)
{
    if (m_fTimer[0] > 0.0f)
        m_fTimer[0] -= dt;
    if (m_fTimer[1] > 0.0f)
        m_fTimer[1] -= dt;
    if (m_fTimer[2] > 0.0f)
        m_fTimer[2] -= dt;
}

// Clones effect template `effect` (0 ship collision, 1 underwater dust from a ship, 2 underwater
// dust) at `pos` under the object - but only once less than half of the effect's duration is
// left on that slot's timer, so continuous scraping does not spawn an effect every frame.
// FUNCTION: SH3COLLISIONS 0x10009950
sObject *CCollisionFx::Launch(int effect, float (*pos)[3])
{
    if (!m_pObject)
        return 0;
    if (effect >= 3 || !s_pEffects[effect])
        return 0;
    sObject *clone = 0;
    CEffectCtl *ctl = (CEffectCtl *)utl::FindCtl(s_pEffects[effect], EFFECTCTL_CLASSID, false);
    if (ctl && ctl->m_fDuration * 0.5f > m_fTimer[effect]) {
        clone = utl::CloneObject(s_pEffects[effect], m_pObject, pos);
        m_fTimer[effect] = ctl->m_fDuration;
    }
    return clone;
}

// FUNCTION: SH3COLLISIONS 0x100099e0
SH3CollisionEffects::SH3CollisionEffects(SH3CollisionEffects &other) : sRuntimeInstance(other)
{
    if (other.m_pObject.Get())
        m_pObject.Assign(other.m_pObject.Get(), 0, 0, 0);
}

// FUNCTION: SH3COLLISIONS 0x10009a40
unsigned int SH3CollisionEffects::GetClassID() { return SH3COLLISIONEFFECTS_CLASSID; }

// FUNCTION: SH3COLLISIONS 0x10009a50
bool SH3CollisionEffects::IsKindOf(unsigned int classID) { return classID == SH3COLLISIONEFFECTS_CLASSID || sRuntimeInstance::IsKindOf(classID); }

// FUNCTION: SH3COLLISIONS 0x10009a80
sRuntimeClass *SH3CollisionEffects::GetRuntimeClass() { return &g_SH3CollisionEffectsClass; }

// Projectile hits are not handled here: claims (returns true for) only hits without a source.
// FUNCTION: SH3COLLISIONS 0x10009a90
bool SH3CollisionEffects::OnHit(char *hit) { return *(int *)(hit + 0x44) ? false : true; }

// FUNCTION: SH3COLLISIONS 0x10009ab0
sRuntimeInstance *SH3CollisionEffects::Clone() { return new SH3CollisionEffects(*this); }

// Registers as hit listener with the scene's event source and looks the three effect templates
// up by name in the scene root's object library (+0xB4).
// FUNCTION: SH3COLLISIONS 0x10009ae0
SH3CollisionEffects::SH3CollisionEffects(sRuntimeInstance **list, sObject *obj) : sRuntimeInstance(list)
{
    CCollisionFx::s_pEffects[0] = 0;
    CCollisionFx::s_pEffects[1] = 0;
    CCollisionFx::s_pEffects[2] = 0;
    if (!obj)
        goto done;
    {
        sRuntimeInstance *ctl = obj->subObjects->FindByID(0, EVENTSOURCE_CLASSID, 0);
        if (ctl) {
            IEventSource *src = (IEventSource *)ctl->Message(MSG_GET_EVENTSOURCE, 0, 0);
            if (src) {
                m_pObject.Assign(obj, 0, 0, 0);
                src->AddListener(this);
            }
        }
        sObject *root = *(sObject **)((char *)obj + 0xB4);
        if (root) {
            for (int i = 0; i < 3; i++) {
                CCollisionFx::s_pEffects[i] = utl::FindSubObjectByName(root, s_szEffectNames[i]);
                if (!CCollisionFx::s_pEffects[i] && root->next)
                    Trace("There is no object with the name %s for collisions between ships effect!", s_szEffectNames[i]);
            }
        }
    }
done:
    CCollisionFx::s_pLauncherClass = sRuntimeClass::GetRuntimeClass("EffectLauncher");
}

// FUNCTION: SH3COLLISIONS 0x10009be0
SH3CollisionEffects::~SH3CollisionEffects()
{
    if (m_pObject.Get()) {
        sRuntimeInstance *ctl = ((sObject *)m_pObject.Get())->subObjects->FindByID(0, EVENTSOURCE_CLASSID, 0);
        if (ctl) {
            IEventSource *src = (IEventSource *)ctl->Message(MSG_GET_EVENTSOURCE, 0, 0);
            if (src)
                src->RemoveListener(this);
        }
    }
}

// FUNCTION: SH3COLLISIONS 0x10009c60
// The collision of two ships: both take the damage of the impact energy (an sAmmoDamageInfo on the
// stack) at their contact point, and the first without an effect launches the collision effect.
// The impact energy is the sum of both bodies' energies times the global collision factor of
// SH3ZonesProps (+0x44); each ship's damage (EF) is that energy times its body's mass value
// (+0x58 of the rigid body), applied as damage type 3 (collision) with a 0.1-0.5 splash radius
// and AP 0.  Hits below 0.1 hit points are ignored.
bool SH3CollisionEffects::OnCollision(char *hit_)
{
    sAmmoDamageInfo info(0);
    SColPairV *pair = (SColPairV *)hit_;
    ColisionableObject *a = pair->m_pA;
    ColisionableObject *b = pair->m_pB;
    STAB_RETV(!g_pZonesProps, false) float e = (pair->m_fEnergyB + pair->m_fEnergyA) * *(float *)((char *)g_pZonesProps + 0x44);   // COL-08: no Zones.cfg: no collision factor
    if (e < 0.0f)
        return false;
    SRayHit h;
    h.m_vDir[0] = 0;
    h.m_vDir[1] = 0;
    h.m_vDir[2] = 0;
    h.m_pZone = 0;
    h.m_pBody = 0;
    h.m_pHit = 0;
    h.m_pZoneType = 0;
    info.m_fAP = 0;
    info.m_fMinRadius = 0.1f;
    info.m_fMaxRadius = 0.5f;
    info.Randomize();
    if (COL_BODY(a) && COL_MASS(b) * e > 0.1f) {
        h.m_pHit = pair->m_pObjA;
        info.m_fEF = e * COL_MASS(a);
        h.m_vLocal[0] = pair->m_vPointA[0];
        h.m_pObject = COL_OBJECT(a);
        h.m_vLocal[1] = pair->m_vPointA[1];
        h.m_vLocal[2] = pair->m_vPointA[2];
        h.m_pColObj = a;
        TransformPoint(h.m_vPoint, &h.m_pObject->world.m[0][0], pair->m_vPointA);
        h.m_vFrom[0] = h.m_vPoint[0];
        h.m_vFrom[1] = h.m_vPoint[1];
        h.m_vFrom[2] = h.m_vPoint[2];
        a->HitDamage(&info, CPCOL_SOURCE, &h, 3);
    }
    if (COL_BODY(b) && (e = e * COL_MASS(b)) > 0.1f) {
        h.m_pHit = pair->m_pObjB;
        h.m_vLocal[0] = pair->m_vPointB[0];
        h.m_pObject = COL_OBJECT(b);
        h.m_vLocal[1] = pair->m_vPointB[1];
        h.m_vLocal[2] = pair->m_vPointB[2];
        h.m_pColObj = b;
        info.m_fEF = e;
        TransformPoint(h.m_vPoint, &h.m_pObject->world.m[0][0], pair->m_vPointB);
        h.m_vFrom[0] = h.m_vPoint[0];
        h.m_vFrom[1] = h.m_vPoint[1];
        h.m_vFrom[2] = h.m_vPoint[2];
        b->HitDamage(&info, CPCOL_SOURCE, &h, 3);
    }
    sAutoPointer *fx = COL_EFFECT(a);
    if (!fx->Get())
        fx->Assign(COL_FX(a)->Launch(0, (float (*)[3])pair->m_vPointA), 0, 0, 0);
    else {
        fx = COL_EFFECT(b);
        if (!fx->Get())
            fx->Assign(COL_FX(b)->Launch(0, (float (*)[3])pair->m_vPointB), 0, 0, 0);
    }
    return true;
}

// FUNCTION: SH3COLLISIONS 0x10009eb0
// The impact of an object on the terrain or the sea bed: the damage of the impact energy, then the
// dust effect (the second one under the player's own ship).
// Damage = 10 * impact energy * the body's mass value, with an AP one above the object's own
// armor (+0xB0), so grounding always penetrates.  Dust is raised only for energies above 1e5.
bool SH3CollisionEffects::OnImpact(char *hit_)
{
    sAmmoDamageInfo info(0);
    STerrainHitV *hit = (STerrainHitV *)hit_;
    ColisionableObject *col = hit->m_pObject;
    float e = hit->m_fEnergy * 10.0f;
    if (e < 0.0f)
        return false;
    SRayHit h;
    h.m_vDir[0] = hit->m_vNormal[0];     // A3-COL-01: the original stores the terrain normal in m_vDir (h+0x24, 0x10009f0e-21), which ZoneDamage reads as the debris impulse direction; m_vNormal stays unset as in the original (nothing reads it)
    h.m_vDir[1] = hit->m_vNormal[1];
    h.m_vDir[2] = hit->m_vNormal[2];
    h.m_pBody = hit->m_pBody;
    h.m_pZone = 0;
    h.m_pObject = COL_OBJECT((ColisionableObject *)h.m_pBody);
    h.m_pZoneType = 0;
    info.m_fMinRadius = 0.1f;
    info.m_fMaxRadius = 0.5f;
    info.m_fAP = *(float *)((char *)col + 0xB0) + 1.0f;
    h.m_pColObj = col;
    h.m_pHit = h.m_pObject;
    VectorInverseTransform(*(float (*)[3])h.m_vLocal, h.m_pObject->world, *(float (*)[3])hit->m_vPoint);
    struct SVec3 { float v[3]; };   // P7: the point copied as a whole (dword moves, as the original; no x87 round trip)
    *(SVec3 *)h.m_vPoint = *(SVec3 *)hit->m_vPoint;
    *(SVec3 *)h.m_vFrom = *(SVec3 *)hit->m_vPoint;
    info.Randomize();
    info.m_fEF = e * COL_MASS(col);
    if (COL_BODY(col) && info.m_fEF > 0.1f) {
        col->HitDamage(&info, 0, &h, 3);
        col->NotifyImpact(hit_);
    }
    if (e > 100000.0) {
        float p[3];
        VectorInverseTransform(p, h.m_pObject->world, *(float (*)[3])hit->m_vPoint);
        int effect = 1;
        if (m_pObject.Get() && *(sObject **)((char *)m_pObject.Get() + 0x7F8) == COL_OBJECT(col))
            effect = 2;
        COL_FX(col)->Launch(effect, &p);
    }
    return true;
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: SH3COLLISIONS 0x10009aa0
// ??_E adjustor thunk (IExplosive)
// FUNCTION: SH3COLLISIONS 0x1000a080
// SH3CollisionEffectsClass::CreateInstance
// FUNCTION: SH3COLLISIONS 0x1000a0b0
// ??_GSH3CollisionEffects
