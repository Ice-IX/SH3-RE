// SimModHooks.h -- SH3Sim's side of the mod API's weapon events (docs/modernization/MOD_API_STEP2_WORKPLAN.md WP4):
// SH3EV_WEAPON_FIRED and SH3EV_EXPLOSION, and SH3EV_SHELL_IMPACT (MOD_API_STEP7_WORKPLAN.md WP3), raised through
// ModFilterHooks.h (sh3.exe's host, found once by the DLL).
// The callers test SH3MOD_DLL_LISTENING first, so without a listening mod (and in the builds without the API, where
// the test is false) none of this runs.
#ifndef SH3SIM_SIMMODHOOKS_H
#define SH3SIM_SIMMODHOOKS_H

#include "../ModApi/ModFilterHooks.h"
#include "SimUnit.h"                        // CSimUnitBase (m_Frame), SSimFound; Sim.h: CSimController
#include "../SimData/SimData.h"             // CUnit (the record's id), CEarthCoords

#define SIMMOD_IID_TARGET 0x4B911073u       // SIMMSG_QUERYKIND: the SSimFound interface (Hydro.cpp's SIMMSG_IID_TARGET)

// The mission unit of a simulation unit (the record its SSimFound interface holds), or SH3_NO_UNIT (no unit, or one
// without a record).  SIMMSG_QUERYKIND only answers: nothing changes.
inline SH3Unit SimModUnit(CSimController *unit)
{
    if (!unit)
        return SH3_NO_UNIT;
    SSimFound *f = (SSimFound *)unit->Message(SIMMSG_QUERYKIND, SIMMOD_IID_TARGET, 0);
    return f ? SH3MOD_UNIT_HANDLE(f->m_p) : SH3_NO_UNIT;
}

// SH3EV_WEAPON_FIRED for an order of weapon `kind` on unit u: count what it fires, left the stock before (-1: none
// counted); the position is the unit's (its frame, metres from the floating origin).  round: the one round the order
// sets off at once (a torpedo, a bomb: its CSimAmmo), or 0.
inline void SimModWeaponFired(int kind, CSimUnitBase *u, int count, int left, CSimController *round = 0)
{
    SH3EvWeaponFired ev = { sizeof(ev), kind, SimModUnit(u), count, left, 0, 0.0, 0.0, 0.0f, 0.0f };
    if (round)
        ev.round = SH3MOD_ROUND(round, kind, ev.owner);
    if (u) {
        CEarthCoords p;
        u->FromScene(&p, u->m_Frame.t);
        ev.x = p.m_dX;
        ev.z = p.m_dZ;
        ev.y = p.m_fY;
    }
    SH3MOD_DLL_RAISE(SH3EV_WEAPON_FIRED, &ev)
}

// SH3EV_ROUND_LAUNCHED (step 5A) of the round `round` (its CSimAmmo, already in the scene) that weapon `kind` of unit
// owner set off; the position is the round's.
inline void SimModRoundLaunched(int kind, CSimController *round, CSimController *owner)
{
    SH3Unit o = SimModUnit(owner);
    SH3EvRoundLaunched ev = { sizeof(ev), kind, SH3MOD_ROUND(round, kind, o), o, 0.0, 0.0, 0.0f, 0.0f };
    float *t = ((sObject *)round->target)->world.t;
    float v[3] = { t[0], t[1], t[2] };
    CEarthCoords p;
    round->FromSceneScaled(&p, v);
    ev.x = p.m_dX;
    ev.z = p.m_dZ;
    ev.y = p.m_fY;
    SH3MOD_DLL_RAISE(SH3EV_ROUND_LAUNCHED, &ev)
}

// SH3EV_EXPLOSION of ammunition `ammo` (a controller of the round; owner its launching unit) at the scene point at
// (scene units under the world root), damaging within radius metres; hit the unit struck, or 0.
inline void SimModExplosion(int kind, CSimController *ammo, CSimController *owner, const float *at, float radius,
                            CSimController *hit)
{
    SH3EvExplosion ev = { sizeof(ev), kind, SimModUnit(owner), SimModUnit(hit), 0.0, 0.0, 0.0f, radius };
    float v[3] = { at[0], at[1], at[2] };
    CEarthCoords p;
    ammo->FromSceneScaled(&p, v);
    ev.x = p.m_dX;
    ev.z = p.m_dZ;
    ev.y = p.m_fY;
    SH3MOD_DLL_RAISE(SH3EV_EXPLOSION, &ev)
}

#if defined(SH3MOD_DLL)                     // (the VS2022 builds with the API only: not even the include elsewhere)
#include "../SH3Collisions/ColisionableObject.h"    // SRayHit::m_pColObj: the struck hull's hit points

// A hit as SH3EV_SHELL_IMPACT needs it, copied before SH3ColManager::Explode: the hit RayCollide returns is the
// manager's one static record (s_RayHit), which Explode fills again for every other object in the blast radius.
struct SimModHit {
    ColisionableObject *col;                // the struck hull's collisionable object, or 0
    CSimController *body;                   // the struck unit, or 0
    float at[3];                            // the scene point
};
inline SimModHit SimModTakeHit(const SRayHit *hit)
{
    SimModHit h = { hit->m_pColObj, (CSimController *)hit->m_pBody, { hit->m_vPoint[0], hit->m_vPoint[1],
                                                                      hit->m_vPoint[2] } };
    return h;
}

// The damage of the hull a hit struck, 0 intact .. 1 destroyed, from its collisionable object's hit points (the ones
// SH3ColManager::Explode takes the hit from at once); -1 when the hit struck nothing that has them.
inline float SimModHullDamage(const SimModHit *hit)
{
    ColisionableObject *c = hit ? hit->col : 0;
    if (!c || !(c->m_fHitPoints > 0.0f))
        return -1.0f;
    float d = 1.0f - c->m_fHitPointsLeft / c->m_fHitPoints;
    return d < 0.0f ? 0.0f : d > 1.0f ? 1.0f : d;
}

// SH3EV_SHELL_IMPACT of a shell or bomb `ammo` (owner its launching unit) at the scene point at: the water entry
// (hit 0), or a hit and the struck hull's damage before it and after it (SimModHullDamage).
inline void SimModShellImpact(int weapon, CSimController *ammo, CSimController *owner, const float *at,
                              const SimModHit *hit, float before, float after)
{
    SH3EvShellImpact ev = { sizeof(ev), hit ? SH3IK_HIT : SH3IK_WATER, weapon, SimModUnit(owner),
                            hit ? SimModUnit(hit->body) : SH3_NO_UNIT, 0, 0.0, 0.0, 0.0f, before, after, 0.0f };
    float v[3] = { at[0], at[1], at[2] };
    CEarthCoords p;
    ammo->FromSceneScaled(&p, v);
    ev.x = p.m_dX;
    ev.z = p.m_dZ;
    ev.y = p.m_fY;
    SH3MOD_DLL_RAISE(SH3EV_SHELL_IMPACT, &ev)
}

// SH3EV_TORPEDO_HIT (5D D2) of torpedo `ammo` (its owner the launching unit) at the scene point at; hit the unit struck
// (or 0), the hull's damage before and after (SimModHullDamage), the contact's cosine (0 magnetic).
inline void SimModTorpedoHit(int kind, int cause, CSimController *ammo, CSimController *owner, const float *at,
                             const SimModHit *hit, float before, float after, float impactCos)
{
    SH3Unit o = SimModUnit(owner);
    SH3EvTorpedoHit ev = { sizeof(ev), kind, cause, SH3MOD_ROUND(ammo, SH3WK_TORPEDO, o), o,
                           hit ? SimModUnit(hit->body) : SH3_NO_UNIT, 0.0, 0.0, 0.0f, before, after, impactCos };
    float v[3] = { at[0], at[1], at[2] };
    CEarthCoords p;
    ammo->FromSceneScaled(&p, v);
    ev.x = p.m_dX;
    ev.z = p.m_dZ;
    ev.y = p.m_fY;
    SH3MOD_DLL_RAISE(SH3EV_TORPEDO_HIT, &ev)
}

// SH3F_RELOAD_TIME (5D D2): the mods' seconds for a reload of `stage` (SH3ReloadStage) on the unit `owner`, in place
// (through a pointer: a float result of a helper does not reach the pass-through emulation the way the game's code
// takes it).  *seconds holds the game's.
inline void SimModReloadTime(float *seconds, int stage, int weapon, CSimController *owner, int index, float crew)
{
    SH3CtxReloadTime ctx = { sizeof(ctx), stage, weapon, SimModUnit(owner), index, crew };
    float v = SH3MOD_FILTER_F32(SH3F_RELOAD_TIME, &ctx, *seconds);
    if (v - v == 0.0f && v >= 0.0f)
        *seconds = v;
}
#define SIMMOD_RELOAD(dst, stage, weapon, owner, index, crew) \
    if (SH3MOD_FILTERING(SH3F_RELOAD_TIME)) SimModReloadTime((float *)&(dst), stage, weapon, owner, index, crew);

// SH3OV_WEAPON_GUIDANCE (5D D2): the scope's match for a round of weapon kind `weapon` fired by `owner` (its unit's
// side and handle; the class is not part of this role's scope).
inline SH3ModOverrideMatch SimModWeaponMatch(CSimController *owner, int weapon)
{
    SSimFound *f = owner ? (SSimFound *)owner->Message(SIMMSG_QUERYKIND, SIMMOD_IID_TARGET, 0) : 0;
    CUnit *u = f ? f->m_p : 0;
    SH3ModOverrideMatch m = { SH3SCOPE_WEAPON | SH3SCOPE_SIDE | SH3SCOPE_UNITS, u ? (sh3i32)u->m_nSide : 0,
                              u ? u->m_pszClass : 0, SH3MOD_UNIT_HANDLE(u), weapon, 0 };
    return m;
}
// A scene point (scene units under the world root) as map metres.
inline void SimModMapPos(CSimController *c, const float *at, double *x, double *z, float *y)
{
    float v[3] = { at[0], at[1], at[2] };
    CEarthCoords p;
    c->FromSceneScaled(&p, v);
    *x = p.m_dX;
    *z = p.m_dZ;
    *y = p.m_fY;
}
#else
#define SIMMOD_RELOAD(dst, stage, weapon, owner, index, crew)
#endif

#endif // SH3SIM_SIMMODHOOKS_H
