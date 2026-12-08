// Shell.cpp - amun_Shell, a gun's shell (our file name; the runtime class name "amun_Shell",
// its description and the property names are attested).  TU 24 of the map in re/docs/sh3sim.md:
// 0x100202a0-0x10020b0f.  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: a gun round in flight (deck gun, flak, ship guns, coastal
// batteries).  The firing gun (wpn_Cannon) clones the shell prototype and gives it its muzzle
// velocity (m_vC0) and air drag coefficient (m_fBC).  The shell flies a drag + gravity ballistic
// path, leaves a trace effect, splashes into the sea, and either hits something on its path (the
// hit manager's trace -> explosion on the object hit) or detonates in the air after travelling
// "Detonation/range" metres (default 50 km, i.e. effectively never; the gun overrides it with the
// fuse distance it was given, wpn_Cannon::SetTarget).
#include "Amun.h"
#include "SimMath.h"

#define SHELL_CLASSID           0x2F9CF7DC

// vftable 0x10037458 (27 slots), 0xcc bytes.
class amun_Shell : public CSimAmmo
{
public:
    sObject *m_pTrace;                      // +0xA8  "trace"
    sObject *m_pSplash;                     // +0xAC  "splash"
    sObject *m_pExplosion;                  // +0xB0  "explosion"
    sObject *m_pEffect;                     // +0xB4  "Detonation/effect"
    float    m_fRange;                      // +0xB8  "Detonation/range" (m; scene units after Init)
    float    m_fBC;                         // +0xBC  air drag coefficient (1/s, linear in the velocity)
    float    m_vC0[3];                      // +0xC0  velocity (scene units/s)

    __declspec(noinline) amun_Shell(sRuntimeInstance **list, sObject *owner);   // 0x10020530 (this edx)   // FITTED noinline
    __declspec(noinline) amun_Shell(amun_Shell &other);                   // 0x100205e0 (this esi, other edi)   // FITTED noinline
    virtual unsigned int GetClassID() { return SHELL_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SHELL_CLASSID || CSimAmmo::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new amun_Shell(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10020660
    virtual int Init();                                                    // 0x10020670
    virtual void Update(float dt);                                         // 0x100206f0
};

class amun_ShellClass : public CRuntimeProps
{
public:
    amun_ShellClass()
    {
        ExportClass("amun_Shell", "Shell Controller.", (RuntimeCategory)1000,
            new CInstanceProp("trace", "object", "Shell's trace effect.", (void *)offsetof(amun_Shell, m_pTrace),
                (sRuntimeInstance **)&sObject::globallist, 0, 0,
            new CInstanceProp("splash", "object", "Water splash effect.", (void *)offsetof(amun_Shell, m_pSplash),
                (sRuntimeInstance **)&sObject::globallist, 0, 0,
            new CInstanceProp("explosion", "object", "Ship hit explosion effect.", (void *)offsetof(amun_Shell, m_pExplosion),
                (sRuntimeInstance **)&sObject::globallist, 0, 0,
            new CGroupProp("Detonation", "Shell's detonation settings", 0,
                new CCopyProp("range", "float", "Shell's detonation range [m].", (void *)0xB8, 4,
                new CInstanceProp("effect", "object", "Shell's detonation effect.", (void *)0xB4,
                    (sRuntimeInstance **)&sObject::globallist, 0, 0, 0)), 0)))));
    }
    virtual unsigned int GetClassID() { return SHELL_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new amun_Shell(list, (sObject *)id0);
    }
};
ENG_ASSERT_OFFSET(amun_Shell, m_pTrace, 0xa8);
ENG_ASSERT_OFFSET(amun_Shell, m_pSplash, 0xac);
ENG_ASSERT_OFFSET(amun_Shell, m_pExplosion, 0xb0);

static amun_ShellClass s_ShellClass;

// FUNCTION: SH3SIM 0x100202a0 amun_Shell::GetClassID
// FUNCTION: SH3SIM 0x100202b0 amun_Shell::IsKindOf
// FUNCTION: SH3SIM 0x100202f0 amun_Shell::Clone
// FUNCTION: SH3SIM 0x10020320 amun_ShellClass::CreateInstance
// FUNCTION: SH3SIM 0x10020350 ??0amun_ShellClass@@QAE@XZ
// FUNCTION: SH3SIM 0x10020580 ??_GCSimAmmo@@UAEPAXI@Z

// FUNCTION: SH3SIM 0x10020530 ??0amun_Shell@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
amun_Shell::amun_Shell(sRuntimeInstance **list, sObject *owner) : CSimAmmo(list, owner)
{
    m_pTrace = m_pSplash = m_pExplosion = m_pEffect = 0;
    m_fBC = 0;
    m_fRange = 50000.0f;
    m_vC0[0] = m_vC0[1] = m_vC0[2] = 0;
}

// FUNCTION: SH3SIM 0x100205e0 ??0amun_Shell@@QAE@AAV0@@Z
amun_Shell::amun_Shell(amun_Shell &other) : CSimAmmo(other)
{
    m_pTrace = other.m_pTrace;
    m_pSplash = other.m_pSplash;
    m_pExplosion = other.m_pExplosion;
    m_pEffect = other.m_pEffect;
    m_fBC = other.m_fBC;
    m_fRange = other.m_fRange;
    m_vC0[0] = other.m_vC0[0];
    m_vC0[1] = other.m_vC0[1];
    m_vC0[2] = other.m_vC0[2];
}

// FUNCTION: SH3SIM 0x10020660
sRuntimeClass *amun_Shell::GetRuntimeClass()
{
    return &s_ShellClass;
}

// FUNCTION: SH3SIM 0x10020670
int amun_Shell::Init()
{
    int r = CSimController::Init();
    if (r)
        return r;
    m_fRange *= 0.1f;
    sObject *obj = (sObject *)target;
    sObject *src = m_pTrace;
    if (src) {
        sObject *t = (sObject *)src->Clone();
        t->RecCloneSubHierarchy(src);
        t->ChangeParent(obj, false);
        t->local.t[0] = 0;
        t->local.t[1] = 0;
        t->local.t[2] = 0;
        t->local.flag = true;
        t->UpdateMatrix(1);
    }
    return 0;
}

// A fast square root (an unsigned shift).   // our name
__forceinline float SimFastSqrt(float x) { *(unsigned int *)&x = (*(unsigned int *)&x >> 1) + 0x1FBC4B00; return x; }

// The flight in sub-steps of at most 0.05 s: move, subtract the distance flown from the fuse range
// (approximate square root), apply linear drag and gravity (0.981 scene units/s^2).  Below the
// surface the splash is spawned once and the shell dies 5 m down; at range 0 the detonation
// effect and an area explosion; a traced hit spawns the hit explosion on the object struck and
// explodes there.  A shell that ends before the frame's time is used up is destroyed.
// FUNCTION: SH3SIM 0x100206f0
void amun_Shell::Update(float dt)
{
    float rem = dt;
    sObject *obj = (sObject *)target;
    while (rem > 0.0005f) {
        float *pos = obj->local.t;
        float step = rem < 0.05f ? rem : 0.05f;
        float d[3];
        d[0] = step * m_vC0[0];
        d[1] = step * m_vC0[1];
        d[2] = step * m_vC0[2];
        m_fRange -= SimFastSqrt(d[1] * d[1] + (d[2] * d[2] + d[0] * d[0]));    // FITTED: the parentheses give the original's term order
        pos[0] += d[0];
        pos[1] += d[1];
        pos[2] += d[2];
        obj->local.flag = true;
        float k = -m_fBC;
        float a[3];
        a[0] = k * m_vC0[0];
        a[1] = k * m_vC0[1];
        a[2] = k * m_vC0[2];
        a[1] -= 0.98100007f;
        m_vC0[0] += a[0] * step;
        m_vC0[1] += a[1] * step;
        m_vC0[2] += a[2] * step;
        if (obj->local.t[1] < 0) {
            if (m_pSplash) {
                float at[3] = { pos[0], 0, obj->local.t[2] };
                m_pSplash = SimSpawn(m_pSplash, obj->parent, at);
                for (sRuntimeInstance *e = (sRuntimeInstance *)m_pSplash->_unk_0xa0; e; e = (sRuntimeInstance *)e->next)
                    if (e->IsKindOf(0xB056FA34))
                        ((float *)e)[0x54 / 4] *= SimRandom(1.0f, 1.5f);
                m_pSplash = 0;
            }
            if (obj->local.t[1] < -0.5f)
                break;
        }
        if (m_fRange <= 0) {
            if (m_pEffect) {
                SimSpawn(m_pEffect, obj->parent, obj->local.t);
                m_pEffect = 0;
                CSimHitMgr *mgr = SimHitMgr(m_pGame);
                if (mgr)
                    mgr->Explode(pos, 0, this, 0);
            }
            break;
        }
        CSimHitMgr *mgr = SimHitMgr(m_pGame);
        if (mgr) {
            SSimHit *hit = mgr->Trace(obj->world.t, pos, 0, this);
            if (hit) {
                if (m_pExplosion) {
                    if (hit->m_pObj)
                        SimSpawn(m_pExplosion, hit->m_pObj, hit->m_vLocal);
                    else
                        SimSpawn(m_pExplosion, obj->parent, hit->m_vAt);
                    m_pExplosion = 0;
                }
                SimHitMgr(m_pGame)->Explode(hit->m_vAt, 0, this, hit);
                break;
            }
        }
        rem -= step;
    }
    if (rem > 0.0005f)
        Destroy(true);
}
