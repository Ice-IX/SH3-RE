// ScalableParticleEffect.h - the "ScalableParticleEffect" controller (ScalableParticleEffect.cpp, class
// 0x36BAFC7F): it scales the particle generator of its object by a bound source value (Bind, slot 14).
// DamageEffects binds a zone's effect to the zone's damage level, DamageMessages restarts it unbound;
// SH3Sim's funnels and ships bind their smoke / fire effects the same way.  Our file name.
#ifndef SH3COL_SCALABLEPARTICLEEFFECT_H
#define SH3COL_SCALABLEPARTICLEEFFECT_H
#include "../Kernel/Kernel.h"

#define SCALABLEPARTICLEEFFECT_CLASSID 0x36BAFC7F
#define MSG_SPE_UNBIND                 0x73CEA0F3

class ParticleGeneratorBase;        // Particles/ParticleGenerator.h

class ScalableParticleEffect : public sController
{
public:
    float        m_fRadius;         // +0x40  "EmissionArea" {Radius, SolidAngle}
    float        m_fSolidAngle;     // +0x44
    float        m_fGenRadius;      // +0x48  the generator's own values (first Action)
    float        m_fGenSolidAngle;  // +0x4C
    float        m_fLifeScale;      // +0x50  "GlobalScale" group (1)
    float        m_fGenLife;        // +0x54
    float        m_fDensityScale;   // +0x58
    float        m_fGenDensity;     // +0x5C
    float        m_fVelocityScale;  // +0x60
    float        m_fGenVelocity;    // +0x64
    float        m_fWeightScale;    // +0x68
    float        m_fGenWeight;      // +0x6C
    float        m_fSizeScale;      // +0x70
    float        m_fGenSize;        // +0x74
    float        m_fSpinScale;      // +0x78
    float        m_fGenSpin;        // +0x7C
    sObject     *m_pMoveTo;         // +0x80  "MoveTo"
    float        m_fScale;          // +0x84  "Scale" (1)
    float        m_fOffset;         // +0x88  Bind
    float        m_fFactor;         // +0x8C  Bind (1)
    bool         m_bAbs;            // +0x90  Bind
    float       *m_pSource;         // +0x94  Bind: Scale = max(0, |*src| * factor - offset)
    sAutoPointer m_Bound;           // +0x98  the bound object (MSG_SPE_UNBIND when it goes)
    float        m_fInit;           // +0xC4  0 until the generator was found
    ParticleGeneratorBase *m_pGen;  // +0xC8  the particle generator controller

    ScalableParticleEffect(sRuntimeInstance **list, sObject *owner);
    ScalableParticleEffect(ScalableParticleEffect &other);
    virtual __forceinline ~ScalableParticleEffect() { Bind(0, 0, 0, true, 1.0f, false); }   // FITTED: __forceinline
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void Bind(sRefTarget *bound, float *source, float offset, bool children, float factor, bool absolute);
};

#endif // SH3COL_SCALABLEPARTICLEEFFECT_H
