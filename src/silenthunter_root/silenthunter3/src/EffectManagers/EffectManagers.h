// EffectManagers.h - classes of EffectManagers.act (original header name unknown; the image has no
// __FILE__ strings, re/docs/effectmanagers.md).
//
// EffectLauncher (clones an effect object into place after a delay), InteriorEffectsManager (plays
// the "$Gen*" effect objects of the submarine interior, driven by the state machine actions of
// InteriorEffectsManager.cpp, with named timers), InteriorSMProxy (gives the interior state machine the
// submarine's damage state: the condition actions of InteriorSMProxy.cpp), LightEffect (light intensity
// sequences) and TextureChanger (texture coordinate offsets).
#ifndef EFFECTMANAGERS_EFFECTMANAGERS_H
#define EFFECTMANAGERS_EFFECTMANAGERS_H
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../StateMachine/StateMachine.h"
#include "../Utils/Utils.h"
#include "../Utils/TRuntime.h"
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

#define EFFECTLAUNCHER_CLASSID          0x38B464A5
#define INTERIOREFFECTSMANAGER_CLASSID  0x38978F5F
#define INTERIORSMPROXY_CLASSID         0x14AF3495
#define LIGHTEFFECT_CLASSID             0x05AFFDE2
#define TEXTURECHANGER_CLASSID          0x714CA7A1

#define MAX_INTERIOR_EFFECTS            30

// A random integer in [0, n): defined (inline) in InteriorEffectsManager.cpp before PlayRandom and in
// InteriorSMProxy.cpp before PlayLightEffect.  The original compiles it after
// InteriorEffectsManager::GetRuntimeClass (0x10001690) and its 2^-32/2^32 constants after the
// class constructor's strings, so it is not defined in this header.

// Named count-down timers (StartTimer / TimerElapsed).  Constructor and destructor in Timers.cpp,
// Update in InteriorEffectsManager.cpp.  Start and IsElapsed are in-class inline virtuals: they are
// emitted with the CInteriorTimers vftable in InteriorEffectsManager.obj (0x10002e80, 0x10002aa0),
// and the std::map<std::string, float> members only they use (operator[], insert, _Insert,
// _Buynode(value), erase(iterator)) come out with them, with the original's inlining (_Buynode
// calls operator new out of line and inlines the node constructor, erase inlines _Max): those
// copies differ from the sObject map's and survive ICF (docs/effectmanagers.md).
class CTimers
{
public:
    std::map<std::string, float> m_Timers; SH3_STL_PAD   // +0x04

    CTimers();
    ~CTimers();
    virtual void Start(char *name, float time) { m_Timers[name] = time; }  // [0]
    virtual bool IsElapsed(char *name)                                      // [1]
    {
        std::map<std::string, float>::iterator it = m_Timers.find(name);
        if (it != m_Timers.end() && it->second <= 0.0f) {
            m_Timers.erase(it);
            return true;
        }
        return false;
    }
    virtual void Update(float dt);                  // [2]
};

// One "Categories" entry of InteriorEffectsManager (CListProp element, 0xC bytes).
struct SEffectCategory
{
    sObject **m_pObjects;       // +0x00 "Objects"
    int       m_nObjects;       // +0x04
    int       m_nToPlay;        // +0x08 "ToPlay"
};

class CInteriorTimers : public CTimers
{
public:
    // implicit destructor: an in-class ~CInteriorTimers() {} emits the vftable early (effectmanagers.md)
};

// "InteriorEffectsManager" action controller of the submarine interior: owns the "$Gen*" effect
// objects found below its target (by name for StartEffect/StopEffect, by category for the random
// plays) and the named timers of the interior state machine.
class InteriorEffectsManager : public sController
{
public:
    CInteriorTimers  m_Timers;                              // +0x40
    sObject         *m_Effects[MAX_INTERIOR_EFFECTS];       // +0x50  the "$Gen*" objects
    int              m_nEffects;                            // +0xC8
    std::map<std::string, sObject *> m_ByName; SH3_STL_PAD              // +0xCC
    SEffectCategory *m_pCategories;                         // +0xD8 "Categories"
    int              m_nCategories;                         // +0xDC
    int              m_nTotalToPlay;                        // +0xE0 "TotalToPlay"
    bool             m_bInit;                               // +0xE4

    InteriorEffectsManager(sRuntimeInstance **list, unsigned int id0);
    InteriorEffectsManager(InteriorEffectsManager &other);
    virtual ~InteriorEffectsManager();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id) { return id == INTERIOREFFECTSMANAGER_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool PlayEffect(sObject *obj, int mode);        // [14] 0: start, 1: stop, 2: init
    virtual bool PlayRandomEffects(int category, int count);// [15]
    virtual void PlayRandom(int count);                     // [16]
    virtual bool StartEffect(char *name);                   // [17]
    virtual bool StopEffect(char *name);                    // [18]
    virtual bool StopEffects();                             // [19]

    void Collect(sObject *obj, bool (*filter)(sObject *));
};

// The runtime class (constructor in InteriorEffectsManager.cpp, CreateInstance in
// InteriorActions.cpp).
class InteriorEffectsManagerClass : public CRuntimeProps
{
public:
    InteriorEffectsManagerClass();
    virtual unsigned int GetClassID() { return INTERIOREFFECTSMANAGER_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int);
};

extern InteriorEffectsManagerClass g_InteriorEffectsManagerClass;

// The submarine's damage state controller ("ShipDamageState", class 0x91CCD685, SH3Sim.act).
struct SHullState
{
    char  _pad[0xB4];
    float m_fMax;               // +0xB4
    float m_fCurrent;           // +0xB8
};
class IDamageState : public sController
{
public:
    char        _pad_0x40[0xC];
    SHullState *m_pHull;        // +0x4C
    int         _unk_0x50;
    int         m_nHitPoints;   // +0x54

    virtual bool HitPointsLost(int hp) = 0;             // [14]
    virtual bool HasFlood() = 0;                        // [15]
    virtual bool HasFloodIn(char *comp) = 0;            // [16]
    virtual bool HasDamageOn(char *comp) = 0;           // [17]
    virtual bool OnCollision() = 0;                     // [18]
    virtual bool OnHitGreaterThan(float value) = 0;     // [19]
};

// One "Effects" entry of a LightEffect set.
struct SLightStep
{
    float m_fValue;             // "Value" multiplier
    float m_fTime;              // "Time"
    SLightStep() { m_fValue = 0; m_fTime = 0; }
};
// One "Categories" entry of LightEffect.
struct SLightSet
{
    SLightStep *m_pSteps;       // +0x00 "Effects"
    int         m_nSteps;       // +0x04
    SLightSet() { m_pSteps = 0; m_nSteps = 0; }
    ~SLightSet() { if (m_pSteps) delete[] m_pSteps; }
    SLightSet &operator=(const SLightSet &other);
};

// "LightEffect" controller of a light: plays one of its sets of timed intensity steps when the
// PlayLightEffect action (or SetToPlay in its data) asks for it.
class CLightEffect : public TRuntime<CLightEffect, LIGHTEFFECT_CLASSID, sController, CRuntimeProps>
{
public:
    typedef TRuntime<CLightEffect, LIGHTEFFECT_CLASSID, sController, CRuntimeProps> Base;

    SLightSet *m_pSets;         // +0x48 "Categories"
    int        m_nSets;         // +0x4C
    int        m_nSetToPlay;    // +0x50 "SetToPlay" (1-based, 0: none)
    int        m_nStep;         // +0x54
    float      m_fSaved;        // +0x58 the light's intensity before the set
    float      m_fTime;         // +0x5C

    CLightEffect(sRuntimeInstance **list, sObject *owner) : Base(list, owner)
    {
        m_pSets = 0;
        m_nSets = 0;
        m_nSetToPlay = 0;
        m_fTime = 0;
        m_nStep = -1;
        m_fSaved = 1.0f;
    }
    CLightEffect(CLightEffect &other);
    virtual ~CLightEffect();
    virtual void Action(float dt);
    virtual bool Play(int set);                         // [14]
};

// "InteriorSMProxy": connects the interior state machine's condition actions (InteriorSMProxy.cpp)
// to the player submarine's damage state and the interior's LightEffect.
class CInteriorSMProxy : public TRuntime<CInteriorSMProxy, INTERIORSMPROXY_CLASSID, sController, sRuntimeClass>
{
public:
    typedef TRuntime<CInteriorSMProxy, INTERIORSMPROXY_CLASSID, sController, sRuntimeClass> Base;

    CLightEffect *m_pLightEffect;   // +0x48

    CInteriorSMProxy(sRuntimeInstance **list, sObject *owner) : Base(list, owner) { m_pLightEffect = 0; }
    CInteriorSMProxy(CInteriorSMProxy &other) : Base(other) { m_pLightEffect = 0; }
    virtual void Action(float dt);
};

// "TextureChanger" render controller: shifts the texture coordinates of one channel while the
// object is drawn (a constant offset set by its properties).
class CTextureChanger : public TRuntime<CTextureChanger, TEXTURECHANGER_CLASSID, sRenderController, CRuntimeProps>
{
public:
    typedef TRuntime<CTextureChanger, TEXTURECHANGER_CLASSID, sRenderController, CRuntimeProps> Base;

    int   m_nChannel;           // +0x48 "Channel"
    float m_fOffsetX;           // +0x4C "OffsetX"
    float m_fOffsetY;           // +0x50 "OffsetY"

    CTextureChanger(sRuntimeInstance **list, sObject *owner) : Base(list, owner)
    {
        m_nChannel = 0;
        m_fOffsetX = 0.5f;
        m_fOffsetY = 0.5f;
    }
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool render);
};

#endif // EFFECTMANAGERS_EFFECTMANAGERS_H
