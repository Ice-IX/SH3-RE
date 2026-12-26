// Shell.cpp - amun_Shell, a gun's shell (our file name; the runtime class name "amun_Shell",
// its description and the property names are attested).  TU 24 of the map in re/archive/docs/sh3sim.md:
// 0x100202a0-0x10020b0f.  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: a gun round in flight (deck gun, flak, ship guns, coastal
// batteries).  The firing gun (wpn_Cannon) clones the shell prototype and gives it its muzzle
// velocity (m_vVel) and air drag coefficient (m_fDrag).  The shell flies a drag + gravity ballistic
// path, leaves a trace effect, splashes into the sea, and either hits something on its path (the
// hit manager's trace -> explosion on the object hit) or detonates in the air after travelling
// "Detonation/range" metres (default 50 km, i.e. effectively never; the gun overrides it with the
// fuse distance it was given, wpn_Cannon::SetFuze).
#include "Amun.h"
#include "SimMath.h"
#include "../Sim/Shell.h"   // amun_Shell (its own header, cleanup C5)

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
                new CCopyProp("range", "float", "Shell's detonation range [m].", (void *)offsetof(amun_Shell, m_fRange), 4,
                new CInstanceProp("effect", "object", "Shell's detonation effect.", (void *)offsetof(amun_Shell, m_pEffect),
                    (sRuntimeInstance **)&sObject::globallist, 0, 0, 0)), 0)))));
    }
    virtual unsigned int GetClassID() { return SHELL_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    {
        return new amun_Shell(list, (sObject *)id0);
    }
};
ENG_ASSERT_OFFSET(amun_Shell, m_fRange, 0xb8);
ENG_ASSERT_OFFSET(amun_Shell, m_pEffect, 0xb4);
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
    m_fDrag = 0;
    m_fRange = 50000.0f;
    m_vVel[0] = m_vVel[1] = m_vVel[2] = 0;
}

// FUNCTION: SH3SIM 0x100205e0 ??0amun_Shell@@QAE@AAV0@@Z
amun_Shell::amun_Shell(amun_Shell &other) : CSimAmmo(other)
{
    m_pTrace = other.m_pTrace;
    m_pSplash = other.m_pSplash;
    m_pExplosion = other.m_pExplosion;
    m_pEffect = other.m_pEffect;
    m_fDrag = other.m_fDrag;
    m_fRange = other.m_fRange;
    m_vVel[0] = other.m_vVel[0];
    m_vVel[1] = other.m_vVel[1];
    m_vVel[2] = other.m_vVel[2];
}

// FUNCTION: SH3SIM 0x10020660
sRuntimeClass *amun_Shell::GetRuntimeClass()
{
    return &s_ShellClass;
}

#if defined(SH3MOD_DLL)
#include "SimModHooks.h"   // SH3OV_WEAPON_GUIDANCE (the mod API, 5D D2; the VC7.1 build keeps its one include below)
// SH3OV_WEAPON_GUIDANCE's Launch for a shell (5D D2): its time fuse distance.
static __declspec(noinline) void ModShellLaunch(amun_Shell *sh)
{
    SH3ModOverrideMatch m = SimModWeaponMatch((CSimController *)sh->m_Link.m_pTarget, SH3WK_GUN);
    SH3GuidanceState s;
    memset(&s, 0, sizeof(s));
    s.size = sizeof(s);
    s.weapon = SH3WK_GUN;
    s.round = SH3MOD_ROUND(sh, SH3WK_GUN, m.unit);
    s.owner = m.unit;
    s.torpedoType = -1;
    s.fields = SH3GO_FUSE_RANGE;
    SimModMapPos(sh, ((sObject *)sh->target)->world.t, &s.x, &s.z, &s.y);
    SH3GuidanceOrder g = { 0.0f, 0.0f, 0.0f, 0.0f, sh->m_fRange * 10.0f };
    SH3GuidanceOrder o = g;
    if (SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, &m, SH3MOD_GUIDANCE_LAUNCH, &s, &o) == SH3MOD_OK
        && o.fuseRange != g.fuseRange && o.fuseRange - o.fuseRange == 0.0f && o.fuseRange > 0.0f)
        sh->m_fRange = o.fuseRange * 0.1f;
}
#endif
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
#if defined(SH3MOD_DLL)
    if (SH3MOD_OWNED(SH3OV_WEAPON_GUIDANCE))    // the mod API (5D D2): SH3OV_WEAPON_GUIDANCE's Launch
        ModShellLaunch(this);
#endif
    return 0;
}

#include "../Particles/ParticleGenerator.h"   // ParticleGeneratorBase (the splash's generators)
#include "SimInline.h"   // SimFindNamed, SimFindCtlHere, SubFind, SimDupBlock, SimSerFloats, SimAngDist, SimSub3, SimMad3, SimFastSqrt, SimRandExp

// The flight in sub-steps of at most 0.05 s: move, subtract the distance flown from the fuse range
// (approximate square root), apply linear drag and gravity (0.981 scene units/s^2).  Below the
// surface the splash is spawned once and the shell dies 5 m down; at range 0 the detonation
// effect and an area explosion; a traced hit spawns the hit explosion on the object struck and
// explodes there.  A shell that ends before the frame's time is used up is destroyed.
#include "SimModHooks.h"   // the mod API's weapon events (WP4; nothing without the API)
// FUNCTION: SH3SIM 0x100206f0
void amun_Shell::Update(float dt)
{
    float rem = dt;
    sObject *obj = (sObject *)target;
    while (rem > 0.0005f) {
        float *pos = obj->local.t;
        float step = rem < 0.05f ? rem : 0.05f;
        float d[3];
        d[0] = step * m_vVel[0];
        d[1] = step * m_vVel[1];
        d[2] = step * m_vVel[2];
        m_fRange -= SimFastSqrt(d[1] * d[1] + (d[2] * d[2] + d[0] * d[0]));
        pos[0] += d[0];
        pos[1] += d[1];
        pos[2] += d[2];
        obj->local.flag = true;
        float k = -m_fDrag;
        float a[3];
        a[0] = k * m_vVel[0];
        a[1] = k * m_vVel[1];
        a[2] = k * m_vVel[2];
        a[1] -= 0.98100007f;
        m_vVel[0] += a[0] * step;
        m_vVel[1] += a[1] * step;
        m_vVel[2] += a[2] * step;
        if (obj->local.t[1] < 0) {
#if defined(SH3MOD_DLL)
            if (SH3MOD_DLL_LISTENING(SH3EV_SHELL_IMPACT) && !(obj->local.t[1] - d[1] < 0)) {    // (this step's entry)
                float at[3] = { pos[0], 0, obj->local.t[2] };
                SimModShellImpact(SH3XK_SHELL, this, (CSimController *)m_Link.m_pTarget, at, 0, -1.0f, -1.0f);
            }
#endif
            if (m_pSplash) {
                float at[3] = { pos[0], 0, obj->local.t[2] };
                m_pSplash = SimSpawn(m_pSplash, obj->parent, at);
                for (sRuntimeInstance *e = (sRuntimeInstance *)m_pSplash->renderControllers; e; e = (sRuntimeInstance *)e->next)
                    if (e->IsKindOf(0xB056FA34))
                        ((ParticleGeneratorBase *)e)->m_SizeScale *= SimRandom(1.0f, 1.5f);
                m_pSplash = 0;
            }
            if (obj->local.t[1] < -0.5f)
                break;
        }
        if (m_fRange <= 0) {
            if (m_pEffect) {
                SimSpawn(m_pEffect, obj->parent, obj->local.t);
                m_pEffect = 0;
                if (SH3MOD_DLL_LISTENING(SH3EV_EXPLOSION))
                    SimModExplosion(SH3XK_SHELL, this, (CSimController *)m_Link.m_pTarget, pos, 0.0f, 0);
                SH3ColManager *mgr = SimHitMgr(m_pGame);
                if (mgr)
                    mgr->Explode(pos, 0, this, 0);
            }
            break;
        }
        SH3ColManager *mgr = SimHitMgr(m_pGame);
        if (mgr) {
            SRayHit *hit = mgr->RayCollide(obj->world.t, pos, 0, this);
            if (hit) {
                if (m_pExplosion) {
                    if (hit->m_pObject)
                        SimSpawn(m_pExplosion, hit->m_pObject, hit->m_vLocal);
                    else
                        SimSpawn(m_pExplosion, obj->parent, hit->m_vPoint);
                    m_pExplosion = 0;
                }
                if (SH3MOD_DLL_LISTENING(SH3EV_EXPLOSION))
                    SimModExplosion(SH3XK_SHELL, this, (CSimController *)m_Link.m_pTarget, hit->m_vPoint, 0.0f,
                                    (CSimController *)hit->m_pBody);
#if defined(SH3MOD_DLL)
                if (SH3MOD_DLL_LISTENING(SH3EV_SHELL_IMPACT)) {
                    SimModHit h = SimModTakeHit(hit);
                    float before = SimModHullDamage(&h);
                    SimHitMgr(m_pGame)->Explode(hit->m_vPoint, 0, this, hit);
                    SimModShellImpact(SH3XK_SHELL, this, (CSimController *)m_Link.m_pTarget, h.at, &h, before,
                                      SimModHullDamage(&h));
                    break;
                }
#endif
                SimHitMgr(m_pGame)->Explode(hit->m_vPoint, 0, this, hit);
                break;
            }
        }
        rem -= step;
    }
    if (rem > 0.0005f)
        Destroy(true);
}
