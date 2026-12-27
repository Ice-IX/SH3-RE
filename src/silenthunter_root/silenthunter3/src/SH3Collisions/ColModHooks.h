// ColModHooks.h -- SH3Collisions' side of the mod API (docs/modernization/MOD_API_STEP5_WORKPLAN.md 5A, A5): the
// include that gives this module's code the hook macros of ModFilterHooks.h (in the VS2022 build SH3MOD_DLL: the host
// in sh3.exe, found once through its export; in VC7.1 the plain values).  The damage hooks (5E E3: SH3EV_DAMAGE,
// SH3F_DAMAGE, SH3F_COLLISION_DAMAGE; the SH3OV_DAMAGE role) are in ColisionableObject.cpp, DamageEffects.cpp and
// SH3CollisionEffects.cpp, all under SH3MOD_DLL.  A site tests its filter, event or role first, so a run without the
// host reads nothing 1.4b doesn't.
#ifndef SH3COLLISIONS_COLMODHOOKS_H
#define SH3COLLISIONS_COLMODHOOKS_H

#include "../ModApi/ModFilterHooks.h"

#if defined(SH3MOD_DLL)
#include "../Sim/SimUnit.h"                 // SSimFound, CSimUnit (Sim.h: SIMMSG_QUERYKIND)
#include "../SimData/SimData.h"             // CUnit (the record's id)

#define COLMOD_IID_TARGET 0x4B911073u       // SIMMSG_QUERYKIND: the SSimFound interface (SH3Sim Hydro.cpp's SIMMSG_IID_TARGET)

// The mission unit of a ship's rigid body (ColisionableObject::m_pBody, SH3Sim's obj_Hydro: the record its SSimFound
// interface holds), or SH3_NO_UNIT (no body: a static object; a body of no record).  SIMMSG_QUERYKIND only answers.
inline SH3Unit ColModUnit(CSimUnit *body)
{
    if (!body)
        return SH3_NO_UNIT;
    SSimFound *f = (SSimFound *)body->Message(SIMMSG_QUERYKIND, COLMOD_IID_TARGET, 0);
    return f ? SH3MOD_UNIT_HANDLE(f->m_p) : SH3_NO_UNIT;
}

// SH3OV_DAMAGE's match of the ship of `body` (5E E3): side, class and unit from its record; unit 0 for an object of
// no unit (no claim covers it).
inline SH3ModOverrideMatch ColModMatch(CSimUnit *body)
{
    SSimFound *f = body ? (SSimFound *)body->Message(SIMMSG_QUERYKIND, COLMOD_IID_TARGET, 0) : 0;
    CUnit *u = f ? f->m_p : 0;
    SH3ModOverrideMatch m = { SH3SCOPE_SIDE | SH3SCOPE_CLASS | SH3SCOPE_UNITS, u ? (sh3i32)u->m_nSide : 0,
                              u ? u->m_pszClass : 0, SH3MOD_UNIT_HANDLE(u), 0, 0 };
    return m;
}

// SH3F_COLLISION_DAMAGE (5E E3): the force `ef` a collision gives the ship of `body`, through the filter.
inline float ColModCollision(CSimUnit *body, CSimUnit *other, int kind, float energy, float ef)
{
    SH3CtxCollision c = { sizeof(c), ColModUnit(body), ColModUnit(other), kind, energy };
    return SH3MOD_FILTER_F32(SH3F_COLLISION_DAMAGE, &c, ef);
}
#endif

#endif // SH3COLLISIONS_COLMODHOOKS_H
