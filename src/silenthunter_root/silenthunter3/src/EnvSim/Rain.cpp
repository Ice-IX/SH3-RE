// Rain.cpp - EnvSim.act, __FILE__ .\Rain.cpp, 0x10004ed0-0x1000600f.  The runtime class is a CRuntimeProps (.bss
// 0x100201d8).  Action (0x10005a20) creates the drop material/geometry, moves the drops and
// follows the rain intensity (reconstructed, as is the rest of the file).
#include "Rain.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "../Stability/Stability.h"
inline float RandomRange(float min, float max) { if (min >= max) return max; return (float)((max - min) * (Random32() * 2.3283064365386963e-10)) + min; }
#include "../Kernel/FastMath.h"   // FastInvSqrt, FastSqrt
static float RandomBetween(float min, float max) { if (min >= max) return max; return (float)((max - min) * (Random32() * 2.3283064365386963e-10) + min); }   // == Flash.cpp's RandomRange (ICF); our name
inline void RainAdd(float *a, const float *b) { a[0] += b[0]; a[1] += b[1]; a[2] += b[2]; }   // P4b: RainAdd, Action's vector adds (stored per step, as the original)
// The rain: DropsNumber streaks (head and tail colour/alpha, random size MinSize..MaxSize) kept in
// a cylinder around the camera; each drop falls at FallSpeed and is blown by the global wind plus
// a random gust wind that changes every ChangeTimeMin..ChangeTimeMax seconds (RandomWind group).
// Drops that leave the cylinder are wrapped to the other side (Wrap).  The rain intensity (0..1,
// set by SEnvMgr's weather) moves toward its target at RainIntensityChangeSpeed and decides how
// many drops are drawn.
// FUNCTION: ENVSIM 0x10004ed0
RainClass::RainClass()
{
    ExportClass("Rain", "Rain Render Controller.", (RuntimeCategory)1001,
    new(__FILE__, __LINE__) CGroupProp("RandomWind", "Random wind parameters", 0,
    new(__FILE__, __LINE__) CCopyProp("ChangeTimeMin", "float", "The minimum time after which the random wind changes", (void *)offsetof(Rain, m_fChangeTimeMin), 4, 
    new(__FILE__, __LINE__) CCopyProp("ChangeTimeMax", "float", "The maximum time after which the random wind changes", (void *)offsetof(Rain, m_fChangeTimeMax), 4, 
    new(__FILE__, __LINE__) CCopyProp("RandomWindSpeedMax", "float", "The maximum intensity of the random wind", (void *)offsetof(Rain, m_fRandomWindSpeedMax), 4, 
    new(__FILE__, __LINE__) CCopyProp("RandomWindSpeedVariationSpeed", "float", "The speed of intensity change for random wind", (void *)offsetof(Rain, m_fWindSpeedVariation), 4, 
    new(__FILE__, __LINE__) CCopyProp("RandomWindHeadingVariationSpeed", "float", "The speed of heading change for random wind", (void *)offsetof(Rain, m_fWindHeadingVariation), 4, 0))))), 

    new(__FILE__, __LINE__) CCopyProp("DropsNumber", "int", "Total number of rain drops", (void *)offsetof(Rain, m_nDrops), 4, 
    new(__FILE__, __LINE__) CCopyProp("FallSpeed", "float", "Rain drop fall speed", (void *)offsetof(Rain, m_fFallSpeed), 4, 
    new(__FILE__, __LINE__) CCopyProp("RainIntensityChangeSpeed", "float", "The speed of change for rain intensity", (void *)offsetof(Rain, m_fIntensityChangeSpeed), 4, 
    new(__FILE__, __LINE__) CCopyProp("MinSize", "float", "Rain drop minimum size", (void *)offsetof(Rain, m_fMinSize), 4, 
    new(__FILE__, __LINE__) CCopyProp("MaxSize", "float", "Rain drop maximum size", (void *)offsetof(Rain, m_fMaxSize), 4, 
    new(__FILE__, __LINE__) CCopyProp("HeadColor", "color", "The color of the start of the drop", (void *)offsetof(Rain, m_dwHeadColor), 4, 
    new(__FILE__, __LINE__) CCopyProp("HeadAlpha", "float", "The alpha of the start of the drop", (void *)offsetof(Rain, m_fHeadAlpha), 4, 
    new(__FILE__, __LINE__) CCopyProp("TailColor", "color", "The color of the end of the drop", (void *)offsetof(Rain, m_dwTailColor), 4, 
    new(__FILE__, __LINE__) CCopyProp("TailAlpha", "float", "The alpha of the end of the drop", (void *)offsetof(Rain, m_fTailAlpha), 4, 0)))))))))));
}
ENG_ASSERT_OFFSET(Rain, m_fChangeTimeMin, 0x40);
ENG_ASSERT_OFFSET(Rain, m_fChangeTimeMax, 0x44);
ENG_ASSERT_OFFSET(Rain, m_fRandomWindSpeedMax, 0x48);
ENG_ASSERT_OFFSET(Rain, m_fWindSpeedVariation, 0x4c);
ENG_ASSERT_OFFSET(Rain, m_fWindHeadingVariation, 0x50);
ENG_ASSERT_OFFSET(Rain, m_nDrops, 0x58);
ENG_ASSERT_OFFSET(Rain, m_fFallSpeed, 0x54);
ENG_ASSERT_OFFSET(Rain, m_fIntensityChangeSpeed, 0x7c);
ENG_ASSERT_OFFSET(Rain, m_fMinSize, 0x5c);
ENG_ASSERT_OFFSET(Rain, m_fMaxSize, 0x60);
ENG_ASSERT_OFFSET(Rain, m_dwHeadColor, 0x68);
ENG_ASSERT_OFFSET(Rain, m_fHeadAlpha, 0x70);
ENG_ASSERT_OFFSET(Rain, m_dwTailColor, 0x64);
ENG_ASSERT_OFFSET(Rain, m_fTailAlpha, 0x6c);
RainClass g_RainClass;

// FUNCTION: ENVSIM 0x10005310
Rain::Rain(sRuntimeInstance **list, sRuntimeInstance *root) : sRenderController(list)
{
    m_bInit = false;
    m_fHalfHeight = 0.2f;
    m_fHeight = 0.4f;
    m_vWind[0] = 0;
    m_vWind[1] = 0;
    m_vWind[2] = 0;
    m_fRadius = 0.3f;
    m_fRadius2 = 0.09f;
    m_fFallSpeed = 0.8f;
    m_fMinSize = 0.024f;
    m_fMaxSize = 0.032f;
    m_dwTailColor = 0xDADADA00;
    m_dwHeadColor = 0xDCDCDC00;
    m_fTailAlpha = 16 / 255.0f;
    m_fHeadAlpha = 48 / 255.0f;
    m_fTimeSinceDraw = 0;
    m_nDrops = RAIN_MAXDROPS;
    m_fWindSpeed = 0;
    m_fWindSpeedTarget = 0;
    m_fWindHeading = 0;
    m_fWindHeadingTarget = 0;
    m_fWindTimer = 0;
    m_pRoot = 0;
    if (root && root->GetClassID() == GAMEROOT_CLASSID)
        m_pRoot = root;
    m_fWindSpeedVariation = 0.005f;
    m_fWindHeadingVariation = 0.005f;
    m_fIntensity = 0;
    m_fTargetIntensity = 0;
    m_fChangeTimeMin = 3.0f;
    m_fChangeTimeMax = 5.0f;
    m_fRandomWindSpeedMax = 0.01f;
    m_fIntensityChangeSpeed = 0.01f;
    m_nTimeScale = 1;
}

// GC-12: a copy of the properties and of the wind / intensity state; the drops are made again by the first
// Action (m_bInit false), as for a new instance.
Rain::Rain(Rain &o) : sRenderController(o)
{
    if (!StabOn())
        return;     // the original: nothing copied
    int i;
    m_fChangeTimeMin = o.m_fChangeTimeMin; m_fChangeTimeMax = o.m_fChangeTimeMax;
    m_fRandomWindSpeedMax = o.m_fRandomWindSpeedMax; m_fWindSpeedVariation = o.m_fWindSpeedVariation;
    m_fWindHeadingVariation = o.m_fWindHeadingVariation; m_fFallSpeed = o.m_fFallSpeed; m_nDrops = o.m_nDrops;
    m_fMinSize = o.m_fMinSize; m_fMaxSize = o.m_fMaxSize; m_dwTailColor = o.m_dwTailColor;
    m_dwHeadColor = o.m_dwHeadColor; m_fTailAlpha = o.m_fTailAlpha; m_fHeadAlpha = o.m_fHeadAlpha;
    m_fIntensity = o.m_fIntensity; m_fTargetIntensity = o.m_fTargetIntensity;
    m_fIntensityChangeSpeed = o.m_fIntensityChangeSpeed; m_nTimeScale = o.m_nTimeScale;
    for (i = 0; i < 3; i++) {
        m_vWind[i] = o.m_vWind[i];
        m_vCamPos[i] = o.m_vCamPos[i];
    }
    m_fTimeSinceDraw = o.m_fTimeSinceDraw; m_fRadius = o.m_fRadius; m_fRadius2 = o.m_fRadius2;
    m_fHalfHeight = o.m_fHalfHeight; m_fHeight = o.m_fHeight;
    m_bInit = false;
    m_fWindSpeed = o.m_fWindSpeed; m_fWindSpeedTarget = o.m_fWindSpeedTarget; m_fWindHeading = o.m_fWindHeading;
    m_fWindHeadingTarget = o.m_fWindHeadingTarget; m_fWindTimer = o.m_fWindTimer;
    m_pRoot = o.m_pRoot;
}

// FUNCTION: ENVSIM 0x10005430
unsigned int Rain::GetClassID() { return RAIN_CLASSID; }

// FUNCTION: ENVSIM 0x10005440
bool Rain::IsKindOf(unsigned int classID) { return classID == RAIN_CLASSID || sRenderController::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x10005470
sRuntimeClass *Rain::GetRuntimeClass() { return &g_RainClass; }

// FUNCTION: ENVSIM 0x10005480
bool Rain::Wrap(RainDrop *drop, float *move)
{
    bool inside = true;
    if (drop->pos[1] < -m_fHalfHeight) {
        inside = false;
        drop->pos[1] += m_fHeight;
    }
    if (drop->pos[1] > m_fHalfHeight) {
        inside = false;
        drop->pos[1] -= m_fHeight;
    }
    float z = drop->pos[2];
    float x = drop->pos[0];
    if (x * x + z * z > m_fRadius2) {
        drop->pos[0] = -(drop->pos[0] - drop->vel[0] - move[0]);
        drop->pos[2] = -(drop->pos[2] - drop->vel[2] - move[2]);
        return false;
    }
    return inside;
}
#include "../ModApi/ModFilterHooks.h"    // SH3F_RAIN_FALL_SPEED (0.13), SH3F_PRECIP_RENDER (the mod API; nothing without it)
struct RainVec { float v[3]; }; static float SH3ModRainFallSpeed(float intensity, float speed);   // a vector copied as a block (device: no member names attested); the mod API's fall speed

// FUNCTION: ENVSIM 0x10005a20
void Rain::Action(float dt)
{
    if (!m_bInit) {
        // first frame: find the root of the object's hierarchy (the first ancestor of class 9),
        // place the drops, and give the object a geometry with one material to draw them
        sObject *obj = (sObject *)target;
#define RAIN_ROOT ((sObject *)obj->currentSector)
        for (obj->currentSector = (sSector *)obj; RAIN_ROOT->parent && !RAIN_ROOT->IsKindOf(9); obj->currentSector = (sSector *)RAIN_ROOT->parent)
            ;
        float *root = RAIN_ROOT->world.t;
        m_vCamPos[0] = obj->world.t[0] - root[0];
        m_vCamPos[1] = obj->world.t[1] - root[1];
        m_vCamPos[2] = obj->world.t[2] - root[2];
#undef RAIN_ROOT
        InitDrops();
        if (!obj->geometry) {
            obj->geometry = new(__FILE__, __LINE__) sGeometry(0);
            obj->geometry->refcount++;
            obj->geometry->numMaterials = 1;
            // one material
            obj->geometry->materials = (sMaterial **)EngAlloc(sizeof(sMaterial *), __FILE__, __LINE__);
            obj->geometry->materials[0] = new(__FILE__, __LINE__) sMaterial(0xFE, 0, 0, 0, 0, 0, 0, 0);
            obj->geometry->materials[0]->refcount++;
            obj->geometry->radius = 1e10f;
        }
        m_bInit = true;
        m_dwTailColor = m_dwTailColor & 0xFFFFFF00 | (unsigned char)(m_fTailAlpha * 255.0f);
        m_dwHeadColor = m_dwHeadColor & 0xFFFFFF00 | (unsigned char)(m_fHeadAlpha * 255.0f);
        return;
    }
    // follow the rain intensity
    float d = m_fTargetIntensity - m_fIntensity;
    float step = (float)m_nTimeScale * m_fIntensityChangeSpeed;
    if (fabs(d) < step * dt)
        m_fIntensity = m_fTargetIntensity;
    else
        m_fIntensity += (float)(d < 0 ? -1 : 1) * step * dt;
    if (m_pRoot)
        ((CGameSim *)m_pRoot)->m_precipitation = m_fIntensity;
    if (m_fIntensity <= 0)
        return;
    m_fTimeSinceDraw += dt;
    m_fHeight = m_fHalfHeight + m_fHalfHeight;     // (COL-30: HalfHeight 0 is no fault: x / 0 is a masked inf, ftol gives an integer, and n * 0 leaves pos[1] as it is)
    // the wind: the game's (scaled) plus a random one that changes now and then
    float wind[3];
    if (m_pRoot) {
        float k = dt * ((CGameSim *)m_pRoot)->m_water.m_sea.m_windSpeed * 0.040000003f;   // 0x3d23d70b, one ulp above 0.04f (a folded 0.1f * 0.4f?)
        wind[0] = k * ((CGameSim *)m_pRoot)->m_water.m_sea.m_windDir[0];
        wind[1] = k * ((CGameSim *)m_pRoot)->m_water.m_sea.m_windDir[1];
        wind[2] = k * ((CGameSim *)m_pRoot)->m_water.m_sea.m_windDir[2];
    } else {
        wind[2] = 0;
        wind[1] = 0;
        wind[0] = 0;
    }
    if ((m_fWindTimer -= dt) <= 0) {
        m_fWindTimer = RandomBetween(m_fChangeTimeMin, m_fChangeTimeMax);
        m_fWindSpeedTarget = RandomBetween(0, m_fRandomWindSpeedMax);
        m_fWindHeadingTarget = RandomBetween(0, 6.283185f);
    }
    d = m_fWindSpeedTarget - m_fWindSpeed;
    if (fabs(d) < dt * m_fWindSpeedVariation)
        m_fWindSpeed = m_fWindSpeedTarget;
    else
        m_fWindSpeed += (float)(d < 0 ? -1 : 1) * dt * m_fWindSpeedVariation;
    if (fabs(m_fWindHeading - m_fWindHeadingTarget) < dt * m_fWindHeadingVariation)
        m_fWindHeading = m_fWindHeadingTarget;
    else
        m_fWindHeading += (float)(m_fWindHeadingTarget - m_fWindHeading < 0 ? -1 : 1) * dt * m_fWindHeadingVariation;
    x87float c = (x87float)cosf(m_fWindHeading) * m_fWindSpeed;     // (x86 adds the products unrounded: X87Float.h)
    x87float sn = (x87float)sinf(m_fWindHeading) * m_fWindSpeed;
    wind[0] = (float)(wind[0] + c);
    wind[2] = (float)(wind[2] + sn);
    // the camera's move since the last frame
    sObject *cam = sCamera::camlist;
    float *root = ((sObject *)cam->currentSector)->world.t;
    float pos[3], move[3];
    pos[0] = cam->world.t[0] - root[0];
    pos[1] = cam->world.t[1] - root[1];
    pos[2] = cam->world.t[2] - root[2];
    move[0] = m_vCamPos[0] - pos[0];
    move[1] = m_vCamPos[1] - pos[1];
    move[2] = m_vCamPos[2] - pos[2];
    m_vCamPos[0] = pos[0];
    m_vCamPos[1] = pos[1];
    m_vCamPos[2] = pos[2];
    SH3MOD_RAIN_FALL_BEGIN(m_fIntensity, m_fFallSpeed)
    for (unsigned short i = 0; i < m_nDrops && (!StabOn() || i < RAIN_MAXDROPS); i++) {   // COL-30: DropsNumber > 2000 bounded by the 2000-drop array (and the unsigned short counter); negative runs no drop, as the original
        RainDrop *drop = &m_drops[i];
        *(RainVec *)drop->vel = *(RainVec *)wind;
        drop->vel[1] -= dt * drop->speed;
        RainAdd(drop->pos, drop->vel);      // P4b fix: pos += vel, then pos += move, each rounded to float in
        RainAdd(drop->pos, move);           // memory (ours had fused them into (move + pos) + vel)
        drop->pos[1] -= (int)(drop->pos[1] / m_fHeight) * m_fHeight;
        if (!Wrap(drop, move)) {
            drop->size = RandomRange(m_fMinSize, m_fMaxSize);
            drop->speed = FastSqrt(drop->size * 12.810457f) * SH3MOD_RAIN_FALL(m_fFallSpeed);
        }
    }
}

#include "../ModApi/ModFilterHooks.h"    // SH3F_PRECIP_RENDER (the mod API, step 3; nothing without it)
#if defined(SH3MOD_DLL)
#include <float.h>                          // _finite
// SH3F_PRECIP_RENDER: the look of this frame's streaks; false: none drawn.
static bool ModPrecipRender(void *root, float intensity, int drops, SH3PrecipRender *look)
{
    SH3CtxPrecipRender ctx = { sizeof(ctx), intensity, drops, 0.0f, 0.0f, 0.0f };
    if (root) {
        ctx.windSpeed = ((CGameSim *)root)->m_water.m_sea.m_windSpeed;
        ctx.windDirX = ((CGameSim *)root)->m_water.m_sea.m_windDir[0];
        ctx.windDirZ = ((CGameSim *)root)->m_water.m_sea.m_windDir[2];
    }
    SH3MOD_FILTER_VALUE(SH3F_PRECIP_RENDER, &ctx, look, sizeof(*look));
    if (!_finite(look->lengthFactor) || look->lengthFactor < 0.0f)
        look->lengthFactor = 1.0f;
    if (look->kind == SH3PK_SNOW) {         // (5B) flakes: a tenth of a streak, one colour; the drops fall as the rain's
        look->tailColor = look->headColor;
        look->lengthFactor *= 0.1f;
    }
    return look->draw != 0 && look->kind != SH3PK_OFF;
}
#define RAIN_HEAD look.headColor            // (the mod API's look of the streaks; the game's without a filter)
#define RAIN_TAIL look.tailColor
#define RAIN_SIZE(s) ((s) * look.lengthFactor)
#else
#define RAIN_HEAD m_dwHeadColor
#define RAIN_TAIL m_dwTailColor
#define RAIN_SIZE(s) (s)
#endif

// Draws intensity * DropsNumber drops as lines (head colour to tail colour, one drop size long,
// along the drop's velocity) in a cylinder just in front of the camera; nothing during the water
// reflection pass (the owner answers message 10).
// FUNCTION: ENVSIM 0x10005510
bool Rain::BeforeRender(sCamera *cam, Transform3D *tr, bool render)
{
    int count = __min(m_nDrops, (int)(m_nDrops * m_fIntensity)); STAB_DO(if (count > RAIN_MAXDROPS) count = RAIN_MAXDROPS)   // COL-30: at most the 2000 drops of the array are drawn (a count <= 0 is left as the original)
    if (!count)
        return false;
    if (m_pRoot && m_pRoot->Message(10, 0, 0))
        return false;
#if defined(SH3MOD_DLL)
    SH3PrecipRender look = { 1, m_dwHeadColor, m_dwTailColor, 1.0f, SH3PK_RAIN };
    if (SH3MOD_FILTERING(SH3F_PRECIP_RENDER) && !ModPrecipRender(m_pRoot, m_fIntensity, count, &look)) {
        m_fTimeSinceDraw = 0;               // (drawn as far as the rain's update knows)
        return false;
    }
#endif
    static float s_pos[3];
    static float s_dir[3];
    static Transform3D s_view;
    cam->world.GetColumn(s_dir, 2);
    float d = m_fRadius * 0.5f + cam->zNear;
    s_pos[0] = s_dir[0] * d;
    s_pos[1] = s_dir[1] * d;
    s_pos[2] = s_dir[2] * d;
    s_pos[0] += cam->world.t[0];
    s_pos[1] += cam->world.t[1];
    s_pos[2] += cam->world.t[2];
    cam->world.Inverse(s_view);
    sCamera::LoadModelViewMatrix(&s_view);
    sCamera::EnableDepthWrite(false);
    sCamera::SetLineStyle(1.0f, 0x1FFFF, false);
    cam->BeginLines(false);
    for (unsigned short i = 0; i < count; i++) {
        RainDrop *drop = &m_drops[i];
        float p[3], w[3], scr[3];
        p[0] = drop->pos[0];
        p[1] = drop->pos[1];
        p[2] = drop->pos[2];
        w[0] = s_pos[0] + p[0];
        w[1] = s_pos[1] + p[1];
        w[2] = s_pos[2] + p[2];
        VectorInverseTransform(p, cam->world, w);
        if (!cam->ProjectToViewport(scr, p))
            continue;
        cam->MoveTo3D(w, RAIN_HEAD);
        float l2 = drop->vel[2] * drop->vel[2] + drop->vel[1] * drop->vel[1]; l2 += drop->vel[0] * drop->vel[0]; float k = FastInvSqrt(l2) * RAIN_SIZE(drop->size);   // P4b: the original's (z^2 + y^2) + x^2
        p[0] = k * drop->vel[0];
        p[1] = k * drop->vel[1];
        p[2] = k * drop->vel[2];
        w[0] -= p[0];
        w[1] -= p[1];
        w[2] -= p[2];
        cam->LineTo3D(w, RAIN_TAIL);
    }
    cam->EndLines();
    sCamera::SetLineStyle(1.0f, 0x1FFFF, false);
    sCamera::LoadModelViewMatrix(0);
    m_fTimeSinceDraw = 0;
    return false;
}

// Every drop gets a random size and a fall speed of FallSpeed * sqrt(12.8 * size) (bigger drops
// fall faster), and a random place in the cylinder (radius m_fRadius, height 2 * m_fHalfHeight).
// FUNCTION: ENVSIM 0x100057d0
void Rain::InitDrops()
{
    RainDrop *d = m_drops;
    for (int i = RAIN_MAXDROPS; i > 0; i--, d++) {
        d->size = RandomRange(m_fMinSize, m_fMaxSize);
        d->speed = FastSqrt(d->size * 12.810457f) * m_fFallSpeed;
        float angle = RandomRange(-0.1f, 0.1f) * 31.415924f;
        float r = RandomRange(0.001f, m_fRadius);
        d->pos[0] = cosf(angle) * r;
        d->pos[1] = RandomRange(-m_fHalfHeight, m_fHalfHeight);
        d->pos[2] = sinf(angle) * r;
        memset(d->vel, 0, sizeof(d->vel));
    }
}

// In-class members:
// FUNCTION: ENVSIM 0x10005970
// Rain::Clone
// FUNCTION: ENVSIM 0x100059b0
// RainClass::CreateInstance
// FUNCTION: ENVSIM 0x100059f0
// ??_GRain
// FUNCTION: ENVSIM 0x10005fd0
// sMaterial::`scalar deleting destructor' (the `new sMaterial` of Action)
// FUNCTION: ENVSIM 0x10005ff0
// sGeometry::`scalar deleting destructor'

#if defined(SH3MOD_DLL)
// SH3F_RAIN_FALL_SPEED (the mod API, step 8 WP7): the fall speed of the drops that start again this frame.
static float SH3ModRainFallSpeed(float intensity, float speed)
{
    SH3CtxRainFallSpeed ctx = { sizeof(ctx), intensity };
    float v = SH3MOD_FILTER_F32(SH3F_RAIN_FALL_SPEED, &ctx, speed);
    return v > 0.0f && v - v == 0.0f ? v : speed;
}
#endif
