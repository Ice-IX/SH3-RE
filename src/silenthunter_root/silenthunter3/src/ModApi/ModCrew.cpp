// ModCrew.cpp -- the player's crew, the override role SH3OV_CREW (docs/modernization/MOD_API_STEP5_WORKPLAN.md G1).
// Host side: the owner's Tick, Efficiency, Casualties, Repair or Heal for one call.  The game's side asks through
// SH3MOD_OVERRIDE(SH3OV_CREW, call, &context, &out) with its own answer in *out: sh3.exe CPageBarracks (UpdateWatch,
// GetSkill, RecoverCrew, TrainOfficer, TrainItem, TrainSkill, TickCategory).  An answer out of range keeps the game's
// (logged once per mod and call).  Compiled only with SH3MOD_ENABLED.
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3MOD_CREW_*
#include <string.h>

namespace sh3mod
{
namespace
{
bool Has(const OverrideClaim &c, size_t off, size_t n = sizeof(void *))
{
    const SH3CrewProvider *p = (const SH3CrewProvider *)c.callbacks;
    return c.callbacksSize >= off + n && p->size >= off + n;
}

bool In(float v, float lo, float hi)
{
    return v >= lo && v <= hi;              // (false for a NaN)
}

void Refused(const OverrideClaim &owner, const char *call)
{
    static const ModRecord *s_logged[8];
    static const char *s_call[8];
    for (int i = 0; i < 8; i++) {
        if (s_logged[i] == owner.mod && s_call[i] == call)
            return;
        if (!s_logged[i]) {
            s_logged[i] = owner.mod;
            s_call[i] = call;
            break;
        }
    }
    HostLog("crew: '%s' answered %s out of range: the game's answer stands", owner.mod->id, call);
}
}

int CrewCall(const OverrideClaim &owner, int call, const void *context, void *out)
{
    const SH3CrewProvider *p = (const SH3CrewProvider *)owner.callbacks;
    if (!context)
        return SH3MOD_DEFAULT;
    int r;
    switch (call) {
    case SH3MOD_CREW_TICK:
        if (Has(owner, offsetof(SH3CrewProvider, Tick)) && p->Tick) {
            CurrentScope scope(owner.mod);
            p->Tick(p->user, (const SH3CrewTick *)context);
        }
        return SH3MOD_DEFAULT;
    case SH3MOD_CREW_EFFICIENCY: {
        if (!out || !Has(owner, offsetof(SH3CrewProvider, Efficiency)) || !p->Efficiency)
            return SH3MOD_DEFAULT;
        SH3CrewSkill work = *(SH3CrewSkill *)out;
        {
            CurrentScope scope(owner.mod);
            r = p->Efficiency(p->user, (const SH3CrewEfficiency *)context, &work);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        if (!In(work.level, 0.0f, 1.0f) || !In(work.strength, 0.0f, 1.0f)) {
            Refused(owner, "Efficiency");
            return SH3MOD_DEFAULT;
        }
        *(SH3CrewSkill *)out = work;
        return SH3MOD_OK; }
    case SH3MOD_CREW_CASUALTIES: {
        const SH3CrewCasualties *c = (const SH3CrewCasualties *)context;
        if (!out || !Has(owner, offsetof(SH3CrewProvider, Casualties)) || !p->Casualties || c->count < 1
            || c->count > SH3_CREW_CASUALTIES_MAX)
            return SH3MOD_DEFAULT;
        sh3i32 work[SH3_CREW_CASUALTIES_MAX];
        int i, given = 0;
        for (i = 0; i < c->count; i++)
            work[i] = -1;                   // (-1: the game's share)
        {
            CurrentScope scope(owner.mod);
            r = p->Casualties(p->user, c, work);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        for (i = 0; i < c->count; i++)
            given += work[i] != -1;
        if (given == 0)                     // (all left at -1: the game's share)
            return SH3MOD_DEFAULT;
        for (i = 0; i < c->count; i++)
            if (work[i] < 0 || work[i] > 8) {
                Refused(owner, "Casualties");
                return SH3MOD_DEFAULT;
            }
        memcpy(out, work, c->count * sizeof(sh3i32));
        return SH3MOD_OK; }
    case SH3MOD_CREW_REPAIR:
    case SH3MOD_CREW_HEAL: {
        bool repair = call == SH3MOD_CREW_REPAIR;
        if (!out || (repair ? !Has(owner, offsetof(SH3CrewProvider, Repair)) || !p->Repair
                            : !Has(owner, offsetof(SH3CrewProvider, Heal)) || !p->Heal))
            return SH3MOD_DEFAULT;
        float work = *(float *)out;
        {
            CurrentScope scope(owner.mod);
            r = repair ? p->Repair(p->user, (const SH3CrewRepair *)context, &work)
                       : p->Heal(p->user, (const SH3CrewHeal *)context, &work);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        if (!In(work, 0.0f, repair ? 4.0f : 10.0f)) {
            Refused(owner, repair ? "Repair" : "Heal");
            return SH3MOD_DEFAULT;
        }
        *(float *)out = work;
        return SH3MOD_OK; }
    default:
        return SH3MOD_DEFAULT;
    }
}

void CrewClaimEnded(const OverrideClaim &claim)
{
    const SH3CrewProvider *p = (const SH3CrewProvider *)claim.callbacks;
    if (Has(claim, offsetof(SH3CrewProvider, Release)) && p->Release) {
        CurrentScope scope(claim.mod);
        p->Release(p->user);
    }
}
}
