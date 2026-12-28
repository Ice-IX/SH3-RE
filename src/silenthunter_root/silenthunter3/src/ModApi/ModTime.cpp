// ModTime.cpp -- time compression, the override role SH3OV_TC_POLICY (docs/modernization/MOD_API_STEP5_WORKPLAN.md
// H2).  Host side: the owner's Cause or Frame for one call, SH3EV_TC_CHANGED and GetTimeCompression.  The game's side:
// every SetTimeCompr(cause, 1.0f) of sh3.exe goes through SH3MOD_TC_CAUSE (ModHooks.h) to ModTcCause (Game.cpp:
// SH3F_TC_CAUSE, then Cause); CGame::Action asks Frame after the mods' caps (SH3MOD_TC_FRAME).  Neither is asked during
// a save's replay (the history replays as the game had it) or in multiplayer (the role is not owned there).  An answer
// that is NaN or below 0 keeps the game's (logged once per mod and call).
// Compiled only with SH3MOD_ENABLED.
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3MOD_TCP_*
#include <string.h>

namespace sh3mod
{
namespace
{
bool Has(const OverrideClaim &c, size_t off, size_t n = sizeof(void *))
{
    const SH3TcPolicyProvider *p = (const SH3TcPolicyProvider *)c.callbacks;
    return c.callbacksSize >= off + n && p->size >= off + n;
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
    HostLog("time compression: '%s' answered %s out of range: the game's answer stands", owner.mod->id, call);
}

template <class C>
int AskLimit(const OverrideClaim &owner, int (SH3MOD_CALL *fn)(void *, const C *, float *), const char *name,
             const void *context, void *out)
{
    const SH3TcPolicyProvider *p = (const SH3TcPolicyProvider *)owner.callbacks;
    float work = *(float *)out;
    int r;
    {
        CurrentScope scope(owner.mod);
        r = fn(p->user, (const C *)context, &work);
    }
    if (r != SH3MOD_OK)
        return SH3MOD_DEFAULT;
    if (!(work == 0.0f || work >= 1.0f)) {   // (NaN, below 0, or between 0 and 1: no slow motion)
        Refused(owner, name);
        return SH3MOD_DEFAULT;
    }
    *(float *)out = work;
    return SH3MOD_OK;
}

// SH3EV_TC_CHANGED: the lowest limit the causes set, this frame and the one before (a drop shows in the compression
// the frame after its cause: the manager's EndFrame)
struct Record {
    bool valid;
    int cause, site;
    sh3u32 unit;
    float limit;
};
Record s_cur, s_prev;
float s_last = -1.0f;

void Keep(Record &r, int cause, int site, sh3u32 unit, float limit)
{
    if (r.valid && r.limit <= limit)
        return;
    r.valid = true;
    r.cause = cause;
    r.site = site;
    r.unit = unit;
    r.limit = limit;
}
}

int TcPolicyCall(const OverrideClaim &owner, int call, const void *context, void *out)
{
    const SH3TcPolicyProvider *p = (const SH3TcPolicyProvider *)owner.callbacks;
    if (!context || !out)
        return SH3MOD_DEFAULT;
    switch (call) {
    case SH3MOD_TCP_CAUSE:
        if (!Has(owner, offsetof(SH3TcPolicyProvider, Cause)) || !p->Cause)
            return SH3MOD_DEFAULT;
        return AskLimit<SH3CtxTcCause>(owner, p->Cause, "Cause", context, out);
    case SH3MOD_TCP_FRAME:
        if (!Has(owner, offsetof(SH3TcPolicyProvider, Frame)) || !p->Frame)
            return SH3MOD_DEFAULT;
        return AskLimit<SH3TcFrame>(owner, p->Frame, "Frame", context, out);
    default:
        return SH3MOD_DEFAULT;
    }
}

void TcClaimEnded(const OverrideClaim &claim)
{
    const SH3TcPolicyProvider *p = (const SH3TcPolicyProvider *)claim.callbacks;
    if (Has(claim, offsetof(SH3TcPolicyProvider, Release)) && p->Release) {
        CurrentScope scope(claim.mod);
        p->Release(p->user);
    }
}

void TcRecord(int cause, int site, sh3u32 unit, float limit)
{
    Keep(s_cur, cause, site, unit, limit);
}

// (ModTcCause's reads: the manager is Utils.dll's, its values written through the pointers)
void TcCauseState(int cause, float *limit, float *compression, float *maximum)
{
    SH3TimeCompression t;
    memset(&t, 0, sizeof(t));
    if (cause < 0 || cause >= 15 || !Game().TcState(&t))
        return;
    *limit = t.causes[cause];
    *compression = t.compression;
    *maximum = t.maximum;
}

sh3u32 TcContactUnit(const void *contact)
{
    return contact ? Game().ContactUnitOf(contact) : SH3_NO_UNIT;
}

void TcFrame(bool mapOpen)
{
    if (!g_inMission || g_replaying || g_multiplayer)
        return;
    SH3TcFrame f;
    memset(&f, 0, sizeof(f));
    f.size = sizeof(f);
    if (!Game().TcFrameState(&f))
        return;
    f.mapOpen = mapOpen ? 1 : 0;
    float cap = f.limit;
    if (OverrideCall(SH3OV_TC_POLICY, SH3MOD_TCP_FRAME, &f, &cap) != SH3MOD_OK || !(cap < f.limit))
        return;
    Game().CapTimeCompression(cap);
    if (g_eventHandlers[SH3EV_TC_CHANGED])
        Keep(s_cur, SH3TCC_NONE, SH3TC_POLICY, SH3_NO_UNIT, cap);
}

// EvFrame: the compression of the last frame against the one before
void TcFrameEvent(float compression)
{
    Record use = s_prev;
    if (s_cur.valid)
        Keep(use, s_cur.cause, s_cur.site, s_cur.unit, s_cur.limit);
    s_prev = s_cur;
    memset(&s_cur, 0, sizeof(s_cur));
    if (s_last < 0.0f || compression == s_last) {
        s_last = compression;
        return;
    }
    SH3EvTcChanged ev = { sizeof(ev), s_last, compression, SH3TCC_NONE, SH3TC_OTHER, SH3_NO_UNIT };
    if (compression < s_last && use.valid && use.limit <= compression) {
        ev.cause = use.cause;
        ev.site = use.site;
        ev.unit = use.unit;
    }
    s_last = compression;
    Raise(SH3EV_TC_CHANGED, &ev);
}

void TcMission()
{
    memset(&s_cur, 0, sizeof(s_cur));
    memset(&s_prev, 0, sizeof(s_prev));
    s_last = -1.0f;
}

int SH3MOD_CALL Api_GetTimeCompression(SH3TimeCompression *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!out || out->size < sizeof(SH3TimeCompression))
        return ApiError(mod, "GetTimeCompression", SH3MOD_E_INVALID);
    SH3TimeCompression t;
    memset(&t, 0, sizeof(t));
    if (!Game().TcState(&t))
        return SH3MOD_E_STATE;
    t.size = out->size;
    memcpy(out, &t, sizeof(t));
    return SH3MOD_OK;
}
}
