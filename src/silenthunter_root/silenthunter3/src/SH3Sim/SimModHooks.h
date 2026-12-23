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
// counted); the position is the unit's (its frame, metres from the floating origin).
inline void SimModWeaponFired(int kind, CSimUnitBase *u, int count, int left)
{
    SH3EvWeaponFired ev = { sizeof(ev), kind, SimModUnit(u), count, left, 0, 0.0, 0.0, 0.0f, 0.0f };
    if (u) {
        CEarthCoords p;
        u->FromScene(&p, u->m_Frame.t);
        ev.x = p.m_dX;
        ev.z = p.m_dZ;
        ev.y = p.m_fY;
    }
    SH3MOD_DLL_RAISE(SH3EV_WEAPON_FIRED, &ev)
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

// The damage of the hull a hit struck, 0 intact .. 1 destroyed, from its collisionable object's hit points (the ones
// SH3ColManager::Explode takes the hit from at once); -1 when the hit struck nothing that has them.
inline float SimModHullDamage(SRayHit *hit)
{
    ColisionableObject *c = hit ? hit->m_pColObj : 0;
    if (!c || !(c->m_fHitPoints > 0.0f))
        return -1.0f;
    float d = 1.0f - c->m_fHitPointsLeft / c->m_fHitPoints;
    return d < 0.0f ? 0.0f : d > 1.0f ? 1.0f : d;
}

// SH3EV_SHELL_IMPACT of a shell or bomb `ammo` (owner its launching unit) at the scene point at: the water entry
// (hit 0), or a hit and the struck hull's damage before it and after it (SimModHullDamage).
inline void SimModShellImpact(int weapon, CSimController *ammo, CSimController *owner, const float *at, SRayHit *hit,
                              float before, float after)
{
    SH3EvShellImpact ev = { sizeof(ev), hit ? SH3IK_HIT : SH3IK_WATER, weapon, SimModUnit(owner),
                            hit ? SimModUnit((CSimController *)hit->m_pBody) : SH3_NO_UNIT, 0, 0.0, 0.0, 0.0f,
                            before, after, 0.0f };
    float v[3] = { at[0], at[1], at[2] };
    CEarthCoords p;
    ammo->FromSceneScaled(&p, v);
    ev.x = p.m_dX;
    ev.z = p.m_dZ;
    ev.y = p.m_fY;
    SH3MOD_DLL_RAISE(SH3EV_SHELL_IMPACT, &ev)
}
#endif

#endif // SH3SIM_SIMMODHOOKS_H
