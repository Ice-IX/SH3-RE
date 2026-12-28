// DepthCharge.cpp - amun_DepthCharge (our file name; the runtime class name
// "amun_DepthCharge", its description and the property names are attested).  TU 23 of the map
// in re/archive/docs/sh3sim.md: 0x1001f2d0-0x1002029f.  The class is declared in Amun.h (amun_Bomb, TU 22,
// derives from it).  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: a depth charge dropped from a rack or thrown by a K-gun or
// hedgehog.  It falls through the air under gravity, splashes, sinks at its "fall_speed" and
// explodes when it passes its (randomised) detonation depth or when its path hits an object; the
// explosion itself (damage) is done by the game's hit manager in sh3.exe, the push it gives the
// unit hit is applied here (Hit).
//
// Units: the properties are in metres, m/s and t*m/s (as their descriptions say); Init converts
// them into scene units, which are 10 m (the factor 0.1 throughout), and tonnes into kg (x
// 1016.047, the long ton).  Positive scene y is above the sea surface.
#include "Amun.h"
#include "SimUnit.h"
#include "SimMath.h"
#include "../Particles/ParticleGenerator.h"   // ParticleGeneratorBase (the splash's generators)

static amun_DepthChargeClass s_DepthChargeClass;

// FUNCTION: SH3SIM 0x1001f2d0
unsigned int amun_DepthCharge::GetClassID()
{
    return DEPTHCHARGE_CLASSID;
}

// FUNCTION: SH3SIM 0x1001f2e0
sRuntimeInstance *amun_DepthCharge::Clone()
{
    return new amun_DepthCharge(*this);
}

// FUNCTION: SH3SIM 0x1001f310 amun_DepthChargeClass::CreateInstance

// FUNCTION: SH3SIM 0x1001f340
amun_DepthChargeClass::amun_DepthChargeClass()
{
    ExportClass("amun_DepthCharge", "Depth Charge Controller.", (RuntimeCategory)1000,
        new CCopyProp("fall_speed", "float", "The under water falling speed [m/s]", (void *)offsetof(amun_DepthCharge, m_fFallSpeed), 4,
        new CCopyProp("detonate_depth", "float", "The detonating depth [m]", (void *)offsetof(amun_DepthCharge, m_fDetonateDepth), 4,
        new CCopyProp("depth_precision", "float", "The depth sensor precision [m]", (void *)offsetof(amun_DepthCharge, m_fPrecision), 4,
        new CCopyProp("explosion_range", "float", "The explosion range [m]", (void *)offsetof(amun_DepthCharge, m_fRange), 4,
        new CCopyProp("explosion_impulse", "float", "The explosion impulse [t*m/s]", (void *)offsetof(amun_DepthCharge, m_fImpulse), 4,
        new CInstanceProp("splash", "object", "Water hit splash effect.", (void *)offsetof(amun_DepthCharge, m_pSplash),
            (sRuntimeInstance **)&sObject::globallist, 0, 0,
        new CInstanceProp("bubbles", "object", "Water bubbles effect.", (void *)offsetof(amun_DepthCharge, m_pBubbles),
            (sRuntimeInstance **)&sObject::globallist, 0, 0,
        new CInstanceProp("water_explosion", "object", "Water column explosion effect.", (void *)offsetof(amun_DepthCharge, m_pWaterExpl),
            (sRuntimeInstance **)&sObject::globallist, 0, 0,
        new CInstanceProp("under_explosion", "object", "Under water explosion effect.", (void *)offsetof(amun_DepthCharge, m_pUnderExpl),
            (sRuntimeInstance **)&sObject::globallist, 0, 0,
        new CInstanceProp("above_explosion", "object", "Above water explosion effect.", (void *)offsetof(amun_DepthCharge, m_pAboveExpl),
            (sRuntimeInstance **)&sObject::globallist, 0, 0, 0)))))))))));
}
ENG_ASSERT_OFFSET(amun_DepthCharge, m_fFallSpeed, 0xa8);
ENG_ASSERT_OFFSET(amun_DepthCharge, m_fDetonateDepth, 0xb0);
ENG_ASSERT_OFFSET(amun_DepthCharge, m_fPrecision, 0xb4);
ENG_ASSERT_OFFSET(amun_DepthCharge, m_fRange, 0xb8);
ENG_ASSERT_OFFSET(amun_DepthCharge, m_fImpulse, 0xbc);
ENG_ASSERT_OFFSET(amun_DepthCharge, m_pSplash, 0xc0);
ENG_ASSERT_OFFSET(amun_DepthCharge, m_pBubbles, 0xc4);
ENG_ASSERT_OFFSET(amun_DepthCharge, m_pWaterExpl, 0xc8);
ENG_ASSERT_OFFSET(amun_DepthCharge, m_pUnderExpl, 0xcc);
ENG_ASSERT_OFFSET(amun_DepthCharge, m_pAboveExpl, 0xd0);

// FUNCTION: SH3SIM 0x1001f650 ??0amun_DepthCharge@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
amun_DepthCharge::amun_DepthCharge(sRuntimeInstance **list, sObject *owner) : CSimAmmo(list, owner)
{
    m_pSplash = m_pBubbles = m_pWaterExpl = m_pUnderExpl = m_pAboveExpl = 0;
    m_bAlignToVel = false;
    m_fHitRadius = 0.1f;
    m_fFallSpeed = 3.0f;
    m_fDetonateDepth = 25.0f;
    m_fPrecision = 5.0f;
    m_fRange = 30.0f;
    m_fImpulse = 2000.0f;
    m_vVel[0] = m_vVel[1] = m_vVel[2] = 0;
    m_vSpin[0] = m_vSpin[1] = m_vSpin[2] = 0;
}

// FUNCTION: SH3SIM 0x1001f6f0 ??0amun_DepthCharge@@QAE@AAV0@@Z
amun_DepthCharge::amun_DepthCharge(amun_DepthCharge &other) : CSimAmmo(other)
{
    m_fHitRadius = other.m_fHitRadius;
    m_fFallSpeed = other.m_fFallSpeed;
    m_fDetonateDepth = other.m_fDetonateDepth;
    m_fPrecision = other.m_fPrecision;
    m_fRange = other.m_fRange;
    m_fImpulse = other.m_fImpulse;
    m_pSplash = other.m_pSplash;
    m_pBubbles = other.m_pBubbles;
    m_pWaterExpl = other.m_pWaterExpl;
    m_pUnderExpl = other.m_pUnderExpl;
    m_pAboveExpl = other.m_pAboveExpl;
    m_bAlignToVel = other.m_bAlignToVel;
    m_vVel[0] = other.m_vVel[0];
    m_vVel[1] = other.m_vVel[1];
    m_vVel[2] = other.m_vVel[2];
    m_vSpin[0] = other.m_vSpin[0];
    m_vSpin[1] = other.m_vSpin[1];
    m_vSpin[2] = other.m_vSpin[2];
}

// FUNCTION: SH3SIM 0x1001f7e0
sRuntimeClass *amun_DepthCharge::GetRuntimeClass()
{
    return &s_DepthChargeClass;
}

// Converts the designer values to simulation units once the object exists: the hit radius is at
// least the geometry radius, the sink rate becomes a drag-adjusted scene-units/s value, the
// detonation depth gets +-depth_precision of random error (and at least 2 m), and the impulse is
// turned from tonnes to kg.
#if defined(SH3MOD_DLL)
#include "SimModHooks.h"   // SH3OV_WEAPON_GUIDANCE (the mod API, 5D D2; the VC7.1 build keeps its one include below)
// SH3OV_WEAPON_GUIDANCE's context for a depth charge or a bomb (5D D2).
static void ModFallingMatch(amun_DepthCharge *d, SH3ModOverrideMatch *m, int *weapon)
{
    *weapon = d->IsKindOf(BOMB_CLASSID) ? SH3WK_BOMB : SH3WK_DEPTH_CHARGE_RACK;
    *m = SimModWeaponMatch((CSimController *)d->m_Link.m_pTarget, *weapon);
}
// Launch: the detonation depth after the game's random error.
static __declspec(noinline) void ModFallingLaunch(amun_DepthCharge *d)
{
    SH3ModOverrideMatch m;
    SH3GuidanceState s;
    memset(&s, 0, sizeof(s));
    s.size = sizeof(s);
    ModFallingMatch(d, &m, &s.weapon);
    s.round = SH3MOD_ROUND(d, s.weapon, m.unit);
    s.owner = m.unit;
    s.torpedoType = -1;
    s.fields = SH3GO_DEPTH;
    SimModMapPos(d, ((sObject *)d->target)->world.t, &s.x, &s.z, &s.y);
    SH3GuidanceOrder g = { 0.0f, d->m_fDetonateDepth * 10.0f, 0.0f, 0.0f, 0.0f };
    SH3GuidanceOrder o = g;
    if (SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, &m, SH3MOD_GUIDANCE_LAUNCH, &s, &o) == SH3MOD_OK && o.depth != g.depth
        && o.depth - o.depth == 0.0f)
        d->m_fDetonateDepth = (o.depth < 2.0f ? 2.0f : o.depth > 11000.0f ? 11000.0f : o.depth) * 0.1f;   // (2 m to the deepest sea)
}
// Fuse: the game's test (the same calls), then the owner's answer (1 goes off, 0 not).
static __declspec(noinline) int ModFallingFuse(amun_DepthCharge *d, sObject *obj, float *pos, SRayHit **hit)
{
    SH3ColManager *mgr;
    bool game = -obj->local.t[1] > d->m_fDetonateDepth
                || ((mgr = SimHitMgr(d->m_pGame)) != 0 && (*hit = mgr->RayCollide(obj->world.t, pos, d->m_fHitRadius, d)) != 0);
    SH3ModOverrideMatch m;
    SH3GuidanceFuse f;
    memset(&f, 0, sizeof(f));
    f.size = sizeof(f);
    ModFallingMatch(d, &m, &f.weapon);
    f.round = SH3MOD_ROUND(d, f.weapon, m.unit);
    f.owner = m.unit;
    f.cause = SH3FC_FALLING;
    f.target = *hit ? SimModUnit((CSimController *)(*hit)->m_pBody) : SH3_NO_UNIT;
    SimModMapPos(d, pos, &f.x, &f.z, &f.y);
    f.depthLeft = (d->m_fDetonateDepth + obj->local.t[1]) * 10.0f;
    sh3i32 r = game ? 1 : 0;
    if (SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, &m, SH3MOD_GUIDANCE_FUSE, &f, &r) != SH3MOD_OK)
        return game ? 1 : 0;
    return r ? 1 : 0;
}
#endif
// FUNCTION: SH3SIM 0x1001f7f0
int amun_DepthCharge::Init()
{
    if (CSimController::Init())
        return 1;
    sObject *obj = (sObject *)target;
    m_fHitRadius = SimRadius(obj) < m_fHitRadius ? m_fHitRadius : SimRadius(obj);
    m_fFallSpeed = SimDrag(m_fFallSpeed * 0.1f);
    m_fDetonateDepth += SimRandom(-m_fPrecision, m_fPrecision);
    m_fDetonateDepth = SimMax(m_fDetonateDepth, 2.0f) * 0.1f;
    float range = m_fRange * 0.1f;
    m_fRange = range > m_fHitRadius ? range : m_fHitRadius;
    m_fImpulse *= 1016.047f;
#if defined(SH3MOD_DLL)
    if (SH3MOD_OWNED(SH3OV_WEAPON_GUIDANCE))    // the mod API (5D D2): SH3OV_WEAPON_GUIDANCE's Launch
        ModFallingLaunch(this);
#endif
    return 0;
}

// The fall, integrated in sub-steps of at most 0.05 s.  Above water: ballistic with gravity
// (0.981 scene units/s^2 = 9.81 m/s^2).  In the water: velocity and spin (m_vSpin) are damped by a
// quadratic drag (SimDrag) and the charge sinks at m_fFallSpeed; the splash and bubble effects are
// spawned once on entry.  m_bAlignToVel orients the charge along its velocity instead of spinning it.  It
// explodes below m_fDetonateDepth or when the hit manager's trace along its path hits something;
// a charge that explodes (or sinks below 300 m, y < -30) before the frame's time is used up is
// destroyed.
#include "SimModHooks.h"   // the mod API's weapon events (WP4; nothing without the API)
// FUNCTION: SH3SIM 0x1001f970
void amun_DepthCharge::Update(float dt)
{
    float rem = dt;
    sObject *obj = (sObject *)target;
    if (rem > 0.0005f) {
    float *pos = obj->local.t;
    do {
        float step = rem < 0.05f ? rem : 0.05f;
        float y0 = obj->local.t[1];
        pos[0] += step * m_vVel[0];
        pos[1] += step * m_vVel[1];
        pos[2] += step * m_vVel[2];
        if (obj->local.t[1] < -30.0f)
            break;
        if (m_bAlignToVel) {
            float x[3] = { obj->local.m[0][0], obj->local.m[1][0], obj->local.m[2][0] };
            GetMatrix(obj->local.m, *(float (*)[3])m_vVel, x, (GetMatrixMode)4);
        } else {
            MatrixTranspose(obj->local.m);
            float w[3] = { step * m_vSpin[0], step * m_vSpin[1], step * m_vSpin[2] };
            float r[3];
            VectorialProduct(r, w, obj->local.m[1]);
            obj->local.m[1][0] += r[0];
            obj->local.m[1][1] += r[1];
            obj->local.m[1][2] += r[2];
            Normalize(obj->local.m[1], obj->local.m[1]);
            VectorialProduct(r, w, obj->local.m[0]);
            obj->local.m[0][0] += r[0];
            obj->local.m[0][1] += r[1];
            obj->local.m[0][2] += r[2];
            VectorialProduct(obj->local.m[2], obj->local.m[1], obj->local.m[0]);
            Normalize(obj->local.m[2], obj->local.m[2]);
            VectorialProduct(obj->local.m[0], obj->local.m[2], obj->local.m[1]);
            Normalize(obj->local.m[0], obj->local.m[0]);
            MatrixTranspose(obj->local.m);
        }
        obj->local.flag = true;
        if (obj->local.t[1] > 0) {
            m_vVel[1] -= step * 0.98100007f;
        } else {
            float d[3];
            d[0] = SimDrag(m_vSpin[0]) * 0.1f;
            d[1] = SimDrag(m_vSpin[1]) * 0.1f;
            d[2] = SimDrag(m_vSpin[2]) * 0.1f;
            m_vSpin[0] += -step * d[0];
            m_vSpin[1] += -step * d[1];
            m_vSpin[2] += -step * d[2];
            d[0] = SimDrag(m_vVel[0]);
            d[1] = SimDrag(m_vVel[1]);
            d[2] = SimDrag(m_vVel[2]);
            m_vVel[0] += -step * d[0];
            float v1 = m_vVel[1] + -step * d[1];
            m_vVel[2] += -step * d[2];
            m_vVel[1] = v1 - step * m_fFallSpeed;
#if defined(SH3MOD_DLL)
            if (y0 > 0 && SH3MOD_DLL_LISTENING(SH3EV_SHELL_IMPACT) && IsKindOf(BOMB_CLASSID)) {   // a bomb's water entry
                float at[3] = { pos[0], 0, obj->local.t[2] };
                SimModShellImpact(SH3XK_BOMB, this, (CSimController *)m_Link.m_pTarget, at, 0, -1.0f, -1.0f);
            }
#endif
            if (y0 > 0 && m_pSplash) {
                float at[3] = { pos[0], 0, obj->local.t[2] };
                m_pSplash = SimSpawn(m_pSplash, obj->parent, at);
                for (sRuntimeInstance *e = (sRuntimeInstance *)m_pSplash->renderControllers; e; e = (sRuntimeInstance *)e->next) {
                    if (e->IsKindOf(0xB056FA34)) {
                        ParticleGeneratorBase *f = (ParticleGeneratorBase *)e;
                        f->m_SizeScale *= SimRandom(0.5f, 1.5f);
                        Normalize(f->m_GlobalWind, *(float (*)[3])m_vVel);
                        f->m_GlobalWind[1] = 0;
                        f->m_GlobalWind[0] *= 0.5f;
                        f->m_GlobalWind[1] *= 0.5f;
                        f->m_GlobalWind[2] *= 0.5f;
                        break;
                    }
                }
                m_pSplash = 0;
            }
            if (m_pBubbles) {
                SimSpawn(m_pBubbles, obj, 0);
                m_pBubbles = 0;
            }
        }
        SRayHit *hit = 0;
        SH3ColManager *mgr;
#if defined(SH3MOD_DLL)
        int modFuse = SH3MOD_OWNED(SH3OV_WEAPON_GUIDANCE) ? ModFallingFuse(this, obj, pos, &hit) : -1;   // (5D D2: Fuse)
        if (modFuse >= 0 ? modFuse != 0
                         : (-obj->local.t[1] > m_fDetonateDepth
                            || ((mgr = SimHitMgr(m_pGame)) != 0
                                && (hit = mgr->RayCollide(obj->world.t, pos, m_fHitRadius, this)) != 0))) {
#else
        if (-obj->local.t[1] > m_fDetonateDepth
            || ((mgr = SimHitMgr(m_pGame)) != 0 && (hit = mgr->RayCollide(obj->world.t, pos, m_fHitRadius, this)) != 0)) {
#endif
            if (obj->local.t[1] > 0) {
                if (m_pAboveExpl) {
                    SimSpawn(m_pAboveExpl, obj->parent, pos);
                    m_pAboveExpl = 0;
                }
            } else {
                if (m_pUnderExpl) {
                    SimSpawn(m_pUnderExpl, obj->parent, pos);
                    m_pUnderExpl = 0;
                }
                if (m_pWaterExpl) {
                    float at[3] = { pos[0], 0, obj->local.t[2] };
                    SimSpawn(m_pWaterExpl, obj->parent, at);
                    m_pWaterExpl = 0;
                }
            }
            if (SH3MOD_DLL_LISTENING(SH3EV_EXPLOSION))
                SimModExplosion(IsKindOf(BOMB_CLASSID) ? SH3XK_BOMB : SH3XK_DEPTH_CHARGE, this, (CSimController *)m_Link.m_pTarget,
                                pos, m_fRange * 10.0f, hit ? (CSimController *)hit->m_pBody : 0);
#if defined(SH3MOD_DLL)
            if (hit && SH3MOD_DLL_LISTENING(SH3EV_SHELL_IMPACT) && IsKindOf(BOMB_CLASSID)) {     // a bomb's hit
                SimModHit h = SimModTakeHit(hit);
                float at[3] = { pos[0], pos[1], pos[2] };
                float before = SimModHullDamage(&h);
                if ((mgr = SimHitMgr(m_pGame)) != 0)
                    mgr->Explode(pos, m_fRange, this, hit);
                SimModShellImpact(SH3XK_BOMB, this, (CSimController *)m_Link.m_pTarget, at, &h, before,
                                  SimModHullDamage(&h));
                break;
            }
#endif
            if ((mgr = SimHitMgr(m_pGame)) != 0)
                mgr->Explode(pos, m_fRange, this, hit);
            break;
        }
        rem -= step;
    } while (rem > 0.0005f);
    if (rem > 0.0005f)
        Destroy(true);
    }
}

// Called for a unit inside the explosion range (hit: the hit record, its unit m_pBody).  The
// shock pushes the unit away from the charge with an impulse falling off linearly with distance
// (full at 0, none at explosion_range), applied at the hit point relative to the unit's centre;
// two delayed impulses follow (-1.5x after 0.3-0.5 s, then +1.5x after 0.6-0.8 s), which makes the
// hull shake back and forth.
// FUNCTION: SH3SIM 0x10020080
void amun_DepthCharge::Hit(SRayHit *hit)
{
    CSimAmmo::Hit(hit);
    CSimUnitBase *unit = (CSimUnitBase *)hit->m_pBody;
    if (!unit)
        return;
    float *at = hit->m_vPoint;
    float *pos = ((sObject *)target)->local.t;
    float j[3], r[3];
    j[0] = at[0] - pos[0];
    j[1] = at[1] - pos[1];
    j[2] = at[2] - pos[2];
    float d = SimClamp(Normalize(*(float (*)[3])j, *(float (*)[3])j), 0, m_fRange);
    SimScale(j, j, (1 - d / m_fRange) * m_fImpulse);
    r[0] = at[3] - unit->m_vCenter[0];
    r[1] = at[4] - unit->m_vCenter[1];
    r[2] = at[5] - unit->m_vCenter[2];
    SimScale(r, r, 10.0f);
    unit->ApplyImpulse(j, r);
    SimScale(j, j, -1.5f);
    unit->AddDelayedImpulse(j, r, SimRandom(0.3f, 0.5f));
    SimScale(j, j, -1.0f);
    unit->AddDelayedImpulse(j, r, SimRandom(0.6f, 0.8f));
}
