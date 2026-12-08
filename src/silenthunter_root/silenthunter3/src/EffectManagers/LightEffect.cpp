// LightEffect.cpp - LightEffect, the light intensity effect controller (EffectManagers.act, fifth
// object, 0x10004210-0x1000491f; name not attested).  A separate object, as the original's layout
// shows: its in-place functions (SLightStep, Action, Play) are followed by its own TRuntime members
// (IsKindOf, GetRuntimeClass) and end phase, after InteriorSMProxy.obj's end phase (CDamageActions'
// constructor), and the .CRT$XCU table ends with its rtClass initializer (no trailing zero slots;
// docs/effectmanagers.md, "Third pass").
#include "StdAfx.h"
#include <string.h>
#include "EffectManagers.h"
#include "../Kernel/EngOperators.h"

// ---------------------------------------------------------------------------
// LightEffect: plays a set of (intensity multiplier, time) steps on its light
// ---------------------------------------------------------------------------
// While set SetToPlay (1-based) runs, each step's Value is written as the light's intensity
// (+0xD8, the property text calls it a multiplier) for Time seconds; at the end of the set the
// intensity saved at its start is restored and SetToPlay goes back to 0.  Only on lights (class 0xB).
// FUNCTION: EFFECTMANAGERS 0x10004220
void CLightEffect::Action(float dt)
{
    sLight *light = (sLight *)target;
    if (!light)
        return;
    if (!light->IsKindOf(0xB)) {
        WriteLog("ERROR: A Light Effect controller is assigned on %s which is not light\n", light->name);
        Remove();
        DeleteMe();
        return;
    }
    if (m_nSetToPlay > m_nSets)
        m_nSetToPlay = m_nSets;
    if (m_nSetToPlay > 0) {
        SLightSet &set = m_pSets[m_nSetToPlay - 1];
        if (m_nStep < 0) {
            m_nStep = 0;
            m_fTime = 0;
            m_fSaved = *(float *)&light->_unk_0xd8;
        }
        m_fTime += dt;
        while (m_nStep < set.m_nSteps && m_fTime > set.m_pSteps[m_nStep].m_fTime) {
            m_fTime -= set.m_pSteps[m_nStep].m_fTime;
            m_nStep++;
        }
        if (m_nStep == set.m_nSteps) {
            m_nStep = -1;
            m_nSetToPlay = 0;
            *(float *)&light->_unk_0xd8 = m_fSaved;
            light->_unk_0xe0 = true;
            return;
        }
        *(float *)&light->_unk_0xd8 = set.m_pSteps[m_nStep].m_fValue;
        light->_unk_0xe0 = true;
    }
}

// starts set `set` (1-based); ignored (but true) while another set is playing
// FUNCTION: EFFECTMANAGERS 0x10004320
bool CLightEffect::Play(int set)
{
    if (set > m_nSets) {
        Trace("ERROR: Trying to play an invalid light effect: %d from %d\n", set, m_nSets);
        return false;
    }
    if (m_nSetToPlay > 0)
        return true;
    m_nSetToPlay = set;
    m_nStep = -1;
    m_fTime = 0;
    return true;
}

// FUNCTION: EFFECTMANAGERS 0x100043a0
SLightSet &SLightSet::operator=(const SLightSet &other)
{
    if (m_pSteps) {
        delete[] m_pSteps;
        m_pSteps = 0;
    }
    if (other.m_pSteps) {
        m_nSteps = other.m_nSteps;
        m_pSteps = new SLightStep[m_nSteps];
        memcpy(m_pSteps, other.m_pSteps, m_nSteps * sizeof(SLightStep));
    }
    return *this;
}

// The CAllocListProp allocators.
// FUNCTION: EFFECTMANAGERS 0x10004420
static void AllocSteps(void *list, unsigned int count, bool alloc)
{
    SLightStep **steps = (SLightStep **)list;
    if (!steps)
        return;
    if (alloc)
        *steps = new SLightStep[count];
    else
        delete[] *steps;
}

// FUNCTION: EFFECTMANAGERS 0x10004480
CLightEffect::CLightEffect(CLightEffect &other) : Base(other)
{
    if (!other.m_pSets) {
        m_pSets = 0;
        m_nSets = 0;
    } else {
        m_nSets = other.m_nSets;
        m_pSets = new SLightSet[m_nSets];
        for (int i = 0; i < m_nSets; i++)
            m_pSets[i] = other.m_pSets[i];
    }
    m_nSetToPlay = other.m_nSetToPlay;
    m_fTime = 0;
    m_nStep = -1;
    m_fSaved = 1.0f;
}

// FUNCTION: EFFECTMANAGERS 0x10004550
CLightEffect::~CLightEffect()
{
    if (m_pSets)
        delete[] m_pSets;
}

// FUNCTION: EFFECTMANAGERS 0x10004600
static void AllocSets(void *list, unsigned int count, bool alloc)
{
    SLightSet **sets = (SLightSet **)list;
    if (!sets)
        return;
    if (alloc)
        *sets = new SLightSet[count];
    else
        delete[] *sets;
}

// FUNCTION: EFFECTMANAGERS 0x10004690
template <> inline TRuntime<CLightEffect, LIGHTEFFECT_CLASSID, sController, CRuntimeProps>::RuntimeClass::RuntimeClass()
{
    ExportClass("LightEffect", "Light Effect controller", (RuntimeCategory)1000,
        new CAllocListProp("Categories", "List of effect categories", (void *)offsetof(CLightEffect, m_pSets), (void *)offsetof(CLightEffect, m_nSets), 8, AllocSets,
            new CAllocListProp("Effects", "Effects to play", (void *)0, (void *)4, 8, AllocSteps,
                new CGroupProp(0, 0, 0,
                    new CCopyProp("Value", "float", "The multiplier to apply on light", (void *)0, 4,
                    new CCopyProp("Time", "float", "The time this multiplier is active", (void *)4, 4, 0)), 0), 0),
        new CCopyProp("SetToPlay", "int", "The index of set to be played", (void *)offsetof(CLightEffect, m_nSetToPlay), 4, 0)));
}
ENG_ASSERT_OFFSET(CLightEffect, m_pSets, 0x48);
ENG_ASSERT_OFFSET(CLightEffect, m_nSets, 0x4c);
ENG_ASSERT_OFFSET(CLightEffect, m_nSetToPlay, 0x50);
template class TRuntime<CLightEffect, LIGHTEFFECT_CLASSID, sController, CRuntimeProps>;
template <> TRuntime<CLightEffect, LIGHTEFFECT_CLASSID, sController, CRuntimeProps>::RuntimeClass TRuntime<CLightEffect, LIGHTEFFECT_CLASSID, sController, CRuntimeProps>::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> TRuntime<CLightEffect, LIGHTEFFECT_CLASSID, sController, CRuntimeProps>::RuntimeClass TRuntime<CLightEffect, LIGHTEFFECT_CLASSID, sController, CRuntimeProps>::rtClass{};
#endif

// Compiler-generated and template members of this object (bound by sh3match):
// FUNCTION: EFFECTMANAGERS 0x10003a40
// ??_H `vector constructor iterator' (the original keeps InteriorSMProxy.obj's copy, at its head: open)
// FUNCTION: EFFECTMANAGERS 0x10004210
// SLightStep::SLightStep (folded with SLightSet::SLightSet)
// FUNCTION: EFFECTMANAGERS 0x10004360
// TRuntime<CLightEffect,...>::IsKindOf
// FUNCTION: EFFECTMANAGERS 0x10004390
// TRuntime<CLightEffect,...>::GetRuntimeClass
// FUNCTION: EFFECTMANAGERS 0x100045b0
// TRuntime<CLightEffect,...>::Clone
// FUNCTION: EFFECTMANAGERS 0x100045e0
// ??_G TRuntime<CInteriorSMProxy,...> / CInteriorSMProxy
// FUNCTION: EFFECTMANAGERS 0x10004850
// TRuntime<CLightEffect,...>::GetClassID
// FUNCTION: EFFECTMANAGERS 0x10004860
// ??_GCAllocListProp
// FUNCTION: EFFECTMANAGERS 0x10004880
// ??_G TRuntime<CLightEffect,...>::RuntimeClass (ICF survivor for every CRuntimeProps class)
// FUNCTION: EFFECTMANAGERS 0x100048a0
// TRuntime<CLightEffect,...>::RuntimeClass::CreateInstance
// FUNCTION: EFFECTMANAGERS 0x10004900
// ??_GCLightEffect

// FITTED (not recovered source): a dead rand() caller.  It supplies the one phantom import of the
// original (Rich Import0 200 against the 199 imports the image keeps; the utils.md phantom model):
// an MSVCR71.dll phantom keeps every import run's FirstThunk and puts property.dll's IAT order
// closer to the original's.  It was Placeholder1.cpp's (a code-less object) until LightEffect.cpp
// took that object's place in the Rich count; in this TU it gives the lowest residue (Timers,
// TextureChanger, InteriorSMProxy and EffectLauncher are worse).  The original's phantom function
// is unknown (docs/effectmanagers.md, "Fitted, not recovered").
#include <stdlib.h>
int EmUnusedRandom() { return rand(); }
