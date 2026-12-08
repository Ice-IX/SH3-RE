// InteriorEffectsManager.cpp - InteriorEffectsManager and its state machine actions (EffectManagers.act,
// second object, 0x10001480-0x10003a3f; name not attested).  The manager collects up to 30 "$Gen*"
// objects below its target (the submarine interior), indexes them by name and starts/stops their
// effect controllers: particle systems (0xB056FA34), sounds (0xAB65A3D0), animated objects (0x17)
// and texture changers.  The actions reach it through the state machine owner's controllers.
#include "StdAfx.h"
#include <string.h>
#include "EffectManagers.h"
#include "../Kernel/EngOperators.h"
#include "../Stability/Stability.h"

STAB_SWITCH(FixInteriorTextureEffects, 0)
// The effect controllers PlayEffect drives (other plugins; names reconstructed).
#define PARTICLES_CLASSID   0xB056FA34
#define SOUNDCTL_CLASSID    0xAB65A3D0
// A particle generator of Particles.act (ParticleGeneratorBase): +0x80 is its age m_fAge (0..1,
// zeroed through an int here), +0x8D its m_bStopped flag (no more emission; live particles finish).
struct SParticleCtl : public sController
{
    char  _pad_0x40[0x40];
    int   m_nTime;              // +0x80
    char  _pad_0x84[9];
    bool  m_bStopping;          // +0x8D
};
class ISoundCtl : public sController
{
public:
    char  _pad_0x40[0x202];
    bool  m_bLoop;              // +0x242
    virtual void Create(const char *name, bool reset) = 0;  // [14] (Sound.act SoundSourceCtl; not called here)
    virtual void Enable(bool on, bool loop) = 0;    // [15] SoundSourceCtl::Play
};

static sObject *s_pPlaying;     // the root of the PlayEffect recursion

// FUNCTION: EFFECTMANAGERS 0x10001480
static bool IsGen(sObject *obj)
{
    if (obj && obj->name)
        return strnicmp(obj->name, "$Gen", 4) == 0;
    return false;
}

// FUNCTION: EFFECTMANAGERS 0x100014b0
InteriorEffectsManagerClass::InteriorEffectsManagerClass()
{
    ExportClass("InteriorEffectsManager", "InteriorEffectsManager Action Controller.", (RuntimeCategory)1000,
        new CListProp("Categories", "List of effect categories", (void *)offsetof(InteriorEffectsManager, m_pCategories), (void *)offsetof(InteriorEffectsManager, m_nCategories), 0xC,
            new CGroupProp(0, 0, 0,
                new CListProp("Objects", "Objects in this category", (void *)0, (void *)4, 4,
                    new CInstanceProp("Object", "object", "3D object referrence", (void *)0, (sRuntimeInstance **)&sObject::globallist, 0, 0, 0), 0),
                new CCopyProp("ToPlay", "int?=1", "Number of effects to play random", (void *)8, 4, 0)),
        new CCopyProp("TotalToPlay", "int?=10", "Total Number of effects to play random", (void *)offsetof(InteriorEffectsManager, m_nTotalToPlay), 4, 0)));
}
ENG_ASSERT_OFFSET(InteriorEffectsManager, m_pCategories, 0xd8);
ENG_ASSERT_OFFSET(InteriorEffectsManager, m_nCategories, 0xdc);
ENG_ASSERT_OFFSET(InteriorEffectsManager, m_nTotalToPlay, 0xe0);
InteriorEffectsManagerClass g_InteriorEffectsManagerClass;

// FUNCTION: EFFECTMANAGERS 0x10001670
unsigned int InteriorEffectsManager::GetClassID() { return INTERIOREFFECTSMANAGER_CLASSID; }
// FUNCTION: EFFECTMANAGERS 0x10001680
sRuntimeClass *InteriorEffectsManager::GetRuntimeClass() { return &g_InteriorEffectsManagerClass; }

// FUNCTION: EFFECTMANAGERS 0x10001690
inline int RandomInt(int n) { return (int)(n * (Random32() * (1.0 / 4294967296.0))); }

// Plays the categories' ToPlay random effects, then the rest of count among all effects.
// Random choice without repetition: idx[] holds the candidates, a drawn one is replaced by the
// last.  When the rest exceeds 30 the clamp is stored into m_pCategories[i] (one past the last
// category) instead of limiting `left`: kept as reconstructed from the binary.
// FUNCTION: EFFECTMANAGERS 0x100016c0
void InteriorEffectsManager::PlayRandom(int count)
{
    int idx[MAX_INTERIOR_EFFECTS];
    int left = count;
    int i = 0;
    if (m_pCategories && m_nCategories) {
        for (i = 0; i < m_nCategories; i++) {
            if (m_pCategories[i].m_nToPlay > m_pCategories[i].m_nObjects)
                m_pCategories[i].m_nToPlay = m_pCategories[i].m_nObjects;
            int j;
            for (j = 0; j < m_pCategories[i].m_nObjects; j++)
                idx[j] = j;
            for (j = 0; j < m_pCategories[i].m_nToPlay; j++) {
                int *p = &idx[RandomInt(m_pCategories[i].m_nObjects - j)];
                PlayEffect(m_pCategories[i].m_pObjects[*p], 0);
                *p = idx[m_pCategories[i].m_nObjects - j - 1];
            }
            left -= m_pCategories[i].m_nToPlay;
        }
    }
    if (left) {
        if (left > MAX_INTERIOR_EFFECTS)
            m_pCategories[i].m_nToPlay = MAX_INTERIOR_EFFECTS;
        int j;
        for (j = 0; j < MAX_INTERIOR_EFFECTS; j++)
            idx[j] = j;
        for (j = 0; j < left; j++) {
            int *p = &idx[RandomInt(MAX_INTERIOR_EFFECTS - j)];
            PlayEffect(m_Effects[*p], 0);
            *p = idx[MAX_INTERIOR_EFFECTS - j - 1];
        }
    }
}

// Plays count random effects of the (1-based) category whose objects are referenced elsewhere too.
// FUNCTION: EFFECTMANAGERS 0x10001890
bool InteriorEffectsManager::PlayRandomEffects(int category, int count)
{
    int idx[MAX_INTERIOR_EFFECTS];
    if (STAB_SEL(category > m_nCategories || category < 1, category > m_nCategories)) {   // COL-58: category 0 / negative (a missing script argument)
        Trace("WARNING! Invalid category number in PlayRandomEffects %d\n", category);
        return false;
    }
    SEffectCategory &cat = m_pCategories[category - 1];
    int n = 0;
    for (int i = 0; i < cat.m_nObjects; i++) {
        if (STAB_SEL(n < MAX_INTERIOR_EFFECTS && cat.m_pObjects[i] && cat.m_pObjects[i]->refcount > 1, cat.m_pObjects[i]->refcount > 1))   // COL-58: unresolved (NULL) objects; at most 30 in idx[]
            idx[n++] = i;
    }
    if (count > n)
        count = n;
    for (int j = 0; j < count; j++) {
        int *p = &idx[RandomInt(n - j)];
        PlayEffect(cat.m_pObjects[*p], 0);
        *p = idx[n - j - 1];
    }
    return true;
}

// FUNCTION: EFFECTMANAGERS 0x10001980
bool InteriorEffectsManager::StopEffects()
{
    for (int i = 0; i < m_nEffects; i++) {
        if (m_Effects[i] && m_Effects[i]->parent)
            PlayEffect(m_Effects[i], 1);
    }
    return true;
}

// Starts (0), stops (1) or initialises (2) the effect controllers of obj and its hierarchy.
// Particle generators (render controllers, +0xA0) restart / stop emitting / stop at once; sound
// controllers are enabled only for mode 0 (keeping their loop flag); class-0x17 controllers and
// texture changers are reset or stopped.  The recursion covers obj's children and, below the
// root (s_pPlaying), their siblings.  An object with a texture changer is moved under the root
// effect's parent when started.
// FUNCTION: EFFECTMANAGERS 0x10001b70
bool InteriorEffectsManager::PlayEffect(sObject *obj, int mode)
{
    if (!obj)
        return false;
    if (STAB_SEL(!s_pPlaying && !obj->parent, !s_pPlaying && !(s_pPlaying = obj)->parent)) {   // COL-56: the root is set only after the parent test
        Trace("WARNING: Trying to play invalid effect %s\n", obj->name);
        return false;
    } STAB_DO(if (!s_pPlaying) s_pPlaying = obj)   // COL-56
    for (SParticleCtl *p = (SParticleCtl *)obj->_unk_0xa0; p; p = (SParticleCtl *)p->next) {
        if (p->IsKindOf(PARTICLES_CLASSID)) {
            switch (mode) {
            case 0:
                p->m_bStopping = false;
                p->m_nTime = 0;
                p->Reset();
                break;
            case 1:
                p->m_bStopping = true;
                break;
            case 2:
                p->Stop();
                break;
            }
        }
    }
    bool changer = false;
    for (sController *c = obj->controllers; c; c = (sController *)c->next) {
        if (c->IsKindOf(SOUNDCTL_CLASSID))
            ((ISoundCtl *)c)->Enable(mode == 0, ((ISoundCtl *)c)->m_bLoop);
        bool hit = c->IsKindOf(0x17);
        if (!hit) {
            // COL-91: the original assigns `changer` here, so every later non-0x17 controller resets it
            bool isChanger = c->IsKindOf(TEXTURECHANGER_CLASSID);
            changer = STAB_FIX(FixInteriorTextureEffects) ? changer || isChanger : isChanger;
            hit = isChanger;
        }
        if (hit) {
            switch (mode) {
            case 0:
                c->Reset();
                break;
            case 1:
            case 2:
                c->Stop();
                break;
            }
        }
    }
    // COL-91 (B, FixInteriorTextureEffects): a texture changer moves itself to the render controller list (+0xA0)
    // on its first frame, where the loop above never finds it again, so after that it is never switched on or
    // off with its effect (the changed texture sticks).  Found there too; `changer` stays set once one is found.
    if (STAB_FIX(FixInteriorTextureEffects))
        for (sController *c = (sController *)obj->_unk_0xa0; c; c = (sController *)c->next)
            if (c->IsKindOf(TEXTURECHANGER_CLASSID)) {
                changer = true;
                if (mode == 0)
                    c->Reset();
                else if (mode == 1 || mode == 2)
                    c->Stop();
            }
    if (s_pPlaying != obj && obj->sibling)
        PlayEffect(obj->sibling, mode);
    if (obj->child)
        PlayEffect(obj->child, mode);
    if (changer && mode == 0 && s_pPlaying->parent)
        obj->ChangeParent(s_pPlaying->parent, true);
    if (s_pPlaying == obj)
        s_pPlaying = 0;
    return true;
}

// counts every running timer down by dt seconds (IsElapsed removes a timer once it is <= 0)
// FUNCTION: EFFECTMANAGERS 0x100021c0
void CTimers::Update(float dt)
{
    for (std::map<std::string, float>::iterator it = m_Timers.begin(); it != m_Timers.end(); ++it) {
        if (it->second > 0.0f)
            it->second -= dt;
    }
}

// FUNCTION: EFFECTMANAGERS 0x10002210
bool InteriorEffectsManager::StartEffect(char *name)
{
    std::map<std::string, sObject *>::iterator it = m_ByName.find(name);
    if (it == m_ByName.end()) {
        Trace("WARNING! Interior effects: no effect with name %s\n", name);
        return false;
    }
    return PlayEffect(it->second, 0);
}

// FUNCTION: EFFECTMANAGERS 0x100022b0
bool InteriorEffectsManager::StopEffect(char *name)
{
    std::map<std::string, sObject *>::iterator it = m_ByName.find(name);
    if (it == m_ByName.end()) {
        Trace("WARNING! Interior effects: no effect with name %s\n", name);
        return false;
    }
    return PlayEffect(it->second, 1);
}

// Walks the hierarchy below the target and keeps (and references) every object the filter
// accepts, up to 30; names must be unique (a duplicate is logged and only the first is indexed).
// FUNCTION: EFFECTMANAGERS 0x10002750
void InteriorEffectsManager::Collect(sObject *obj, bool (*filter)(sObject *))
{
    if (!obj || m_nEffects == MAX_INTERIOR_EFFECTS)
        return;
    if (filter(obj)) {
        m_Effects[m_nEffects] = obj;
        obj->refcount++;
        m_nEffects++;
        std::map<std::string, sObject *>::iterator it = m_ByName.find(obj->name);
        if (it != m_ByName.end())
            WriteLog("ERROR: Interior effects; two objects with name %s\n", obj->name);
        else {
            std::string key(obj->name);
            m_ByName.insert(std::map<std::string, sObject *>::value_type(key, obj));
        }
    }
    if (obj != target && obj->sibling)
        Collect(obj->sibling, IsGen);
    if (obj->child)
        Collect(obj->child, IsGen);
}

// first run: collect the "$Gen*" objects and put every effect in its stopped state; then only the
// timers run
// FUNCTION: EFFECTMANAGERS 0x10002870
void InteriorEffectsManager::Action(float dt)
{
    if (!m_bInit) {
        Collect((sObject *)target, IsGen);
        for (int i = 0; i < m_nEffects; i++) {
            if (m_Effects[i] && m_Effects[i]->parent)
                PlayEffect(m_Effects[i], 2);
        }
        m_bInit = true;
    }
    m_Timers.CTimers::Update(dt);
}

// FUNCTION: EFFECTMANAGERS 0x100029a0
InteriorEffectsManager::~InteriorEffectsManager()
{
    for (int i = 0; i < MAX_INTERIOR_EFFECTS; i++) {
        if (m_Effects[i])
            m_Effects[i]->DeleteMe();
    }
    for (int j = 0; j < m_nCategories; j++) {
        if (m_pCategories[j].m_pObjects)
            delete m_pCategories[j].m_pObjects;
    }
    if (m_pCategories)
        delete m_pCategories;
}

// FUNCTION: EFFECTMANAGERS 0x10003410
InteriorEffectsManager::InteriorEffectsManager(sRuntimeInstance **list, unsigned int) : sController(list)
{
    m_pCategories = 0;
    m_nCategories = 0;
    m_nEffects = 0;
    m_nTotalToPlay = 10;
    for (int i = 0; i < MAX_INTERIOR_EFFECTS; i++)
        m_Effects[i] = 0;
    m_bInit = false;
}

// FUNCTION: EFFECTMANAGERS 0x10003540
InteriorEffectsManager::InteriorEffectsManager(InteriorEffectsManager &other) : sController(other)
{
    m_pCategories = 0;
    m_nCategories = 0;
    m_nEffects = 0;
    m_nTotalToPlay = other.m_nTotalToPlay;
    for (int i = 0; i < MAX_INTERIOR_EFFECTS; i++)
        m_Effects[i] = 0;
    m_bInit = false;
}

// FUNCTION: EFFECTMANAGERS 0x10003650
sRuntimeInstance *InteriorEffectsManager::Clone() { return new InteriorEffectsManager(*this); }

// FUNCTION: EFFECTMANAGERS 0x10003680
sRuntimeInstance *InteriorEffectsManagerClass::CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
{
    return new InteriorEffectsManager(list, id0);
}

// Compiler-generated and STL members of this object (bound by sh3match):
// FUNCTION: EFFECTMANAGERS 0x100019c0
// less<string>::operator()
// FUNCTION: EFFECTMANAGERS 0x100019e0
// ??_GCGroupProp
// FUNCTION: EFFECTMANAGERS 0x10001a00
// ??_GCListProp
// FUNCTION: EFFECTMANAGERS 0x10001a20
// ?what@logic_error@std
// FUNCTION: EFFECTMANAGERS 0x10001a30
// ??_Glogic_error@std
// FUNCTION: EFFECTMANAGERS 0x10001ab0
// ??_Glength_error@std
// FUNCTION: EFFECTMANAGERS 0x10001ae0
// ??_Gout_of_range@std
// FUNCTION: EFFECTMANAGERS 0x10003520
// ??_GInteriorEffectsManager
// FUNCTION: EFFECTMANAGERS 0x10002a70
// InteriorEffectsManager::IsKindOf (EffectManagers.h)
// FUNCTION: EFFECTMANAGERS 0x10002aa0
// CTimers::IsElapsed (EffectManagers.h)
// FUNCTION: EFFECTMANAGERS 0x10002e80
// CTimers::Start (EffectManagers.h)
