// Amun.h - the ammunition of SH3Sim: the common base of the depth charges, bombs, shells and
// torpedoes, and amun_DepthCharge (file, class and member names are ours; the runtime class names
// "amun_DepthCharge" .. "amun_AcousticTorpedo", descriptions and property names are attested).
// TUs 21-28 of the map in re/archive/docs/sh3sim.md (0x1001e700-).  amun_Bold derives from obj_Hydro,
// not from CSimAmmo.
//
// Image: SH3Sim.act.  All ammunition are controllers attached to a scene object that is cloned
// from a prototype when the weapon fires; their designer properties (in metres, m/s, tonnes) are
// converted to scene units (1 unit = 10 m) in Init.
#ifndef SIM_AMUN_H
#define SIM_AMUN_H
#include "Sim.h"
#include "../Stability/Stability.h"     // SIM-110 (~CSimAmmo)
#include "../SimData/SimData.h"         // CUnit: SimData.dll's mission unit record (amun_Bold's sonar contact)
#if defined(SH3MOD_ENABLED) || defined(SH3MOD_DLL)
#include "../ModApi/ModFilterHooks.h"   // SH3MOD_ROUND_GONE (~CSimAmmo; the VS2022 builds with the mod API only)
#endif

#define SIMAMMO_SLOTS           1024        // CSimController::s_ap44988; m_nSlot == SIMAMMO_SLOTS: no slot (table full)
#define SIMAMMO_CLASSID        0x3689B344
#define SIMAMMONET_CLASSID      0x5032F983
#define DEPTHCHARGE_CLASSID     0x30022BA9
#define SIMBOMBNET_CLASSID      0x2DD7CC01
#define AIRPLANE_CLASSID        0x393E3683

// The game's hit/explosion manager (CGameSim::m_colManager): SH3Collisions' SH3ColManager (slot 14
// RayCollide, 16 Explode).
#include "../SH3Collisions/SH3ColManager.h"
#include "SimScene.h"   // CGameSim::m_colManager
inline SH3ColManager *SimHitMgr(CGameSim *g) { return (SH3ColManager *)g->m_colManager; }

// The radius of an object's geometry, or of its first child's.
inline float SimRadius(sObject *o)
{
    if (o->geometry)
        return o->geometry->radius;
    if (o->child && o->child->geometry)
        return o->child->geometry->radius;
    return 0;
}

inline float SimAbs(float x) { return x < 0 ? -x : x; }
// Linear-plus-quadratic drag term v*(|v|+1), used for the water resistance of falling rounds.
inline float SimDrag(float x) { return (SimAbs(x) + 1) * x; }

// Clone proto with its sub-hierarchy under parent, at p (or at the origin).
inline sObject *SimSpawn(sObject *proto, sObject *parent, const float *p)
{
    sObject *o = (sObject *)proto->Clone();
    o->RecCloneSubHierarchy(proto);
    o->ChangeParent(parent, false);
    o->local.t[0] = p ? p[0] : 0;
    o->local.t[1] = p ? p[1] : 0;
    o->local.t[2] = p ? p[2] : 0;
    o->local.flag = true;
    o->UpdateMatrix(1);
    return o;
}

// The base of the shells, depth charges, bombs and torpedoes (0xa8 bytes, vftable 0x10036e68,
// 27 slots).  Every live instance has a slot in CSimController::s_ap44988 (its index at +0xA4).
// Its out-of-line members open TU 21 (Bold.cpp).
// Target record of a launched torpedo (CSimAmmo::m_pTargetInfo, EngAlloc'd by sh3.exe's SubCmd::FireTorpedo): the
// selected part (g_nSelPart or -1), the runtime ID of the target's 3-D object, the tube (our names; layout from
// 0x511e8f-0x511eb7).  GameInfoSensor's TargetRange tests id; SH3Collisions' hit code compares part with the zone's
// category and id with the hit unit's ID.
struct STorpedoTarget
{
    int part;                   // +0x00
    unsigned int id[2];         // +0x04 sRuntimeInstance::ID of the target object
    int tube;                   // +0x0c
};

class CSimAmmo : public CSimController
{
public:
    CSimLink      m_Link;                   // +0x58
    bool          m_bCanHitLauncher;        // +0x9C  false: the rays skip the unit that fired it (SH3ColManager); torpedoes set it
    void         *m_pTargetInfo;            // +0xA0  owned; a torpedo's aimed target (sh3.exe's SubCmd: STorpedoTarget, zone category and object ID; the critical-hit check and the hit counters read it)
    unsigned int  m_nSlot;                  // +0xA4  index into s_ap44988

    CSimAmmo(sRuntimeInstance **list, sObject *owner);                     // 0x1001e760
    CSimAmmo(CSimAmmo &other);                                             // 0x1001e830
    virtual ~CSimAmmo()
    {
#if defined(SH3MOD_ENABLED) || defined(SH3MOD_DLL)
        if (SH3MOD_ROUNDS_KNOWN)            // mod API step 5A: the host forgets this round's handle and data
            SH3MOD_ROUND_GONE(this);
#endif
        if (m_pRoot == this && STAB_SEL(m_nSlot < SIMAMMO_SLOTS, true))     // SIM-110: a root created with the table full has no slot (m_nSlot == 1024): s_ap44988[1024] is past the table
            s_ap44988[m_nSlot] = 0;
        if (m_pTargetInfo)
            EngFree(m_pTargetInfo);
    }
    virtual unsigned int GetClassID();                                     // 0x1001e710
    virtual bool IsKindOf(unsigned int id);                                // 0x1001e720
    virtual int GetSlot();                                                 // 25 0x1001e700
    virtual void Hit(SRayHit *hit);                                  // 26 0x1001e8a0
};

// The common net side of the ammunition (no instance of its own; its ctor is inline).
class CSimAmmoNet : public CSimNetCtl
{
public:
    CSimAmmoNet(CSimController *ctl) : CSimNetCtl(ctl) {}
    virtual bool IsKindOf(unsigned int id) { return id == SIMAMMONET_CLASSID || CSimNetCtl::IsKindOf(id); }
};

// amun_Bomb's net side (0x84 bytes, vftable 0x10037178; its members are in the TU 28 area).
class CSimBombNet : public CSimAmmoNet
{
public:
    CSimBombNet(CSimController *ctl) : CSimAmmoNet(ctl) {}
    virtual unsigned int GetClassID() { return SIMBOMBNET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMBOMBNET_CLASSID || CSimAmmoNet::IsKindOf(id); }
    virtual void Action(float) {}
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x10023aa0
    virtual int SendNetMessage(int msg, uintptr_t p1, uintptr_t p2);  // 0x10023990
    virtual void SerializeState(CMsgStream *s);                            // 0x10023bc0
};

// vftable 0x10037208 (27 slots), 0xf0 bytes.  Its members are TU 23 (DepthCharge.cpp).
class amun_DepthCharge : public CSimAmmo
{
public:
    float    m_fFallSpeed;                  // +0xA8  "fall_speed"
    float    m_fHitRadius;                  // +0xAC  0.1; the hit radius (scene units, >= the geometry radius after Init)
    float    m_fDetonateDepth;              // +0xB0  "detonate_depth"
    float    m_fPrecision;                  // +0xB4  "depth_precision"
    float    m_fRange;                      // +0xB8  "explosion_range"
    float    m_fImpulse;                    // +0xBC  "explosion_impulse"
    sObject *m_pSplash;                     // +0xC0  "splash"
    sObject *m_pBubbles;                    // +0xC4  "bubbles"
    sObject *m_pWaterExpl;                  // +0xC8  "water_explosion"
    sObject *m_pUnderExpl;                  // +0xCC  "under_explosion"
    sObject *m_pAboveExpl;                  // +0xD0  "above_explosion"
    float    m_vVel[3];                     // +0xD4  velocity (scene units/s), set by the launcher
    float    m_vSpin[3];                    // +0xE0  angular velocity (tumbling), damped in the water
    bool     m_bAlignToVel;                 // +0xEC  true: keep the charge aligned with its velocity

    amun_DepthCharge(sRuntimeInstance **list, sObject *owner);   // 0x1001f650
    amun_DepthCharge(amun_DepthCharge &other);       // 0x1001f6f0
    virtual unsigned int GetClassID();                                     // 0x1001f2d0
    virtual bool IsKindOf(unsigned int id) { return id == DEPTHCHARGE_CLASSID || CSimAmmo::IsKindOf(id); }
    virtual sRuntimeInstance *Clone();                                     // 0x1001f2e0
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1001f7e0
    virtual int Init();                               // 0x1001f7f0 (amun_Bomb::Init calls it)
    virtual void Update(float dt);                    // 0x1001f970 (amun_Bomb::Update calls it)
    virtual void Hit(SRayHit *hit);                                  // 26 0x10020080
};

// The runtime class of amun_DepthCharge (ctor 0x1001f340, this on the stack); amun_BombClass
// derives from it.
class amun_DepthChargeClass : public CRuntimeProps
{
public:
    amun_DepthChargeClass();
    virtual unsigned int GetClassID() { return DEPTHCHARGE_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    {
        return new amun_DepthCharge(list, (sObject *)id0);
    }
};

// amun_Bomb (TU 22, Bomb.cpp); here for its net side (SimNetEx.cpp).
#define BOMB_CLASSID            0x39EDF13A
#define SIMMSG_BOMBDROP         0x97C       // to the net side: the bomb was released   // our name

// vftable 0x10037078 (28 slots), 0x104 bytes.
class amun_Bomb : public amun_DepthCharge
{
public:
    float        m_fDelay;                  // +0xF0  seconds to the release, < 0 once released
    SSimAutoList m_List;                    // +0xF4  in the airplane's bomb bay; m_nMember: this

    amun_Bomb(sRuntimeInstance **list, sObject *owner) : amun_DepthCharge(list, owner) { m_fDelay = 0; }
    amun_Bomb(amun_Bomb &other) : amun_DepthCharge(other) { m_fDelay = other.m_fDelay; }
    virtual ~amun_Bomb();
    virtual unsigned int GetClassID() { return BOMB_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == BOMB_CLASSID || amun_DepthCharge::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new amun_Bomb(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1001f0c0
    virtual int Init();                                                    // 0x1001f110
    virtual void Update(float dt);                                         // 0x1001f210
    virtual void CreateNet();                                              // 0x1001f0d0
    virtual void Release(float delay);                                     // 27 0x1001f1e0
};

#endif // SIM_AMUN_H
