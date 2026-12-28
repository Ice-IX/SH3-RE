// ModAirStrike.cpp -- the air strikes (docs/modernization/MOD_API_STEP5_WORKPLAN.md D3): the override role
// SH3OV_AIRSTRIKE's calls and SpawnAirStrike's queue.  The game's side (sh3.exe MisFight.cpp,
// CMisUnitsConfig::UpdateAirStrikes) asks through SH3MOD_OVERRIDE(SH3OV_AIRSTRIKE, call, &context, &out) with its
// own answer in *out, and takes the queued strikes with AirSpawnNext at each logic step.  Compiled only with
// SH3MOD_ENABLED.
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3MOD_AIR_*
#include <string.h>
#include <vector>

namespace sh3mod
{
int g_airQueued;                            // strikes waiting for the next logic step (the game's site reads it)

namespace
{
struct Spawn {
    ModRecord *mod;
    SH3Unit base, target;
    int squadron, planes;
    sh3u32 seed;
};
std::vector<Spawn> s_queue;

// Whether the provider (as the mod gave it: callbacksSize, size) has the callback at offset off.
bool Has(const OverrideClaim &c, size_t off)
{
    const SH3AirStrikeProvider *p = (const SH3AirStrikeProvider *)c.callbacks;
    return c.callbacksSize >= off + sizeof(void *) && p->size >= off + sizeof(void *);
}
}

int AirStrikeCall(const OverrideClaim &owner, int call, const void *context, void *out)
{
    const SH3AirStrikeProvider *p = (const SH3AirStrikeProvider *)owner.callbacks;
    if (!context || !out)
        return SH3MOD_DEFAULT;
    int r = SH3MOD_DEFAULT;
    if (call == SH3MOD_AIR_SESSION) {
        if (!Has(owner, offsetof(SH3AirStrikeProvider, Session)) || !p->Session)
            return SH3MOD_DEFAULT;
        sh3i32 work = *(sh3i32 *)out;
        {
            CurrentScope scope(owner.mod);
            r = p->Session(p->user, (const SH3AirSession *)context, &work);
        }
        if (r == SH3MOD_OK)
            *(sh3i32 *)out = work ? 1 : 0;
    } else if (call == SH3MOD_AIR_PAIR) {
        if (!Has(owner, offsetof(SH3AirStrikeProvider, Pair)) || !p->Pair)
            return SH3MOD_DEFAULT;
        SH3AirDecision work = *(SH3AirDecision *)out;
        {
            CurrentScope scope(owner.mod);
            r = p->Pair(p->user, (const SH3AirPair *)context, &work);
        }
        if (r == SH3MOD_OK) {
            work.strike = work.strike ? 1 : 0;
            *(SH3AirDecision *)out = work;
        }
    }
    return r == SH3MOD_OK ? SH3MOD_OK : SH3MOD_DEFAULT;
}

void AirStrikeClaimEnded(const OverrideClaim &claim)
{
    const SH3AirStrikeProvider *p = (const SH3AirStrikeProvider *)claim.callbacks;
    if (Has(claim, offsetof(SH3AirStrikeProvider, Release)) && p->Release) {
        CurrentScope scope(claim.mod);
        p->Release(p->user);
    }
}

int SH3MOD_CALL Api_SpawnAirStrike(SH3Unit base, sh3i32 squadron, sh3i32 planes, SH3Unit target)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission || g_replaying || g_multiplayer)
        return SH3MOD_E_STATE;
    if (!(mod->info.flags & SH3MOD_AFFECTS_SIM))
        return ApiError(mod, "SpawnAirStrike", SH3MOD_E_PRESENTATION);
    if (base == SH3_NO_UNIT || target == SH3_NO_UNIT || base == target || squadron < 0 || planes < 1
        || planes > SH3_AIRSTRIKE_PLANES_MAX)
        return ApiError(mod, "SpawnAirStrike", SH3MOD_E_INVALID);
    float distance;
    int r = Game().AirStrike(base, squadron, planes, target, 0, false, &distance);
    if (r == SH3MOD_E_INVALID)
        return ApiError(mod, "SpawnAirStrike", r);
    if (r != SH3MOD_OK)
        return r;
    Spawn s = { mod, base, target, squadron, planes, RandomOf(mod, SH3_STREAM_AIRSTRIKE) };
    s_queue.push_back(s);
    g_airQueued = (int)s_queue.size();
    return SH3MOD_OK;
}

// The game's site (UpdateAirStrikes, the server, each logic step): creates the queued strikes in order (each checked
// again: a unit may have gone) and raises SH3EV_AIRSTRIKE for each made.
void AirSpawnRun()
{
    std::vector<Spawn> q;
    q.swap(s_queue);
    g_airQueued = 0;
    for (size_t i = 0; i < q.size(); i++) {
        const Spawn &s = q[i];
        float distance = 0.0f;
        if (Game().AirStrike(s.base, s.squadron, s.planes, s.target, s.seed, true, &distance) != SH3MOD_OK)
            continue;
        if (g_eventHandlers[SH3EV_AIRSTRIKE]) {
            SH3EvAirStrike ev = { sizeof(ev), SH3AS_SPAWN, s.base, s.target, s.squadron, s.planes, s.seed,
                                  distance };
            Raise(SH3EV_AIRSTRIKE, &ev);
        }
    }
}

void AirStrikesMission()
{
    s_queue.clear();
    g_airQueued = 0;
}
}
