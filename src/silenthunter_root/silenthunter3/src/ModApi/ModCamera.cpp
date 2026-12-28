// ModCamera.cpp -- the camera director, the override role SH3OV_CAMERA_DIRECTOR (docs/modernization/
// MOD_API_STEP5_WORKPLAN.md I2).  Host side: the owner's Event or Frame for one call, in map coordinates (the event
// camera's scene values converted with the floating origin, the answer converted back), and GetEventView.  The game's
// side is EventCamera.act's CEventCamera: StartEvent asks Event once a view started (the game's start unchanged),
// Action asks Frame each frame of a directed view after the game's path and shake, and both raise SH3EV_CAMERA_EVENT.
// A presentation role: owned in multiplayer too.  An answer out of range keeps the game's (logged once per mod and
// call).
// Compiled only with SH3MOD_ENABLED.
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3MOD_CAMDIR_*, SH3ModCameraScene
#include <math.h>
#include <string.h>

namespace sh3mod
{
namespace
{
bool Has(const OverrideClaim &c, size_t off, size_t n = sizeof(void *))
{
    const SH3CameraDirector *p = (const SH3CameraDirector *)c.callbacks;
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
    HostLog("camera director: '%s' answered %s out of range: the game's answer stands", owner.mod->id, call);
}

bool Finite(double v) { return v - v == 0.0; }

// A rotation the engine can take: finite, rows of unit length and at right angles (to a few thousandths)
bool RotationOk(const float *r)
{
    for (int i = 0; i < 9; i++)
        if (!Finite(r[i]))
            return false;
    for (int i = 0; i < 3; i++)
        for (int j = i; j < 3; j++) {
            double d = (double)r[i * 3] * r[j * 3] + (double)r[i * 3 + 1] * r[j * 3 + 1] + (double)r[i * 3 + 2] * r[j * 3 + 2];
            if (fabs(d - (i == j ? 1.0 : 0.0)) > 0.005)
                return false;
        }
    double det = (double)r[0] * ((double)r[4] * r[8] - (double)r[5] * r[7]) - (double)r[1] * ((double)r[3] * r[8] - (double)r[5] * r[6])
                 + (double)r[2] * ((double)r[3] * r[7] - (double)r[4] * r[6]);
    return det > 0.0;                       // (not a reflection: the view would be mirrored)
}

void ToMap(const float o[3], const float t[3], double *x, float *y, double *z)
{
    *x = ((double)o[0] + t[0]) * 10.0;
    *y = (o[1] + t[1]) * 10.0f;
    *z = ((double)o[2] + t[2]) * 10.0;
}

int s_directed;                             // the event the owner said it directs (0: none)
}

int CameraCall(const OverrideClaim &owner, int call, const void *context, void *out)
{
    const SH3CameraDirector *p = (const SH3CameraDirector *)owner.callbacks;
    if (!context || !out)
        return SH3MOD_DEFAULT;
    const SH3ModCameraScene *s = (const SH3ModCameraScene *)context;
    float o[3] = { 0.0f, 0.0f, 0.0f };
    Game().SceneOrigin(o);
    switch (call) {
    case SH3MOD_CAMDIR_EVENT: {
        s_directed = 0;
        if (!Has(owner, offsetof(SH3CameraDirector, Event)) || !p->Event)
            return SH3MOD_DEFAULT;
        SH3CameraEvent e;
        memset(&e, 0, sizeof(e));
        e.size = sizeof(e);
        e.event = s->event;
        e.priority = s->priority;
        e.hasSource = s->hasSource;
        e.hasTarget = s->hasTarget;
        e.lifeTime = s->lifeTime;
        if (s->name) {
            strncpy(e.name, s->name, sizeof(e.name) - 1);
        }
        if (s->hasSource)
            ToMap(o, s->source, &e.sourceX, &e.sourceY, &e.sourceZ);
        if (s->hasTarget)
            ToMap(o, s->target, &e.targetX, &e.targetY, &e.targetZ);
        sh3i32 direct = *(sh3i32 *)out;
        int r;
        {
            CurrentScope scope(owner.mod);
            r = p->Event(p->user, &e, &direct);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        if (direct != 0 && direct != 1) {
            Refused(owner, "Event");
            return SH3MOD_DEFAULT;
        }
        s_directed = direct ? s->event : 0;
        *(sh3i32 *)out = direct;
        return SH3MOD_OK;
    }
    case SH3MOD_CAMDIR_FRAME: {
        if (!Has(owner, offsetof(SH3CameraDirector, Frame)) || !p->Frame)
            return SH3MOD_DEFAULT;
        if (!s_directed || s_directed != s->event)
            return SH3MOD_DEFAULT;              // (a view this owner did not take: another's claim ended during it)
        SH3CameraFrame f;
        memset(&f, 0, sizeof(f));
        f.size = sizeof(f);
        f.event = s->event;
        f.timeLeft = s->timeLeft;
        f.lifeTime = s->lifeTime;
        f.hasSource = s->hasSource;
        f.hasTarget = s->hasTarget;
        if (s->hasSource)
            ToMap(o, s->source, &f.sourceX, &f.sourceY, &f.sourceZ);
        if (s->hasTarget)
            ToMap(o, s->target, &f.targetX, &f.targetY, &f.targetZ);
        f.game.size = sizeof(f.game);
        ToMap(o, s->position, &f.game.x, &f.game.y, &f.game.z);
        memcpy(f.game.rotation, s->rotation, sizeof(f.game.rotation));
        SH3CameraPose pose = f.game;
        int r;
        {
            CurrentScope scope(owner.mod);
            r = p->Frame(p->user, &f, &pose);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        if (!Finite(pose.x) || !Finite(pose.y) || !Finite(pose.z) || !RotationOk(pose.rotation)
            || fabs(pose.x - f.game.x) > 1.0e6 || fabs(pose.z - f.game.z) > 1.0e6 || fabs(pose.y) > 1.0e5) {   // (1000 km)
            Refused(owner, "Frame");
            return SH3MOD_DEFAULT;
        }
        SH3ModCameraScene *w = (SH3ModCameraScene *)out;
        w->position[0] = (float)(pose.x / 10.0 - o[0]);
        w->position[1] = pose.y / 10.0f - o[1];
        w->position[2] = (float)(pose.z / 10.0 - o[2]);
        memcpy(w->rotation, pose.rotation, sizeof(w->rotation));
        return SH3MOD_OK;
    }
    default:
        return SH3MOD_DEFAULT;
    }
}

void CameraClaimEnded(const OverrideClaim &claim)
{
    s_directed = 0;
    const SH3CameraDirector *p = (const SH3CameraDirector *)claim.callbacks;
    if (Has(claim, offsetof(SH3CameraDirector, Release)) && p->Release) {
        CurrentScope scope(claim.mod);
        p->Release(p->user);
    }
}

int SH3MOD_CALL Api_GetEventView(SH3EventView *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!out || out->size < sizeof(SH3EventView))
        return ApiError(mod, "GetEventView", SH3MOD_E_INVALID);
    SH3EventView v;
    memset(&v, 0, sizeof(v));
    v.pose.size = sizeof(v.pose);
    float rotation[9], position[3];
    if (!g_inMission || !Game().EventView(&v, rotation, position))
        return SH3MOD_E_STATE;
    if (v.active) {
        float o[3] = { 0.0f, 0.0f, 0.0f };
        Game().SceneOrigin(o);
        ToMap(o, position, &v.pose.x, &v.pose.y, &v.pose.z);
        memcpy(v.pose.rotation, rotation, sizeof(v.pose.rotation));
        v.directed = g_roleOwned[SH3OV_CAMERA_DIRECTOR] && s_directed && s_directed == v.event;
    }
    v.size = out->size;
    memcpy(out, &v, sizeof(v));
    return SH3MOD_OK;
}
}
