// ModUnitAI.cpp -- the AI ships' decisions, the override role SH3OV_UNIT_AI (docs/modernization/
// MOD_API_STEP5_WORKPLAN.md E1).  Host side: the owner's Think or Decide for one call.  The game's side (SH3Sim
// cmdr_AIShip) asks through SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, match, call, &context, &out) with its own answer in *out
// and applies what changed.  Compiled only with SH3MOD_ENABLED.
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3MOD_AI_*
#include <string.h>

namespace sh3mod
{
namespace
{
// Whether the provider (as the mod gave it: callbacksSize, size) has the field at offset off.
bool Has(const OverrideClaim &c, size_t off, size_t n = sizeof(void *))
{
    const SH3UnitAIProvider *p = (const SH3UnitAIProvider *)c.callbacks;
    return c.callbacksSize >= off + n && p->size >= off + n;
}
}

int UnitAICall(const OverrideClaim &owner, int call, const void *context, void *out)
{
    const SH3UnitAIProvider *p = (const SH3UnitAIProvider *)owner.callbacks;
    if (!context)
        return SH3MOD_DEFAULT;
    if (call == SH3MOD_AI_THINK) {
        if (Has(owner, offsetof(SH3UnitAIProvider, Think)) && p->Think) {
            CurrentScope scope(owner.mod);
            p->Think(p->user, (const SH3AIThink *)context);
        }
        return SH3MOD_DEFAULT;
    }
    if (call != SH3MOD_AI_DECIDE || !out || !Has(owner, offsetof(SH3UnitAIProvider, Decide)) || !p->Decide)
        return SH3MOD_DEFAULT;
    const SH3AIDecide *d = (const SH3AIDecide *)context;
    if (d->decision <= 0 || d->decision >= 32 || !(p->flags & SH3AD_BIT(d->decision)))
        return SH3MOD_DEFAULT;              // (a decision the owner did not ask for)
    SH3AIChoice work = *(SH3AIChoice *)out;
    int r;
    {
        CurrentScope scope(owner.mod);
        r = p->Decide(p->user, d, &work);
    }
    if (r != SH3MOD_OK)
        return SH3MOD_DEFAULT;
    if (d->decision == SH3AD_ESCORT_TASK) {
        if (work.choice < SH3AT_NONE || work.choice > SH3AT_NIGHT_SEARCH)
            return SH3MOD_DEFAULT;          // (not a task: the game's)
    } else if (d->decision != SH3AD_TARGET)
        work.choice = work.choice ? 1 : 0;
    *(SH3AIChoice *)out = work;
    return SH3MOD_OK;
}

void UnitAIClaimEnded(const OverrideClaim &claim)
{
    const SH3UnitAIProvider *p = (const SH3UnitAIProvider *)claim.callbacks;
    if (Has(claim, offsetof(SH3UnitAIProvider, Release)) && p->Release) {
        CurrentScope scope(claim.mod);
        p->Release(p->user);
    }
}
}
