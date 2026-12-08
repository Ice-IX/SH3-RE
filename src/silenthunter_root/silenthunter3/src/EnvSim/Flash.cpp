// Flash.cpp - the lightning action controller (EnvSim.act, __FILE__ .\Flash.cpp,
// 0x10003040-0x10003629).  EngAlloc lines 29-37 are attested: keep them in place.
#include "Flash.h"
#include <string.h>
#include "../Stability/Stability.h"
#include <math.h>
#include "../Utils/Utils.h"

static int s_bDebugKey;             // 0x100200c4: the debug key was down last frame
// Lightning: while active (SEnvMgr::Update: rain clouds and m_f3d8 > 0.5), every MinTime..MaxTime s one named effect
// objects (from the scene's object library) is cloned at Height, MinDistance..MaxDistance from
// the controller's object in a random direction; a strike outside the camera's view is kept
// only with a 30% chance.  In Debug mode key 0x63 triggers one strike straight ahead (+z).
// (The '//' lines keep the property tree's EngAlloc __LINE__ values in place.)
//
//
//
//
//
//
//
//
//
//
//
//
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
    m_fTimer = RandomRange(m_fMinTime, m_fMaxTime);
    if (m_bDebug)
        m_bActive = false;
    int index = 0;
    if (!m_bDebug)
        index = (int)(RandomRange(0.0f, 0.99f) * m_nEffectNames);
    if (!m_pRoot || !m_nEffectNames)
        return;
    sObject *effect = utl::FindSubObjectByName(*(sObject **)((char *)m_pRoot + 0xB4), m_pEffectNames[index].name);
    if (!effect)
        return;
    float distance = RandomRange(m_fMinDistance, m_fMaxDistance);
    float angle = RandomRange(0.0f, 6.2831850f);
    float pos[3];
    if (m_bDebug) {
        pos[0] = 0;
        pos[1] = m_fHeight;
        pos[2] = distance;
    } else {
        pos[0] = (float)cos(angle) * distance;
        pos[1] = m_fHeight;
        pos[2] = (float)sin(angle) * distance;
    }
    sCamera *cam = sCamera::activeCamera;
    float view[3];
    VectorInverseTransform(view, cam->world, pos);
    if (!cam->ProjectToViewport(view, view) && !(RandomRange(0.0f, 1.0f) < 0.3f))
        return;
    sObject *obj = utl::CloneObject(effect, (sObject *)target, 0);
    obj->local.Init(true, true);
    obj->local.t[0] = pos[0];
    obj->local.t[1] = pos[1];
    obj->local.t[2] = pos[2];
    obj->local.flag = true;
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: ENVSIM 0x10003580
// Flash::Clone
// FUNCTION: ENVSIM 0x100035c0
// FlashClass::CreateInstance
// FUNCTION: ENVSIM 0x100035f0
// ??_GFlash
