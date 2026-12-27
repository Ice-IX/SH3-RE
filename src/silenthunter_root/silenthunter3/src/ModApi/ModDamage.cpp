// ModDamage.cpp -- what a hit does to a ship, the override role SH3OV_DAMAGE (docs/modernization/
// MOD_API_STEP5_WORKPLAN.md E3).  Host side: the owner's Hit, Sink or Flood for one call.  The game's side
// (SH3Collisions: ColisionableObject::HitDamage and Action, DamageEffects::Flood) asks through
// SH3MOD_OVERRIDE_AT(SH3OV_DAMAGE, match, call, &context, &out) with its own answer in *out and applies what changed.
// The damage zones' functions (GetZone, SetZoneState, SinkUnit; the game's side: GameAdapter::Zone, SetZone, Sink in
// ModGame.cpp).  Compiled only with SH3MOD_ENABLED.
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3MOD_DAMAGE_*
#include <string.h>

namespace sh3mod
{
namespace
{
// Whether the provider (as the mod gave it: callbacksSize, size) has the field at offset off.
bool Has(const OverrideClaim &c, size_t off, size_t n = sizeof(void *))
{
    const SH3DamageProvider *p = (const SH3DamageProvider *)c.callbacks;
    return c.callbacksSize >= off + n && p->size >= off + n;
}
bool Finite(float v) { return v == v && v - v == v - v; }
}

int DamageCall(const OverrideClaim &owner, int call, const void *context, void *out)
{
    const SH3DamageProvider *p = (const SH3DamageProvider *)owner.callbacks;
    if (!context || !out)
        return SH3MOD_DEFAULT;
    int r = SH3MOD_DEFAULT;
    switch (call) {
    case SH3MOD_DAMAGE_HIT: {
        if (!Has(owner, offsetof(SH3DamageProvider, Hit)) || !p->Hit)
            return SH3MOD_DEFAULT;
        SH3DamageOutcome work = *(SH3DamageOutcome *)out;
        {
            CurrentScope scope(owner.mod);
            r = p->Hit(p->user, (const SH3DamageHit *)context, &work);
        }
        if (r != SH3MOD_OK || !Finite(work.hullHitPoints) || !Finite(work.zoneFactor) || work.hullHitPoints < 0.0f
            || work.zoneFactor < 0.0f)
            return SH3MOD_DEFAULT;          // (not an answer: the game's)
        *(SH3DamageOutcome *)out = work;
        return SH3MOD_OK; }
    case SH3MOD_DAMAGE_SINK: {
        if (!Has(owner, offsetof(SH3DamageProvider, Sink)) || !p->Sink)
            return SH3MOD_DEFAULT;
        sh3i32 work = *(sh3i32 *)out;
        {
            CurrentScope scope(owner.mod);
            r = p->Sink(p->user, (const SH3DamageSink *)context, &work);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        *(sh3i32 *)out = work ? 1 : 0;
        return SH3MOD_OK; }
    case SH3MOD_DAMAGE_FLOOD: {
        if (!Has(owner, offsetof(SH3DamageProvider, Flood)) || !p->Flood || !(p->flags & SH3DMG_FLOOD))
            return SH3MOD_DEFAULT;
        float work = *(float *)out;
        {
            CurrentScope scope(owner.mod);
            r = p->Flood(p->user, (const SH3ZoneFlood *)context, &work);
        }
        if (r != SH3MOD_OK || !Finite(work))
            return SH3MOD_DEFAULT;
        *(float *)out = work < 0.0f ? 0.0f : work > 1.0f ? 1.0f : work;
        return SH3MOD_OK; }
    default:
        return SH3MOD_DEFAULT;
    }
}

void DamageClaimEnded(const OverrideClaim &claim)
{
    const SH3DamageProvider *p = (const SH3DamageProvider *)claim.callbacks;
    if (Has(claim, offsetof(SH3DamageProvider, Release)) && p->Release) {
        CurrentScope scope(claim.mod);
        p->Release(p->user);
    }
}

// ---- the damage zones (E3 part 3)
int SH3MOD_CALL Api_GetZone(SH3Unit unit, sh3i32 index, SH3ZoneInfo *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (!out || out->size < sizeof(SH3ZoneInfo) || unit == SH3_NO_UNIT || index < 0)
        return ApiError(mod, "GetZone", SH3MOD_E_INVALID);
    SH3ZoneInfo full;
    memset(&full, 0, sizeof(full));
    full.size = sizeof(full);
    full.unit = unit;
    full.index = index;
    full.type = -1;
    full.category = -1;
    int r = Game().Zone(unit, index, &full);
    if (r != SH3MOD_OK)
        return r;
    sh3u32 size = out->size;
    memcpy(out, &full, sizeof(full));
    out->size = size;
    return SH3MOD_OK;
}

namespace
{
// A simulation change of a zone or the hull: a simulation mod, in a mission, not while a save loads, not in
// multiplayer (the machines would part).
int ChangePrologue(const char *fn, SH3Unit unit, ModRecord **mod)
{
    int err;
    *mod = Caller(&err);
    if (!*mod)
        return err;
    if (!g_inMission || g_replaying || g_multiplayer)
        return SH3MOD_E_STATE;
    if (!((*mod)->info.flags & SH3MOD_AFFECTS_SIM))
        return ApiError(*mod, fn, SH3MOD_E_PRESENTATION);
    if (unit == SH3_NO_UNIT)
        return ApiError(*mod, fn, SH3MOD_E_INVALID);
    return SH3MOD_OK;
}
bool StateValue(float v) { return Finite(v) && v <= 1.0f; }    // 0..1, or negative: keep
}

int SH3MOD_CALL Api_SetZoneState(SH3Unit unit, sh3i32 index, float level, float water, float flood)
{
    ModRecord *mod;
    int r = ChangePrologue("SetZoneState", unit, &mod);
    if (r != SH3MOD_OK)
        return r;
    if (index < 0 || !StateValue(level) || !StateValue(water) || !StateValue(flood))
        return ApiError(mod, "SetZoneState", SH3MOD_E_INVALID);
    return Game().SetZone(unit, index, level, water, flood);
}

int SH3MOD_CALL Api_SinkUnit(SH3Unit unit)
{
    ModRecord *mod;
    int r = ChangePrologue("SinkUnit", unit, &mod);
    if (r != SH3MOD_OK)
        return r;
    r = Game().Sink(unit);
    if (r == SH3MOD_OK)
        HostLog("unit %08x: sunk by '%s' (SinkUnit)", unit, mod->id);
    return r;
}
}
