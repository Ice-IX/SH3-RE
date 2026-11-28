// DamageEffects.cpp - the "DamageEffects" controller (SH3Collisions.act, 0x10005220-0x100079ef; the
// image has no __FILE__ strings, so the file name is a reconstruction; the class name is attested
// by its runtime class, "DamageEffects Action Controller.").  The damage of an object's zones
// (CZoneState, 0x68 bytes each, kept by SH3ZonesCtrl), its sinking and the network replication
// of the damage: the controller is itself the CDamageMessage it sends (base at +0x40) and an
// ISaveLoad (+0x74).  Debris creates it directly (Debris.cpp's CSinking).  The controller code was
// written in the eighth pass (FITTED member names; see re/docs/sh3collisions.md).
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/Utils.h"
#include <string.h>
#include <vector>
#include "SH3ColMessages.h"
#include "AmmoDamageInfo.h"
#include "../Stability/Stability.h"

STAB_SWITCH(FixZoneLinkRelink, 0)
#define DAMAGEEFFECTS_CLASSID   0x3697E86F
#define COLOBJECT_CLASSID       0x3420F55B
#define ZONES_CLASSID           0x1D477B17
#define REMAINS_CLASSID         0x3205B553      // ObjectRemains.cpp
#define EFFECTCTL_CLASSID       0x36BAFC7F      // the particle effect controller (another DLL)
#define MSG_COL_SETNET          0xF2127783      // ColisionableObject.h

class CZonesProps;
struct IExplosiveSink { virtual void Release(int) = 0; };    // FITTED
extern CZonesProps *g_pZonesProps;              // SH3ZonesProps.cpp

// Views of other TUs' classes (only the members used here).   // FITTED
class CZoneType { public: int GetCargo(int custom); };      // SH3ZonesProps.cpp (0x10010730)
class CObjectRemains { public: sObject *CreateRemains(); }; // ObjectRemains.cpp (0x100088f0)
struct SZoneEffectV { float m_fLevel; int m_nChance; sObject *m_pEffect; };
struct CZoneTypeV
{
    void *_vfptr;
    float m_fMultiplier;            // +0x04
    float m_fFlotation;             // +0x08
    float m_fFloodRate;             // +0x0C
    float m_f10;                    // +0x10
    float m_fWaterLimit;            // +0x14
    float m_f18;                    // +0x18
    float m_f1C;                    // +0x1C
    bool  m_b20;                    // +0x20
    float m_f24;                    // +0x24
    bool  m_bCritical;              // +0x28
    int   m_n2C;                    // +0x2C
    int   m_nCargo;                 // +0x30
    int   m_nLinkType;              // +0x34
    std::vector<SZoneEffectV> *m_pEffects;  // +0x38
    int   m_n3C;                    // +0x3C
    float m_f40;                    // +0x40
};
struct SCargoV { char _pad[0x10]; sObject *m_pEffect; float m_fFactor; };
struct SZonesPropsV
{
    char  _pad[0x30];
    CZoneTypeV *m_pTypes;           // +0x30
    int   m_n34;                    // +0x34
    SCargoV *m_pCargo;              // +0x38
    int   m_n3C;                    // +0x3C
    float m_fExplosion;             // +0x40
};
#define ZPROPS ((SZonesPropsV *)g_pZonesProps)

// A2-SIM-01: a zone type by index; with the fixes on, a type < 0 (-1: no type, the CZone default) gives
// SH3ZonesProps.cpp's default record instead of &m_pTypes[-1] (a read of the heap in front of the array).
void *StabNoZoneType();             // SH3ZonesProps.cpp
// A2-SIM-01: a zone type by index; with the fixes on, type -1 (no type) gives the neutral record of
// SH3ZonesProps.cpp StabNoZoneType (damage factor 0: the original's effect) instead of reading the heap in front of
// the array. Loaded data never gets here with type -1 (CZonesCtrl::Load removes those zones); see StabNoZoneType.
#define STAB_ZONETYPE(types, type) STAB_SEL((type) < 0 ? (CZoneTypeV *)StabNoZoneType() : &(types)[type], &(types)[type])

struct CZoneShape                   // SH3ZonesCtrl.h's CZone
{
    virtual ~CZoneShape() = 0;
    virtual void v1() = 0;
    virtual void SetCenter(float *c) = 0;
    virtual void Translate(float *v) = 0;
    virtual void Grow(float *v) = 0;
    virtual void SetExtents(float *v) = 0;
    virtual void SetHalfSize(float s, int axis) = 0;
    virtual float *GetCenter() = 0;                 // 7
    virtual float GetHalfSize(int axis) = 0;        // 8
    virtual void GetSize(float *out) = 0;           // 9
    virtual float Distance2(float *p, float *closest) = 0;  // 10
    int   m_nShape;                 // +0x04
    int   m_nType;                  // +0x08
    bool  m_bCollision;             // +0x0C
    float m_fArmor;                 // +0x10
    sRefTarget *m_pLinkTo;          // +0x14  "LinkTo" (a CInstanceProp: the linked object)
    sRefTarget *m_pLink;            // +0x18  (released by ~CZone)
    float m_vData[4];               // +0x1C  box min (or sphere centre, radius)
    float m_vMax[3];                // +0x28
};

// The damage state of a zone (0x68 bytes, vftable 0x1001a520; SH3ZonesCtrl keeps an array of them).
struct CZoneState                               // FITTED name
{
    CZoneState *m_pParent;          // +0x04  the zone it is linked to
    CZoneState **m_pLinks;          // +0x08
    int   m_nLinks;                 // +0x0C
    CZoneShape *m_pZone;            // +0x10
    float m_fLevel;                 // +0x14  damage [0..1]
    int   m_nType;                  // +0x18  damage type
    float m_fFlood;                 // +0x1C
    float m_fWater;                 // +0x20
    sAutoPointer m_Effect;          // +0x24
    sAutoPointer *m_pLinkObj;       // +0x50
    float m_fWaterDelta;            // +0x54
    float m_fWaterTimer;            // +0x58
    float m_fDelta;                 // +0x5C
    float m_fTimer;                 // +0x60
    int   m_nNextType;              // +0x64

    CZoneState();
    virtual CZoneTypeV *GetType();                  // 0
    virtual float GetFlood();                       // 1
    virtual float GetTimeToSink();                  // 2
    virtual float SetDamage(float damage, bool below, int type, float delay);  // 3
    ~CZoneState();
    void Unlink(CZoneState *z);
    void AddLink(CZoneState *z);
    __declspec(noinline) void LinkTo(CZoneState *z);     // FITTED: noinline (the original calls it from LinkZones)
    void Update(float dt, float *plane);
    void FindLinkObject(sObject *obj);
    void LinkZones(sObject *obj, Transform3D *tr);
};

// The three bytes of a zone in a CDamageMessage.   // FITTED
struct SZoneNet
{
    unsigned char m_nLevel, m_n1, m_nFlood;
    void Apply(CZoneState *z);
};

// The zones of an object (SH3ZonesCtrl.h's CZonesCtrl).   // FITTED view
struct CZonesMeshV { void *_vfptr; void *m_p04; void *m_p08; int m_n0C; int m_n10; char *m_pAll; int m_nAll; };
struct CZonesCtrlV : public sRefTarget
{   void *m_pSwitchVfptr;           // +0x28 (IRuntimeSwitch, the second base)
    CZonesMeshV *m_pMesh;           // +0x2C
    int   m_n30;                    // +0x30
    int   m_nCargo;                 // +0x34
    CZoneState *m_pStates;          // +0x38
    virtual int GetZoneCount() = 0; // 11
};

// The ColisionableObject controller (ColisionableObject.h; only what is used here).   // FITTED view
struct CColObjV : public sController
{
    char  _pad40[0x17C - 0x40];
    sController *m_pColMgr;         // +0x17C
};
struct CColMgrV : public sController
{
    virtual void Reset() = 0;
    virtual void Stop() = 0;
    virtual void Assign(void *, bool *, bool *) = 0;
    virtual void v14() = 0;
    virtual void v15() = 0;
    virtual void Explode(float *p, float radius, sRuntimeInstance *ammo, void *hit) = 0;   // 16
};
struct CHydroV : public sController
{
    virtual void v14() = 0;
    virtual void v15() = 0;
    virtual void v16() = 0;
    virtual void v17() = 0;
    virtual void v18() = 0;
    virtual void v19() = 0;
    virtual void v20() = 0;
    virtual void v21() = 0;
    virtual void Settle() = 0;                      // 22
    virtual void v23() = 0;
    virtual void v24() = 0;
    virtual void v25() = 0;
    virtual void v26() = 0;
    virtual void v27() = 0;
    virtual void v28() = 0;
    virtual void ApplyImpulse(float *imp, float *p) = 0;    // 29
};
struct CEffectCtlV : public sController
{   // (Start is slot 14, the first after sController's: [edx+0x38] in the original)
    virtual sRuntimeInstance *Start(void *zones, float *level, float threshold, int, float, int) = 0;   // 14
};

typedef int (*ZoneFn)(sObject *obj, CZoneState *zone, void *ctx);
sObject *SweepZones(sObject *obj, ZoneFn fn, void *ctx);            // SH3ZonesCtrl.cpp
void ReparentChildren(sObject *obj, sObject *parent);               // DamageMessages.cpp
void SetNetHierarchy(sObject *obj, bool set, bool breakable);       // ColisionableObject.cpp
float RandomRange(float min, float max);                            // AmmoDamageInfo.cpp
void TransformPoint(float *r, float *tr, float *v);                 // ColisionableObject.cpp

class ColisionableObject { public: void CreateDamage(sObject *obj, CZoneState *zone, float *dir); };

class DamageEffects : public sController, public CDamageMessage, public ISaveLoad
{
public:
    bool          m_bStarted;       // +0x78
    float         m_fSinkDepth;     // +0x7C
    float         m_fSinkSpeed;     // +0x80
    float         m_fFadeTime;      // +0x84
    float         m_fLastDepth;     // +0x88
    bool          m_bMaster;        // +0x8C
    sObject      *m_pRoot;          // +0x90
    CZonesCtrlV  *m_pZones;         // +0x94
    CObjectRemains *m_pRemains;     // +0x98
    float         m_vDir[3];        // +0x9C
    float        *m_pLevels;        // +0xA8
    int           m_nState;         // +0xAC
    int           m_nB0;            // +0xB0
    float         m_fSendTimer;     // +0xB4

    DamageEffects(sRuntimeInstance **list, unsigned int owner, int);
    DamageEffects(DamageEffects &other);
    virtual ~DamageEffects();
    virtual unsigned int GetClassID() { return DAMAGEEFFECTS_CLASSID; }
    virtual bool IsKindOf(unsigned int id);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone() { return new DamageEffects(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void *GetInterface(unsigned int iid, unsigned short role);
    virtual bool HandleMessage(IBaseObject *sender);
    virtual void ConfigObject(unsigned int cfg);
    virtual int InstantSave(IMessenger *messenger, char const *const file, char const *const name);

    void Explode(CZoneShape *zone);
    bool Sink(float *dir, CZonesCtrlV *zones);
    void StartEffect(CZoneState *zone, float *pos);
    int Flood(float dt);
};

class DamageEffectsClass : public CRuntimeProps
{
public:
    DamageEffectsClass()
    {
        ExportClass("DamageEffects", "DamageEffects Action Controller.", (RuntimeCategory)1000, 0);
    }
    virtual unsigned int GetClassID() { return DAMAGEEFFECTS_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int id1)
    {
        return new DamageEffects(list, id0, id1);
    }
};

sAutoPointer g_DamagePointer;                   // 0x10020398   // FITTED name and file
DamageEffectsClass g_DamageEffectsClass;        // 0x100203c4
static sRuntimeClass *s_pHydroClass;            // 0x10020390
static sRuntimeClass *s_pColObjectClass;        // 0x10020394

// The explosion record of Explode (.bss 0x100203e0).   // FITTED
struct SExplosionHit
{
    float m_vPoint[3];
    char  _pad0C[0x3C - 0x0C];
    void *m_pObject;                // +0x3C
    void *m_pHit;                   // +0x40
    void *m_pSource;                // +0x44
    int   m_n48;                    // +0x48
    int   m_n4C;                    // +0x4C
    int   m_pZone;                  // +0x50
    int   m_n54;                    // +0x54
    int   m_pBody;                  // +0x58
    int   m_pColObj;                // +0x5C
};
static SExplosionHit s_ExplosionHit;

// The context of the linked zones' damage (Flood).   // FITTED
struct SLinkCtx
{
    DamageEffects *m_pOwner;
    ColisionableObject *m_pCol;
    CZoneState *m_pZone;
};

// FUNCTION: SH3COLLISIONS 0x10005220
// Damages the zones linked to a flooded zone.   // FITTED name
static int DamageLinked(sObject *obj, CZoneState *zone, void *ctx_)
{
    SLinkCtx *ctx = (SLinkCtx *)ctx_;
    if (!ctx->m_pCol)
        return 0;
    if (zone->m_pParent == ctx->m_pZone) {
        zone->SetDamage(1.0f, obj->world.t[0] < 0.0f, ctx->m_pZone->m_nType, 0);
        ctx->m_pCol->CreateDamage(obj, zone, 0);
    }
    return (int)zone;       // (non-zero: SweepZones goes on; as CheckZone)
}

// FUNCTION: SH3COLLISIONS 0x100052a0
sRuntimeClass *DamageEffects::GetRuntimeClass() { return &g_DamageEffectsClass; }

// FUNCTION: SH3COLLISIONS 0x100052d0
void DamageEffects::ConfigObject(unsigned int cfg)
{
    m_bMaster = !(cfg & 1);
}

// FUNCTION: SH3COLLISIONS 0x10005300
// The first controller of a class in an object or its parents (render controllers first).  // FITTED name
sController *FindController(unsigned int id, sObject *obj, bool running)
{
    for (;;) {
        if (!obj)
            return 0;
        sController *c;
        for (c = *(sController **)&obj->_unk_0xa0; c; c = (sController *)c->next)
            if (c->IsKindOf(id)) {
                if (!running)
                    return c;
                if (c->running)
                    return c;
            }
        for (c = obj->controllers; c; c = (sController *)c->next)
            if (c->IsKindOf(id) && (!running || c->running))
                return c;
        obj = obj->parent;
    }
}

// FUNCTION: SH3COLLISIONS 0x10005380
void SZoneNet::Apply(CZoneState *z)
{
    z->SetDamage(m_nLevel * 0.003921569f - z->m_fLevel, false, z->m_nType, 0);
    z->m_fFlood = m_nFlood * 0.003921569f;
}

// The explosion of a zone's cargo: damages the objects around (SH3ColManager::Explode).
// Strength from the zone's volume: EF = 0.5 * volume * 1000 * cargo force multiplier (random
// 60%-140% of that per hit), AP 100; full damage within the zone's smallest half size, splash up
// to CargoExplosionRange * multiplier * sqrt(EF / 100) (approximate square root).  The cargo's
// explosion effect is spawned on top of the zone.
// FUNCTION: SH3COLLISIONS 0x100054b0
void DamageEffects::Explode(CZoneShape *zone)
{
    static sAmmoDamageInfo s_Info(0);
    CColObjV *col = (CColObjV *)FindController(COLOBJECT_CLASSID, (sObject *)target, true);
    void *ct;
    if (!col || !m_pRoot || !(ct = col->target))
        return;
    CColMgrV *mgr = *(CColMgrV **)((char *)m_pRoot + 0x818);    // the collision manager the explosion goes to
    if (!mgr)
        return;
    SCargoV *cargo = &ZPROPS->m_pCargo[((CZoneType *)STAB_ZONETYPE(ZPROPS->m_pTypes, zone->m_nType))->GetCargo(m_pZones->m_nCargo)];   // A2-SIM-01: type -1
    float size[3];
    zone->GetSize(size);
    s_Info.m_n34 = 1;
    s_Info.m_fAP = 100.0f;
    float ef = size[2] * size[1] * size[0] * 1000.0f; ef *= cargo->m_fFactor; s_Info.m_fEF = ef * 0.5f;
    s_Info.m_fMinEF = s_Info.m_fEF * 0.6f;
    s_Info.m_fMaxEF = s_Info.m_fEF * 1.4f;
    // the smallest half size (a min macro: the inner min is evaluated again for the result)
#define ZMIN(a, b) ((a) < (b) ? (a) : (b))
    s_Info.m_fMinRadius = ZMIN(ZMIN(zone->GetHalfSize(0), zone->GetHalfSize(1)), zone->GetHalfSize(2));
#undef ZMIN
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
    float e = s_Info.m_fEF * 0.01f;
    *(unsigned int *)&e = (*(unsigned int *)&e >> 1) + 0x1FBC4B00;
    s_Info.m_fMaxRadius = ZPROPS->m_fExplosion * cargo->m_fFactor * e;
    float p[3];
    if (cargo->m_pEffect) {
        float *c = zone->GetCenter();
        p[0] = c[0];
        p[1] = c[1];
        p[2] = c[2]; p[1] += zone->GetHalfSize(1);
        utl::CloneObject(cargo->m_pEffect, (sObject *)target, &p);
    }
    float *c = zone->GetCenter();
    p[0] = c[0];
    p[1] = c[1];
    p[2] = c[2];
    TransformPoint(p, &((sObject *)target)->world.m[0][0], p);
    s_ExplosionHit.m_pSource = 0;
    s_ExplosionHit.m_pColObj = (int)col;
    s_ExplosionHit.m_pZone = 0;
    s_ExplosionHit.m_pBody = 0;
    s_ExplosionHit.m_pObject = ct;
    s_ExplosionHit.m_pHit = target;
    s_ExplosionHit.m_n54 = 0;
    s_ExplosionHit.m_vPoint[0] = p[0];
    s_ExplosionHit.m_vPoint[1] = p[1];
    s_ExplosionHit.m_vPoint[2] = p[2];
    mgr->Explode(s_ExplosionHit.m_vPoint, s_Info.m_fMaxRadius, (sRuntimeInstance *)&s_Info, 0);

}

// Sinks the object: frees it from its parent ship, gives it a hydro and a collision controller.
// Used for a destroyed part with its own zones (a gun, a mast, a deck house): it is moved up to
// the nearest ancestor of kind 9 (the sSector it is in), gets floating physics with a random mass (300-500, scaled) and
// is thrown up by an impulse of 2500-5000 plus the hit direction (clamped to 6000), applied at a
// point near the centre of its box so it tumbles; its visible geometric children are dropped.
// FUNCTION: SH3COLLISIONS 0x10005780
bool DamageEffects::Sink(float *dir, CZonesCtrlV *zones)
{
    sObject *obj = (sObject *)target;
    if (!zones->m_pMesh->m_pAll || !s_pColObjectClass || !s_pHydroClass)
        return false;
    ReparentChildren(obj, obj->parent);
    sObject *p;
    for (p = obj->parent; p; p = p->parent)
        if (p->IsKindOf(9))
            break;
    if (!p)
        return false;
    obj->ChangeParent(p, true);
    sRuntimeInstance **list = s_pHydroClass->category == 1001 ? (sRuntimeInstance **)&obj->_unk_0xa0 : (sRuntimeInstance **)&obj->controllers;
    if (!(*list)->FindByID(0, ((sRuntimeInstance *)s_pHydroClass)->GetClassID(), 0)) {
        int *h = (int *)s_pHydroClass->CreateInstance(list, (unsigned int)m_pRoot, 0);
        ((sAutoList *)(h + 0x6F))->Remove();
        ((sController *)h)->Assign(obj, 0, 0);
        ((sController *)h)->Reset();
        float mass = RandomRange(300.0f, 500.0f);
        h[0xA5] = 4;
        ((float *)h)[0x5F] = mass * 0.0009842064f;
        ((float *)h)[0x61] = 0.5f;
        h[0x60] = 0;
        for (int i = 0; i < 2; i++) {
            float *d = (float *)(h + i * 5 + 0x65);
            for (int k = 0; k < 3; k++)
                d[2 + k] = (float)(0.05f * (Random32() * 2.3283064365386963e-10)) + 0.05f;
            if (i == 0)
                d[0] = ((float *)h)[0x5F] * 0.25f;
            else
                d[0] = ((float *)h)[0x5F] * 0.5f;
        }
        ((CHydroV *)h)->Settle();
        float *s = (float *)(h + 0x17);
        for (int n = 3; n; n--, s += 4)
            *s *= 0.5f;
        *(bool *)(h + 0x10) = true;
        float r = (float)(Random32() * 2.3283064365386963e-10);
        float imp[3];
        imp[0] = 0;
        imp[1] = (float)(r * 500.0) * 5.0f + 2500.0f;
        imp[2] = 0;
        float c[3];
        sGeometry *g = obj->geometry;
        if (g) {
            c[0] = g->bboxMax[0] * 0.5f + g->bboxMin[0];
            c[1] = g->bboxMax[1] * 0.5f + g->bboxMin[1];
            c[2] = g->bboxMax[2] * 0.5f + g->bboxMin[2];
            for (int k = 0; k < 3; k++)
                c[k] = (float)(0.2f * (Random32() * 2.3283064365386963e-10)) - 0.1f + c[k];
        } else {
            c[2] = 0;
            c[1] = 0;
            c[0] = 0;
        }
        c[0] -= ((float *)h)[0x20]; c[1] -= ((float *)h)[0x21]; c[2] -= ((float *)h)[0x22];
        c[0] *= 10.0f; c[1] *= 10.0f;
        c[2] *= 10.0f;
        if (dir) {
            imp[0] += dir[0];
            imp[1] += dir[1];
            imp[2] += dir[2];
            float l = imp[0] * imp[0] + imp[1] * imp[1] + imp[2] * imp[2];
            if (l > 3.6e7f) {   // clamp to 6000: inverse square root with one Newton step (0x10005ab3..)
                float y = l; *(int *)&y = 0x5F3485BD - (*(int *)&y >> 1);
                float k = (1.5f - y * y * l * 0.5f) * y * 6000.0f;
                imp[0] *= k; imp[1] *= k;
                imp[2] *= k;
            }
        }
        ((CHydroV *)h)->ApplyImpulse(imp, c);
    }
    list = s_pColObjectClass->category == 1001 ? (sRuntimeInstance **)&obj->_unk_0xa0 : (sRuntimeInstance **)&obj->controllers;
    if (!(*list)->FindByID(0, ((sRuntimeInstance *)s_pColObjectClass)->GetClassID(), 0)) {
        sController *c = (sController *)s_pColObjectClass->CreateInstance(list, (unsigned int)m_pRoot, 0);
        c->Assign(obj, 0, 0);
        c->Reset();
        c->Action(0);
    }
    for (sObject *ch = obj->child; ch;) {
        sObject *next = ch->sibling;
        if (ch->geometry && ch->visible)
            obj->RemoveChild(ch, false, true);
        ch = next;
    }
    return true;
}

// FUNCTION: SH3COLLISIONS 0x10005bd0
int DamageEffects::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == MSG_COL_SETNET) {
        bool *net = (bool *)p1;
        if (!net[1]) {
            MsgNet::GetDefaultIDManager()->ReleaseID(m_ID);
            m_ID.SetNil();
        } else if (!m_nState) {
            m_bMaster = net[0];
            if (m_ID.IsNil())
                m_ID = MsgNet::GetDefaultIDManager()->RegisterObject(static_cast<IBaseObject *>(this));
        }
    }
    return sController::Message(msg, p1, p2);
}

// FUNCTION: SH3COLLISIONS 0x10005c70
void *DamageEffects::GetInterface(unsigned int iid, unsigned short role)
{
    if (iid == 0xDC4D7B64) {
        if (this)
            return static_cast<ISaveLoad *>(this);
        return 0;
    }
    return CDamageMessage::GetInterface(iid, role);     // (inlined: its own null test of the message base)
}

// FUNCTION: SH3COLLISIONS 0x10005cb0
void CDamageMessage::SetStates(unsigned char n)
{
    if (m_pStates)
        EngFree(m_pStates);
    m_nStates = n;
    m_pStates = (unsigned char *)EngAlloc(n * 3, 0, 0);
    memset(m_pStates, 0, m_nStates * 3);
}

// A received zone-state message (from the machine that owns the object): every zone takes the
// sent damage level and flooding (bytes 0..255 = 0..1).
// FUNCTION: SH3COLLISIONS 0x10005e60
bool CDamageMessage::OnReceive(IMessenger *messenger)
{
    DamageEffects *de = m_pOwner;
    if (de) {
        STAB_RETV(!de->m_bStarted && (!de->target || !((sObject *)de->target)->subObjects || !((sObject *)de->target)->subObjects->FindByID(0, ZONES_CLASSID, 0) || !g_pZonesProps), true) if (!de->running) {   // COL-07: Action(0) would delete the controller
            de->running = true;
            de->Action(0);
        }
        if (m_pOwner->m_pZones) {
            for (int i = 0; i < m_pOwner->m_pZones->GetZoneCount(); i++)
                if (i < m_nStates)
                    ((SZoneNet *)(m_pStates + i * 3))->Apply(&m_pOwner->m_pZones->m_pStates[i]);
        }
    }
    return true;
}

// FUNCTION: SH3COLLISIONS 0x10005ff0
DamageEffects::DamageEffects(sRuntimeInstance **list, unsigned int owner, int) : sController(list), CDamageMessage(true)
{
    m_bStarted = false;
    m_nState = 0;
    m_pZones = 0;
    m_pLevels = 0;
    m_pRemains = 0;
    m_pRoot = (sObject *)owner;
    m_fSinkDepth = 0;
    m_fSinkSpeed = 0;
    m_bMaster = true;
    m_fFadeTime = 0;
    m_fLastDepth = 0;
    m_vDir[2] = 0;
    m_vDir[1] = 0;
    m_vDir[0] = 0;
    m_nB0 = 0;
    m_fSendTimer = 0;
    if (!s_pColObjectClass)
        s_pColObjectClass = sRuntimeClass::GetRuntimeClass("ColisionableObject");
    if (!s_pHydroClass)
        s_pHydroClass = sRuntimeClass::GetRuntimeClass("obj_Hydro");
    m_Flags |= 4;
    m_pOwner = this;
}

// FUNCTION: SH3COLLISIONS 0x10006110
bool DamageEffects::IsKindOf(unsigned int id)
{
    return id == DAMAGEEFFECTS_CLASSID || sController::IsKindOf(id);
}

// FUNCTION: SH3COLLISIONS 0x10006170
DamageEffects::DamageEffects(DamageEffects &other) : sController(other), CDamageMessage(true)
{
    m_bStarted = false;
    m_nState = 0;
    m_pZones = 0;
    m_pLevels = 0;
    m_pRemains = 0;
    m_pRoot = other.m_pRoot;
    m_fSinkDepth = other.m_fSinkDepth;
    m_fSinkSpeed = other.m_fSinkSpeed;
    m_fFadeTime = 0;
    m_fLastDepth = 0;
    m_bMaster = other.m_bMaster;
    m_vDir[2] = 0;
    m_vDir[1] = 0;
    m_vDir[0] = 0;
    m_Flags |= 4;
    m_nB0 = 0;
    m_fSendTimer = 0;
    m_pOwner = this;
}

// FUNCTION: SH3COLLISIONS 0x10006260
DamageEffects::~DamageEffects()
{
    if (m_pLevels)
        EngFree(m_pLevels);
    if (m_pZones) {
        for (int i = 0; i < m_pZones->GetZoneCount(); i++) {
            sRefTarget *e = m_pZones->m_pStates[i].m_Effect.Get();
            if (e) {
                CEffectCtlV *ctl = (CEffectCtlV *)e->controllers->FindByID(0, EFFECTCTL_CLASSID, 0);
                if (ctl)
                    ctl->Start(0, 0, 0, 1, 1.0f, 0);
            }
        }
    }
    m_ID.IsNil();
    // (the CDamageMessage base's destructor frees m_pStates, after ~ISaveLoad, as the original's;
    //  callcheck 2026-11-24: before, only this destructor freed it and every other CDamageMessage leaked)
}

// FUNCTION: SH3COLLISIONS 0x100063a0
int DamageEffects::InstantSave(IMessenger *messenger, char const *const file, char const *const name)
{
    if (m_bStarted) {
        CSaveDamageMessage *msg = new CSaveDamageMessage(false);
        msg->m_To = m_ID;
        messenger->Post(msg, 0, 0);
    }
    return 1;
}

// FUNCTION: SH3COLLISIONS 0x10006480
// Starts the damage effect of a zone at its level (the strongest effect of the zone type under it).
void DamageEffects::StartEffect(CZoneState *zone, float *pos)
{
    float level = zone->m_fLevel;
    if (level < 0.0f)
        return;
    sRefTarget *cur = zone->m_Effect.Get();
    std::vector<SZoneEffectV> *fx = zone->GetType()->m_pEffects;
    if (!fx->size())
        return;
    float best = 0;
    unsigned int found = 0xFFFFFFFF;
    for (unsigned int i = 0; i < fx->size(); i++)
        if ((*fx)[i].m_fLevel <= zone->m_fLevel && best < (*fx)[i].m_fLevel) {
            best = (*fx)[i].m_fLevel;
            found = i;
        }
    sObject *obj = (sObject *)target;
    if (found == 0xFFFFFFFF) {
        if (cur)
            ReparentChildren((sObject *)cur, obj);
        return;
    }
    if (cur) {
        if (*(sObject **)&cur->ID[0] == (*fx)[found].m_pEffect)
            return;
        ReparentChildren((sObject *)cur, obj);
    }
    float p[3];
    if (!pos) {
        float hz = zone->m_pZone->GetHalfSize(2);
        float hy = zone->m_pZone->GetHalfSize(1);
        float hx = zone->m_pZone->GetHalfSize(0);
        p[0] = RandomRange(-hx, hx);
        p[1] = hy;
        p[2] = RandomRange(-hz, hz);
        float *c = zone->m_pZone->GetCenter();
        p[0] += c[0];
        p[1] += c[1];
        p[2] += c[2];
    } else {
        p[0] = pos[0];
        p[1] = pos[1];
        p[2] = pos[2];
    }
    sObject *clone = utl::CloneObject((*fx)[found].m_pEffect, obj, &p);
    if (!clone)
        return;
    clone->ID[0] = (unsigned int)(*fx)[found].m_pEffect;
    zone->m_Effect.Assign(clone, 0, 0, 0);
    CEffectCtlV *ctl = (CEffectCtlV *)clone->controllers->FindByID(0, EFFECTCTL_CLASSID, 0);
    if (!ctl)
        return;
    ctl->Start(m_pZones, &zone->m_fLevel, best, 1, 1.0f, 0);
}

// Network messages for this damaged object: 0x4B the part broke off (sink it with the sender's
// seed and hit direction), 0x4C the part was destroyed in place (remains), 0x52 zone n exploded,
// 0x53 saved damage (nothing to do).
// FUNCTION: SH3COLLISIONS 0x100066c0
bool DamageEffects::HandleMessage(IBaseObject *sender)
{
    sObject *obj = (sObject *)target;
    if (!sender)
        return false;
    STAB_DO(if (!m_bStarted && (!obj || !obj->subObjects || !obj->subObjects->FindByID(0, ZONES_CLASSID, 0) || !g_pZonesProps)) { running = true; return false; }) if (!running || !m_bStarted) {   // COL-07: Action(0) would delete the controller; the next tick does
        running = true;
        Action(0);
    }
    switch (sender->GetObjectType()) {
    case 0x4B: {
        CDamageObjMessage *msg = (CDamageObjMessage *)sender;
        m_nB0 = msg->m_nObject;
        RandomSeed(msg->m_nObject);
        m_vDir[0] = *(float *)&msg->m_Pos.a;
        m_vDir[1] = *(float *)&msg->m_Pos.b;
        m_vDir[2] = *(float *)&msg->m_Pos.c;
        if (!Sink(m_vDir, m_pZones))
            Trace(" NET: Object %s couldn't create collisionable", obj->name ? obj->name : "NULL");
        m_nState = 3;
        m_fFadeTime = RandomRange(20.0f, 30.0f);
        SetNetHierarchy(obj, false, m_bMaster);
        return true;
    }
    case 0x4C:
        if (m_pRemains) {
            m_fSinkDepth = 0;
            m_pRemains->CreateRemains();
        }
        m_nState = 2;
        SetNetHierarchy(obj, false, m_bMaster);
        return true;
    case 0x52: {
        unsigned int i = ((CExplosionMessage *)sender)->m_nType;
        if ((int)i >= m_pZones->GetZoneCount()) {
            Trace("NET: Invalid compartiment %d received by DamageEffects", i, obj->name ? obj->name : "NULL");
            return false;
        }
        CZoneState *z = &m_pZones->m_pStates[i];
        z->m_fLevel = 1.0f;
        Explode(z->m_pZone);
        StartEffect(z, 0);
    }
    case 0x53:
        return true;
    default:
        Trace("NET: Invalid message %d received by DamageEffects", sender->GetObjectType());
        break;
    }
    return false;
}

// Floods the zones; a zone at full damage explodes its cargo, starts its effect and floods its links.
// Per tick and zone: CZoneState::Update (flooding against the water plane of the object), the
// damage effect when the level changed, and for a destroyed (level 1) zone: the cargo explosion
// (ammo/fuel; on the master machine only, mirrored by CExplosionMessage), full damage to the
// zones linked to it, and its "LinkTo" object moved under this object.  Returns 1 when a
// critical zone (or one of an object with ObjectRemains) is destroyed: the object must go.
// Every 5 s (m_fSendTimer) the zone levels are packed into this CDamageMessage.
// FUNCTION: SH3COLLISIONS 0x10006870
int DamageEffects::Flood(float dt)
{
    sObject *obj = (sObject *)target;
    unsigned int i = 0;
    if (m_pZones->GetZoneCount() > 0) {
        int off = 0;
        do {
            float plane[4];
            plane[0] = -obj->world.m[1][0];
            CZoneState *z = (CZoneState *)((char *)m_pZones->m_pStates + off);
            plane[1] = -obj->world.m[1][1];
            plane[2] = -obj->world.m[1][2];
            plane[3] = -obj->world.t[1];
            CZoneTypeV *t = STAB_ZONETYPE(ZPROPS->m_pTypes, z->m_pZone->m_nType);   // A2-SIM-01: type -1
            z->Update(dt, plane);
            if (m_pLevels[i] != z->m_fLevel) {
                if (z->m_fLevel < 1.0f || ((CZoneType *)t)->GetCargo(m_pZones->m_nCargo) < 1)
                    StartEffect(z, 0);
                else if (m_bMaster) {
                    Explode(z->m_pZone);
                    StartEffect(z, 0);
                    if (!m_ID.IsNil()) {
                        CExplosionMessage *msg = (CExplosionMessage *)IObjectCreator::Create(0x52);
                        msg->m_bStatic = false;
                        msg->m_To = m_ID;
                        msg->m_nType = (unsigned char)i;
                        MsgNet::GetDefaultMessenger()->Post(static_cast<IMessage *>(msg), 0, 0);
                    }
                }
                m_pLevels[i] = z->m_fLevel;
                if (z->m_fLevel >= 1.0f && z->m_nLinks) {
                    SLinkCtx ctx;
                    ctx.m_pCol = (ColisionableObject *)FindController(COLOBJECT_CLASSID, (sObject *)target, true);
                    ctx.m_pOwner = this;
                    ctx.m_pZone = z;
                    SweepZones(obj, DamageLinked, &ctx);
                }
            }
            if (m_fSendTimer < 0.0f && (unsigned char)i <= 0x7F) {
                unsigned char *s = m_pStates + (i & 0xFF) * 3;
                s[0] = (unsigned char)(int)(z->m_fLevel * 255.0f);
                s[2] = (unsigned char)(int)(z->m_fFlood * 255.0f);
            }
            if (m_bMaster && z->m_fLevel >= 1.0f) {
                if (t->m_bCritical || m_pRemains)
                    m_nState = 1;
                if (z->m_pLinkObj && z->m_pLinkObj->Get() && ((sObject *)z->m_pLinkObj->Get())->parent != obj) {
                    sRefTarget *next = obj->sibling;
                    if (z->m_pLinkObj->Get() == next)
                        Trace("Cannot link the object %s to %s because the first is the next brother of second",
                            next->name, obj->name);
                    else
                        ((sObject *)z->m_pLinkObj->Get())->ChangeParent(obj, true);
                }
            }
            off += 0x68;
            i++;
        } while ((int)i < m_pZones->GetZoneCount());
    }
    return m_nState;
}

// The damage controller's tick.  m_nState: 0 damaged but intact (flood the zones), 1 destroyed
// (decided by Flood), 2 sinking in place: the object slides down by half its height (speed grows
// by 0.98/s up to 0.6/s) and is then removed, 3 broken off and floating: a water splash is
// spawned whenever its lowest collision zone crosses the surface, and it fades out during the last
// 5 s of its 20-30 s life.  A destroyed object is broken off when it can float (Sink succeeds),
// otherwise it sinks in place (leaving its remains); the decision is sent to the other machines.
// FUNCTION: SH3COLLISIONS 0x10006b30
void DamageEffects::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!m_bStarted) {
        if (obj) {
            if (obj->geometry)
                m_fSinkDepth = (obj->geometry->bboxMax[1] - obj->geometry->bboxMin[1]) * 0.5f;
            m_pZones = obj->subObjects ? (CZonesCtrlV *)obj->subObjects->FindByID(0, ZONES_CLASSID, 0) : 0;
        }
        if (!m_pZones || !obj || !g_pZonesProps) {
            sAutoList::Remove();
            sRefTarget::DeleteMe();
            return;
        }
        unsigned int n = m_pZones->GetZoneCount();
        if (n) {
            m_pLevels = new float[n];
            memset(m_pLevels, 0, n * 4);
        }
        if (!m_pRoot) {
            m_pRoot = obj;
            while (m_pRoot->parent)
                m_pRoot = m_pRoot->parent;
        }
        m_pRemains = (CObjectRemains *)obj->subObjects->FindByID(0, REMAINS_CLASSID, 0);
        if (!g_DamagePointer.Get() && m_pRoot->IsKindOf(0x775ABC28))
            g_DamagePointer.Assign(((sRefTarget *)*(sRefTarget **)(*(char **)((char *)m_pRoot + 0xB4) + 0x30))->FindByName("&debris_water_explosion"), 0, 0, 0);
        SetStates(STAB_SEL((unsigned char)(n >= 256 && (n & 0xFF) < 128 ? 128 : n), (unsigned char)n)); STAB_DO(m_nStates = (unsigned char)n)   // COL-05: Flood writes up to state 127 (byte 383); the wire count stays n & 0xFF
        m_bStarted = true;
    }
    if (m_bMaster)
        m_fSendTimer -= dt;
    int state = m_nState;
    if (state) {
        if (state == 2) {
            if (m_fSinkDepth == 0.0f) {
                ReparentChildren(obj, obj->parent);
            } else {
                if (m_fSinkDepth <= 0.0f)
                    return;
                float v = dt * 0.98f + m_fSinkSpeed;
                m_fSinkSpeed = v;
                if (v > 0.6f)
                    m_fSinkSpeed = 0.6f;
                float d = dt * m_fSinkSpeed;
                float s = m_fSinkDepth - d;
                m_fSinkDepth = s;
                if (s < 0.0f)
                    m_fSinkDepth = 0;
                obj->world.t[1] -= d;
                VectorInverseTransform(*(float (*)[3])obj->local.t, obj->parent->world, *(float (*)[3])obj->world.t);
                obj->local.flag = true;     // (the local transform changed: the original marks local)
                return;
            }
        } else {
            if (state != 3)
                goto send;
            if (m_fFadeTime <= 0.0f)
                return;
            if (g_DamagePointer.Get()) {
                float ux = obj->world.m[1][1];
                float uy = obj->world.m[1][0];
                float uz = obj->world.m[1][2];
                float ty = obj->world.t[1];
                float low = 3.4028235e+38f;
                CZonesMeshV *mesh = m_pZones->m_pMesh;
                for (int i = 0; i < mesh->m_nAll; i++) {
                    float *c = ((CZoneShape *)(mesh->m_pAll + i * 0x2C))->GetCenter();
                    float h = uy * c[0] + ux * c[1] + uz * c[2] + ty;
                    if (h < low)
                        low = h;
                    mesh = m_pZones->m_pMesh;
                }
                if (low * m_fLastDepth < 0.0f)
                    utl::CloneObject((sObject *)g_DamagePointer.Get(), obj->parent, (float (*)[3])obj->local.t);
                m_fLastDepth = low;
            }
            float t = m_fFadeTime - dt;
            m_fFadeTime = t;
            if (t >= 0.0f) {
                if (t < 5.0f)
                    utl::FadeObject(obj, t * 0.2f);
                return;
            }
        }
        obj->parent->RemoveChild(obj, true, true);
        return;
    }
    if (Flood(dt) == 1 && m_bMaster) {
        unsigned int seed = Random32();
        if (!Sink(m_vDir, m_pZones)) {
            m_nState = 2;
            if (m_pRemains) {
                m_fSinkDepth = 0;
                m_pRemains->CreateRemains();
            }
            if (!m_ID.IsNil()) {
                CDamageObjMessage2 *msg = (CDamageObjMessage2 *)IObjectCreator::Create(0x4C);
                msg->m_bStatic = false;
                msg->m_To = m_ID;
                MsgNet::GetDefaultMessenger()->Post(static_cast<IMessage *>(msg), 0, 0);
            }
        } else {
            m_nState = 3;
            m_fFadeTime = RandomRange(20.0f, 30.0f);
            m_fSinkDepth = -1.0f;
            if (!m_ID.IsNil()) {
                CDamageObjMessage *msg = (CDamageObjMessage *)IObjectCreator::Create(0x4B);
                msg->m_bStatic = false;
                msg->m_To = m_ID;
                msg->m_nObject = seed;
                msg->m_Pos.a = *(int *)&m_vDir[0];
                msg->m_Pos.b = *(int *)&m_vDir[1];
                msg->m_Pos.c = *(int *)&m_vDir[2];
                MsgNet::GetDefaultMessenger()->Post(static_cast<IMessage *>(msg), 0, 0);
            }
        }
        SetNetHierarchy(obj, false, m_bMaster);
    }
send:
    if (m_fSendTimer < 0.0f && !m_nState) {
        if (!m_ID.IsNil())
            MsgNet::GetDefaultMessenger()->Post(static_cast<IMessage *>(this), 0, 0);
        m_fSendTimer += 5.0f;
    }
}

// FUNCTION: SH3COLLISIONS 0x10007090
CZoneState::CZoneState()
{
    m_pParent = 0;
    m_pLinks = 0;
    m_nLinks = 0;
    m_pZone = 0;
    m_fLevel = 0;
    m_nType = 0;
    m_fFlood = 0;
    m_fWater = 0;
    m_pLinkObj = 0;
    m_fWaterDelta = 0;
    m_fWaterTimer = 0;
    m_fDelta = 0;
    m_fTimer = 0;
    m_nNextType = 0;
}

// FUNCTION: SH3COLLISIONS 0x100070e0
void CZoneState::Unlink(CZoneState *z)
{
    for (int i = 0; i < m_nLinks; i++)
        if (z == m_pLinks[i]) {
            m_pLinks[i] = 0;
            return;
        }
}

// Adds damage to the zone (in zone units: 1.0 = destroyed) and returns the excess beyond 1.
// `below`: the hit is under water, so the same amount also goes into m_fWater (the size of the
// leak).  With a delay (seconds) the damage and the leak are queued and applied by Update when
// the timer runs out (several queued hits keep the shortest delay) - this staggers the damage of
// an explosion by the distance of each zone.
// FUNCTION: SH3COLLISIONS 0x10007120
float CZoneState::SetDamage(float damage, bool below, int type, float delay)
{
    float rest = 0.0f;
    if (delay == 0.0f) {
        if (below) {
            float w = damage + m_fWater;
            m_fWater = w;
            if (w > 1.0f)
                m_fWater = 1.0f;
            else if (w < 0.0f)
                m_fWater = 0;
        }
        damage += m_fLevel;
        m_fLevel = damage;
        if (damage > 1.0f) {
            m_fLevel = 1.0f;
            m_nType = type;
            return damage - 1.0f;
        }
        if (damage < 0.0f) {
            m_fLevel = 0;
            rest = damage;
        }
        m_nType = type;
        return rest;
    }
    if (m_fLevel < 1.0f) {
        // (the full zone returns the damage, below)
    if (below) {
        m_fWaterDelta = damage + m_fWaterDelta;
        float t = delay;
        if (m_fWaterTimer != 0.0f && m_fWaterTimer < delay)
            t = m_fWaterTimer;
        m_fWaterTimer = t;
    }
    float l = m_fDelta + m_fLevel;
    if (l > 1.0f)
        l = 1.0f;
    if (l + damage > 1.0f)          // V-02 (audit 3): the original's sense (0x10007255 fcom 1.0 / test ah,0x41 / jne -> 0): a NaN sum returns 0, not NaN
        rest = l + damage - 1.0f;
    else
        rest = 0.0f;
    m_fDelta = damage + m_fDelta;
    float t2 = delay; if (m_fTimer != 0.0f && m_fTimer < delay) t2 = m_fTimer;
    m_fTimer = t2;
    m_nNextType = type; return rest;
    } return damage;
}

// Seconds until the zone is completely flooded at its current leak rate, -1 if it does not flood.
// FUNCTION: SH3COLLISIONS 0x100072d0
float CZoneState::GetTimeToSink()
{
    CZoneTypeV *t = STAB_ZONETYPE(ZPROPS->m_pTypes, m_pZone->m_nType);   // A2-SIM-01: type -1
    float f = GetFlood();
    if (t->m_fFlotation > 0.0f && f > 0.0f && t->m_fFloodRate > 0.0f) {
        float fl = m_fFlood < 1.0f ? m_fFlood : 1.0f;
        return (1.0f - fl) / (f * t->m_fFloodRate);
        //
    }
    return -1.0f;
}

// FUNCTION: SH3COLLISIONS 0x10007370
// The corner of a box on the side a direction points to.   // FITTED name
void BoxCorner(float *dir, float *box, float *out)
{
    out[0] = dir[0] >= 0.0f ? box[3] : box[0];
    out[1] = dir[1] >= 0.0f ? box[4] : box[1];
    out[2] = dir[2] < 0.0f ? box[2] : box[5];
}

// FUNCTION: SH3COLLISIONS 0x100073d0
CZoneTypeV *CZoneState::GetType()
{
    if (g_pZonesProps)
        return STAB_ZONETYPE(ZPROPS->m_pTypes, m_pZone->m_nType);   // A2-SIM-01: type -1
    return 0;
}

// The leak of the zone (0..1): 1 when destroyed, 0 below the type's minimum leak, else m_fWater.
// FUNCTION: SH3COLLISIONS 0x100073f0
float CZoneState::GetFlood()
{
    if (m_fLevel == 1.0f)
        return 1.0f;
    if (m_fWater < STAB_ZONETYPE(ZPROPS->m_pTypes, m_pZone->m_nType)->m_fWaterLimit)   // A2-SIM-01: type -1
        return 0.0f;
    return m_fWater;
}

// FUNCTION: SH3COLLISIONS 0x10007430
// The object a zone moves with (linked by instance ID): released, or found and pointed to.
void CZoneState::FindLinkObject(sObject *obj)
{
    if (!m_pZone || !m_pZone->m_pLinkTo)
        return;
    if (m_pLinkObj && STAB_FIX(FixZoneLinkRelink)) {
        // COL-23 (B, FixZoneLinkRelink): a second set-up of the zones (the ship's halves set their zones up
        // again when the ship breaks) looks the linked part up again under the new root and keeps the old link
        // when it is not found there; the original deletes the linked part (gun, mast) instead
        sObject *o = utl::FindSubObjectByInstance(obj, m_pZone->m_pLinkTo->ID[0]);
        if (o && o != (sObject *)m_pLinkObj->Get()) {
            delete m_pLinkObj;
            m_pLinkObj = new sAutoPointer;
            m_pLinkObj->Assign(o, 0, 0, 0);
        }
        return;
    }
    if (m_pLinkObj) {
        if (m_pLinkObj->Get())
            ((sObject *)m_pLinkObj->Get())->parent->RemoveChild((sObject *)m_pLinkObj->Get(), true, true);
        delete m_pLinkObj;
        m_pLinkObj = 0;
        return;
    }
    sObject *o = utl::FindSubObjectByInstance(obj, m_pZone->m_pLinkTo->ID[0]);
    if (o) {
        m_pLinkObj = new sAutoPointer;
        m_pLinkObj->Assign(o, 0, 0, 0);
    }
}

// FUNCTION: SH3COLLISIONS 0x10007510
void CZoneState::AddLink(CZoneState *z)
{
    if (!z)
        return;
    int i;
    for (i = 0; i < m_nLinks; i++)
        if (z == m_pLinks[i])
            break;
    m_nLinks++;
    CZoneState **links = (CZoneState **)EngAlloc(m_nLinks * 4, 0, 0);
    if (m_pLinks) {
        for (i = 0; i < m_nLinks - 1; i++)
            links[i] = m_pLinks[i];
        EngFree(m_pLinks);
    }
    m_pLinks = links;
    links[m_nLinks - 1] = z;
}

// FUNCTION: SH3COLLISIONS 0x100075a0
void CZoneState::LinkTo(CZoneState *z)
{
    CZoneState *p = m_pParent;
    if (z == p || z == this)
        return;
    if (!z) {
        if (p)
            p->Unlink(this);
        m_pParent = 0;
        return;
    }
    int type = m_pZone->m_nType;
    if (type < 0)
        return;
    if (m_pParent) {
        if (z->m_pZone->m_nType != ZPROPS->m_pTypes[m_pZone->m_nType].m_nLinkType)
            return;
    }
    if (p)
        p->Unlink(this);
    m_pParent = z;
    z->AddLink(this);
}

// Per tick: applies queued (delayed) damage and leaks, then floods the zone.  A zone of a type with
// flotability floods at FloodRate (1 / FloodingTime per second) times its leak while its lowest
// point (box corner or sphere bottom toward `plane`, the water plane in object space) is under
// the surface; m_fFlood goes from 0 (dry) to 1 (full).  The hydrodynamics code reads the flooding
// of the zones to compute the buoyancy loss.
// FUNCTION: SH3COLLISIONS 0x10007610
void CZoneState::Update(float dt, float *plane)
{
    if (m_fDelta != 0.0f) {
        float t = m_fTimer - dt;
        m_fTimer = t;
        if (t < 0.0f) {
            float l = m_fLevel + m_fDelta;
            m_fLevel = l;
            if (l > 1.0f)
                m_fLevel = 1.0f;
            else if (l < 0.0f)
                m_fLevel = 0;
            m_fDelta = 0;
            m_fTimer = 0;
            m_nType = m_nNextType;
        }
    }
    if (m_fWaterDelta != 0.0f) {
        float t = m_fWaterTimer - dt;
        m_fWaterTimer = t;
        if (t < 0.0f) {
            float w = m_fWater + m_fWaterDelta;
            m_fWater = w;
            if (w > 1.0f)
                m_fWater = 1.0f;
            else if (w < 0.0f)
                m_fWater = 0;
            m_fWaterDelta = 0;
            m_fWaterTimer = 0;
        }
    }
    if (m_fLevel >= 1.0f)
        m_fWater = 1.0f;
    CZoneShape *zone = m_pZone;
    CZoneTypeV *t = STAB_ZONETYPE(ZPROPS->m_pTypes, zone->m_nType);   // A2-SIM-01: type -1
    if (t->m_fFlotation > 0.0f && t->m_fWaterLimit <= m_fWater) {
        float p[3];
        if (zone->m_nShape == 1)
            BoxCorner(plane, zone->m_vData, p);
        else {
            float r = zone->m_vData[3];
            float *c = zone->GetCenter();
            p[0] = r * plane[0] + c[0];
            p[1] = r * plane[1] + c[1];
            p[2] = r * plane[2] + c[2];
        }
        if (p[0] * plane[0] + p[1] * plane[1] + p[2] * plane[2] + plane[3] > 0.0f) {
            float f = t->m_fFloodRate * m_fWater * dt + m_fFlood;
            m_fFlood = f;
            if (f > 1.0f) {
                m_fFlood = 1.0f;
                return;
            }
            if (f < 0.0f)
                m_fFlood = 0;
        }
    }
}

// FUNCTION: SH3COLLISIONS 0x100077f0
// Links the zone to the zones of the hierarchy above it that it touches.
void CZoneState::LinkZones(sObject *obj, Transform3D *tr)
{
    for (;;) {
        CZonesCtrlV *zones = (CZonesCtrlV *)obj->subObjects->FindByID(0, ZONES_CLASSID, 0);
        if (zones && zones->m_pMesh) {
            CZoneState *states = zones->m_pStates;
            int n = zones->GetZoneCount();
            for (CZoneState *z = states; n > 0; n--, z++) {
                if (STAB_SEL(m_pZone->m_nType >= 0 && z->m_pZone->m_nType == ZPROPS->m_pTypes[m_pZone->m_nType].m_nLinkType, z->m_pZone->m_nType == ZPROPS->m_pTypes[m_pZone->m_nType].m_nLinkType)) {   // COL-08: no m_pTypes[-1] read for a type -1 zone
                    LinkTo(z);
                    continue;
                }
                float p[3];
                float *c = z->m_pZone->GetCenter();
                p[0] = c[0];
                p[1] = c[1];
                p[2] = c[2];
                TransformPoint(p, &tr->m[0][0], p);
                if (m_pZone->Distance2(p, 0) == 0.0f) {
                    z->LinkTo(this);
                    continue;
                }
                c = m_pZone->GetCenter();
                p[0] = c[0];
                p[1] = c[1];
                p[2] = c[2];
                VectorInverseTransform(p, *tr, p);
                if (z->m_pZone->Distance2(p, 0) == 0.0f)
                    LinkTo(z);
            }
        }
        if (!obj->parent)
            return;
        VectorInverseTransform(*(float (*)[3])tr->t, obj->local, *(float (*)[3])tr->t);
        MatrixProductWithTranspose(tr->m, tr->m, obj->local.m);
        obj = obj->parent;
    }
}

// FUNCTION: SH3COLLISIONS 0x10007970
CZoneState::~CZoneState()
{
    delete m_pLinkObj;
    if (m_pParent)
        m_pParent->Unlink(this);
    if (m_pLinks) {
        for (int i = 0; i < m_nLinks; i++) {
            CZoneState *z = m_pLinks[i];
            if (z && z->m_pParent) {
                z->m_pParent->Unlink(z);
                z->m_pParent = 0;
            }
        }
        EngFree(m_pLinks);
    }
}

// In-class and compiler-generated members (bound by sh3match):
// FUNCTION: SH3COLLISIONS 0x10005290
// DamageEffectsClass::GetClassID
// FUNCTION: SH3COLLISIONS 0x10006140
// FUNCTION: SH3COLLISIONS 0x10006150
// FUNCTION: SH3COLLISIONS 0x10006160
// ??_E adjustor thunks
// FUNCTION: SH3COLLISIONS 0x10006400
// DamageEffects::Clone
// FUNCTION: SH3COLLISIONS 0x10006430
// DamageEffectsClass::CreateInstance
// FUNCTION: SH3COLLISIONS 0x10006460
// ??_GDamageEffects
// FUNCTION: SH3COLLISIONS 0x100052e0
// vector<SZoneEffectV>::size
// FUNCTION: SH3COLLISIONS 0x100053f0
// ??_G TColMessage<0x4A>
// FUNCTION: SH3COLLISIONS 0x10005440
// ??_G TColMessage<0x53>
// FUNCTION: SH3COLLISIONS 0x10005d30
// ~CDamageMessage
// FUNCTION: SH3COLLISIONS 0x10005fa0
// CSaveDamageMessage(bool)
// FUNCTION: SH3COLLISIONS 0x10005e20
// ??_G CDamageMessage
// FUNCTION: SH3COLLISIONS 0x10005e40
// ??_G CSaveDamageMessage
// FUNCTION: SH3COLLISIONS 0x100074f0
// a ??_G of the TU (ICF)
