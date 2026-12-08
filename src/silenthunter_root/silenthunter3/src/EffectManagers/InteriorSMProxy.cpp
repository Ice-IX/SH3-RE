// InteriorSMProxy.cpp - InteriorSMProxy and the damage condition actions
// (EffectManagers.act, fourth object, 0x10003a40-0x1000420f; name not attested; LightEffect is
// the next object, LightEffect.cpp).  The proxy sits on
// the interior's state machine object.  It finds the submarine's damage state controller (or
// creates a "ShipDamageState") and the interior's LightEffect, and the condition actions read them.
// The `vector constructor iterator' (0x10003a40, LightEffect's arrays) heads the object.
#include "StdAfx.h"
#include <string.h>
#include "EffectManagers.h"
#include "../Kernel/EngOperators.h"
#include "../Stability/Stability.h"
#define SUBMARINE_CLASSID       0x775ABC28
#define SUBSTATE_CLASSID        0x3420F55B
#define SHIPDAMAGESTATE_CLASSID 0x91CCD685

// The proxy's owner (the player's submarine unit; field name reconstructed).
struct SSubmarineOwner : public sController
{
    char     _pad_0x40[0x7F8 - 0x40];
    sObject *m_pObject;         // +0x7F8
};

sAutoPointer s_apSubState;
sAutoPointer s_apDamageState;
static sController  *s_pSubState;
static IDamageState *s_pDamageState;
static char s_szComp[0x40];

template <> inline TRuntime<CInteriorSMProxy, INTERIORSMPROXY_CLASSID, sController, sRuntimeClass>::RuntimeClass::RuntimeClass()
    : sRuntimeClass("InteriorSMProxy", 0, (RuntimeCategory)1000) {}
template class TRuntime<CInteriorSMProxy, INTERIORSMPROXY_CLASSID, sController, sRuntimeClass>;
template <> TRuntime<CInteriorSMProxy, INTERIORSMPROXY_CLASSID, sController, sRuntimeClass>::RuntimeClass TRuntime<CInteriorSMProxy, INTERIORSMPROXY_CLASSID, sController, sRuntimeClass>::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> TRuntime<CInteriorSMProxy, INTERIORSMPROXY_CLASSID, sController, sRuntimeClass>::RuntimeClass TRuntime<CInteriorSMProxy, INTERIORSMPROXY_CLASSID, sController, sRuntimeClass>::rtClass{};
#endif

// Runs once (m_bFlag): when the owner is the player's submarine, fills the shared pointers to its
// controller 0x3420F55B and to the damage state of its unit (the first ancestor of class 9;
// created as "ShipDamageState" when missing); the sAutoPointers clear them when those die.  Then
// it looks up the interior's LightEffect and moves itself to the target's sub-object list, where
// PlayLightEffect finds it.
// FUNCTION: EFFECTMANAGERS 0x10003a90
void CInteriorSMProxy::Action(float dt)
{
    if (!target || m_bFlag)
        return;
    if (m_pOwner && !m_pOwner->IsKindOf(SUBMARINE_CLASSID))
        m_pOwner = 0;
    if (m_pOwner) {
        sObject *sub = ((SSubmarineOwner *)m_pOwner)->m_pObject;
        if (sub) {
            if (!s_pSubState) {
                s_pSubState = utl::FindCtl(sub, SUBSTATE_CLASSID, false);
                s_apSubState.Assign(s_pSubState, (void **)&s_pSubState, 0, 0);
            }
            sObject *unit = sub;
            while (!unit->IsKindOf(9)) {
                unit = unit->parent;
                if (!unit) {
                    unit = sub;
                    break;
                }
            }
            if (!s_pDamageState) {
                s_pDamageState = (IDamageState *)utl::FindCtl(unit, SHIPDAMAGESTATE_CLASSID, false);
                if (!s_pDamageState) {
                    s_pDamageState = (IDamageState *)sRuntimeClass::Create("ShipDamageState", (sRuntimeInstance **)&unit->controllers, (unsigned int)m_pOwner, 0);
                    if (s_pDamageState) {
                        s_pDamageState->Assign(sub, 0, 0);
                        s_pDamageState->Reset();
                    }
                }
                if (s_pDamageState)
                    s_apDamageState.Assign(s_pDamageState, (void **)&s_pDamageState, 0, 0);
                else
                    WriteLog("ERROR: No Damage State controller on the submarine\n");
            }
        }
    }
    m_pLightEffect = (CLightEffect *)utl::FindCtl((sObject *)target, LIGHTEFFECT_CLASSID, true);
    if (!m_pLightEffect)
        WriteLog("ERROR: No Light Effect controller in submarine interior\n");
    Remove();
    Link((sAutoList **)&((sObject *)target)->subObjects);
    m_bFlag = true;
}

// Copies a component name, '_' standing for ' '.
static __forceinline char *CompName(char *args)
{
    STAB_DO(StabCopy(s_szComp, args ? args : "", sizeof(s_szComp))) STAB_ORIG(strcpy(s_szComp, args))   // COL-80: 64-byte static (and NULL args)
    for (char *p = s_szComp; *p; p++) {
        if (*p == '_')
            *p = ' ';
    }
    return s_szComp;
}

// "HitPointsLostGreaterThan hp"
class HitPointsLostGreaterThan : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x10003c00
bool HitPointsLostGreaterThan::Execute(void *owner, char *args)
{
    if (((SME::IStateMachine *)owner)->GetUserData() && s_pDamageState && s_pSubState)
        return s_pDamageState->HitPointsLost(s_pDamageState->m_nHitPoints - atoi(args));
    return false;
}

// "HullIntegrity percent": true while the hull's current / maximum is at most percent / 100
class HullIntegrity : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x10003c50
bool HullIntegrity::Execute(void *owner, char *args)
{
    if (!args) {
        Trace("ERROR: A value must be specified in HullIntegrity");
        return false;
    }
    // COL-79: no hull (no collision object).  A zero maximum is no fault (the masked x87 division gives +-inf or NaN, and
    // the compare is defined, as in the original).  (Tested before the value is computed, so the value stays
    // in its x87 register for the compare, as in the original; docs/stability/FLOAT_RESTORE.md.)
    bool known = STAB_SEL(s_pDamageState && s_pDamageState->m_pHull,
                          s_pDamageState != 0);
    float value = (float)atof(args) * 0.01f;
    if (known)
        return value >= s_pDamageState->m_pHull->m_fCurrent / s_pDamageState->m_pHull->m_fMax;
    return false;
}

// "HasFlood"
class HasFlood : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x10003cb0
bool HasFlood::Execute(void *owner, char *args)
{
    if (s_pDamageState)
        return s_pDamageState->HasFlood();
    return false;
}

// "HasFloodIn compartment"
class HasFloodIn : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x10003cd0
bool HasFloodIn::Execute(void *owner, char *args)
{
    if (!args)
        return false;
    CompName(args);
    if (s_pDamageState)
        return s_pDamageState->HasFloodIn(s_szComp);
    return false;
}

// "HasDamageOn compartment"
class HasDamageOn : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x10003d30
bool HasDamageOn::Execute(void *owner, char *args)
{
    if (!args)
        return false;
    CompName(args);
    if (s_pDamageState)
        return s_pDamageState->HasDamageOn(s_szComp);
    return false;
}

// "NoFlood"
class NoFlood : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x10003d90
bool NoFlood::Execute(void *owner, char *args)
{
    return s_pDamageState ? !s_pDamageState->HasFlood() : false;
}

// "NoFloodIn compartment": tests the damage, as NoDamageOn does (one ICF survivor, 0x10003db0)
class NoFloodIn : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x10003db0
bool NoFloodIn::Execute(void *owner, char *args)
{
    if (!args)
        return false;
    CompName(args);
    return s_pDamageState ? !s_pDamageState->HasDamageOn(s_szComp) : false;
}

// "NoDamageOn compartment"
class NoDamageOn : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
bool NoDamageOn::Execute(void *owner, char *args)
{
    if (!args)
        return false;
    CompName(args);
    return s_pDamageState ? !s_pDamageState->HasDamageOn(s_szComp) : false;
}

// "OnCollision"
class OnCollision : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x10003e20
bool OnCollision::Execute(void *owner, char *args)
{
    if (s_pDamageState)
        return s_pDamageState->OnCollision();
    return false;
}

// "OnHitGreaterThan value"
class OnHitGreaterThan : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x10003e40
bool OnHitGreaterThan::Execute(void *owner, char *args)
{
    if (args && s_pDamageState)
        return s_pDamageState->OnHitGreaterThan((float)atof(args));
    return false;
}

// A random integer in [0, n) (the same inline as InteriorEffectsManager.cpp's; link keeps that
// object's copy, 0x10001690, which PlayLightEffect calls).
inline int RandomInt(int n) { return (int)(n * (Random32() * (1.0 / 4294967296.0))); }

// "PlayLightEffect [set]" (no set: a random one)
class PlayLightEffect : public SME::CAction { public: virtual bool Execute(void *owner, char *args); };
// FUNCTION: EFFECTMANAGERS 0x10003e70
bool PlayLightEffect::Execute(void *owner, char *args)
{
    sRefTarget *obj = (sRefTarget *)((SME::IStateMachine *)owner)->GetUserData();
    if (!obj)
        return false;
    CInteriorSMProxy *proxy = (CInteriorSMProxy *)obj->subObjects->FindByID(0, INTERIORSMPROXY_CLASSID, 0);
    if (proxy && proxy->m_pLightEffect) {
        if (STAB_SEL(args && *args, *args)) {   // COL-79: no arguments (the other actions test args)
            int set = atoi(args);
            return proxy->m_pLightEffect->Play(set);
        }
        int set = RandomInt(proxy->m_pLightEffect->m_nSets) + 1;
        return proxy->m_pLightEffect->Play(set);
    }
    return false;
}

// Registers the actions for the lifetime of the DLL (EActionType 0: a condition the state
// machine tests, 1: a command it executes).
class CDamageActions : public SME::CActionRegister
{
public:
    CDamageActions();
};

// FUNCTION: EFFECTMANAGERS 0x10004010
CDamageActions::CDamageActions()
{
    SME::CAction::RegisterAction("HitPointsLostGreaterThan", new HitPointsLostGreaterThan, (SME::EActionType)0);
    SME::CAction::RegisterAction("HullIntegrity", new HullIntegrity, (SME::EActionType)0);
    SME::CAction::RegisterAction("HasFlood", new HasFlood, (SME::EActionType)0);
    SME::CAction::RegisterAction("HasFloodIn", new HasFloodIn, (SME::EActionType)0);
    SME::CAction::RegisterAction("HasDamageOn", new HasDamageOn, (SME::EActionType)0);
    SME::CAction::RegisterAction("NoFlood", new NoFlood, (SME::EActionType)0);
    SME::CAction::RegisterAction("NoFloodIn", new NoFloodIn, (SME::EActionType)0);
    SME::CAction::RegisterAction("NoDamageOn", new NoDamageOn, (SME::EActionType)0);
    SME::CAction::RegisterAction("OnCollision", new OnCollision, (SME::EActionType)0);
    SME::CAction::RegisterAction("OnHitGreaterThan", new OnHitGreaterThan, (SME::EActionType)0);
    SME::CAction::RegisterAction("PlayLightEffect", new PlayLightEffect, (SME::EActionType)1);
}
CDamageActions g_DamageActions;

// Compiler-generated and template members of this object (bound by sh3match):
// (0x10003a40, the `vector constructor iterator' ??_H, heads this object in the original but only
// LightEffect.cpp uses it: annotated there)
// FUNCTION: EFFECTMANAGERS 0x10003a70
// ??_G TRuntime<CInteriorSMProxy,...>::RuntimeClass
// FUNCTION: EFFECTMANAGERS 0x10003ef0
// TRuntime<CInteriorSMProxy,...>::IsKindOf
// FUNCTION: EFFECTMANAGERS 0x10003f20
// TRuntime<CInteriorSMProxy,...>::GetRuntimeClass
// FUNCTION: EFFECTMANAGERS 0x10003f30
// TRuntime<CInteriorSMProxy,...>::GetClassID
// FUNCTION: EFFECTMANAGERS 0x10003f40
// SME::CAction::DeleteMe
// FUNCTION: EFFECTMANAGERS 0x10003f50
// ??_G of the actions
// FUNCTION: EFFECTMANAGERS 0x10003f70
// TRuntime<CInteriorSMProxy,...>::Clone
// FUNCTION: EFFECTMANAGERS 0x10003fc0
// TRuntime<CInteriorSMProxy,...>::RuntimeClass::CreateInstance
