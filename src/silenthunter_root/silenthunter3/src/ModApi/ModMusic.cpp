// ModMusic.cpp -- the music, the override role SH3OV_MUSIC (docs/modernization/MOD_API_STEP5_WORKPLAN.md I1).  Host
// side: the owner's State or Track for one call, SH3EV_MUSIC_CHANGED and GetSituation.  The game's side is SH3Sound's
// SdMusic: Action asks State after the game's rule (GetState), StartLoad asks Track after the game's draw, and Switch
// tells the host of each track that starts (through the link's Raise, with the host there: MusicStarted keeps it for
// GetSituation and raises the event).  A presentation role: owned in multiplayer too.  An answer out of range keeps
// the game's (logged once per mod and call).
// Compiled only with SH3MOD_ENABLED.
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3MOD_MUSIC_*
#include <string.h>

namespace sh3mod
{
namespace
{
bool Has(const OverrideClaim &c, size_t off, size_t n = sizeof(void *))
{
    const SH3MusicProvider *p = (const SH3MusicProvider *)c.callbacks;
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
    HostLog("music: '%s' answered %s out of range: the game's answer stands", owner.mod->id, call);
}

// A track's file as music.cfg has them: relative to the game folder, not absolute, no way out of it
bool FileOk(const char *f)
{
    if (!f[0] || f[0] == '/' || f[0] == '\\' || strchr(f, ':'))
        return false;
    for (const char *c = f; *c; c++)
        if (c[0] == '.' && c[1] == '.' && (c == f || c[-1] == '/' || c[-1] == '\\')
            && (c[2] == 0 || c[2] == '/' || c[2] == '\\'))
            return false;
    return true;
}

SH3EvMusicChanged s_now;                    // the last track that started (s_now.size 0: none yet)
}

void MusicMissionEnd()
{
    memset(&s_now, 0, sizeof(s_now));      // (the next mission's scene starts its own tracks)
}

int MusicCall(const OverrideClaim &owner, int call, const void *context, void *out)
{
    const SH3MusicProvider *p = (const SH3MusicProvider *)owner.callbacks;
    if (!context || !out)
        return SH3MOD_DEFAULT;
    switch (call) {
    case SH3MOD_MUSIC_STATE: {
        if (!Has(owner, offsetof(SH3MusicProvider, State)) || !p->State)
            return SH3MOD_DEFAULT;
        const SH3MusicSituation *s = (const SH3MusicSituation *)context;
        sh3i32 work = *(sh3i32 *)out;
        int r;
        {
            CurrentScope scope(owner.mod);
            r = p->State(p->user, s, &work);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        if (work < 0 || work >= s->states) {
            Refused(owner, "State");
            return SH3MOD_DEFAULT;
        }
        *(sh3i32 *)out = work;
        return SH3MOD_OK;
    }
    case SH3MOD_MUSIC_TRACK: {
        if (!Has(owner, offsetof(SH3MusicProvider, Track)) || !p->Track)
            return SH3MOD_DEFAULT;
        const SH3MusicPick *pick = (const SH3MusicPick *)context;
        SH3MusicTrack *t = (SH3MusicTrack *)out;
        SH3MusicTrack work = *t;
        int r;
        {
            CurrentScope scope(owner.mod);
            r = p->Track(p->user, pick, &work);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        work.size = t->size;
        work.file[sizeof(work.file) - 1] = 0;
        bool otherFile = strcmp(work.file, t->file) != 0;
        if ((otherFile && !FileOk(work.file)) || (!otherFile && (work.track < 0 || work.track >= pick->tracks))) {
            Refused(owner, "Track");
            return SH3MOD_DEFAULT;
        }
        *t = work;
        return SH3MOD_OK;
    }
    default:
        return SH3MOD_DEFAULT;
    }
}

void MusicClaimEnded(const OverrideClaim &claim)
{
    const SH3MusicProvider *p = (const SH3MusicProvider *)claim.callbacks;
    if (Has(claim, offsetof(SH3MusicProvider, Release)) && p->Release) {
        CurrentScope scope(claim.mod);
        p->Release(p->user);
    }
}

// SdMusic::Switch: a track started (its from is the host's: the state of the track before)
void MusicStarted(const SH3EvMusicChanged *started)
{
    if (!started || started->size < sizeof(SH3EvMusicChanged))
        return;
    SH3EvMusicChanged ev = *started;
    ev.size = sizeof(ev);
    ev.from = s_now.size ? s_now.to : -1;
    ev.stateName[sizeof(ev.stateName) - 1] = 0;
    ev.file[sizeof(ev.file) - 1] = 0;
    s_now = ev;
    if (g_eventHandlers[SH3EV_MUSIC_CHANGED])
        Raise(SH3EV_MUSIC_CHANGED, &ev);
}

int SH3MOD_CALL Api_GetSituation(SH3Situation *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!out || out->size < sizeof(SH3Situation))
        return ApiError(mod, "GetSituation", SH3MOD_E_INVALID);
    SH3Situation s;
    memset(&s, 0, sizeof(s));
    if (!g_inMission || !Game().Situation(&s.situation, &s.deep))
        return SH3MOD_E_STATE;
    s.size = out->size;
    s.musicState = s_now.size ? s_now.to : -1;
    s.musicTrack = s_now.size ? s_now.track : -1;
    memcpy(s.musicStateName, s_now.stateName, sizeof(s.musicStateName));
    memcpy(s.musicFile, s_now.file, sizeof(s.musicFile));
    memcpy(out, &s, sizeof(s));
    return SH3MOD_OK;
}
}
