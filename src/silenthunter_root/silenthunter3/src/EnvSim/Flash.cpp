// Flash.cpp - the lightning action controller (EnvSim.act, __FILE__ .\Flash.cpp,
// 0x10003040-0x10003629).
#include "Flash.h"
#include <string.h>
#include "../Stability/Stability.h"
#include <math.h>
#include "../Utils/Utils.h"
#include "../ModApi/ModFilterHooks.h"    // the mod API (step 5B): SH3F_LIGHTNING_STRIKE, SH3EV_LIGHTNING, the tunables
#include "../ModApi/ModTunableTable.h"
#include <float.h>

#if defined(SH3MOD_DLL) || defined(SH3MOD_ENABLED)
#define FLASH_MOD 1
// A property through its tunable (k: the property's unit in the tunable's, scene units = 10 m); the property itself
// while nobody set one (the same float: v * k / k in double gives v back)
#define FLASH_TUNED(index, v, k) ((float)(SH3MOD_TUNED(index, (double)(v) * (k)) / (k)))
#else
#define FLASH_TUNED(index, v, k) (v)
#endif

static int s_bDebugKey;             // 0x100200c4: the debug key was down last frame
// Lightning: while active (SEnvMgr::Update: rain clouds and m_fStormFactor > 0.5), every MinTime..MaxTime s one named effect
// objects (from the scene's object library) is cloned at Height, MinDistance..MaxDistance from
// the controller's object in a random direction; a strike outside the camera's view is kept
// only with a 30% chance.  In Debug mode key 0x63 triggers one strike straight ahead (+z).
// FUNCTION: ENVSIM 0x10003040
FlashClass::FlashClass()
{
    ExportClass("Flash", "Flash Action Controller.", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("Debug", "bool", "", (void *)offsetof(Flash, m_bDebug), 1,
        new(__FILE__, __LINE__) CListProp("EffectNames", "", (void *)offsetof(Flash, m_pEffectNames), (void *)offsetof(Flash, m_nEffectNames), 0x14,
            new(__FILE__, __LINE__) CStrProp("EffectName", "EffectName", 0, 0x14, 0),

        new(__FILE__, __LINE__) CCopyProp("Height", "float", "The height where the lightning is placed", (void *)offsetof(Flash, m_fHeight), 4,
        new(__FILE__, __LINE__) CCopyProp("MinDistance", "float", "The minimum distance from main camera where lighting appears", (void *)offsetof(Flash, m_fMinDistance), 4,
        new(__FILE__, __LINE__) CCopyProp("MaxDistance", "float", "", (void *)offsetof(Flash, m_fMaxDistance), 4,
        new(__FILE__, __LINE__) CCopyProp("MinTime", "float", "When debug = false, minimum time in seconds between 2 lightnings", (void *)offsetof(Flash, m_fMinTime), 4,
        new(__FILE__, __LINE__) CCopyProp("MaxTime", "float", "When debug = false, maximum time in seconds between 2 lightnings", (void *)offsetof(Flash, m_fMaxTime), 4, 0))))))));
}
ENG_ASSERT_OFFSET(Flash, m_bDebug, 0x60);
ENG_ASSERT_OFFSET(Flash, m_pEffectNames, 0x44);
ENG_ASSERT_OFFSET(Flash, m_nEffectNames, 0x48);
ENG_ASSERT_OFFSET(Flash, m_fHeight, 0x4c);
ENG_ASSERT_OFFSET(Flash, m_fMinDistance, 0x50);
ENG_ASSERT_OFFSET(Flash, m_fMaxDistance, 0x54);
ENG_ASSERT_OFFSET(Flash, m_fMinTime, 0x58);
ENG_ASSERT_OFFSET(Flash, m_fMaxTime, 0x5c);
FlashClass g_FlashClass;

// FUNCTION: ENVSIM 0x10003290
static float RandomRange(float min, float max)
{
    if (min >= max)
        return max;
    return (float)((max - min) * (Random32() * 2.3283064365386963e-10) + min);
}

#ifdef FLASH_MOD
// The game's strike in the API's terms, from the numbers Action drew (no maths library call: the pass-through path;
// inline: the pass-through emulation runs the caller's own code only)
static __forceinline void GameStrike(const Flash *f, float distance, float angle, float height, int index, bool keep,
                       SH3LightningStrike *s)
{
    s->distance = distance * 10.0f;
    s->bearing = f->m_bDebug ? 0.0f : 90.0f - angle * 57.29578f;     // (from east towards north: compass)
    if (s->bearing < 0.0f)
        s->bearing += 360.0f;
    s->height = height * 10.0f;
    s->effect = index;
    s->strike = keep ? 1 : 0;
}

// SH3F_LIGHTNING_STRIKE: *s is the game's strike (pos in scene units from the scene's origin, *index the effect); a
// changed field replaces the game's (in pos, *index, *effect, *s).  False: no strike.
static bool ModStrike(Flash *f, float *pos, int *index, sObject **effect, bool inView, bool keep, SH3LightningStrike *io)
{
    SH3CtxLightningStrike ctx = { sizeof(ctx), f->m_nEffectNames, inView ? 1 : 0, f->m_bDebug ? 1 : 0 };
    SH3LightningStrike s = *io, game = *io;
    SH3MOD_FILTER_VALUE(SH3F_LIGHTNING_STRIKE, &ctx, &s, sizeof(s));
    if (!memcmp(&s, &game, sizeof(s)))
        return keep;
    if (s.effect != game.effect && s.effect >= 0 && s.effect < f->m_nEffectNames && f->m_pRoot) {
        sObject *e = utl::FindSubObjectByName(((CGameSim *)f->m_pRoot)->m_equipmentLib, f->m_pEffectNames[s.effect].name);
        if (e) {
            *effect = e;
            *index = s.effect;
        }
    }
    io->effect = *index;
    bool where = _finite(s.distance) && _finite(s.bearing) && _finite(s.height) && s.distance >= 0.0f
                 && s.distance <= 100000.0f && fabs(s.height) <= 100000.0f;
    if (where && (s.distance != game.distance || s.bearing != game.bearing || s.height != game.height)) {
        double a = (90.0 - s.bearing) * 0.017453292519943295;
        pos[0] = (float)(cos(a) * s.distance * 0.1);
        pos[1] = s.height * 0.1f;
        pos[2] = (float)(sin(a) * s.distance * 0.1);
        io->distance = s.distance;
        io->bearing = s.bearing;
        io->height = s.height;
    }
    io->strike = s.strike != 0;
    return s.strike != 0;
}

// SH3EV_LIGHTNING: a strike placed
static void ModLightningEvent(const SH3LightningStrike *s, bool inView)
{
    SH3EvLightning ev = { sizeof(ev), s->distance, s->bearing, s->height, s->effect, inView ? 1 : 0 };
    SH3MOD_DLL_RAISE(SH3EV_LIGHTNING, &ev)
}
#endif

// FUNCTION: ENVSIM 0x100032e0
Flash::Flash(sRuntimeInstance **list, sObject *owner) : sController(list)
{
    m_pRoot = 0;
    if (owner && owner->GetClassID() == GAMEROOT_CLASSID)
        m_pRoot = owner;
    m_pEffectNames = 0;
    m_nEffectNames = 0;
    m_fHeight = 20.0f;
    m_fMinDistance = 120.0f;
    m_fMaxDistance = 180.0f;
    m_bDebug = true;
    m_bActive = false;
    m_fMinTime = 2.0f;
    m_fMaxTime = 5.0f;
    m_fTimer = 0;
}

// GC-12: a copy of the properties with its own EffectNames list (the destructor EngFrees it); not active,
// timer 0, as a new instance.
Flash::Flash(Flash &o) : sController(o)
{
    if (!StabOn())
        return;     // the original: nothing copied
    m_pRoot = o.m_pRoot;
    m_pEffectNames = 0;
    m_nEffectNames = 0;
    if (o.m_pEffectNames && o.m_nEffectNames > 0) {
        m_pEffectNames = (FlashEffectName *)EngAlloc(o.m_nEffectNames * sizeof(FlashEffectName), __FILE__, __LINE__);
        if (m_pEffectNames) {
            memcpy(m_pEffectNames, o.m_pEffectNames, o.m_nEffectNames * sizeof(FlashEffectName));
            m_nEffectNames = o.m_nEffectNames;
        }
    }
    m_fHeight = o.m_fHeight;
    m_fMinDistance = o.m_fMinDistance;
    m_fMaxDistance = o.m_fMaxDistance;
    m_fMinTime = o.m_fMinTime;
    m_fMaxTime = o.m_fMaxTime;
    m_bDebug = o.m_bDebug;
    m_bActive = false;
    m_fTimer = 0;
}

// FUNCTION: ENVSIM 0x10003350
unsigned int Flash::GetClassID() { return FLASH_CLASSID; }

// FUNCTION: ENVSIM 0x10003360
bool Flash::IsKindOf(unsigned int classID) { return classID == FLASH_CLASSID || sController::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x10003390
sRuntimeClass *Flash::GetRuntimeClass() { return &g_FlashClass; }

// FUNCTION: ENVSIM 0x100033a0
void Flash::Action(float dt)
{
    if (sInput::Input->keys[0x63] != 0.0f) {
        if (!s_bDebugKey) {
            s_bDebugKey = 1;
            if (m_bDebug)
                m_bActive = true;
        }
    } else
        s_bDebugKey = 0;

    if (!m_bActive)
        return;
    m_fTimer -= dt;
    if (!(m_fTimer <= 0.0f) && !m_bDebug)
        return;
    m_fTimer = RandomRange(FLASH_TUNED(SH3TUN_LIGHTNING_MIN_TIME, m_fMinTime, 1.0),
                           FLASH_TUNED(SH3TUN_LIGHTNING_MAX_TIME, m_fMaxTime, 1.0));
    if (m_bDebug)
        m_bActive = false;
    int index = 0;
    if (!m_bDebug)
        index = (int)(RandomRange(0.0f, 0.99f) * m_nEffectNames);
    if (!m_pRoot || !m_nEffectNames)
        return;
    sObject *effect = utl::FindSubObjectByName(((CGameSim *)m_pRoot)->m_equipmentLib, m_pEffectNames[index].name);
    if (!effect)
        return;
    float distance = RandomRange(FLASH_TUNED(SH3TUN_LIGHTNING_MIN_DISTANCE, m_fMinDistance, 10.0),
                                 FLASH_TUNED(SH3TUN_LIGHTNING_MAX_DISTANCE, m_fMaxDistance, 10.0));
    float angle = RandomRange(0.0f, 6.2831850f);
    float pos[3];
    if (m_bDebug) {
        pos[0] = 0;
        pos[1] = FLASH_TUNED(SH3TUN_LIGHTNING_HEIGHT, m_fHeight, 10.0);
        pos[2] = distance;
    } else {
        pos[0] = (float)cos(angle) * distance;
        pos[1] = FLASH_TUNED(SH3TUN_LIGHTNING_HEIGHT, m_fHeight, 10.0);
        pos[2] = (float)sin(angle) * distance;
    }
    sCamera *cam = sCamera::activeCamera;
    float view[3];
    VectorInverseTransform(view, cam->world, pos);
#ifdef FLASH_MOD
    bool inView = cam->ProjectToViewport(view, view);
    bool keep = inView || RandomRange(0.0f, 1.0f) < 0.3f;     // (the game's test, its random number drawn alike)
    SH3LightningStrike strike;
    GameStrike(this, distance, angle, pos[1], index, keep, &strike);
    if (SH3MOD_FILTERING(SH3F_LIGHTNING_STRIKE)) {
        if (!ModStrike(this, pos, &index, &effect, inView, keep, &strike))
            return;
    } else if (!keep)
        return;
#else
    if (!cam->ProjectToViewport(view, view) && !(RandomRange(0.0f, 1.0f) < 0.3f))
        return;
#endif
    sObject *obj = utl::CloneObject(effect, (sObject *)target, 0);
    obj->local.Init(true, true);
    obj->local.t[0] = pos[0];
    obj->local.t[1] = pos[1];
    obj->local.t[2] = pos[2];
    obj->local.flag = true;
#ifdef FLASH_MOD
    if (SH3MOD_DLL_LISTENING(SH3EV_LIGHTNING))
        ModLightningEvent(&strike, inView);
#endif
}

// In-class members:
// FUNCTION: ENVSIM 0x10003580
// Flash::Clone
// FUNCTION: ENVSIM 0x100035c0
// FlashClass::CreateInstance
// FUNCTION: ENVSIM 0x100035f0
// ??_GFlash
