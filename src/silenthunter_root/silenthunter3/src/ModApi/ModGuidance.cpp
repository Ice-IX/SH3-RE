// ModGuidance.cpp -- the weapons' guidance, the override role SH3OV_WEAPON_GUIDANCE (docs/modernization/
// MOD_API_STEP5_WORKPLAN.md D2).  Host side: the owner's Launch, Steer or Fuse for one call.  The game's side (SH3Sim
// amun_Torpedo, amun_DepthCharge, amun_Shell) asks through SH3MOD_OVERRIDE_AT(SH3OV_WEAPON_GUIDANCE, match, call,
// &context, &out) with its own answer in *out, and applies what changed (each field checked there, in the game's
// units).  Compiled only with SH3MOD_ENABLED.
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3MOD_GUIDANCE_*
#include <string.h>

namespace sh3mod
{
namespace
{
// Whether the provider (as the mod gave it: callbacksSize, size) has the callback at offset off.
bool Has(const OverrideClaim &c, size_t off)
{
    const SH3GuidanceProvider *p = (const SH3GuidanceProvider *)c.callbacks;
    return c.callbacksSize >= off + sizeof(void *) && p->size >= off + sizeof(void *);
}
}

int GuidanceCall(const OverrideClaim &owner, int call, const void *context, void *out)
{
    const SH3GuidanceProvider *p = (const SH3GuidanceProvider *)owner.callbacks;
    if (!context || !out)
        return SH3MOD_DEFAULT;
    int r = SH3MOD_DEFAULT;
    if (call == SH3MOD_GUIDANCE_LAUNCH || call == SH3MOD_GUIDANCE_STEER) {
        size_t off = call == SH3MOD_GUIDANCE_LAUNCH ? offsetof(SH3GuidanceProvider, Launch)
                                                    : offsetof(SH3GuidanceProvider, Steer);
        int (SH3MOD_CALL *fn)(void *, const SH3GuidanceState *, SH3GuidanceOrder *) =
            call == SH3MOD_GUIDANCE_LAUNCH ? p->Launch : p->Steer;
        if (!Has(owner, off) || !fn)
            return SH3MOD_DEFAULT;
        SH3GuidanceOrder work = *(SH3GuidanceOrder *)out;
        {
            CurrentScope scope(owner.mod);
            r = fn(p->user, (const SH3GuidanceState *)context, &work);
        }
        if (r == SH3MOD_OK)
            *(SH3GuidanceOrder *)out = work;
    } else if (call == SH3MOD_GUIDANCE_FUSE) {
        if (!Has(owner, offsetof(SH3GuidanceProvider, Fuse)) || !p->Fuse)
            return SH3MOD_DEFAULT;
        sh3i32 work = *(sh3i32 *)out;
        {
            CurrentScope scope(owner.mod);
            r = p->Fuse(p->user, (const SH3GuidanceFuse *)context, &work);
        }
        if (r == SH3MOD_OK)
            *(sh3i32 *)out = work ? 1 : 0;
    }
    return r == SH3MOD_OK ? SH3MOD_OK : SH3MOD_DEFAULT;
}

void GuidanceClaimEnded(const OverrideClaim &claim)
{
    const SH3GuidanceProvider *p = (const SH3GuidanceProvider *)claim.callbacks;
    if (Has(claim, offsetof(SH3GuidanceProvider, Release)) && p->Release) {
        CurrentScope scope(claim.mod);
        p->Release(p->user);
    }
}
}
