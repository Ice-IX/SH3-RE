// ScalableParticleEffect.cpp - the "ScalableParticleEffect" controller (SH3Collisions.act,
// 0x10009040-0x100098e5; the image has no __FILE__ strings, so the file name is a reconstruction).
// It scales the parameters of the particle generator on its object by Scale (0..1): the
// generator's own values at 0, the GlobalScale coefficients at 1.  A bound source float
// (Bind, also on the effects of the object's children) drives Scale.
#include <math.h>
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/Utils.h"

#include "ScalableParticleEffect.h"   // ScalableParticleEffect (its own header, cleanup C5)
#include "../Particles/ParticleGenerator.h"   // ParticleGeneratorBase, PARTICLEGENERATOR_CLASSID (the generator scaled here)
#define FASTPARTICLEGENERATOR_CLASSID  0x39EEEBA5

#define SPE_MAX(a, b) ((a) > (b) ? (a) : (b))

class ScalableParticleEffectClass : public CRuntimeProps
{
public:
    ScalableParticleEffectClass();
    virtual unsigned int GetClassID() { return SCALABLEPARTICLEEFFECT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new ScalableParticleEffect(list, (sObject *)id0);
    }
};

// FUNCTION: SH3COLLISIONS 0x10009040
ScalableParticleEffect::ScalableParticleEffect(sRuntimeInstance **list, sObject *owner) : sController(list)
{
    m_fRadius = 0;
    m_fSolidAngle = 0;
    m_fLifeScale = 1.0f;
    m_fDensityScale = 1.0f;
    m_fVelocityScale = 1.0f;
    m_fWeightScale = 1.0f;
    m_fSizeScale = 1.0f;
    m_fSpinScale = 1.0f;
    m_pMoveTo = 0;
    m_fScale = 1.0f;
    m_fOffset = 0;
    m_fFactor = 1.0f;
    m_bAbs = false;
    m_pSource = 0;
    m_pGen = 0;
    m_fInit = 0;
}

// FUNCTION: SH3COLLISIONS 0x100090c0
unsigned int ScalableParticleEffect::GetClassID() { return SCALABLEPARTICLEEFFECT_CLASSID; }

// FUNCTION: SH3COLLISIONS 0x100090d0
bool ScalableParticleEffect::IsKindOf(unsigned int classID)
{
    return classID == SCALABLEPARTICLEEFFECT_CLASSID || sController::IsKindOf(classID);
}

// FUNCTION: SH3COLLISIONS 0x10009100
ScalableParticleEffect::ScalableParticleEffect(ScalableParticleEffect &other) : sController(other)
{
    m_fRadius = other.m_fRadius;
    m_fSolidAngle = other.m_fSolidAngle;
    m_fLifeScale = other.m_fLifeScale;
    m_fDensityScale = other.m_fDensityScale;
    m_fVelocityScale = other.m_fVelocityScale;
    m_fWeightScale = other.m_fWeightScale;
    m_fSizeScale = other.m_fSizeScale;
    m_fSpinScale = other.m_fSpinScale;
    m_pMoveTo = other.m_pMoveTo;
    m_fScale = other.m_fScale;
    m_fOffset = other.m_fOffset;
    m_fFactor = other.m_fFactor;
    m_bAbs = other.m_bAbs;
    m_pSource = 0;
    m_pGen = 0;
    m_fInit = 0;
}

ScalableParticleEffectClass g_ScalableParticleEffectClass;

// FUNCTION: SH3COLLISIONS 0x100091b0
sRuntimeClass *ScalableParticleEffect::GetRuntimeClass() { return &g_ScalableParticleEffectClass; }

// Bind: from now on Scale follows a float owned by another component (e.g. a damage level), as
// max(0, (|*source| if absolute) * factor - offset).  `bound` is the object that owns the float:
// when it is deleted the auto pointer sends MSG_SPE_UNBIND.  With `children` the same binding is
// given to the ScalableParticleEffect controllers of the direct child objects.
// FUNCTION: SH3COLLISIONS 0x100091c0
void ScalableParticleEffect::Bind(sRefTarget *bound, float *source, float offset, bool children, float factor, bool absolute)
{
    m_Bound.Assign(bound, 0, this, MSG_SPE_UNBIND);
    m_pSource = source;
    m_fOffset = offset;
    m_fFactor = factor;
    m_bAbs = absolute;
    sObject *obj = (sObject *)target;
    if (obj && children) {
        for (sObject *child = obj->child; child; child = child->sibling) {
            ScalableParticleEffect *ctl = (ScalableParticleEffect *)((sRuntimeInstance *)child->controllers)->FindByID(0, SCALABLEPARTICLEEFFECT_CLASSID, 0);
            if (ctl)
                ctl->Bind(bound, source, offset, false, factor, absolute);
        }
    }
}

// The source went away: the generator's age is set to its end (m_fAge = 1) and it is stopped (RUN_STOP).
// FUNCTION: SH3COLLISIONS 0x10009260
int ScalableParticleEffect::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == MSG_SPE_UNBIND) {
        if (m_pGen) {
            m_pGen->m_fAge = 1.0f;
            m_pGen->m_RunMode = RUN_STOP;
        }
        m_pSource = 0;
    }
    return 0;
}

// FUNCTION: SH3COLLISIONS 0x100092a0
void VectorLerp(float (&out)[3], float (&a)[3], float (&b)[3], float t)
{
    out[0] = (b[0] - a[0]) * t + a[0];
    out[1] = (b[1] - a[1]) * t + a[1];
    out[2] = (b[2] - a[2]) * t + a[2];
}

// FUNCTION: SH3COLLISIONS 0x100092e0
sRuntimeInstance *ScalableParticleEffect::Clone() { return new ScalableParticleEffect(*this); }

// FUNCTION: SH3COLLISIONS 0x10009310
ScalableParticleEffectClass::ScalableParticleEffectClass()
{
    ExportClass("ScalableParticleEffect", "ScalableParticleEffect Action Controller.", (RuntimeCategory)1000,
        new CCopyProp("EmissionArea", "struct{float Radius;float SolidAngle/*In degrees*/;}",
            "Emission area(circular) radius and solid angle. Direction is along generator's Y axix (up)", (void *)offsetof(ScalableParticleEffect, m_fRadius), 8,
        new CGroupProp("GlobalScale", "Global scale coefficients for all subparticles", 0,
            new CCopyProp("LifeScale", "float", "Particle life scale", (void *)offsetof(ScalableParticleEffect, m_fLifeScale), 4,
            new CCopyProp("DensityScale", "float", "Global density (number) scale", (void *)offsetof(ScalableParticleEffect, m_fDensityScale), 4,
            new CCopyProp("VelocityScale", "float", "Global velocity scale", (void *)offsetof(ScalableParticleEffect, m_fVelocityScale), 4,
            new CCopyProp("WeightScale", "float", "Global weight scale", (void *)offsetof(ScalableParticleEffect, m_fWeightScale), 4,
            new CCopyProp("SizeScale", "float", "Global size scale", (void *)offsetof(ScalableParticleEffect, m_fSizeScale), 4,
            new CCopyProp("SpinScale", "float", "Global spin scale", (void *)offsetof(ScalableParticleEffect, m_fSpinScale), 4, 0)))))),
        new CInstanceProp("MoveTo", "object", "The new target to be moved to when scale=1. It Must be brother of generator object!",
            (void *)offsetof(ScalableParticleEffect, m_pMoveTo), (sRuntimeInstance **)&sObject::globallist, 0, 0,
        new CCopyProp("Scale", "float", "the [0..1] coef to be applied on the parameters", (void *)offsetof(ScalableParticleEffect, m_fScale), 4, 0)))));
}
ENG_ASSERT_OFFSET(ScalableParticleEffect, m_fLifeScale, 0x50);
ENG_ASSERT_OFFSET(ScalableParticleEffect, m_fDensityScale, 0x58);
ENG_ASSERT_OFFSET(ScalableParticleEffect, m_fVelocityScale, 0x60);
ENG_ASSERT_OFFSET(ScalableParticleEffect, m_fWeightScale, 0x68);
ENG_ASSERT_OFFSET(ScalableParticleEffect, m_fSizeScale, 0x70);
ENG_ASSERT_OFFSET(ScalableParticleEffect, m_fSpinScale, 0x78);
ENG_ASSERT_OFFSET(ScalableParticleEffect, m_fRadius, 0x40);
ENG_ASSERT_OFFSET(ScalableParticleEffect, m_pMoveTo, 0x80);
ENG_ASSERT_OFFSET(ScalableParticleEffect, m_fScale, 0x84);

// Each tick: the first time, finds the (fast) particle generator on the object and remembers its
// own parameters.  Then every generator parameter becomes lerp(generator value, coefficient,
// Scale): at Scale 0 the generator runs as authored, at Scale 1 with the "EmissionArea" and
// "GlobalScale" values.  With MoveTo set the emitter also slides toward that sibling object.
// FUNCTION: SH3COLLISIONS 0x10009630
void ScalableParticleEffect::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (m_fInit == 0.0f) {
        m_pGen = obj ? (ParticleGeneratorBase *)((sRuntimeInstance *)obj->renderControllers)->FindByID(0, PARTICLEGENERATOR_CLASSID, 0) : 0;
        if (!m_pGen)
            m_pGen = obj ? (ParticleGeneratorBase *)((sRuntimeInstance *)obj->renderControllers)->FindByID(0, FASTPARTICLEGENERATOR_CLASSID, 0) : 0;
        if (!m_pGen) {
            Trace("The ScalableParticleEffect controller on %s is useless:There is no particle generator assigned on this object!",
                  obj && obj->name ? obj->name : "NO_NAME");
            Remove();
            DeleteMe();
            return;
        }
        m_fGenRadius = m_pGen->m_EmissionArea[0];
        m_fGenSolidAngle = m_pGen->m_EmissionArea[1];
        m_fGenLife = m_pGen->m_LifeScale;
        m_fGenDensity = m_pGen->m_DensityScale;
        m_fGenVelocity = m_pGen->m_VelocityScale;
        m_fGenWeight = m_pGen->m_WeightScale;
        m_fGenSize = m_pGen->m_SizeScale;
        m_fGenSpin = m_pGen->m_SpinScale;
        m_fInit = 1.0f;
    }
    if (m_pSource)
        m_fScale = SPE_MAX(0.0f, (m_bAbs ? (float)fabs(*m_pSource) : *m_pSource) * m_fFactor - m_fOffset);
    float inv = 1.0f - m_fScale;
    if (m_pGen) {
        m_pGen->m_EmissionArea[0] = m_fRadius * m_fScale + inv * m_fGenRadius;
        m_pGen->m_EmissionArea[1] = m_fSolidAngle * m_fScale + inv * m_fGenSolidAngle;
        m_pGen->m_LifeScale = m_fLifeScale * m_fScale + inv * m_fGenLife;
        m_pGen->m_DensityScale = m_fDensityScale * m_fScale + inv * m_fGenDensity;
        m_pGen->m_VelocityScale = m_fVelocityScale * m_fScale + inv * m_fGenVelocity;
        m_pGen->m_WeightScale = m_fWeightScale * m_fScale + inv * m_fGenWeight;
        m_pGen->m_SizeScale = m_fSizeScale * m_fScale + inv * m_fGenSize;
        m_pGen->m_SpinScale = m_fSpinScale * m_fScale + inv * m_fGenSpin;
    }
    sObject *to = m_pMoveTo;
    if (to) {
        float scale = m_fScale;
        float *p = obj->local.t;
        p[0] = (to->local.t[0] - p[0]) * scale + p[0];
        p[1] = (to->local.t[1] - p[1]) * scale + p[1];
        p[2] = (to->local.t[2] - p[2]) * scale + p[2];
        obj->local.flag = true;
    }
}

// In-class members emitted with the vftables:
// FUNCTION: SH3COLLISIONS 0x100095e0
// ??_GCGroupProp
// FUNCTION: SH3COLLISIONS 0x10009600
// ScalableParticleEffectClass::CreateInstance
// FUNCTION: SH3COLLISIONS 0x100098a0
// ??_GScalableParticleEffect
