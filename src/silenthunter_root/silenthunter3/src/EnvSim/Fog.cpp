// Fog.cpp - EnvSim.act, 0x10003af0-0x10003cca: a 4-entry weather parameter table and its
// interpolators (called by SEnvMgr).  File, class and member names are ours (see Fog.h).
#include "Fog.h"
#ifdef ENVSIM_CP
#include "CPEnvSim.h"
#endif
#include "../Kernel/ArgLog.h"
static inline float Lerp(float a, float b, float t) { return a + (b - a) * t; }

// FUNCTION: ENVSIM 0x10003af0
FogTable::FogTable()
{
    for (int i = 0; i < FOG_WEATHER_TYPES; i++) {
        m_params[i].m_fNear = 0.5f;
        m_params[i].m_fFar = 2.0f;
        m_params[i].m_fDensityMin = -0.004f;
        m_params[i].m_fDensityMax = 0.018f;
        m_params[i].m_fA = 0.9f;
        m_params[i].m_fB = 0.95f;
        m_params[i].m_fC = 2.0f;
        m_params[i].m_fD = 2.1f;
        m_params[i].m_fE = 0.3f;
        m_params[i].m_fF = 1.0f;
        m_params[i].m_fG = 0;
    }
    m_nCurrent = 0;
    m_nTarget = 0;
    m_fBlend = 0;
    m_fSpeed = 1.0f;
    m_fScale = 1.0f;
}

// FUNCTION: ENVSIM 0x10003b70
void FogTable::SetTarget(int type)
{
    m_nTarget = type;
    m_fBlend = 0;
}

// A fog change blends from the current to the target fog type over 1 / m_fSpeed seconds
// ("FogChangeSpeed"); every Get* value is interpolated by that blend (m_fScale follows the sea's
// wave scale, SEnvMgr::UpdateWaves).
// FUNCTION: ENVSIM 0x10003b90
void FogTable::Update(float dt)
{
    if (m_nCurrent != m_nTarget) {
        m_fBlend += dt * m_fSpeed;
        if (m_fBlend >= 1.0f) {
            m_nCurrent = m_nTarget;
            m_fBlend = 0;
        }
    }
}

// FUNCTION: ENVSIM 0x10003bc0
void FogTable::GetRange(float *a, float *b)
{
    *a = Lerp(m_params[m_nCurrent].m_fNear, m_params[m_nTarget].m_fNear, m_fBlend) * m_fScale;
#ifdef ENVSIM_CP
    if (g_cpEnvSim.nightVision) {   // community patch hsie.night_vision (CPEnvSim.cpp; GWX: cave at +0x46)
        *b = CPEnvSim_NightFar(this, Lerp(m_params[m_nCurrent].m_fFar, m_params[m_nTarget].m_fFar, m_fBlend) * m_fScale);
        return;
    }
#endif
    *b = Lerp(m_params[m_nCurrent].m_fFar, m_params[m_nTarget].m_fFar, m_fBlend) * m_fScale;
}

// FUNCTION: ENVSIM 0x10003c10
void FogTable::GetAB(float *a, float *b)
{ SH3_ARGLOG(SH3ArgRec("EnvSim!FogTable::GetAB").T(this, 0, sizeof(FogTable)));
    *a = Lerp(m_params[m_nCurrent].m_fA, m_params[m_nTarget].m_fA, m_fBlend);
    *b = Lerp(m_params[m_nCurrent].m_fB, m_params[m_nTarget].m_fB, m_fBlend);
}

// FUNCTION: ENVSIM 0x10003c60
void FogTable::GetEF(float *a, float *b)
{ SH3_ARGLOG(SH3ArgRec("EnvSim!FogTable::GetEF").T(this, 0, sizeof(FogTable)));
    *a = Lerp(m_params[m_nCurrent].m_fE, m_params[m_nTarget].m_fE, m_fBlend) * m_fScale;
    *b = Lerp(m_params[m_nCurrent].m_fF, m_params[m_nTarget].m_fF, m_fBlend) * m_fScale;
}

// FUNCTION: ENVSIM 0x10003cb0
float FogTable::GetG()
{ SH3_ARGLOG(SH3ArgRec("EnvSim!FogTable::GetG").T(this, 0, sizeof(FogTable)));
    return Lerp(m_params[m_nCurrent].m_fG, m_params[m_nTarget].m_fG, m_fBlend);
}
