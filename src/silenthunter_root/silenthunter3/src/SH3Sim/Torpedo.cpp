// Torpedo.cpp - amun_Torpedo, the torpedo (our file name; the runtime class name
// "amun_Torpedo", its description and the property names are attested).  TU 25 of the map in
// re/archive/docs/sh3sim.md: 0x10020b10-0x10022ebf.  It opens with the torpedo net class and the
// class-definition block of Torpedo.h (the inline members of all four torpedo classes).  Member
// names are ours.
//
// Image: SH3Sim.act.  In game terms: a running torpedo (and the base of the pattern-running,
// ladder-running and acoustic torpedoes).  The submarine's tube system (wpn_SubTorpedoSys) clones a
// torpedo prototype, sets its gyro angle, depth and speed setting and starts it.  Update then
// integrates the run: speed from the selected "Speeds" entry (knots, with its range in metres),
// depth keeping with a limited dive angle, the gyro turn towards the set course with a fixed turn
// radius, the end of the run at the range (the torpedo becomes a dud and sinks), and the pistol:
// arming distance, contact detonation with an impact-angle dependent dud chance, and for the
// magnetic pistol a proximity detonation near a hull plus premature detonations in heavy seas.
// The probabilities and distances come from STorpSteer (by type and game date) and are reduced to
// a quarter when gameplay switch 10 (presumably the dud-torpedo realism option) is off.
//
// Units in the simulation: scene units of 10 m, radians, seconds; knots -> scene units/s is
// x 0.0515 (0.515 m/s per knot / 10).
#include "Torpedo.h"
#include "SimUnit.h"
#include "SimMath.h"
#include <math.h>

#define SIMMSG_TORPEDOEXPL      0x97F       // to the net side: the torpedo exploded at p1   // our name
amun_Torpedo *g_apSimTorpedoes[11];
// The default value source of CSimAttached (0x10045990, .bss, just before g_apSimTorpedoes).
float g_fSimNullRef;

static amun_TorpedoClass s_TorpedoClass;

// FUNCTION: SH3SIM 0x10020bc0 amun_Torpedo::GetTorpedoes
// FUNCTION: SH3SIM 0x10020bd0 amun_Torpedo::GetClassID
// FUNCTION: SH3SIM 0x10020be0 amun_Torpedo::IsKindOf
// FUNCTION: SH3SIM 0x10020c20 amun_Torpedo::Clone
// FUNCTION: SH3SIM 0x10020c50 amun_TorpedoClass::CreateInstance
// FUNCTION: SH3SIM 0x10020b10 CSimTorpedoNet::GetClassID
// FUNCTION: SH3SIM 0x10020b20 CSimTorpedoNet::IsKindOf
// FUNCTION: SH3SIM 0x10020b60 ??_GCSimTorpedoNet@@UAEPAXI@Z
// (??_GCListProp 0x10008400: annotated in Ship.cpp, its first user)

// The pistol model of one torpedo family (type, from the copy ctor's switch: 1 = T_I, T_I FAT,
// T_I LUT before July 1943 and T_II; 2 = T_III, T_III FAT, T_III LUT; 3 = the T_I family from
// July 1943; 4 = T_IV; 5 = T_V; 6 = T_XI and T_VII):
//   m_fArmDist  arming distance (m; scene units after Init): 150, 250, 400 or 300;
//   m_fDudCos1..m_fDudChance4 four (cos impact angle, dud probability) pairs, read in order: an impact whose
//              cosine (1 = square to the hull) is <= the first value of a pair is a dud with the
//              second value's probability (e.g. type 1: beyond ~69 deg always, beyond ~40 deg 33%,
//              else 1%; m_fDudCos4/m_fDudChance4 are left unset for types 4-6, whose third pair already
//              covers every angle);
//   m_bMagnetic  the magnetic (proximity) pistol is active (always set here);
//   m_nMaxSignal  (read as a float) the strongest proximity signal so far;
//   m_fPrematureRate  the premature-detonation rate of the magnetic pistol, scaled by the sea state.
// With gameplay switch 10 off (presumably the "dud torpedoes" realism option) the dud and
// premature rates are a quarter.
// FUNCTION: SH3SIM 0x10021010
STorpSteer::STorpSteer(int type)
{
    m_fArmDist = 150.0f;
    m_fDudCos1 = 0;
    m_fDudChance1 = 1.0f;
    m_fDudCos2 = 1.0f;
    m_fDudChance2 = 0;
    m_bMagnetic = true;
    m_nMaxSignal = 0;
    m_fPrematureRate = 0;
    switch (type) {
    case 1: m_fArmDist = 250.0f; break;
    case 4: m_fArmDist = 400.0f; break;
    case 5: m_fArmDist = 300.0f; break;
    }
    switch (type) {
    case 1:
        m_fDudChance2 = 1.0f;
        m_fDudCos2 = (float)cos(1.2042771577835083);
        m_fDudChance3 = 0.33f;
        m_fDudCos4 = 1.0f;
        m_fDudChance4 = 0.01f;
        m_fDudCos3 = (float)cos(0.6981316804885864);
        break;
    case 2:
    case 3:
        m_fDudChance2 = 1.0f;
        m_fDudCos2 = (float)cos(1.2042771577835083);
        m_fDudCos4 = 1.0f;
        m_fDudChance4 = 0.01f;
        m_fDudCos3 = (float)cos(0.6981316804885864);
        m_fDudChance3 = 0.05f;
        break;
    case 4:
    case 5:
    case 6:
        m_fDudChance2 = 0.5f;
        m_fDudCos2 = (float)cos(1.483529806137085);
        m_fDudCos3 = 1.0f;
        m_fDudChance3 = 0.01f;
        break;
    }
    switch (type) {
    case 1: m_fPrematureRate = 0.5f; break;
    case 2: case 3: m_fPrematureRate = 0.15f; break;
    case 4: case 5: case 6: m_fPrematureRate = 0.05f; break;
    }
    GameplaySettings *gs = GetGameplaySettings();
    if (gs && !gs->m_bSwitch[10]) {
        m_fDudChance2 *= 0.25f;
        m_fDudChance3 *= 0.25f;
        m_fDudChance4 *= 0.25f;
        m_fPrematureRate *= 0.25f;
    }
}

// FUNCTION: SH3SIM 0x10021180
amun_TorpedoClass::amun_TorpedoClass()
{
    ExportClass("amun_Torpedo", "Torpedo Controller.", (RuntimeCategory)1001,
        new CCopyProp("type", "enum{T_I, T_I_FAT_I, T_II, T_III, T_III_FAT_II, T_IV, T_V, T_I_LUT_I, T_III_LUT_II, T_XI, T_VII}",
            "The torpedo's type.", (void *)offsetof(amun_Torpedo, m_nType), 4,
        new CCopyProp("depth", "float", "Default torpedo's depth [m].", (void *)offsetof(amun_Torpedo, m_fDepth), 4,
        new CCopyProp("max_dive_angle", "float", "The torpedo's max dive angle [deg].", (void *)offsetof(amun_Torpedo, m_fMaxDiveAngle), 4,
        new CListProp("Speeds", "The torpedo's speeds settings.", (void *)offsetof(amun_Torpedo, m_pSpeeds), (void *)offsetof(amun_Torpedo, m_nSpeeds), sizeof(STorpSpeed),
            new CGroupProp("", "", 0,
                new CCopyProp("speed", "float", "The torpedo's speed [kt].", (void *)offsetof(STorpSpeed, m_fSpeed), 4,
                new CCopyProp("range", "float", "The torpedo's range at this speed [m].", (void *)offsetof(STorpSpeed, m_fRange), 4, 0)), 0),
        new CCopyProp("max_turn_angle", "float", "The torpedo's max turn angle [deg].", (void *)offsetof(amun_Torpedo, m_fMaxTurnAngle), 4,
        new CGroupProp("Detonating", "Torpedo's detonating settings.", 0,
            new CCopyProp("impulse", "float", "The impulse applied to the hitted hydro object [t*m/s].", (void *)offsetof(amun_Torpedo, m_fImpulse), 4,
            new CInstanceProp("splash", "object", "Water hit splash effect.", (void *)offsetof(amun_Torpedo, m_pSplash),
                (sRuntimeInstance **)&sObject::globallist, 0, 0,
            new CInstanceProp("dud_effect", "object", "Dud torpedo effect.", (void *)offsetof(amun_Torpedo, m_pDud),
                (sRuntimeInstance **)&sObject::globallist, 0, 0,
            new CInstanceProp("water_explosion", "object", "Water column explosion effect.", (void *)offsetof(amun_Torpedo, m_pWaterExpl),
                (sRuntimeInstance **)&sObject::globallist, 0, 0,
            new CInstanceProp("under_explosion", "object", "Under water explosion effect.", (void *)offsetof(amun_Torpedo, m_pUnderExpl),
                (sRuntimeInstance **)&sObject::globallist, 0, 0,
            new CInstanceProp("above_explosion", "object", "Above water explosion effect.", (void *)offsetof(amun_Torpedo, m_pAboveExpl),
                (sRuntimeInstance **)&sObject::globallist, 0, 0, 0)))))), 0)))))));
}
ENG_ASSERT_SIZE(STorpSpeed, 0x8);
ENG_ASSERT_OFFSET(STorpSpeed, m_fSpeed, 0x0);
ENG_ASSERT_OFFSET(STorpSpeed, m_fRange, 0x4);
ENG_ASSERT_OFFSET(amun_Torpedo, m_fImpulse, 0xe4);
ENG_ASSERT_OFFSET(amun_Torpedo, m_pSplash, 0xd0);
ENG_ASSERT_OFFSET(amun_Torpedo, m_pDud, 0xd4);
ENG_ASSERT_OFFSET(amun_Torpedo, m_pWaterExpl, 0xd8);
ENG_ASSERT_OFFSET(amun_Torpedo, m_pUnderExpl, 0xdc);
ENG_ASSERT_OFFSET(amun_Torpedo, m_pAboveExpl, 0xe0);
ENG_ASSERT_OFFSET(amun_Torpedo, m_nType, 0xa8);
ENG_ASSERT_OFFSET(amun_Torpedo, m_fDepth, 0xbc);
ENG_ASSERT_OFFSET(amun_Torpedo, m_fMaxDiveAngle, 0xc0);
ENG_ASSERT_OFFSET(amun_Torpedo, m_pSpeeds, 0xcc);
ENG_ASSERT_OFFSET(amun_Torpedo, m_nSpeeds, 0xc4);
ENG_ASSERT_OFFSET(amun_Torpedo, m_fMaxTurnAngle, 0xf0);
#include "../Sim/SimScene.h"         // CGameSim: m_time, m_water
#include "Hydro.h"                    // obj_Hydro: the hit unit's record (SSimFound::m_p) and commander
#include "../Particles/ParticleGenerator.h"   // ParticleGeneratorBase (the splash's generators)
#include "../Stability/Stability.h"   // (after the class ctor: an include before it changes that ctor's stack slots)
// SIM-112: not a bug of 1.4b (the switch FixMagneticPistolAxis was removed 2026-11-30; see below)
STAB_SWITCH(FixDudEffectRepeat, 1)
// FUNCTION: SH3SIM 0x100215c0 ??0amun_Torpedo@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
amun_Torpedo::amun_Torpedo(sRuntimeInstance **list, sObject *owner) : CSimAmmo(list, owner)
{
    m_nType = 0;
    m_nSpeeds = m_nSpeedSel = 0;
    m_pSpeeds = 0;
    m_pSplash = m_pDud = m_pWaterExpl = m_pUnderExpl = m_pAboveExpl = 0;
    m_pSteer = 0;
    m_fGyroAngle = 0;
    m_fYaw = m_fPitch = 0;
    m_fRunTimeLeft = 0;
    m_vRun[0] = m_vRun[1] = m_vRun[2] = 0;
    m_bCanHitLauncher = true;
    m_fDepth = 5.0f;
    m_fMaxDiveAngle = 20.0f;
    m_fImpulse = 2000.0f;
    m_fTurnRadius = 95.0f;
    m_fMaxTurnAngle = 135.0f;
    m_fTurnRate = 0.16263138f;                   // 0x3e2688d7, 1.4b's
    m_vLocalVel[0] = m_vLocalVel[1] = m_vLocalVel[2] = 0;
}

// FUNCTION: SH3SIM 0x100216b0 ??_Gamun_Torpedo@@UAEPAXI@Z

// The game date (CGameSim::m_time) is before year/month.
inline bool SimDateBefore(CGameSim *g, unsigned short y, unsigned short m)
{
    unsigned short gy = g->m_time.wYear;
    return !(gy > y || (gy == y && g->m_time.wMonth >= m));
}

// The copy made when a torpedo is fired.  It picks the pistol model from the torpedo type and the
// game date (types 0/1/7 get the improved pistol from July 1943, the early one before) and the
// maximum gyro angle (95 deg before May 1941, 135 deg after).
// FUNCTION: SH3SIM 0x100216d0 ??0amun_Torpedo@@QAE@AAV0@@Z
amun_Torpedo::amun_Torpedo(amun_Torpedo &other) : CSimAmmo(other)
{
    m_nType = other.m_nType;
    m_fDepth = other.m_fDepth;
    m_fMaxDiveAngle = other.m_fMaxDiveAngle;
    unsigned int n = other.m_nSpeeds;
    m_nSpeeds = n;
    m_pSpeeds = (other.m_pSpeeds && n * 8)
        ? (STorpSpeed *)memcpy(EngAlloc(n * 8, 0, 0), other.m_pSpeeds, n * 8) : 0;
    m_nSpeedSel = other.m_nSpeedSel;
    m_pSplash = other.m_pSplash;
    m_pDud = other.m_pDud;
    m_pWaterExpl = other.m_pWaterExpl;
    m_pUnderExpl = other.m_pUnderExpl;
    m_pAboveExpl = other.m_pAboveExpl;
    m_fImpulse = other.m_fImpulse;
    int steer = 0;
    switch (m_nType) {
    case 0: case 1: case 7:
        if (!SimDateBefore(m_pGame, 1943, 7)) {
            steer = 3;
            break;
        }
    case 2:
        steer = 1;
        break;
    case 3: case 4: case 8:
        steer = 2;
        break;
    case 5:
        steer = 4;
        break;
    case 6:
        steer = 5;
        break;
    case 9: case 10:
        steer = 6;
        break;
    }
    m_pSteer = new STorpSteer(steer);
    m_fTurnRadius = other.m_fTurnRadius;
    m_fMaxTurnAngle = SimDateBefore(m_pGame, 1941, 5) ? 95.0f : 135.0f;
    m_fGyroAngle = other.m_fGyroAngle;
    m_vRun[0] = m_vRun[1] = m_vRun[2] = m_fRunTimeLeft = m_fYaw = m_fPitch = 0;
    m_fTurnRate = other.m_fTurnRate;
    m_vLocalVel[0] = m_vLocalVel[1] = m_vLocalVel[2] = 0;
}

// FUNCTION: SH3SIM 0x10021910
amun_Torpedo::~amun_Torpedo()
{
    if (g_apSimTorpedoes[m_nType] == this)
        g_apSimTorpedoes[m_nType] = 0;
    if (m_pSpeeds)
        EngFree(m_pSpeeds);
    if (m_pSteer)
        EngFree(m_pSteer);
}

// FUNCTION: SH3SIM 0x100219b0
sRuntimeClass *amun_Torpedo::GetRuntimeClass()
{
    return &s_TorpedoClass;
}

// FUNCTION: SH3SIM 0x100219c0
void amun_Torpedo::CreateNet()
{
    new CSimTorpedoNet(this);
}

// Loading a torpedo prototype registers it as the prototype of its type (g_apSimTorpedoes), which
// the tube system clones when it fires that type.
// FUNCTION: SH3SIM 0x10021a20
int amun_Torpedo::Load(char *data, int size)
{
    int r = sRuntimeInstance::Load(data, size);
    if (m_pGame) {
        g_apSimTorpedoes[m_nType] = this;
        SetBC(m_fDepth);
    }
    return r;
}

// FUNCTION: SH3SIM 0x10021a70
void amun_Torpedo::Stop()
{
    running = false;
    if (target)
        SimForAllCtls((sObject *)target, SimStopCtls, this, 0x12, true);
}

// FUNCTION: SH3SIM 0x10021a90
void amun_Torpedo::Reset()
{
    running = true;
    if (target)
        SimForAllCtls((sObject *)target, SimResetCtls, this, 0x12, true);
}

// Spawn an effect at x/z of at (its own height kept).
inline sObject *SimSpawnXZ(sObject *proto, sObject *parent, const float *at)
{
    sObject *o = (sObject *)proto->Clone();
    o->RecCloneSubHierarchy(proto);
    o->ChangeParent(parent, false);
    o->local.t[0] = at[0];
    o->local.t[2] = at[2];
    o->local.flag = true;
    o->UpdateMatrix(1);
    return o;
}

// The visual effects of the explosion only: above-water explosion, or water column plus the
// underwater explosion (made 1.7x bigger).  Each effect is used once.
// FUNCTION: SH3SIM 0x10021ab0
void amun_Torpedo::Explode(float *at)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    if (at[1] > 0) {
        if (m_pAboveExpl) {
            sObject *proto = m_pAboveExpl;
            sObject *o = (sObject *)proto->Clone();
            o->RecCloneSubHierarchy(proto);
            o->ChangeParent(obj->parent, false);
            o->local.t[0] = at[0];
            o->local.t[1] = at[1];
            o->local.t[2] = at[2];
            o->local.flag = true;
            o->UpdateMatrix(1);
            m_pAboveExpl = 0;
        }
        return;
    }
    if (m_pWaterExpl) {
        SimSpawnXZ(m_pWaterExpl, obj->parent, at);
        m_pWaterExpl = 0;
    }
    if (m_pUnderExpl) {
        m_pUnderExpl = SimSpawn(m_pUnderExpl, obj->parent, obj->local.t);
        for (sRuntimeInstance *e = (sRuntimeInstance *)m_pUnderExpl->renderControllers; e; e = (sRuntimeInstance *)e->next) {
            if (e->IsKindOf(0xB056FA34)) {
                ((ParticleGeneratorBase *)e)->m_SizeScale *= 1.7f;
                break;
            }
        }
        m_pUnderExpl = 0;
    }
}

// A real detonation: effects, the net message to the clients, and the hit manager's explosion
// (radius 1.5 scene units = 15 m) which damages the unit hit.
#include "SimModHooks.h"   // the mod API's weapon events (WP4; nothing without the API)
#if defined(SH3MOD_DLL)
// SH3EV_TORPEDO_HIT (5D D2): Update's contact detonation tells Detonate its cause and the contact's cosine (else the
// magnetic pistol); cleared by Detonate.
static int s_modContact;
static float s_modContactCos;
// The manager's explosion between the hull's damage before and after, then the event (a helper of its own: see
// SimModHooks.h).
static __declspec(noinline) void ModTorpedoDetonate(amun_Torpedo *t, float *at, SRayHit *hit)
{
    int contact = s_modContact;             // (the statics are used only while a mod listens)
    s_modContact = 0;
    float point[3] = { at[0], at[1], at[2] };      // (the hit is the manager's record: Explode fills it again)
    SimModHit h = { 0, 0, { point[0], point[1], point[2] } };
    if (hit)
        h = SimModTakeHit(hit);
    float before = SimModHullDamage(hit ? &h : 0);
    SimHitMgr(t->m_pGame)->Explode(at, 1.5f, t, hit);
    SimModTorpedoHit(SH3TH_DETONATED, contact ? SH3TC_CONTACT : SH3TC_MAGNETIC, t, (CSimController *)t->m_Link.m_pTarget,
                     point, hit ? &h : 0, before, SimModHullDamage(hit ? &h : 0), contact ? s_modContactCos : 0.0f);
}
// A failed contact: the torpedo's course against the hull's normal n
static __declspec(noinline) void ModTorpedoFailed(amun_Torpedo *t, SRayHit *hit, const float *n, int kind)
{
    sObject *obj = (sObject *)t->target;
    float z[3] = { obj->local.m[0][2], obj->local.m[1][2], obj->local.m[2][2] };
    float c = -(z[0] * n[0] + z[1] * n[1] + z[2] * n[2]);
    SimModHit h = SimModTakeHit(hit);
    float d = SimModHullDamage(&h);
    SimModTorpedoHit(kind, SH3TC_CONTACT, t, (CSimController *)t->m_Link.m_pTarget, h.at, &h, d, d, c);
}
#endif
// FUNCTION: SH3SIM 0x10021c70
void amun_Torpedo::Detonate(SRayHit *hit)
{
    float *at = hit ? hit->m_vPoint : ((sObject *)target)->local.t;
    Explode(at);
    if (m_bMaster && m_pNet)
        m_pNet->Message(SIMMSG_TORPEDOEXPL, (uintptr_t)at, 0);
    if (SH3MOD_DLL_LISTENING(SH3EV_EXPLOSION))
        SimModExplosion(SH3XK_TORPEDO, this, (CSimController *)m_Link.m_pTarget, at, 15.0f,
                        hit ? (CSimController *)hit->m_pBody : 0);
#if defined(SH3MOD_DLL)
    if (SH3MOD_DLL_LISTENING(SH3EV_TORPEDO_HIT) && SimHitMgr(m_pGame)) {
        ModTorpedoDetonate(this, at, hit);
        return;
    }
#endif
    if (SimHitMgr(m_pGame))
        SimHitMgr(m_pGame)->Explode(at, 1.5f, this, hit);
}

// The torpedo fails (end of its range, or a hard dud impact): its sub-controllers (propeller
// effects etc.) stop, the engine speed becomes 0 (it then sinks, see Update), the depth setting is
// pushed out of reach and the pistol is removed so it can no longer detonate.
// FUNCTION: SH3SIM 0x10021cd0
void amun_Torpedo::Dud()
{
    SimForAllCtls((sObject *)target, SimStopCtls, this, 0x12, false);
    SimDetach((sObject *)target, ((sObject *)target)->parent);
    m_vRun[0] = 0;
    m_fDepth = 100.0f;
    if (m_pSteer) {
        EngFree(m_pSteer);
        m_pSteer = 0;
    }
}

// The running depth setting, limited to 1..25 m.
// FUNCTION: SH3SIM 0x10021d30
void amun_Torpedo::SetBC(float v)
{
    m_fDepth = SimClamp(v, 1.0f, 25.0f);
}

#if defined(SH3MOD_DLL)
// SH3F_TORPEDO_FAILURE (5D D2): the pistol record as the copy constructor built it (metres, the unscaled premature
// rate), before Init scales it; only what a mod changed is written back.
static __declspec(noinline) void ModTorpedoFailure(amun_Torpedo *t)
{
    STorpSteer *s = t->m_pSteer;
    CSimController *owner = (CSimController *)t->m_Link.m_pTarget;
    SH3Unit o = SimModUnit(owner);
    GameplaySettings *gs = GetGameplaySettings();
    SH3CtxTorpedoFailure ctx = { sizeof(ctx), SH3MOD_ROUND(t, SH3WK_TORPEDO, o), o, t->m_nType,
                                 gs && gs->m_bSwitch[10] ? 1 : 0 };
    float *tab = &s->m_fDudCos1;
    SH3TorpedoPistol p, g;
    p.armDistance = s->m_fArmDist;
    for (int i = 0; i < 4; i++) {
        p.dudCos[i] = tab[i * 2];
        p.dudChance[i] = tab[i * 2 + 1];
    }
    p.prematureRate = s->m_fPrematureRate;
    p.magnetic = s->m_bMagnetic ? 1 : 0;
    g = p;
    SH3MOD_FILTER_VALUE(SH3F_TORPEDO_FAILURE, &ctx, &p, sizeof(p));
    if (p.armDistance != g.armDistance && p.armDistance - p.armDistance == 0.0f && p.armDistance >= 0.0f)
        s->m_fArmDist = p.armDistance;
    for (int i = 0; i < 4; i++) {
        if (p.dudCos[i] != g.dudCos[i] && p.dudCos[i] >= -1.0f && p.dudCos[i] <= 1.0f)   // (a cosine)
            tab[i * 2] = p.dudCos[i];
        if (p.dudChance[i] != g.dudChance[i] && p.dudChance[i] >= 0.0f && p.dudChance[i] <= 1.0f)
            tab[i * 2 + 1] = p.dudChance[i];
    }
    if (p.prematureRate != g.prematureRate && p.prematureRate - p.prematureRate == 0.0f && p.prematureRate >= 0.0f)
        s->m_fPrematureRate = p.prematureRate;
    if (p.magnetic != g.magnetic)
        s->m_bMagnetic = p.magnetic != 0;
}

// SH3OV_WEAPON_GUIDANCE (5D D2).  The game's yaw is radians with the compass the other way round (a forward axis of
// (-sin yaw, 0, cos yaw) in x east, z north): compass = -yaw.
static float ModCompass(float yaw)
{
    double c = -yaw * 57.295779513;
    c -= 360.0 * floor(c / 360.0);
    return c >= 360.0 ? 0.0f : (float)c;
}
// The context and the game's order for Launch / Steer, the order's changed fields applied.
static __declspec(noinline) void ModGuide(amun_Torpedo *t, int call, float dt)
{
    CSimController *owner = (CSimController *)t->m_Link.m_pTarget;
    SH3ModOverrideMatch m = SimModWeaponMatch(owner, SH3WK_TORPEDO);
    SH3GuidanceState s;
    memset(&s, 0, sizeof(s));
    s.size = sizeof(s);
    s.weapon = SH3WK_TORPEDO;
    s.round = SH3MOD_ROUND(t, SH3WK_TORPEDO, m.unit);
    s.owner = m.unit;
    s.torpedoType = t->m_nType;
    s.fields = SH3GO_COURSE | SH3GO_DEPTH | SH3GO_SPEED | SH3GO_TURN_RATE;
    SimModMapPos(t, ((sObject *)t->target)->world.t, &s.x, &s.z, &s.y);
    s.heading = ModCompass(t->m_fYaw);
    s.pitch = t->m_fPitch * 57.29578f;
    s.speed = t->m_vLocalVel[2] / 0.051499933f;
    s.distanceRun = t->m_vRun[2] * 10.0f;
    s.range = t->m_vRun[1] * 10.0f;
    s.dt = dt;
    SH3GuidanceOrder g = { ModCompass(t->m_fGyroAngle), t->m_fDepth * 10.0f, t->m_vRun[0] / 0.051499933f,
                           t->m_fTurnRate * 57.29578f, 0.0f };
    SH3GuidanceOrder o = g;
    if (SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, &m, call, &s, &o) != SH3MOD_OK)
        return;
    if (o.course != g.course && o.course - o.course == 0.0f) {     // (the shorter way round from the heading now)
        double d = -o.course / 57.295779513 - t->m_fYaw;
        d -= 6.283185307 * floor((d + 3.141592654) / 6.283185307);
        t->m_fGyroAngle = t->m_fYaw + (float)d;
    }
    if (o.depth != g.depth && o.depth - o.depth == 0.0f)
        t->m_fDepth = (o.depth < 0.5f ? 0.5f : o.depth > 100.0f ? 100.0f : o.depth) * 0.1f;
    if (o.speed != g.speed && o.speed - o.speed == 0.0f)
        t->m_vRun[0] = (o.speed < 0.0f ? 0.0f : o.speed > 60.0f ? 60.0f : o.speed) * 0.051499933f;
    if (o.turnRate != g.turnRate && o.turnRate - o.turnRate == 0.0f)
        t->m_fTurnRate = (o.turnRate < 0.0f ? 0.0f : o.turnRate > 90.0f ? 90.0f : o.turnRate) / 57.29578f;
}
// Fuse: the game's answer `game`; n the hull's normal (a contact) or 0; hit the manager's record or 0.
static __declspec(noinline) bool ModTorpedoFuse(amun_Torpedo *t, int cause, bool game, const float *n, float signal,
                                                SRayHit *hit)
{
    CSimController *owner = (CSimController *)t->m_Link.m_pTarget;
    SH3ModOverrideMatch m = SimModWeaponMatch(owner, SH3WK_TORPEDO);
    sObject *obj = (sObject *)t->target;
    SH3GuidanceFuse f;
    memset(&f, 0, sizeof(f));
    f.size = sizeof(f);
    f.weapon = SH3WK_TORPEDO;
    f.round = SH3MOD_ROUND(t, SH3WK_TORPEDO, m.unit);
    f.owner = m.unit;
    f.cause = cause;
    f.target = hit ? SimModUnit((CSimController *)hit->m_pBody) : SH3_NO_UNIT;
    SimModMapPos(t, hit ? hit->m_vPoint : obj->local.t, &f.x, &f.z, &f.y);
    if (n) {
        float c = -(obj->local.m[0][2] * n[0] + obj->local.m[1][2] * n[1] + obj->local.m[2][2] * n[2]);
        f.impactCos = c < 1.0f ? c : 1.0f;
    }
    f.signal = signal;
    sh3i32 d = game ? 1 : 0;
    if (SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, &m, SH3MOD_GUIDANCE_FUSE, &f, &d) != SH3MOD_OK)
        return game;
    return d != 0;
}
#endif
// The launch: converts the settings to simulation units (depth and distances / 10, degrees to
// radians, tonnes to kg), clamps the speed setting index and the gyro angle (+-max_turn_angle),
// turns the gyro angle into an absolute course (relative to the launch heading), and sets up
// m_vRun = (speed, range, distance run) and the turn rate m_fTurnRate = speed / turn radius.  A torpedo
// without speed settings removes itself.
// FUNCTION: SH3SIM 0x10021d80
int amun_Torpedo::Init()
{
    int r = CSimController::Init();
    if (r)
        return r;
    sObject *obj = (sObject *)target;
    SetBC(m_fDepth);
    m_fDepth *= 0.1f;
    m_fMaxDiveAngle *= 0.017453292f;
    if (m_nSpeeds <= 0) {
        obj->parent->RemoveChild(obj, true, true);
        return 1;
    }
    m_nSpeedSel = m_nSpeedSel < 0 ? 0 : (m_nSpeedSel > m_nSpeeds ? m_nSpeeds : m_nSpeedSel);
    m_fImpulse *= 1016.047f;
#if defined(SH3MOD_DLL)
    if (m_pSteer && SH3MOD_FILTERING(SH3F_TORPEDO_FAILURE))
        ModTorpedoFailure(this);
#endif
    if (m_pSteer) {
        m_pSteer->m_fArmDist *= 0.1f;
        m_pSteer->m_fPrematureRate *= m_pSpeeds[m_nSpeedSel].m_fSpeed / m_pSpeeds[m_nSpeedSel].m_fRange;
    }
    m_fTurnRadius *= 0.1f;
    m_fMaxTurnAngle *= 0.017453292f;
    SimWrap(&m_fGyroAngle, -3.1415925f, 3.1415925f);
    m_fGyroAngle = SimClamp(m_fGyroAngle, -m_fMaxTurnAngle, m_fMaxTurnAngle);
    float a[3];
    obj->local.ToRadAngles(a, (AxisMode)2);
    m_fYaw = a[1];
    SimWrap(&m_fYaw, -3.1415925f, 3.1415925f);
    m_fPitch = a[0];
    SimWrap(&m_fPitch, -3.1415925f, 3.1415925f);
    m_fGyroAngle += m_fYaw;
    SimScale(m_vLocalVel, m_vLocalVel, 0.1f);
    STorpSpeed *sp = &m_pSpeeds[m_nSpeedSel];
    m_vRun[2] = 0;
    m_vRun[0] = sp->m_fSpeed * 0.051499933f;
    m_vRun[1] = sp->m_fRange * 0.1f;
    m_List.m_nMember = (intptr_t)this;
    m_fTurnRate = m_vRun[0] / m_fTurnRadius;
    m_List.Link((sAutoList **)&CSimController::s_p44984);
#if defined(SH3MOD_DLL)
    if (SH3MOD_OWNED(SH3OV_WEAPON_GUIDANCE))    // the mod API (5D D2): SH3OV_WEAPON_GUIDANCE's Launch
        ModGuide(this, SH3MOD_GUIDANCE_LAUNCH, 0.0f);
#endif
    return 0;
}

// The drag step of a velocity component: (|v| + 1) * v * dt, never more than v.
inline float SimDampStep(float v, float dt)
{
    float s = v < 0 ? -1.0f : 1.0f;
    float d = (float)fabs(SimDrag(v)) * dt;
    float a = (float)fabs(v);
    return (d < a ? d : a) * s;
}

#include "SimClampXform.h"   // SimXform

inline float SimDot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// The run, in sub-steps of at most 0.05 s (m_vLocalVel: velocity in the torpedo's own frame):
// - the master copy first lets the derived class steer (Steer: pattern/ladder/homing course);
// - out of the water (above the wave height) only gravity acts; in the water the sideways and
//   vertical velocity is damped, the forward speed approaches the set speed at 0.515 units/s^2,
//   and with the engine stopped the torpedo sinks towards 3 m/s;
// - pitch approaches (depth error clamped to +-1 unit) * max dive angle at 5 deg/s; once more than
//   10 m are run, the heading turns towards the gyro course at m_fTurnRate rad/s;
// - the master copy then checks: deeper than 300 m -> destroyed; past the range -> dud; the
//   pistol (only once the arming distance is run): random premature detonation in waves
//   (Poisson draw: waves * rate * dt against -log(uniform)), a traced hit along the torpedo's
//   length (ignoring the launcher in the first 10 m), the dud-by-angle draw, the bounce off the
//   hull (restitution 1.3, deflected along the surface; a hard dud stops the engine), and the
//   magnetic proximity signal from a 2 m trace at the torpedo, which detonates it once the
//   signal falls 0.05 below its maximum (the torpedo has passed its closest point to a hull).
// FUNCTION: SH3SIM 0x10021fc0
void amun_Torpedo::Update(float dt)
{
    float rem = dt;
    sObject *obj = (sObject *)target;
    if (rem > 0.0005f) {
    Transform3D *T = &obj->local;
    do {
        dt = rem < 0.05f ? rem : 0.05f;
        m_fRunTimeLeft -= dt;
        if (m_fRunTimeLeft < 0)
            m_fRunTimeLeft = 0;
        Transform3D old = obj->local;
        if (m_bMaster)
            Steer(dt);
#if defined(SH3MOD_DLL)
        if (m_bMaster && SH3MOD_OWNED(SH3OV_WEAPON_GUIDANCE))      // (5D D2: Steer, after the game's)
            ModGuide(this, SH3MOD_GUIDANCE_STEER, dt);
#endif
        if (obj->local.t[1] > -0.1f
            && X87_STORED(obj->local.t[1] - m_pGame->m_water.GetHeight(obj->local.t[0], obj->local.t[2])) >= 0) {
            float g = dt * -0.98100007f;
            m_vLocalVel[0] += g * obj->local.m[1][0];
            m_vLocalVel[1] += g * obj->local.m[1][1];
            m_vLocalVel[2] += g * obj->local.m[1][2];
            SimApproach(&m_fPitch, SimClamp(-obj->local.t[1] - m_fDepth, -1.0f, 1.0f) * m_fMaxDiveAngle, 0.4363323f, dt);
        } else {
            if (m_vRun[0] != 0) {
                if (m_vLocalVel[1] != 0)
                    m_vLocalVel[1] -= SimDampStep(m_vLocalVel[1], dt);
            } else
                SimApproach(&m_vLocalVel[1], -0.3f, 0.03f, dt);
            if (m_vLocalVel[0] != 0)
                m_vLocalVel[0] -= SimDampStep(m_vLocalVel[0], dt);
            SimApproach(&m_vLocalVel[2], m_vRun[0], 0.51499933f, dt);
            m_vRun[2] += dt * m_vLocalVel[2];
        }
        float a[3];
        SimScale((float *)a, m_vLocalVel, dt);
        SimXform(obj->local.t, *T, (float *)a);
        if (a[1] != 0 && old.t[1] >= 0 && obj->local.t[1] <= 0 && m_pSplash) {
            float at[3] = { obj->local.t[0], 0, obj->local.t[2] };
            m_pSplash = SimSpawn(m_pSplash, obj->parent, at);
            for (sRuntimeInstance *e = (sRuntimeInstance *)m_pSplash->renderControllers; e; e = (sRuntimeInstance *)e->next) {
                if (e->IsKindOf(0xB056FA34)) {
                    float k = SimClamp(-SimDot(m_vLocalVel, obj->local.m[1]), 0.1f, 1.5f);
                    ((ParticleGeneratorBase *)e)->m_SizeScale *= SimRandom(1.0f, 1.5f) * k;
                    break;
                }
            }
            m_pSplash = 0;
        }
        SimApproach(&m_fPitch, SimClamp(-obj->local.t[1] - m_fDepth, -1.0f, 1.0f) * m_fMaxDiveAngle, 0.08726646f, dt);
        if (m_vRun[2] > 1.0f)
            SimApproach(&m_fYaw, m_fGyroAngle, m_fTurnRate, dt);
        m_fYaw -= dt * m_vLocalVel[0] * 1.5f;
        obj->local.SetRotation(m_fPitch, m_fYaw, 0, (AxisMode)2);
        obj->local.flag = true;
        if (m_bMaster) {
            if (obj->local.t[1] < -30.0f)
                goto die;
            if (m_vRun[2] > m_vRun[1] && m_vRun[0] != 0)
                Dud();
            STorpSteer *s = 0;
            float chance = 0;
            if (m_pSteer && m_vRun[2] > m_pSteer->m_fArmDist) {
                s = m_pSteer;
                if (s->m_bMagnetic)
                    chance = (float)(_SimMan::s_pSimMan->m_fWaves * s->m_fPrematureRate * dt
                                     > 22.18071f - (float)log((float)Random32() + 1.1754944e-38f));
            }
            SRayHit *hit = 0;
            SH3ColManager *mgr = SimHitMgr(m_pGame);
            if (mgr) {
                float r = STAB_SEL(SimRadius(obj), obj->geometry->radius);   // SIM-115: a root without geometry (the first child's)
                float from[3], to[3];
                from[0] = from[1] = 0;
                from[2] = -r;
                to[0] = to[1] = 0;
                to[2] = r;
                SimXform(from, old, from);
                SimXform(to, *T, to);
                hit = mgr->RayCollide(from, to, 0, this);
                if (hit && ((CSimController *)hit->m_pBody != (CSimController *)m_Link.m_pTarget || m_vRun[2] > 1.0f)) {
                    CSimUnitBase *u = (CSimUnitBase *)hit->m_pBody;
                    float uv[3];
                    if (u)
                        SimScale((float *)uv, u->m_vV, 0.1f);
                    else
                        uv[0] = uv[1] = uv[2] = 0;
                    float *n = hit->m_vNormal;
                    float d[3];
                    d[0] = SimDot(obj->local.m[0], m_vLocalVel) - uv[0];
                    d[1] = SimDot(obj->local.m[1], m_vLocalVel) - uv[1];
                    d[2] = SimDot(obj->local.m[2], m_vLocalVel) - uv[2];
                    float k = -1.3f * SimDot(d, n);
                    d[0] += k * n[0];
                    d[1] += k * n[1];
                    d[2] += k * n[2];
                    VectorInverseRotate(*(float (*)[3])m_vLocalVel, obj->local.m, d);
                    if (s) {
                        float z[3] = { obj->local.m[0][2], obj->local.m[1][2], obj->local.m[2][2] };
                        float c = -SimDot(z, n);
                        if (!(c < 1.0f))    // (the original's NaN form: a NaN cosine becomes 1)
                            c = 1.0f;
#if defined(SH3MOD_DLL)
                        if (SH3MOD_OWNED(SH3OV_WEAPON_GUIDANCE)) {    // (5D D2: the game's roll, then Fuse)
                            bool game = false;
                            float *tb = &s->m_fDudCos1;
                            for (unsigned int i = 0; i < 4; i++)
                                if (c <= tb[i * 2]) {
                                    game = Random32() * (1.0 / 4294967296.0) >= tb[i * 2 + 1];
                                    break;
                                }
                            if (ModTorpedoFuse(this, SH3FC_CONTACT, game, n, 0.0f, hit)) {
                                if (SH3MOD_DLL_LISTENING(SH3EV_TORPEDO_HIT)) {
                                    s_modContact = 1;
                                    s_modContactCos = c;
                                }
                                goto boom;
                            }
                        } else
#endif
                        {
                        float *tab = &s->m_fDudCos1;
                        for (unsigned int i = 0; i < 4; i++) {
                            if (c <= tab[i * 2]) {
                                if (Random32() * (1.0 / 4294967296.0) >= tab[i * 2 + 1]) {
#if defined(SH3MOD_DLL)
                                    if (SH3MOD_DLL_LISTENING(SH3EV_TORPEDO_HIT)) {
                                        s_modContact = 1;   // (SH3EV_TORPEDO_HIT's cause)
                                        s_modContactCos = c;
                                    }
#endif
                                    goto boom;
                                }
                                break;
                            }
                        }
                        }
                    }
#if defined(SH3MOD_DLL)
                    if (!s && m_pSteer && SH3MOD_OWNED(SH3OV_WEAPON_GUIDANCE)
                        && ModTorpedoFuse(this, SH3FC_UNARMED, false, n, 0.0f, hit))
                        goto boom;
#endif
                    if (!hit->m_pBody)
                        goto die;
#if defined(SH3MOD_DLL)
                    if (SH3MOD_DLL_LISTENING(SH3EV_TORPEDO_HIT))      // a failed contact (before the game's dud)
                        ModTorpedoFailed(this, hit, n, s || !m_pSteer ? SH3TH_DUD : SH3TH_UNARMED);
#endif
                    if (m_pDud) {
                        SimSpawn(m_pDud, obj->parent, hit->m_vPoint);
                        // SIM-113 (B, FixDudEffectRepeat): the original keeps m_pDud, so every 0.05 s sub-step that
                        // touches the hull spawns the effect again; the fix spawns it once, as the splash and the
                        // explosion effects (cleared after use).
                        if (STAB_FIX(FixDudEffectRepeat))
                            m_pDud = 0;
                    }
                    if (k > 0.051499937f) {
                        Dud();
                        s = 0;
                    }
                    float *h = hit->m_vDir;
                    m_fGyroAngle = m_fYaw - (h[2] * n[0] - h[0] * n[2]);
                    float e[3];
                    e[0] = to[0] - hit->m_vPoint[0];
                    e[1] = to[1] - hit->m_vPoint[1];
                    e[2] = to[2] - hit->m_vPoint[2];
                    float *pos = obj->local.t;     // (and the position: re-read after each step)
                    pos[0] -= e[0];
                    pos[1] -= e[1];
                    pos[2] -= e[2];
                    float p = SimDot((float *)e, n);
                    to[0] = p * n[0];
                    to[1] = p * n[1];
                    to[2] = p * n[2];
                    e[0] -= to[0];
                    e[1] -= to[1];
                    e[2] -= to[2];
                    pos[0] += e[0];
                    pos[1] += e[1];
                    pos[2] += e[2];
                } else {
                    if (!s)
                        goto next;
                    if (s->m_bMagnetic) {
                        float *pos = obj->local.t;
                        hit = mgr->RayCollide(0, pos, 0.2f, this);
                        if (hit) {
                            float d[3];
                            d[0] = hit->m_vPoint[0] - pos[0];
                            d[1] = hit->m_vPoint[1] - pos[1];
                            d[2] = hit->m_vPoint[2] - pos[2];
                            FastNormalize(d, d);
                            // SIM-112: 1.4b takes the vertical component d[1] (world y: the hull overhead). 0x10022ca9
                            // reads [esp+0x24] while FastNormalize's two arguments are still pushed (= d+4); the DLL
                            // rebuild (v1.3 .. v2.0) read it after the add esp,8 and wrote d[2], a reconstruction error.
                            float c = (float)fabs(d[1]);
                            chance = c > 0.7f ? c : 0;
                        }
                    }
                }
            }
            if (s && s->m_bMagnetic) {
#if defined(SH3MOD_DLL)
                if (SH3MOD_OWNED(SH3OV_WEAPON_GUIDANCE)
                        ? ModTorpedoFuse(this, SH3FC_MAGNETIC, chance + 0.05f < *(float *)&s->m_nMaxSignal, 0, chance, hit)
                        : chance + 0.05f < *(float *)&s->m_nMaxSignal) {
#else
                if (chance + 0.05f < *(float *)&s->m_nMaxSignal) {
#endif
boom:
                    Detonate(hit);
                    goto die;
                }
                if (*(float *)&s->m_nMaxSignal < chance)
                    *(float *)&s->m_nMaxSignal = chance;
            }
        }
next:
        rem -= dt;
    } while (rem > 0.0005f);
    return;
die:
    if (rem > 0.0005f) {
        m_pWaterExpl = 0;
        Explode(((sObject *)target)->local.t);
        Destroy(true);
    }
    }
}

// The push given to the unit hit: an upward impulse ("Detonating/impulse") at the hit point
// (lever arm shortened lengthwise), repeated after 1 s, and a 5x downward one after 0.3 s, which
// lifts and drops the hull; then the unit's damage/target interface is notified.
// FUNCTION: SH3SIM 0x10022d80
void amun_Torpedo::Hit(SRayHit *hit)
{
    CSimAmmo::Hit(hit);
    CSimUnitBase *unit = (CSimUnitBase *)hit->m_pBody;
    if (!unit)
        return;
    float *at = hit->m_vPoint;
    float j[3], r[3];
    j[0] = 0;
    j[1] = m_fImpulse;
    j[2] = 0;
    r[0] = at[3] - unit->m_vCenter[0];
    r[1] = at[4] - unit->m_vCenter[1];
    r[2] = at[5] - unit->m_vCenter[2];
    SimScale(r, r, 10.0f);
    r[0] *= 0.25f;
    unit->ApplyImpulse(j, r);
    unit->AddDelayedImpulse(j, r, 1.0f);
    r[2] *= 0.25f;
    j[1] *= -5.0f;
    unit->AddDelayedImpulse(j, r, 0.3f);
    if (unit->m_bMaster) {
        CUnit *f = ((obj_Hydro *)unit)->m_p;
        if (f && SimUnitCmdr(f))
            SimUnitCmdr(f)->Message(SIMCONTROLLER_CLASSID, 0, 0);
    }
}
