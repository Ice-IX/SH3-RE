// ModSensor.cpp -- the sensor model, the override role SH3OV_SENSOR (docs/modernization/MOD_API_STEP5_WORKPLAN.md D1).
// Host side: the owner's Check for one sensor check.  The game's side (SH3Sim cmdr_AIFight::Detect for the AI, sh3.exe
// CSensorsCtl::Detect for the player's boat) asks through SH3MOD_OVERRIDE_AT(SH3OV_SENSOR, match, SH3MOD_SENSOR_CHECK,
// &check, &result) after its own check, with its answer in *result, and applies the answer it gets back.  Compiled
// only with SH3MOD_ENABLED.
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3MOD_SENSOR_CHECK
#include <float.h>
#include <string.h>

namespace sh3mod
{
// The game asks for one check: the owner's Check with the game's answer in *out.  SH3MOD_OK: *out applies (a rate that
// is not finite or below 0 keeps the game's rate; detected is 0 or 1).
int SensorCall(const OverrideClaim &owner, int call, const void *context, void *out)
{
    SH3SensorResult *result = (SH3SensorResult *)out;
    const SH3SensorProvider *p = (const SH3SensorProvider *)owner.callbacks;
    if (call != SH3MOD_SENSOR_CHECK || !result || !context || !p->Check)
        return SH3MOD_DEFAULT;
    const SH3SensorCheck *check = (const SH3SensorCheck *)context;
    if (check->gate == SH3SG_REJECTED && !(p->flags & SH3SP_ASK_REJECTED))
        return SH3MOD_DEFAULT;
    SH3SensorResult work = *result;
    int r;
    {
        CurrentScope scope(owner.mod);
        r = p->Check(p->user, check, &work);
    }
    if (r != SH3MOD_OK)
        return SH3MOD_DEFAULT;
    result->detected = work.detected ? 1 : 0;
    if (_finite(work.rate) && work.rate >= 0.0f)
        result->rate = work.rate;
    return SH3MOD_OK;
}

void SensorClaimEnded(const OverrideClaim &claim)
{
    const SH3SensorProvider *p = (const SH3SensorProvider *)claim.callbacks;
    if (claim.callbacksSize >= offsetof(SH3SensorProvider, Release) + sizeof(p->Release) &&
        p->size >= offsetof(SH3SensorProvider, Release) + sizeof(p->Release) && p->Release) {
        CurrentScope scope(claim.mod);
        p->Release(p->user);
    }
}
}
