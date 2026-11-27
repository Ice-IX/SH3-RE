// Amun.h - the ammunition of SH3Sim: the common base of the depth charges, bombs, shells and
// torpedoes, and amun_DepthCharge (FITTED file, class and member names; the runtime class names
// "amun_DepthCharge" .. "amun_AcousticTorpedo", descriptions and property names are attested).
// TUs 21-28 of the map in re/docs/sh3sim.md (0x1001e700-).  amun_Bold derives from obj_Hydro,
// not from CSimAmmo.
//
// Image: SH3Sim.act.  All ammunition are controllers attached to a scene object that is cloned
// from a prototype when the weapon fires; their designer properties (in metres, m/s, tonnes) are
// converted to scene units (1 unit = 10 m) in Init.
#ifndef SIM_AMUN_H
#define SIM_AMUN_H
#include "Sim.h"
#include "../Stability/Stability.h"     // SIM-110 (~CSimAmmo)

#define SIMAMMO_SLOTS           1024        // CSimController::s_ap44988; m_nSlot == SIMAMMO_SLOTS: no slot (table full)
#define SIMAMMO_CLASSID        0x3689B344
#define SIMAMMONET_CLASSID      0x5032F983
#define DEPTHCHARGE_CLASSID     0x30022BA9
#define SIMBOMBNET_CLASSID      0x2DD7CC01
#define AIRPLANE_CLASSID        0x393E3683

// SimData.dll's mission unit record (sh3.exe allocates 200 bytes; SH3Sim calls its imported
// ctor through a thunk).  Only what SH3Sim touches.   // FITTED stand-in (SimData.h's CUnit)
class CUnit
{
public:
    CUnit();
    virtual void v0();
    virtual void v1();
    virtual void v2();
    virtual void v3();
    virtual ~CUnit();                       // slot 4
    char  _4[0x4c - 4];
    long  m_eType;                          // +0x4C
    char  _50[0xc8 - 0x50];
};

// unit_Airplane's bomb bay (Airplane.cpp: +0x3D0 the count, +0x3D4 the bombs' list).   // FITTED view
struct SSimBombBay
{
    char       _0[0x3d0];
    int        m_nBombs;                    // +0x3D0
    sAutoList *m_pBombs;                    // +0x3D4
};

// The game's hit/explosion manager (sh3.exe; CGameSim + 0x818).   // FITTED stand-in
struct SSimHit                              // what CSimHitMgr::Trace hit   // FITTED
{
    float    m_vAt[3];                      // +0x00  world (scene) point
    float    m_vLocal[3];                   // +0x0C  the point in m_pObj's frame
    char     _18[0x3c - 0x18];
    sObject *m_pObj;                        // +0x3C  the object hit (or 0)
    char     _40[0x58 - 0x40];
    CSimController *m_pUnit;                // +0x58  its unit controller
};
struct CSimHitMgr
{
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3(); virtual void v4();
    virtual void v5(); virtual void v6(); virtual void v7(); virtual void v8(); virtual void v9();
    virtual void v10(); virtual void v11(); virtual void v12(); virtual void v13();
    virtual SSimHit *Trace(float *from, float *to, float radius, CSimController *who);     // 14
    virtual void v15();
    virtual void Explode(float *at, float range, CSimController *who, SSimHit *hit);      // 16
};
inline CSimHitMgr *SimHitMgr(CGameSim *g) { return *(CSimHitMgr **)((char *)g + 0x818); }   // FITTED

// The radius of an object's geometry, or of its first child's.   // FITTED
inline float SimRadius(sObject *o)
{
    if (o->geometry)
        return *(float *)((char *)o->geometry + 0x94);
    if (o->child && o->child->geometry)
        return *(float *)((char *)o->child->geometry + 0x94);
    return 0;
}

inline float SimAbs(float x) { return x < 0 ? -x : x; }                    // FITTED
// Linear-plus-quadratic drag term v*(|v|+1), used for the water resistance of falling rounds.
inline float SimDrag(float x) { return (SimAbs(x) + 1) * x; }               // FITTED

// Clone proto with its sub-hierarchy under parent, at p (or at the origin).   // FITTED
__forceinline sObject *SimSpawn(sObject *proto, sObject *parent, const float *p)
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
class CSimAmmo : public CSimController
{
public:
    CSimLink      m_Link;                   // +0x58
    bool          m_b9C;                    // +0x9C
    void         *m_pA0;                    // +0xA0  owned
    unsigned int  m_nSlot;                  // +0xA4  index into s_ap44988

    CSimAmmo(sRuntimeInstance **list, sObject *owner);                     // 0x1001e760 (list eax, owner ecx, this esi)
    CSimAmmo(CSimAmmo &other);                                             // 0x1001e830 (this ecx, other eax)
    virtual ~CSimAmmo()
    {
        if (m_pRoot == this && STAB_SEL(m_nSlot < SIMAMMO_SLOTS, true))     // SIM-110: a root created with the table full has no slot (m_nSlot == 1024): s_ap44988[1024] is past the table
            s_ap44988[m_nSlot] = 0;
        if (m_pA0)
            EngFree(m_pA0);
    }
    virtual unsigned int GetClassID();                                     // 0x1001e710
    virtual bool IsKindOf(unsigned int id);                                // 0x1001e720
    virtual int GetSlot();                                                 // 25 0x1001e700
    virtual void Hit(CSimController *by);                                  // 26 0x1001e8a0
};

// The common net side of the ammunition (no instance of its own; its ctor is inline).   // FITTED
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
    virtual int SendNetMessage(int msg, unsigned int p1, unsigned int p2);  // 0x10023990
    virtual void SerializeState(CMsgStream *s);                            // 0x10023bc0
};

// vftable 0x10037208 (27 slots), 0xf0 bytes.  Its members are TU 23 (DepthCharge.cpp).
class amun_DepthCharge : public CSimAmmo
{
public:
    float    m_fFallSpeed;                  // +0xA8  "fall_speed"
    float    m_fAC;                         // +0xAC  0.1; the hit radius (scene units, >= the geometry radius after Init)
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
    float    m_vE0[3];                      // +0xE0  angular velocity (tumbling), damped in the water
    bool     m_bEC;                         // +0xEC  true: keep the charge aligned with its velocity

    __declspec(noinline) amun_DepthCharge(sRuntimeInstance **list, sObject *owner);   // 0x1001f650 (this edx)   // FITTED noinline
    __declspec(noinline) amun_DepthCharge(amun_DepthCharge &other);       // 0x1001f6f0 (this esi, other edi)   // FITTED noinline
    virtual unsigned int GetClassID();                                     // 0x1001f2d0
    virtual bool IsKindOf(unsigned int id) { return id == DEPTHCHARGE_CLASSID || CSimAmmo::IsKindOf(id); }
    virtual sRuntimeInstance *Clone();                                     // 0x1001f2e0
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1001f7e0
    __declspec(noinline) virtual int Init();                               // 0x1001f7f0 (FITTED noinline: a STUB; amun_Bomb::Init calls it)
    __declspec(noinline) virtual void Update(float dt);                    // 0x1001f970 (FITTED noinline: a STUB; amun_Bomb::Update calls it)
    virtual void Hit(CSimController *by);                                  // 26 0x10020080
};

// The runtime class of amun_DepthCharge (ctor 0x1001f340, this on the stack); amun_BombClass
// derives from it.
class amun_DepthChargeClass : public CRuntimeProps
{
public:
    __declspec(noinline) amun_DepthChargeClass();                          // FITTED noinline (out of line in the original)
    virtual unsigned int GetClassID() { return DEPTHCHARGE_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new amun_DepthCharge(list, (sObject *)id0);
    }
};

// amun_Bomb (TU 22, Bomb.cpp); here for its net side (SimNetEx.cpp).
#define BOMB_CLASSID            0x39EDF13A
#define SIMMSG_BOMBDROP         0x97C       // to the net side: the bomb was released   // FITTED name

// vftable 0x10037078 (28 slots), 0x104 bytes.
class amun_Bomb : public amun_DepthCharge
{
public:
    float        m_fDelay;                  // +0xF0  seconds to the release, < 0 once released
    SSimAutoList m_List;                    // +0xF4  in the airplane's bomb bay; m_nC: this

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
