// GenControl.cpp - "DataType" and the particle generator controllers (SH3Controllers.act,
// __FILE__ .\GenControl.cpp; EngAlloc lines 24-25, 68-69, 139-140, 234-235 must stay).
#include "../Particles/ParticleGenerator.h"   // the generators; the three Actions follow the original (2026-11-04)
#include "GenControl.h"
#include "../Stability/Stability.h"
// FUNCTION: SH3CONTROLLERS 0x10009360
DataTypeClass::DataTypeClass()
{
    ExportClass("DataType", "Applies an identification user data on the object.", (RuntimeCategory)1002,
// "DataType" (user data): two strings that identify an effect object for the game's effect
// code: "type" (data type) and "applies_on" (the kind of object the effect applies to), up to
// 31 characters each.  This plugin only stores them; the game decides what they mean.
//
// The other three classes of this file control the particle generators (Particles.act's
// ParticleGenerator, class 0x2D4176A5) found in the render-controller list of their object:
//   GenHeightControl     stops the generators while the object is outside a height band
//   GenSpeedControl      scales the generators' parameters with their own speed
//   GenInvisibleControl  handles the object becoming invisible (e.g. a destroyed unit part)
// GenSpeedControl scales the generator's velocity / weight / size / opacity scales and its local
// wind by the generator's speed (m_Velocity); the others set m_bStopped, m_fAge and m_RunMode.
//
// (The comment lines in this file are line-number padding for the EngAlloc calls; the two
// #line directives below restore the original numbering after shorter functions.)
        new(__FILE__, __LINE__) CStrProp("type", "Data type.", (void *)0x18, 0x20,
        new(__FILE__, __LINE__) CStrProp("applies_on", "The kind of object that the effect applies on.", (void *)0x38, 0x20, 0)));
}
DataTypeClass g_DataTypeClass;

// FUNCTION: SH3CONTROLLERS 0x10009400
DataTypeUD::DataTypeUD(sRuntimeInstance **list, unsigned int id) : sRuntimeInstance(list)
{
    memset(m_Type, 0, sizeof(m_Type));
    memset(m_AppliesOn, 0, sizeof(m_AppliesOn));
}

// FUNCTION: SH3CONTROLLERS 0x100094a0
sRuntimeClass *DataTypeUD::GetRuntimeClass() { return &g_DataTypeClass; }

// FUNCTION: SH3CONTROLLERS 0x100094b0
GenHeightControlClass::GenHeightControlClass()
{
    ExportClass("GenHeightControl", "Starts/Stops the ParticleGenerators depending on the height.", (RuntimeCategory)1000,
// "GenHeightControl": the first Action stops all generators; from then on, each frame, the
// object's position is taken in the frame of its grandparent (e.g. the unit carrying the
// effect) and the generators run only while that height lies within [Min, Max]
// (defaults 0 and 1).  Typical use: exhaust or spray that must stop when the emitter is
// under water or too high.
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
//
//
//
//
//
//
//
//
        new(__FILE__, __LINE__) CCopyProp("Min", "float", "Under this limit, the particles generator is stopped.", (void *)0x44, 4,
        new(__FILE__, __LINE__) CCopyProp("Max", "float", "Over this limit, the particles generator is stopped.", (void *)0x48, 4, 0)));
}
GenHeightControlClass g_GenHeightControl;

// FUNCTION: SH3CONTROLLERS 0x10009590
sRuntimeClass *GenHeightControl::GetRuntimeClass() { return &g_GenHeightControl; }

// FUNCTION: SH3CONTROLLERS 0x100095a0
void GenHeightControl::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    sRuntimeInstance *c;
    if (!m_bStopped) {
        for (c = (sRuntimeInstance *)obj->_unk_0xa0; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(PARTICLEGENERATOR_CLASSID))
                ((ParticleGenerator *)c)->m_bStopped = true;
        m_bStopped = true;
        return;
    }
    float p[3];
    STAB_RET(!obj->parent || !obj->parent->parent) VectorInverseTransform(p, obj->parent->parent->world, obj->world.t);
    bool off = p[1] < m_fMin || p[1] > m_fMax ? true : false;
    for (c = (sRuntimeInstance *)obj->_unk_0xa0; c; c = (sRuntimeInstance *)c->next)
        if (c->IsKindOf(PARTICLEGENERATOR_CLASSID))
            ((ParticleGenerator *)c)->m_bStopped = off;
}
#line 80 // LAYOUT

// FUNCTION: SH3CONTROLLERS 0x10009670
GenSpeedControlClass::GenSpeedControlClass()
{
    ExportClass("GenSpeedControl", "Interpolates the WindSpeed, Velocity, Weight, Size and Opacity of the ParticleGenerators between the min and max speed limits", (RuntimeCategory)1000,
// "GenSpeedControl" (e.g. the bow wave and wake of a ship): on the first Action the parameters
// of up to six generators (seven floats each: the wind speed, velocity, weight, size and
// opacity values named in the description) are saved and set to 0, and Max is turned into the
// range Max - Min (defaults Min 0, Max 0.5).  Then each frame, for every running generator,
// with v its speed (length of its velocity vector):
//   x = clamp((v - Min) / (Max - Min), 0, 1),  factor = x * (2 - x)
// and the saved parameters times the factor are written back: nothing below Min, full
// effect from Max on, with an ease-out curve in between.  If Max <= Min the controller only
// keeps re-checking (nothing is saved).  Note: GenHeightControl and GenSpeedControl share the
// class id 0x30590CAA in the original.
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
//
//
//
//
//
//
//
//
        new(__FILE__, __LINE__) CCopyProp("Min", "float", "Min speed to start interpolate.", (void *)offsetof(GenSpeedControl, m_fMin), 4,
        new(__FILE__, __LINE__) CCopyProp("Max", "float", "Max speed to stop interpolate.", (void *)offsetof(GenSpeedControl, m_fMax), 4, 0)));
}
ENG_ASSERT_OFFSET(GenSpeedControl, m_fMin, 0x44);
ENG_ASSERT_OFFSET(GenSpeedControl, m_fMax, 0x48);
GenSpeedControlClass g_GenSpeedControlClass;

// FUNCTION: SH3CONTROLLERS 0x10009730
sRuntimeClass *GenSpeedControl::GetRuntimeClass() { return &g_GenSpeedControlClass; }

// FUNCTION: SH3CONTROLLERS 0x10009740
GenInvisibleControlClass::GenInvisibleControlClass()
{
    ExportClass("GenInvisibleControl", "GenInvisibleControl Action Controller.", (RuntimeCategory)1000,
// "GenInvisibleControl": acts only while its object is invisible.
//   stop_particles (default on): the generators are told to stop (their float at +0x80 is set
//                  to 1 and the int at +0x40 to 0; the exact meaning of both is not known)
//   make_global    (default on): the object is moved up to the outermost ancestor of kind 9
//                  and made visible again, so the smoke/fire it emits stays in the world
//                  after the part it was attached to has gone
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
//
//
//
//
//
        new(__FILE__, __LINE__) CCopyProp("stop_particles", "bool", "Stop particle generators when owner object is invisible.", (void *)0x40, 1,
        new(__FILE__, __LINE__) CCopyProp("make_global", "bool", "Make global the owner object when it is invisible.", (void *)0x41, 1, 0)));
}
GenInvisibleControlClass g_GenInvisibleControlClass;

// FUNCTION: SH3CONTROLLERS 0x10009830
sRuntimeClass *GenInvisibleControl::GetRuntimeClass() { return &g_GenInvisibleControlClass; }

// FUNCTION: SH3CONTROLLERS 0x10009840
void GenInvisibleControl::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj || obj->visible)
        return;
    if (m_bStopParticles) {
        for (sRuntimeInstance *c = (sRuntimeInstance *)obj->_unk_0xa0; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(PARTICLEGENERATOR_CLASSID)) {
                ((ParticleGenerator *)c)->m_fAge = 1.0f;
                ((ParticleGenerator *)c)->m_RunMode = 0;
            }
    }
    if (m_bMakeGlobal) {
        for (sObject *p = obj->parent; p; p = p->parent)
            if (p->IsKindOf(9) && p != obj->parent) {
                obj->ChangeParent(p, true);
                obj->visible = true;
            }
    }
}
#line 246 // LAYOUT

// FUNCTION: SH3CONTROLLERS 0x10009c00
void GenSpeedControl::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    sRuntimeInstance *c;
    unsigned int i;
    float *s;
    if (StabOn()) {     // COL-87: the same steps, Max untouched and the records bound by generator
        if (!m_bInit) {
            if (!m_bRangeSet) {
                m_fRange = m_fMax;
                m_bRangeSet = true;
            }
            float range = m_fRange - m_fMin;    // reduced again while range <= 0, as the original's m_fMax
            m_fRange = range;
            if (range <= 0.0f)
                return;
            i = 0;
            for (c = (sRuntimeInstance *)obj->_unk_0xa0; c && i < 6; c = (sRuntimeInstance *)c->next, i++) {
                m_pSavedGen[i] = 0;
                if (c->IsKindOf(PARTICLEGENERATOR_CLASSID)) {
                    ParticleGenerator *g = (ParticleGenerator *)c;
                    s = (float *)m_Saved + 7 * i;
                    s[0] = g->m_VelocityScale; s[1] = g->m_WeightScale; s[2] = g->m_SizeScale; s[3] = g->m_OpacityScale;
                    s[4] = g->m_LocalWind[0]; s[5] = g->m_LocalWind[1]; s[6] = g->m_LocalWind[2];
                    g->m_VelocityScale = 0; g->m_WeightScale = 0; g->m_SizeScale = 0; g->m_OpacityScale = 0; g->m_LocalWind[2] = 0; g->m_LocalWind[1] = 0; g->m_LocalWind[0] = 0;
                    m_pSavedGen[i] = c;
                }
            }
            m_bInit = true;
        } else if (dt != 0.0f) {
            for (c = (sRuntimeInstance *)obj->_unk_0xa0; c; c = (sRuntimeInstance *)c->next) {
                if (!c->IsKindOf(PARTICLEGENERATOR_CLASSID) || ((ParticleGenerator *)c)->m_bStopped)
                    continue;
                for (i = 0; i < 6 && m_pSavedGen[i] != c; i++)
                    ;
                if (i == 6)
                    continue;   // not one of the generators taken at the start (the original: whatever sat there)
                ParticleGenerator *g = (ParticleGenerator *)c;
                s = (float *)m_Saved + 7 * i;
                float v2 = g->m_Velocity[2] * g->m_Velocity[2] + g->m_Velocity[1] * g->m_Velocity[1]; v2 = v2 + g->m_Velocity[0] * g->m_Velocity[0];
                int bits = (*(unsigned int *)&v2 >> 1) + 0x1FBC4B00;
                float v = *(float *)&bits;
                if (v <= m_fMin)
                    v = 0.0f;
                else
                    v -= m_fMin;
                if (v >= m_fRange)
                    v = 1.0f;
                else {
                    v /= m_fRange;
                    v = (2.0f - v) * v; }
                g->m_VelocityScale = v * s[0]; g->m_WeightScale = v * s[1]; g->m_SizeScale = v * s[2]; g->m_OpacityScale = v * s[3];
                g->m_LocalWind[0] = v * s[4]; g->m_LocalWind[1] = v * s[5]; g->m_LocalWind[2] = v * s[6];
            }
        }
        return;
    }
    if (!m_bInit) {
        float range = m_fMax - m_fMin;
        m_fMax = range;
        if (!(range <= 0.0f)) {
            c = (sRuntimeInstance *)obj->_unk_0xa0;
            i = 0;
            if (c) {
                s = (float *)m_Saved + 6;
                do {
                    if (i >= 6)
                        break;
                    if (c->IsKindOf(PARTICLEGENERATOR_CLASSID)) {
                        ParticleGenerator *g = (ParticleGenerator *)c;
                        s[-6] = g->m_VelocityScale;
                        s[-5] = g->m_WeightScale;
                        s[-4] = g->m_SizeScale;
                        s[-3] = g->m_OpacityScale;
                        s[-2] = g->m_LocalWind[0];
                        s[-1] = g->m_LocalWind[1];
                        s[0] = g->m_LocalWind[2];
                        g->m_VelocityScale = 0;
                        g->m_WeightScale = 0;
                        g->m_SizeScale = 0;
                        g->m_OpacityScale = 0;
                        g->m_LocalWind[2] = 0;
                        g->m_LocalWind[1] = 0;
                        g->m_LocalWind[0] = 0;
                    }
                    c = (sRuntimeInstance *)c->next;
                    i++; s += 7;
                    // FITTED (sw2 pass): s points at the record's last float, as the original's IV (+0x64) in both loops
                } while (c);
            }
            m_bInit = true;
            return;
        }
    } else if (dt != 0.0f) {
        c = (sRuntimeInstance *)obj->_unk_0xa0;
        i = 0;
        if (c) {
            s = (float *)m_Saved + 6;
            do {
                if (i >= 6)
                    return;
                if (c->IsKindOf(PARTICLEGENERATOR_CLASSID) && !((ParticleGenerator *)c)->m_bStopped) {
                    ParticleGenerator *g = (ParticleGenerator *)c;
                    float v2 = /* FITTED second spelling: each operand is re-read (item 5) */ g->m_Velocity[2] * ((ParticleGenerator *)c)->m_Velocity[2]+ g->m_Velocity[1] * ((ParticleGenerator *)c)->m_Velocity[1]; v2 = v2 + g->m_Velocity[0] * ((ParticleGenerator *)c)->m_Velocity[0];
                    int bits = (*(unsigned int *)&v2 >> 1) + 0x1FBC4B00;
                    float v = *(float *)&bits;
                    if (v <= m_fMin)
                        v = 0.0f;
                    else
                        v -= m_fMin;
                    if (v >= m_fMax)
                        v = 1.0f;
                    else {
                        v /= m_fMax;
                        v = (2.0f - v) * v; }
                    g->m_VelocityScale = v * s[-6];
                    g->m_WeightScale = v * s[-5];
                    g->m_SizeScale = v * s[-4];
                    g->m_OpacityScale = v * s[-3];
                    g->m_LocalWind[0] = v * s[-2];
                    g->m_LocalWind[1] = v * s[-1];
                    g->m_LocalWind[2] = v * s[0];
                }
                c = (sRuntimeInstance *)c->next;
                i++;
                s += 7;
            } while (c);
        }
    }
}

// Header (GenControl.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10009460
// DataTypeUD::GetClassID (folded with DataTypeClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10009470
// DataTypeUD::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10009560
// GenHeightControl::IsKindOf (folded with GenSpeedControl::IsKindOf)
// FUNCTION: SH3CONTROLLERS 0x10009720
// GenHeightControl::GetClassID (folded with the GenSpeedControl and class GetClassIDs)
// FUNCTION: SH3CONTROLLERS 0x100097f0
// GenInvisibleControl::GetClassID (folded with GenInvisibleControlClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10009800
// GenInvisibleControl::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x100098e0
// CStrProp::`scalar deleting destructor' (local vtable copy)
// FUNCTION: SH3CONTROLLERS 0x10009900
// DataTypeUD::Clone
// FUNCTION: SH3CONTROLLERS 0x10009960
// DataTypeClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10009990
// GenHeightControl::Clone
// FUNCTION: SH3CONTROLLERS 0x100099e0
// GenHeightControlClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10009a30
// GenSpeedControl::Clone
// FUNCTION: SH3CONTROLLERS 0x10009a80
// GenSpeedControlClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10009ad0
// GenInvisibleControl::Clone
// FUNCTION: SH3CONTROLLERS 0x10009b20
// GenInvisibleControlClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10009b70
// DataTypeUD::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10009ba0
// GenHeightControl::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10009bd0
// GenSpeedControl::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10009df0
// GenInvisibleControl::`scalar deleting destructor'
