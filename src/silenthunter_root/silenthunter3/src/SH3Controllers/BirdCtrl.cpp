// BirdCtrl.cpp - "BirdCtrl" (SH3Controllers.act; no __FILE__ of its own: the second TU by link
// order, 0x100012a0-0x100032d0; BirdCtrl.h is attested, the .cpp name is not).
// The flock (UpdateFlock: a boids model with separation, alignment, the goal, unit and sea
// avoidance) and Action follow the original's code; all names are FITTED.  The 'eh vector constructor iterator' at 0x10001320 is
// emitted here first (ICF-shared with SelfColor).
#include "BirdCtrl.h"
#include <math.h>
#include <stdlib.h>
#include "../Stability/Stability.h"
// FITTED: inline vector helpers with pointer parameters (BirdCtrl.h, VecInit); names not attested
inline void VecCopy(float *d, float *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
inline void VecAdd(float *d, float *s) { d[0] = s[0] + d[0]; d[1] = s[1] + d[1]; d[2] = s[2] + d[2]; }
inline void VecSubFrom(float *d, float *s) { d[0] -= s[0]; d[1] -= s[1]; d[2] -= s[2]; }
inline void VecSub(float *out, float *a, float *b) { out[0] = a[0] - b[0]; out[1] = a[1] - b[1]; out[2] = a[2] - b[2]; }
inline void VecSum(float *out, float *a, float *b) { out[0] = a[0] + b[0]; out[1] = a[1] + b[1]; out[2] = a[2] + b[2]; }
inline void VecMul(float *out, float *v, float s) { out[0] = v[0] * s; out[1] = v[1] * s; out[2] = v[2] * s; }
inline void VecScaleBy(float *v, float s) { v[0] *= s; v[1] *= s; v[2] *= s; }


// out = a + s * b (cdecl; name not attested)
// FUNCTION: SH3CONTROLLERS 0x100012a0
void VecMulAdd(float *out, float *a, float *b, float s)
{
    out[0] = s * b[0] + a[0];
    out[1] = s * b[1] + a[1];
    out[2] = s * b[2] + a[2];
}

// out = s * v (cdecl; name not attested)
// FUNCTION: SH3CONTROLLERS 0x100012e0
void VecScale(float *out, float *v, float s)
{
    out[0] = s * v[0];
    out[1] = s * v[1];
    out[2] = s * v[2];
}

sObject *g_pBirdRoot;               // 0x1001f184: the game root of the last BirdCtrl (id of the creation)
BirdCtrlClass g_BirdClass;      // 0x1001f188 (FITTED name, chosen for the .bss order)
#define BIRD_REPEL 0.8f              // full repulsion above this closeness
static float Sqr(float x) { return x * x; }
static float Inv(float x) { return 1.0f / x; }  // FITTED: the original's initializer is dynamic
float g_fBirdDist2 = Sqr(1.0f);                 // 0x1001f1a4  neighbour distance^2 (dynamic initializer)
float g_fBirdRepel = Inv(1.0f - BIRD_REPEL);    // 0x1001f1a8  (dynamic initializer: 0x40a00001)

// the player's unit and the unit grid of the game root (FITTED views)
#define BIRD_PLAYER()       FLD(sObject *, g_pBirdRoot, 0x7F8)
#define BIRD_NOPLAYER()     (!g_pBirdRoot || !BIRD_PLAYER())     // COL-53
struct BirdUnitGrid { sObject **items; int count; char _pad[0x58]; int cx, cz; };
struct BirdUnitList
{
    virtual void _v0() = 0; virtual void _v1() = 0; virtual void _v2() = 0; virtual void _v3() = 0;
    virtual void _v4() = 0; virtual void _v5() = 0; virtual void _v6() = 0; virtual void _v7() = 0;
    virtual void _v8() = 0; virtual void _v9() = 0; virtual void _v10() = 0; virtual void _v11() = 0;
    virtual void _v12() = 0; virtual void _v13() = 0; virtual void _v14() = 0; virtual void _v15() = 0;
    virtual void _v16() = 0;
    virtual sAutoList *First() = 0;     // 17
};

// FUNCTION: SH3CONTROLLERS 0x10001380
sRuntimeClass *BirdCtrl::GetRuntimeClass() { return &g_BirdClass; }

// FUNCTION: SH3CONTROLLERS 0x10001390
bool BirdCtrl::BeforeRender(sCamera *cam, Transform3D *tr, bool b) { return true; }

// FUNCTION: SH3CONTROLLERS 0x100013a0
int BirdCtrl::Message(int msg, unsigned int a, unsigned int b)
{
    if (msg == MSG_ORIGIN_SHIFT) {
        float *d = (float *)b;
#define BIRD_SHIFT(i) { sObject *o = m_pBirdObj[i]; if (STAB_SEL(o != 0, true)) { o->local.t[0] -= d[0]; o->local.t[1] -= d[1]; o->local.t[2] -= d[2]; } }   // COL-51: no Pescarus (all NULL)
        BIRD_SHIFT(0) BIRD_SHIFT(1) BIRD_SHIFT(2) BIRD_SHIFT(3) BIRD_SHIFT(4)
        BIRD_SHIFT(5) BIRD_SHIFT(6) BIRD_SHIFT(7) BIRD_SHIFT(8) BIRD_SHIFT(9)
#undef BIRD_SHIFT
        m_Home[0] -= d[0];
        m_Home[1] -= d[1];
        m_Home[2] -= d[2];
        m_Goal[0] -= d[0];
        m_Goal[1] -= d[1];
        m_Goal[2] -= d[2];
    }
    return 0;
}

// FUNCTION: SH3CONTROLLERS 0x10001550
void BirdCtrl::Scatter(float *at)
{
    for (int i = 0; i < BIRD_COUNT; i++) {
        int rx = (int)(10.0 * (Random32() * 2.3283064365386963e-10));
        float x = rx * 0.2f + at[0] - 1.0f;
        float y = i * 0.2f + at[1] - 1.0f;
        int rz = (int)(10.0 * (Random32() * 2.3283064365386963e-10));
        VecInit(m_pBirdObj[i]->local.t, x, y, rz * 0.2f + at[2] - 1.0f);
        m_pBirdObj[i]->local.flag = true;
    }
    VecCopy(m_Goal, at);
    m_bActive = true;
    if (m_pSound)
        m_pSound->Message(5, 1, 1);
}
// wraps an angle into (-2 pi, 2 pi)
#define BIRD_WRAP(x) { int n = (int)((x) * 0.15915495f); if (n) (x) -= (float)(n * 2) * 3.1415925f; }

// FUNCTION: SH3CONTROLLERS 0x10001680
inline float VecLen(float *v) { return (float)sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
void BirdCtrl::UpdateFlock(float dt)
{
    unsigned short i, j;
    float d[3], n[3], s[3], v[3], g[3];
    for (i = 0; i < BIRD_COUNT; i++) {
        for (j = i + 1; j < BIRD_COUNT; j++) {
            float dx = m_Birds[i].pos[0] - m_Birds[j].pos[0];
            float dy = m_Birds[i].pos[1] - m_Birds[j].pos[1];
            float dz = m_Birds[i].pos[2] - m_Birds[j].pos[2];
            float w = g_fBirdDist2 - (dx * dx + dy * dy + dz * dz);
            if (w < 0.0f)
                w = 0.0f;
            else
                w /= g_fBirdDist2;
            m_Birds[j].w[i] = w;
            m_Birds[i].w[j] = w;
        }
        m_Birds[i].w[i] = 0.0f;
        VecInit(m_Birds[i].align, 0, 0, 0);
        VecInit(m_Birds[i].sep, 0, 0, 0);
        m_Birds[i].nNear = 0;
    }
    for (i = 0; i < BIRD_COUNT; i++) {
        for (j = i + 1; j < BIRD_COUNT; j++) {
            if (m_Birds[i].w[j] > 0.0f) {
                VecSub(d, m_Birds[i].pos, m_Birds[j].pos);
                Normalize(n, d);
                float f = 0.0f;
                float t = m_Birds[i].w[j] - BIRD_REPEL;
                if (t > 0.0f)
                    f = t * g_fBirdRepel;
                if (m_Birds[i].w[j] - (1.0f - BIRD_REPEL) > 0.0f)
                    f -= (1.0f - f) * m_Birds[i].w[j];
                VecMul(s, n, f);
                VecAdd(m_Birds[i].sep, s);
                VecSubFrom(m_Birds[i].sep, s);      // sic: the original never pushes bird j away
                VecMul(g, m_Birds[j].dir, m_Birds[i].w[j]);
                VecAdd(m_Birds[i].align, g);
                VecMul(g, m_Birds[i].dir, m_Birds[i].w[j]);
                VecAdd(m_Birds[j].align, g);
                m_Birds[i].nNear++;
                m_Birds[j].nNear++;
            }
        }
    }
    float damp = (float)pow((double)0.99f, (double)dt);
    for (i = 0; i < BIRD_COUNT; i++) {
        BirdState &b = m_Birds[i];
        if (b.nNear) {
            VecScaleBy(b.align, 1.0f / (float)b.nNear);
            VecSubFrom(b.align, b.dir);
            VecScaleBy(b.align, 1.5f);
        }
        VecSum(v, b.sep, b.align);
        VecSub(d, m_Goal, b.pos);
        Normalize(g, d);
        VecMul(s, g, 0.5f);
        VecSum(d, v, s);
        VecCopy(v, d);
        unsigned int pid[2];
        pid[0] = 0;
        pid[1] = 0x2DD7AA04;
        sRuntimeInstance *l = BIRD_PLAYER()->controllers->FindBypID(pid, 3);
        for (sAutoList *e = STAB_SEL(l ? ((BirdUnitList *)l)->First() : 0, ((BirdUnitList *)l)->First()); e; e = (sAutoList *)e->next) {
            if (FLD(sRuntimeInstance *, e, 0xC)->IsKindOf(0x2DD99997)) {
                sObject *u = FLD(sObject *, FLD(sRuntimeInstance *, e, 0xC), 0x2C);
                if (u) {
                    float p[3];
                    VecCopy(p, u->local.t);
                    float r = FLD(float, u->geometry, 0x94);
                    // FITTED (function, P5): `volatile` marks the values the original keeps as float32 stack
                    // slots (rounded) - x, z, the distance, the scaled y / z, k for y / z and the push; y, the
                    // scaled x and k for x stay on the x87 stack.  Without it the push differed (BirdCtrl in P5.md).
                    volatile float nx = b.pos[0] - p[0];
                    double ny = b.pos[1] - p[1];    // (a double slot holds the x87 value exactly at 53/24-bit)
                    double nzx = b.pos[2] - p[2]; volatile float nz = (float)nzx;   // eosB: z squared as z_x87 * z_float32 (fst; fmul)
                    double l2 = nzx * nz + ny * ny; l2 = l2 + nx * nx;
                    volatile float dist = (float)sqrt(l2);
                    float r2 = r + r;
                    if (r2 + 0.1f < dist)
                        continue;
                    double inv = 1.0f / dist;
                    double ax = nx * inv;
                    volatile float sy = (float)(ny * inv), sz = (float)(nz * inv);
                    double k = (1.0f - dist / r2) * 5.0f;
                    volatile float kf = k;
                    volatile float dx = k * ax, dy = sy * kf, dz = sz * kf;
                    v[0] = dx + v[0]; v[1] = dy + v[1]; v[2] = dz + v[2];
                }
            }
        }
        float y = b.pos[1];
        if (y <= 2.1f) {
            // FITTED (function, P5): the sea push n = (0, y, 0) / y times k with the original's rounding points
            // (1 / y and k rounded to float32 slots, k unrounded for x; double slots hold x87 values exactly)
            volatile float inv = 1.0f / y;
            double n0 = 0.0f * inv;
            volatile float n1 = b.pos[1] * inv, n2 = (float)n0;
            double k = (1.0f - y * 0.5f) * 5.0f;
            volatile float kf = (float)k;
            volatile float d0 = (float)(k * n0), d1 = n1 * kf, d2 = n2 * kf;
            v[0] = d0 + v[0]; v[1] = d1 + v[1]; v[2] = d2 + v[2];
        }
        if (b.pos[1] < 0.1f) {
            b.pitch = (0.1f - b.pos[1]) * (0.8f - b.pitch) + b.pitch;
            goto climb;
        }
        if (v[1] > 0.01f) {
climb:
            b.pitch += dt * 0.02f;
            if (b.pitch > 0.8f)
                b.pitch = 0.8f;
        } else if (v[1] < -0.01f) {
            b.pitch -= dt * 0.02f;
            if (b.pitch < -0.8f)
                b.pitch = -0.8f;
        } else
            b.pitch = (float)(pow((double)0.98f, (double)dt) * b.pitch);
        b.speed = ((b.speed - b.pitch * 0.002f) - 0.2f) * damp + 0.2f;
        if (b.speed < 0.1f)
            b.speed = 0.1f;
        if (b.speed > 1.0f)
            b.speed = 1.0f;
        float h[3];
        VecInit(h, v[0], 0.0f, v[2]);
        VecCopy(v, b.dir);
        Normalize(d, h);
        VecCopy(h, d);
        float c = v[2] * d[2] + d[1] * v[1]; c = c + v[0] * d[0];    // (z + y) + x, as the original
        if (c > 0.7f) {
            c -= 0.7f;
            b.speed += c * 0.005f;
        }
        if (b.speed > 0.4f)
            b.speed = 0.4f;
        VectorialProduct(d, v, h);
        Normalize(h, d);
        float t = (1.0f - c) * 0.035f;
        if (h[1] > 0.05f)
            b.turn = (b.turn * 19.0f + t) * 0.05f;
        else if (h[1] < -0.05f)
            b.turn = (b.turn * 19.0f - t) * 0.05f;
        else
            b.turn = (float)(pow((double)0.98f, (double)dt) * b.turn);
        b.yaw += dt * b.turn;
        b.roll = b.turn * -20.0f;
        BIRD_WRAP(b.roll)
        BIRD_WRAP(b.turn)
        BIRD_WRAP(b.yaw)
        BIRD_WRAP(b.pitch)
    }
}

// FUNCTION: SH3CONTROLLERS 0x10002020
void BirdCtrl::FindBirdGroup(bool *found, float *dir)
{
    *found = false;
    BirdUnitGrid *g = FLD(BirdUnitGrid *, g_pBirdRoot, 0x79C);
    dir[0] = 0.0f;
    dir[1] = 0.0f;
    dir[2] = 0.0f;
    STAB_RET(!g || !BIRD_PLAYER()) for (int i = 0; i < g->count; i++) {
        sObject *u = g->items[i];
        if (abs(FLD(int, u, 0xC4) - g->cx) < 2 && abs(FLD(int, u, 0xC8) - g->cz) < 2 && FLD(float, u, 0xB8) > 0.0f) {
            dir[0] += u->local.t[0];
            dir[2] += u->local.t[2];
            *found = true;
        }
    }
    float x = dir[0];
    dir[0] = x * 0.11111111f;
    float z = dir[2];
    dir[2] = z * 0.11111111f;
    sObject *p = BIRD_PLAYER();
    float d[3];
    d[0] = x * 0.11111111f - p->local.t[0];
    d[1] = dir[1] - p->local.t[1];
    d[2] = z * 0.11111111f - p->local.t[2];
    Normalize(*(float (*)[3])dir, d);
}

// FUNCTION: SH3CONTROLLERS 0x10002110
bool BirdCtrl::FindBirdUnit(sObject **out)
{
    unsigned int pid[2];
    pid[0] = 0;
    pid[1] = 0x2DD7AA04;
    STAB_RETV(!BIRD_PLAYER(), false) sRuntimeInstance *l = BIRD_PLAYER()->controllers->FindBypID(pid, 3); STAB_RETV(!l, false)   // COL-53: no player unit / contact list
    for (sAutoList *e = ((BirdUnitList *)l)->First(); e; e = (sAutoList *)e->next) {
        if (FLD(sRuntimeInstance *, e, 0xC)->IsKindOf(0x2DD99997)) {
            sObject *u = *out = FLD(sObject *, FLD(sRuntimeInstance *, e, 0xC), 0x2C);
            sObject *p;
            if (u && u != (p = BIRD_PLAYER())) {
                float d[3];
                VecSub(d, u->local.t, p->local.t);
                if (d[1] * d[1] + d[0] * d[0] + d[2] * d[2] < 6400.0f)
                    return true;
            }
        }
    }
    return false;
}
// FUNCTION: SH3CONTROLLERS 0x100021d0
void BirdCtrl::SyncPositions()
{
    for (int i = 0; i < BIRD_COUNT; i++) {
        VecCopy(m_Birds[i].pos, m_pBirdObj[i]->local.t);
    }
}

// FUNCTION: SH3CONTROLLERS 0x10002330
void BirdCtrl::BirdAhead(float *dir, float *from, float *out)
{
    out[0] = dir[0] * 100.0f;
    out[1] = dir[1] * 100.0f;
    out[2] = dir[2] * 100.0f;
    out[0] = from[0] + out[0];
    out[1] = from[1] + out[1];
    out[2] = from[2] + out[2];
}

// FUNCTION: SH3CONTROLLERS 0x10002380
void BirdCtrl::GetCenter(float *c)
{
    c[0] = 0.0f;
    c[1] = 0.0f;
    c[2] = 0.0f;
    for (int i = 0; i < BIRD_COUNT; i++) {
        VecAdd(c, m_pBirdObj[i]->local.t);
    }
    c[0] = c[0] * 0.1f;
    c[1] = c[1] * 0.1f;
    c[2] = c[2] * 0.1f;
}

// FUNCTION: SH3CONTROLLERS 0x10002500
BirdCtrl::BirdCtrl(sRuntimeInstance **list, unsigned int id) : sRenderController(list), m_Tr(false)
{
    running = true;
    m_b598 = false;
    g_pBirdRoot = (sObject *)id;
    m_fTime = 0;
    m_bInit = false;
    m_bActive = false;
    m_bGroup = false;
    m_nMode = 0;
    m_pUnit = 0;
    m_Target.Assign(0, 0, 0, 0);
    m_fModeTime = 0;
    m_fGroupTime = 0; STAB_DO(for (int k = 0; k < BIRD_COUNT; k++) m_pBirdObj[k] = 0)   // COL-51: garbage before the first Action
    m_Tr.SetRotation(0.0f, 1.5707963f, -1.5707963f, (AxisMode)5);
}

// FUNCTION: SH3CONTROLLERS 0x10002760
BirdCtrl::BirdCtrl(BirdCtrl &other) : sRenderController(other), m_Tr(false)
{
    running = other.running;
    m_b598 = other.m_b598;
    m_fTime = other.m_fTime;
    m_bInit = other.m_bInit;
    m_bActive = other.m_bActive;
    m_Target.Assign(0, 0, 0, 0); STAB_DO(m_bInit = false; for (int k = 0; k < BIRD_COUNT; k++) m_pBirdObj[k] = 0; m_pSound = 0; m_pUnit = 0; m_nMode = 0; m_fModeTime = 0; m_fGroupTime = 0; m_bGroup = false; m_Tr.SetRotation(0.0f, 1.5707963f, -1.5707963f, (AxisMode)5))   // COL-52: the clone builds its own flock
}

// FUNCTION: SH3CONTROLLERS 0x10002960
void BirdCtrl::Action(float dt)
{
    sObject *obj = (sObject *)target;
    int i;
    float c[3];
    if (!m_bInit) {
        if (!obj->geometry) {
            obj->geometry = new LocalGeometry(0);
            FLD(int, obj->geometry, 0x34) = 1;
            obj->geometry->materials = (sMaterial **)operator new(sizeof(sMaterial *));
            obj->geometry->materials[0] = new LocalMaterial(0xFFFFFFFE, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
        }
        FLD(unsigned char, target, 0xB1) |= 1;
        sRefTarget *bird = FLD(sRefTarget *, g_pBirdRoot, 0xB8)->FindByName("Pescarus");
        if (!bird) {
            for (i = 0; i < BIRD_COUNT; i++)
                m_pBirdObj[i] = 0;
        } else {
            for (i = 0; i < BIRD_COUNT; i++) {
                m_pBirdObj[i] = (sObject *)bird->Clone();
                m_pBirdObj[i]->ChangeParent(((sObject *)target)->parent, true);
                m_pBirdObj[i]->visible = false;
                m_pBirdObj[i]->_unk_0xb0 = 0;
            }
        }
        m_pSound = (sVirtual *)((sObject *)target)->controllers->FindByID(0, 0x382A769F, 0);
        if (m_pSound)
            m_pSound->Message(1, 0, 0);
        m_bInit = true;
        return;
    }
    STAB_RET(BIRD_NOPLAYER() && (m_fGroupTime > 1.0f || m_bGroup || m_bActive)) if (!m_pBirdObj[0])   // COL-53: no player unit: only when this frame reads it below (FindBirdGroup, a group or an active flock); otherwise the statics and timers run as in the original
        return;
    static float prev[3];           // 0x1001f1ac (function-local statics: after the TU's .bss; FITTED names)
    static float cur[3];            // 0x1001f1b8
    VecCopy(prev, cur);
    VecCopy(cur, m_pBirdObj[0]->local.t);
    if (m_fGroupTime > 1.0f) {
        FindBirdGroup(&m_bGroup, m_GroupDir);
        m_fGroupTime = 0;
    }
    m_fGroupTime += dt;
    if (m_bGroup) {
        if (!m_bActive) {
            BirdAhead(m_GroupDir, BIRD_PLAYER()->local.t, m_Home);
            m_Home[1] = 4.0f;
            Scatter(m_Home);
            VecCopy(m_Goal, BIRD_PLAYER()->local.t);
            for (i = 0; i < BIRD_COUNT; i++) {
                m_pBirdObj[i]->visible = true;
                m_pBirdObj[i]->_unk_0xb0 = 1;
            }
        }
    }
    if (!m_bGroup && m_bActive) {
        sObject *p = BIRD_PLAYER();
        for (i = 0; i < BIRD_COUNT; i++) {
            float d[3];
            VecSub(d, m_pBirdObj[i]->local.t, p->local.t);
            if (d[1] * d[1] + d[2] * d[2] + d[0] * d[0] < 10000.0f) {
                VecCopy(m_Goal, m_Home);
                goto fly;
            }
        }
        for (i = 0; i < BIRD_COUNT; i++) {
            m_pBirdObj[i]->visible = false;
            m_pBirdObj[i]->_unk_0xb0 = 0;
        }
        m_bActive = false;
        if (m_pSound)
            m_pSound->Message(1, 0, 0);
    }
fly:
    m_fTime += dt;
    if (!m_bActive)
        return;
    GetCenter(c);
    VecCopy(((sObject *)target)->local.t, c);
    ((sObject *)target)->local.flag = true;
    if (m_bGroup) {
        switch (m_nMode) {
        case 0:
            if (m_fModeTime > 150.0f) {
                m_fModeTime = 0;
                if (FindBirdUnit(&m_pUnit)) {
                    m_nMode = 2;
                    VecCopy(m_Goal, m_pUnit->local.t);
                    m_Target.Assign(m_pUnit, 0, 0, 0);
                    break;
                }
                m_nMode = 1;
                goto circle;
            }
            VecCopy(m_Goal, BIRD_PLAYER()->local.t);
            break;
        case 1:
            if (m_fModeTime > 150.0f) {
                m_fModeTime = 0;
                m_nMode = 0;
                VecCopy(m_Goal, BIRD_PLAYER()->local.t);
            } else {
circle:
                float a = m_fTime * 0.033333335f;
                sObject *p = BIRD_PLAYER();
                float sn = (float)sin(a);
                VecInit(c, 20.0f * sn, (sn + 1.0f) * 2.0f, (float)cos(a) * 20.0f);
                VecSum(m_Goal, c, p->local.t);
            }
            break;
        case 2: {
            bool lost = false;
            sObject *u = m_pUnit = (sObject *)m_Target.Get();
            if (u) {
                float d[3];
                VecSub(d, BIRD_PLAYER()->local.t, u->local.t);
                if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > 25600.0f)
                    lost = true;
            } else lost = true;   // COL-50 (reconstruction correction): 1.4b 0x10002eed `je 0x10002f33` sets lost for a NULL unit
            if (m_fModeTime > 150.0f || lost) {
                m_fModeTime = 0;
                m_nMode = 0;
                VecCopy(m_Goal, BIRD_PLAYER()->local.t);
            } else
                VecCopy(m_Goal, u->local.t);
            break;
        }
        }
    }
    m_fModeTime += dt;
    SyncPositions();
    dt *= 6.0f;
    UpdateFlock(dt);
    for (i = 0; i < BIRD_COUNT; i++) {
        BirdState &b = m_Birds[i];
        m_pBirdObj[i]->local.SetRotation(b.pitch, b.yaw, b.roll, (AxisMode)2);
        float step = dt * b.speed;
        sObject *o = m_pBirdObj[i];
        VecInit(b.dir, o->local.m[0][2], o->local.m[1][2], o->local.m[2][2]);
        // FITTED (function, P5): the original keeps the x step on the x87 stack (a double slot holds it exactly)
        // and the y / z steps as float32 slots (volatile)
        double tx = b.dir[0] * step; volatile float ty = b.dir[1] * step, tz = b.dir[2] * step;
        b.pos[0] = (float)(tx + b.pos[0]); b.pos[1] = ty + b.pos[1]; b.pos[2] = tz + b.pos[2];
        VecCopy(m_pBirdObj[i]->local.t, b.pos);
        float m[3][3];
        MatrixProduct(m, m_Tr.m, m_pBirdObj[i]->local.m);
        memcpy(m_pBirdObj[i]->local.m, m, sizeof(m));
        m_pBirdObj[i]->local.flag = true;
    }
}

// Header (BirdCtrl.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10001310
// BirdCtrl::GetClassID (folded with BirdCtrlClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10001350
// BirdCtrl::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10002720
// BirdCtrl::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10003260
// BirdCtrl::Clone
// FUNCTION: SH3CONTROLLERS 0x10003290
// BirdCtrlClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10001320
//   vector constructor iterator (??_H)
// FUNCTION: SH3CONTROLLERS 0x10003220
// LocalMaterial::`scalar deleting destructor' (SH3CtlCommon.h; the local sMaterial vtable 0x100156b4)
// FUNCTION: SH3CONTROLLERS 0x10003240
// LocalGeometry::`scalar deleting destructor' (SH3CtlCommon.h; the local sGeometry vtable 0x100156e0)
