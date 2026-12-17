// GeneratorControl.cpp - the fast particle generator controls (EnvSim.act, __FILE__
// .\GeneratorControl.cpp, 0x10003f30-0x10004ad8).
#include "../Stability/Stability.h"
#include "GeneratorControl.h"
#include "../Kernel/ArgLog.h"
STAB_SWITCH(FixSpraySpeedRamp, 1)
// Two controllers for the fast particle generators (spray, smoke, wake foam) on the same object:
//   FastGenHeightControl stops the generators while the object's height is outside [Min, Max]
//     (e.g. bow spray only near the water line);
//   FastGenSpeedControl scales the generators with the object's forward speed: below the minimum
//     speed they use MinParameters (fading out to 0 opacity toward speed 0.05), at the maximum
//     their own authored values, linearly in between (the speed is smoothed by 1% per tick).
// FUNCTION: ENVSIM 0x10003f30
FastGenHeightControlClass::FastGenHeightControlClass()
{
    ExportClass("FastGenHeightControl", "Starts/Stops the ParticleGenerators depending on the height.", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("Min", "float", "Under this limit, the particles generator is stopped.", (void *)offsetof(FastGenHeightControl, m_fMin), 4,
        new(__FILE__, __LINE__) CCopyProp("Max", "float", "Over this limit, the particles generator is stopped.", (void *)offsetof(FastGenHeightControl, m_fMax), 4, 0)));
}
ENG_ASSERT_OFFSET(FastGenHeightControl, m_fMin, 0x44);
ENG_ASSERT_OFFSET(FastGenHeightControl, m_fMax, 0x48);
FastGenHeightControlClass g_FastGenHeightClass;

// FUNCTION: ENVSIM 0x10003fe0
unsigned int FastGenHeightControl::GetClassID() { return FASTGENHEIGHTCONTROL_CLASSID; }

// FUNCTION: ENVSIM 0x10003ff0
bool FastGenHeightControl::IsKindOf(unsigned int classID)
{
    return classID == FASTGENHEIGHTCONTROL_CLASSID || sController::IsKindOf(classID);
}

// FUNCTION: ENVSIM 0x10004020
sRuntimeClass *FastGenHeightControl::GetRuntimeClass() { return &g_FastGenHeightClass; }

// FUNCTION: ENVSIM 0x10004490
void FastGenHeightControl::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    if (!m_bInit) {
        for (sRuntimeInstance *ctl = (sRuntimeInstance *)obj->renderControllers; ctl; ctl = (sRuntimeInstance *)ctl->next)
            if (ctl->IsKindOf(FASTPARTICLEGENERATOR_CLASSID))
                ((FastParticleGenerator *)ctl)->m_bStopped = true;
        m_bInit = true;
        return;
    }
    float pos[3];
    VectorTransform(pos, obj->parent->world, obj->local.t);
    m_bStopped = pos[1] < m_fMin || pos[1] > m_fMax;
    for (sRuntimeInstance *ctl = (sRuntimeInstance *)obj->renderControllers; ctl; ctl = (sRuntimeInstance *)ctl->next)
        if (ctl->IsKindOf(FASTPARTICLEGENERATOR_CLASSID))
            ((FastParticleGenerator *)ctl)->m_bStopped = m_bStopped;
}
// FUNCTION: ENVSIM 0x10004030
FastGenSpeedControlClass::FastGenSpeedControlClass()
{
    ExportClass("FastGenSpeedControl", "Interpolates the WindSpeed, Velocity, Weight, Size and Opacity of the ParticleGenerators between the min and max speed limits", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("Min", "float", "Min speed to start interpolate.", (void *)offsetof(FastGenSpeedControl, m_fMin), 4,
        new(__FILE__, __LINE__) CCopyProp("Max", "float", "Max speed to stop interpolate.", (void *)offsetof(FastGenSpeedControl, m_fMax), 4,
        new(__FILE__, __LINE__) CGroupProp("MinParameters", "Global scale coefficients for all subparticles", 0,
            new(__FILE__, __LINE__) CCopyProp("VelocityScale", "float", "Velocity scale", (void *)offsetof(FastGenSpeedControl, m_Params.velocity), 4,
            new(__FILE__, __LINE__) CCopyProp("WeightScale", "float?=0.5", "Weight scale", (void *)offsetof(FastGenSpeedControl, m_Params.weight), 4,
            new(__FILE__, __LINE__) CCopyProp("SizeScale", "float?=0.5", "Size scale", (void *)offsetof(FastGenSpeedControl, m_Params.size), 4,
            new(__FILE__, __LINE__) CCopyProp("OpacityScale", "float?=0.5", "Opacity scale", (void *)offsetof(FastGenSpeedControl, m_Params.opacity), 4,
            new(__FILE__, __LINE__) CCopyProp("LifeScale", "float?=0.5", "Life scale", (void *)offsetof(FastGenSpeedControl, m_Params.life), 4,
            new(__FILE__, __LINE__) CCopyProp("DensityScale", "float?=0.5", "Density scale", (void *)offsetof(FastGenSpeedControl, m_Params.density), 4,
            new(__FILE__, __LINE__) CCopyProp("LocalWind", "struct{float x=0;float y=0;float z=0;}", "Wind speed in generator's space", (void *)offsetof(FastGenSpeedControl, m_Params.wind), 0xC,
            new(__FILE__, __LINE__) CCopyProp("LocalWind2", "struct{float x=0;float y=0;float z=0;}", "Wind speed in generator's space for the second generator (hack)", (void *)offsetof(FastGenSpeedControl, m_vWind2), 0xC, 0)))))))),
        0))));
}
ENG_ASSERT_OFFSET(FastGenSpeedControl, m_Params.velocity, 0x54);
ENG_ASSERT_OFFSET(FastGenSpeedControl, m_Params.weight, 0x58);
ENG_ASSERT_OFFSET(FastGenSpeedControl, m_Params.size, 0x5c);
ENG_ASSERT_OFFSET(FastGenSpeedControl, m_Params.opacity, 0x60);
ENG_ASSERT_OFFSET(FastGenSpeedControl, m_Params.life, 0x64);
ENG_ASSERT_OFFSET(FastGenSpeedControl, m_Params.density, 0x68);
ENG_ASSERT_OFFSET(FastGenSpeedControl, m_Params.wind, 0x6c);
ENG_ASSERT_OFFSET(FastGenSpeedControl, m_vWind2, 0x78);
ENG_ASSERT_OFFSET(FastGenSpeedControl, m_fMin, 0x44);
ENG_ASSERT_OFFSET(FastGenSpeedControl, m_fMax, 0x48);
FastGenSpeedControlClass g_FastGenSpeedControlClass;

// FUNCTION: ENVSIM 0x10004360
unsigned int FastGenSpeedControl::GetClassID() { return FASTGENSPEEDCONTROL_CLASSID; }

// FUNCTION: ENVSIM 0x10004370
sRuntimeClass *FastGenSpeedControl::GetRuntimeClass() { return &g_FastGenSpeedControlClass; }

// FUNCTION: ENVSIM 0x10004380
void VectorLerp(float (&out)[3], float (&a)[3], float (&b)[3], float t)
{ SH3_ARGLOG(SH3ArgRec("EnvSim!VectorLerp").P(1, a, 12).P(2, b, 12).F(3, t));
    out[0] = (b[0] - a[0]) * t + a[0];
    out[1] = (b[1] - a[1]) * t + a[1];
    out[2] = (b[2] - a[2]) * t + a[2];
}

// FUNCTION: ENVSIM 0x10004550
FastGenSpeedControl::FastGenSpeedControl(sRuntimeInstance **list, sObject *owner) : sController(list)
{
    m_fMin = 0;
    m_bInit = false;
    m_nSaved = 0;
    m_pSaved = 0;
    m_fMax = 0.5f;
    m_Params.velocity = 0.5f;
    m_Params.weight = 0.5f;
    m_Params.size = 0.5f;
    m_Params.opacity = 0.5f;
    m_Params.life = 0.5f;
    m_Params.density = 0.5f;
    m_Params.wind[0] = 0;
    m_Params.wind[1] = 0;
    m_Params.wind[2] = 0;
    m_vWind2[0] = 0;
    m_vWind2[1] = 0;
    m_vWind2[2] = 0;
    m_fSmoothedSpeed = 0;
    m_fSpeedFactor = 0;
}

// FUNCTION: ENVSIM 0x100045c0
bool FastGenSpeedControl::IsKindOf(unsigned int classID)
{
    return classID == FASTGENSPEEDCONTROL_CLASSID || sController::IsKindOf(classID);
}

// FUNCTION: ENVSIM 0x100045f0
FastGenSpeedControl::FastGenSpeedControl(FastGenSpeedControl &other) : sController(other)
{
    m_fMin = other.m_fMin;
    m_fMax = other.m_fMax;
    m_bInit = false;
    m_nSaved = 0;
    m_pSaved = 0;
    m_Params = other.m_Params;
    m_vWind2[0] = other.m_vWind2[0];
    m_vWind2[1] = other.m_vWind2[1];
    m_vWind2[2] = other.m_vWind2[2];
    m_fSmoothedSpeed = other.m_fSmoothedSpeed;
    m_fSpeedFactor = other.m_fSpeedFactor;
}

// FUNCTION: ENVSIM 0x10004670
void FastGenSpeedControl::Action(float dt)
{
    sObject *obj = (sObject *)target;
    int i = 0;
    if (!obj)
        return;
    if (!m_bInit) {
        m_fMax -= m_fMin;
        if (m_fMax <= 0)
            return;
        m_nSaved = 0;
        for (sRuntimeInstance *ctl = (sRuntimeInstance *)obj->renderControllers; ctl; ctl = (sRuntimeInstance *)ctl->next)
            if (ctl->IsKindOf(FASTPARTICLEGENERATOR_CLASSID))
                m_nSaved++;
        if (!m_nSaved)
            m_nSaved = 1;
        // save the generators' own parameters and give them MinParameters
        m_pSaved = (FastGenParams *)EngAlloc(m_nSaved * sizeof(FastGenParams), __FILE__, __LINE__);
        // P4b fix: the walk stops once m_nSaved generators are saved (the index i, as the original; ours had a j never incremented)
        for (sRuntimeInstance *gen = (sRuntimeInstance *)obj->renderControllers; gen && i < m_nSaved; gen = (sRuntimeInstance *)gen->next) {
            if (gen->IsKindOf(FASTPARTICLEGENERATOR_CLASSID)) {
                FastParticleGenerator *g = (FastParticleGenerator *)gen;
                m_pSaved[i].velocity = g->m_VelocityScale;
                m_pSaved[i].weight = g->m_WeightScale;
                m_pSaved[i].size = g->m_SizeScale;
                m_pSaved[i].opacity = g->m_OpacityScale;
                m_pSaved[i].life = g->m_LifeScale;
                m_pSaved[i].density = g->m_DensityScale;
                m_pSaved[i].wind[0] = g->m_LocalWind[0];
                m_pSaved[i].wind[1] = g->m_LocalWind[1];
                m_pSaved[i].wind[2] = g->m_LocalWind[2];
                g->m_VelocityScale = m_Params.velocity;
                g->m_WeightScale = m_Params.weight;
                g->m_SizeScale = m_Params.size;
                g->m_OpacityScale = m_Params.opacity;
                if (i != 1) {
                    g->m_LocalWind[0] = m_Params.wind[0];
                    g->m_LocalWind[1] = m_Params.wind[1];
                    g->m_LocalWind[2] = m_Params.wind[2];
                } else {
                    g->m_LocalWind[0] = m_vWind2[0];
                    g->m_LocalWind[1] = m_vWind2[1];
                    g->m_LocalWind[2] = m_vWind2[2];
                }
                i++;
            }
        }
        m_bInit = true;
        return;
    }
    if (dt == 0)
        return;
    bool done = false;
    for (sRuntimeInstance *gen = (sRuntimeInstance *)obj->renderControllers; gen && i < m_nSaved; gen = (sRuntimeInstance *)gen->next) {
        FastParticleGenerator *g = (FastParticleGenerator *)gen;
        STAB_DO(if (gen->IsKindOf(FASTPARTICLEGENERATOR_CLASSID) && g->m_bStopped) { i++; continue; }) if (!gen->IsKindOf(FASTPARTICLEGENERATOR_CLASSID) || g->m_bStopped)   // GC-05: a stopped generator keeps its m_pSaved slot (i counts every fast generator)
            continue;
        if (!done) {
            // the forward speed, smoothed
            float v[3];
            VectorInverseRotate(v, obj->world.m, g->m_Velocity);
            float speed = v[2] > 0 ? v[2] : 0;
            m_fSmoothedSpeed += (speed - m_fSmoothedSpeed) * 0.01f;
            done = true;
        }
        float t;
        if (!(m_fSmoothedSpeed <= m_fMin)) {      // P4b: a NaN speed takes this branch, as in the original
            // GC-04 (B, FixSpraySpeedRamp): m_fMax already holds Max - Min (the init above), so the ramp is
            // (speed - Min) / m_fMax, full at the authored Max; the original subtracts Min a second time (full
            // at Max - Min, ramp width Max - 2 Min)
            t = (m_fSmoothedSpeed - m_fMin) / STAB_FIX_SEL(FixSpraySpeedRamp, m_fMax, m_fMax - m_fMin);
            if (t > 1.0f)
                t = 1.0f;
            else if (t < 0)
                t = 0;
        } else
            t = 0;
        m_fSpeedFactor = t;
        g->m_VelocityScale = (m_pSaved[i].velocity - m_Params.velocity) * t + m_Params.velocity;
        g->m_WeightScale = (m_pSaved[i].weight - m_Params.weight) * t + m_Params.weight;
        g->m_SizeScale = (m_pSaved[i].size - m_Params.size) * t + m_Params.size;
        if (!(m_fSmoothedSpeed <= m_fMin))        // P4b: (the same)
            g->m_OpacityScale =(m_pSaved[i].opacity - m_Params.opacity) * t + m_Params.opacity;
        else {
            float k = (m_fSmoothedSpeed - 0.05f) / (m_fMin - 0.05f);
            if (k < 0)
                k = 0;
            g->m_OpacityScale = k * m_Params.opacity;
        }
        g->m_LifeScale = (m_pSaved[i].life - m_Params.life) * t + m_Params.life;
        g->m_DensityScale = (m_pSaved[i].density - m_Params.density) * t + m_Params.density;
        if (i != 1)
            VectorLerp(g->m_LocalWind, m_Params.wind, m_pSaved[i].wind, t);
        else
            VectorLerp(g->m_LocalWind, m_vWind2, m_pSaved[i].wind, t);
        i++;
    }
}

// In-class members:
// FUNCTION: ENVSIM 0x100043c0
// FastGenHeightControl::Clone
// FUNCTION: ENVSIM 0x10004410
// FastGenHeightControlClass::CreateInstance
// FUNCTION: ENVSIM 0x10004460
// ??_GFastGenHeightControl
// FUNCTION: ENVSIM 0x10004a30
// FastGenSpeedControl::Clone
// FUNCTION: ENVSIM 0x10004a60
// FastGenSpeedControlClass::CreateInstance
// FUNCTION: ENVSIM 0x10004aa0
// ??_GFastGenSpeedControl
