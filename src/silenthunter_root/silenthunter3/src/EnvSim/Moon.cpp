// Moon.cpp - EnvSim.act, 0x10004ca0-0x10004ec6 (no __FILE__ of its own; the header is attested).
// The runtime class is a plain sRuntimeClass (dynamic initializer 0x10014570, atexit
// 0x10014850); its GetClassID and ??_G are folded (ICF) with Moon::GetClassID and GlobalWind's.
#include "Moon.h"
#include "../Stability/Stability.h"

MoonClass g_MoonClass;

// GC-12: a copy of the colour; the first Action sets up the (shared) material again, as for a new instance.
Moon::Moon(Moon &o) : sRenderController(o)
{
    if (!StabOn())
        return;     // the original: nothing copied
    m_bInit = false;
    m_dwColor = o.m_dwColor;
}

// FUNCTION: ENVSIM 0x10004ca0
unsigned int Moon::GetClassID() { return MOON_CLASSID; }

// FUNCTION: ENVSIM 0x10004cb0
bool Moon::IsKindOf(unsigned int classID) { return classID == MOON_CLASSID || sRenderController::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x10004ce0
sRuntimeClass *Moon::GetRuntimeClass() { return &g_MoonClass; }

// FUNCTION: ENVSIM 0x10004cf0
// The moon fades in as the sun sets: its alpha is 0 with the sun above 10 degrees and grows by
// 5% per degree to full at -10 degrees (altitude in radians).
void Moon::SetSunAltitude(float altitude)
{
    float deg = altitude * 57.295784f;
    if (deg < 10.0f) {
        float f = (10.0f - deg) * 0.05f;
        if (f > 1.0)
            f = 1.0f;
        m_dwColor = (unsigned char)(f * 255.0f) | 0xFFFFFF00;
    } else
        m_dwColor = 0xFFFFFF00;
}

// FUNCTION: ENVSIM 0x10004d60
void Moon::Action(float dt)
{
    if (!m_bInit) {
        sGeometry *geom = ((sObject *)target)->geometry;
        geom->_unk_0xa5 |= 4;
        sMaterial *mat = geom->materials[0];
        mat->_unk_0xa4 = false;
        mat->SetTexEnvFunction(0, (RGBAFunc)5, (RGBASource)0, (RGBASource)1, (RGBASource)1, (RGBAOp)2,
                               (RGBAOp)2, (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0,
                               (RGBASource)1, (RGBASource)1, (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
        *(unsigned int *)((char *)mat + 0x80) = m_dwColor | 0xFF;
        m_bInit = true;
    }
}

// FUNCTION: ENVSIM 0x10004dd0
bool Moon::BeforeRender(sCamera *cam, Transform3D *tr, bool render)
{
    sCamera::SetBlendFunction((BlendFunc)7, (BlendFunc)8);
    *(unsigned int *)((char *)((sObject *)target)->geometry->materials[0] + 0x80) = m_dwColor | 0xFFFFFF00;
    return true;
}

// FUNCTION: ENVSIM 0x10004e00
void Moon::AfterRender(sCamera *cam, Transform3D *tr, bool render)
{
    sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: ENVSIM 0x10004e10
// Moon::Clone
// FUNCTION: ENVSIM 0x10004e50
// MoonClass::CreateInstance
// FUNCTION: ENVSIM 0x10004ea0
// ??_GMoon
