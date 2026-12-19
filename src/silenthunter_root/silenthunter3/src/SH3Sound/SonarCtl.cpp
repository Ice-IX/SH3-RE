// SonarCtl.cpp - the hydrophone (SH3Sound.act).
#include <stdio.h>
#include <math.h>
#include "SonarCtl.h"
#include "../Stability/Stability.h"
sAutoList *g_pSonarList;            // every SonarTarget
// s_Circle / s_bCircle are BeforeRender's local statics: SonarCtl.obj's main .bss holds only g_pSonarList
// (0x1000fac4, 4-aligned); the circle table (0x1000fac8) and its flag (0x1000fbb8) have their own sections.

// FUNCTION: SH3SOUND 0x10008c60
template <> TRuntime<SonarTarget, 948706226, sController, CRuntimeProps>::RuntimeClass::RuntimeClass() { ExportClass("SonarTarget", "SonarTarget Action Controller.", (RuntimeCategory)1000, new(__FILE__, __LINE__) CStrProp("SoundIdentifier", "Identifier of the sound to use in sonar mode", (void *)offsetof(SonarTarget, m_szIdent), 0x40, NULL)); }
ENG_ASSERT_OFFSET(SonarTarget, m_szIdent, 0x48);

// FUNCTION: SH3SOUND 0x10008f30
SonarTarget::SonarTarget(sRuntimeInstance **list, sObject *owner) : TRuntime<SonarTarget, 948706226, sController, CRuntimeProps>(list, owner)
{
    m_pSound = 0; m_bHeard = false; m_bWasHeard = false; m_pLink = 0;
    strcpy(m_szIdent, "hyd");
    m_fVolume = 100.0f;
}

// FUNCTION: SH3SOUND 0x10008fc0
SonarTarget::SonarTarget(SonarTarget &other) : TRuntime<SonarTarget, 948706226, sController, CRuntimeProps>(other)
{
    strcpy(m_szIdent, other.m_szIdent);
    m_pSound = 0; m_bHeard = other.m_bHeard; m_bWasHeard = false; m_pLink = 0;
    m_fVolume = 100.0f;
}
// GE-29 (new, ours): the target's sound.  With the fixes on m_pSound is refreshed from m_SoundRef, which Kernel
// clears when the sound is deleted (1.4b read m_pSound as it was: a freed sound of a deleted child effect).
SoundSourceCtl *SonarTarget::Sound()
{
    if (StabOn())
        m_pSound = (SoundSourceCtl *)m_SoundRef.Get();
    return m_pSound;
}

// FUNCTION: SH3SOUND 0x10009030
void SonarTarget::Action(float)
{
    if (!m_bFlag) {
        m_pSound = FindSound((sObject *)target, m_szIdent);
        if (m_pSound && StabOn())
            m_SoundRef.Assign(m_pSound, 0, 0, 0);       // GE-29: follow the sound's lifetime
        if (m_pSound && !m_pSound->loop) { m_pSound->Play(0, 0); m_pSound->play = true; }
        m_pLink = new(__FILE__, __LINE__) CListLink(&g_pSonarList, this);
        m_bFlag = true;
        return;
    }
    // +0x242 is SoundInfo::loop, +0x243 SoundInfo::play (here: a one-shot waiting to be heard)
    SoundSourceCtl *s = Sound();        // GE-29: 0 once the sound is deleted (1.4b: m_pSound)
    if (s) {
        if (s->loop) {
            if (m_bHeard != m_bWasHeard) {
                s->Play(m_bHeard, 1);
                m_bWasHeard = m_bHeard;
                m_bHeard = false;
                return;
            }
        } else {
            if (m_bHeard && s->play) s->Play(1, 0);
            m_pSound->play = false;
        }
    }
    m_bHeard = false;
}

// FUNCTION: SH3SOUND 0x10008cd0
inline void RotateVector(float *out, float *m, float *v)
{
    float x = m[0] * v[0] + m[1] * v[1] + m[2] * v[2];
    float y = m[3] * v[0] + m[4] * v[1] + m[5] * v[2];
    out[2] = m[7] * v[1] + m[6] * v[0] + m[8] * v[2];
    out[0] = x;
    out[1] = y;
}

// The first sound source with this identifier on obj or below it (depth first)
// FUNCTION: SH3SOUND 0x10008e60
SoundSourceCtl *FindSound(sObject *obj, char *ident)
{
    if (!obj)
        return 0;
    for (sController *c = obj->controllers; c; c = (sController *)c->next)
        if (c->IsKindOf(SOUNDSOURCE_CLASSID) && !strcmp(ident, ((SoundSourceCtl *)c)->m_szIdentifier))
            return (SoundSourceCtl *)c;
    for (sObject *o = obj->child; o; o = o->sibling) {
        SoundSourceCtl *s = FindSound(o, ident);
        if (s)
            return s;
    }
    return 0;
}

// FUNCTION: SH3SOUND 0x10009150
SonarCtl::SonarCtl(sRuntimeInstance **list, sObject *owner) : TRuntime<SonarCtl, 947903992, sRenderController, CRuntimeProps>(list, owner)
{
    m_fCos = 0; m_fSin = 0; m_fBearing = 0;
    m_fBeam = 0.17453292f; m_fRange = 4000.0f; m_fNear = 10.0f;
    float *v = m_vDir; v[2] = 0; v[1] = 0; v[0] = 0; m_pBest = 0; m_bOn = true;
}

// FUNCTION: SH3SOUND 0x100091e0
SonarCtl::SonarCtl(SonarCtl &other) : TRuntime<SonarCtl, 947903992, sRenderController, CRuntimeProps>(other)
{
    m_fCos = 0; m_fSin = 0;
    m_fBeam = other.m_fBeam; m_fRange = other.m_fRange; m_fNear = other.m_fNear; m_fBearing = other.m_fBearing;
    m_vDir[0] = other.m_vDir[0]; m_vDir[1] = other.m_vDir[1]; m_vDir[2] = other.m_vDir[2];
    m_bOn = other.m_bOn; m_pBest = 0;
}

// Per frame, on the hydrophone only: for each target within m_fRange,
//  * near (distance < m_fNear): heard all round, volume 97 % at 0 falling to 70 % at m_fNear;
//  * in the beam (cosine of the angle to the beam axis above cos(beam); closer than 100 units
//    the beam widens by the target sound's min radius / 10): volume
//    (100 - 40 * dist / range) * (0.7 + 0.3 * how centred), the larger of the two counting;
//  * the sound gets Clamp(0, 100, gain * target level * volume / 100), gain = g_fMusicVolume
//    (a name is ours: SHSound message 0x6E sets it when the hydrophone is switched on).
// FUNCTION: SH3SOUND 0x10009250
void SonarCtl::Action(float)
{
    sObject *obj = (sObject *)target;
    m_pBest = 0;
    if (!obj)
        return;
    if (m_fCos == 0.0f) {
        m_fCos = (float)cos(m_fBeam);
        m_fSin = (float)sin(m_fBeam);
    }
    float *dir = m_vDir;
    float a = 1.57079625f - 0.00555555569f * (m_fBearing * 3.1415925f);
    float s = (float)sin(a) * m_fRange;
    float c = (float)cos(a) * m_fRange;
    dir[1] = 0;
    dir[0] = c;
    dir[2] = s;
    RotateVector(dir, obj->world.m[0], dir);
    m_vDir[1] = 0;
    Normalize(*(float (*)[3])dir, *(float (*)[3])dir);
    if (g_nAmbientEnv != 4 || !m_bOn)
        return;
    float best = 0.0f;
    for (sAutoList *l = g_pSonarList; l; l = l->next) {
        SonarTarget *t = (SonarTarget *)((CListLink *)l)->m_pOwner;
        sObject *o = (sObject *)t->target;
        if (!o || !t->Sound())          // GE-29: a deleted sound is skipped (1.4b: t->m_pSound)
            continue;
        float dx = obj->world.t[0] - o->world.t[0], dy = obj->world.t[1] - o->world.t[1], dz = obj->world.t[2] - o->world.t[2];
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 > m_fRange * m_fRange)
            continue;
        float v[3];
        v[0] = o->world.t[0] - obj->world.t[0];
        v[2] = o->world.t[2] - obj->world.t[2];
        v[1] = 0.0f;
        Normalize(v, v);
        float limit = m_fCos;
        float vol = 0.0f;
        m_fDist = -1.0f;
        bool heard = d2 < m_fNear * m_fNear;
        if (heard) {
            m_fDist = (float)sqrt(d2);
            float n = m_fNear; vol = (m_fDist - n) / (0.0f - n) * 27.0f + 70.0f;
        }
        if (d2 < 10000.0f) {
            if (m_fDist < 0.0f)
                m_fDist = (float)sqrt(d2);
            float r = t->m_pSound->minRadius * 0.1f;
            limit = (m_fCos * m_fDist - m_fSin * t->m_pSound->minRadius * 0.1f) / (float)sqrt(r * r + d2);
        }
        // A3-DLL-01 restored (docs/stability/FLOAT_RESTORE.md): the original stores the dot product to m_fDot and
        // compares its unrounded x87 value with 0 and the beam limit (a contact at the beam's edge); the volume
        // term reads the stored member (a volatile read: cl would reuse the register).
        float dot = v[0] * m_vDir[0] + v[1] * m_vDir[1] + v[2] * m_vDir[2];
        bool inBeam = (dot > 0.0f) & (dot > limit);         // (both tests on the register: no branch between them)
        m_fDot = dot;
        if (inBeam) {
            if (m_fDist < 0.0f)
                m_fDist = (float)sqrt(d2);
            float w = (100.0f - m_fDist / m_fRange * 40.0f) * ((m_fDot - limit) / (1.0f - limit) * 0.3f + 0.7f);
            heard = true;
            if (vol < w)
                vol = w;
        } else if (!heard)
            goto next;
        t->m_pSound->SetVolume(Clamp(0.0f, 100.0f, g_fMusicVolume * t->m_fVolume * vol * 0.01f));
next:
        t->m_bHeard = heard;
        if (vol >= best) {
            m_pBest = t;
            best = vol;
        }
    }
}

// Debug display on the hydrophone: the beam, its axis and the near circle on the water, and the bearing
// FUNCTION: SH3SOUND 0x100095c0
bool SonarCtl::BeforeRender(sCamera *cam, Transform3D *, bool)
{
    static float s_Circle[30][2];
    static bool s_bCircle;
    sObject *obj = (sObject *)target;
    if (!obj)
        return true;
    if (!s_bCircle) {
        for (int i = 0; i < 30; i++) {
            float a = (1.0f / 30.0f) * (i * 6.283185f);
            s_Circle[i][0] = fastcos(a);
            s_Circle[i][1] = fastsin(a);
        }
        s_bCircle = true;
    }
    if (g_nAmbientEnv == 4) {
        Transform3D t(false);
        cam->world.Inverse(t);
        sCamera::LoadModelViewMatrix(&t);
        float ang[3];
        obj->world.ToRadAngles(ang, (AxisMode)4);
        float r = m_fRange * 0.1f;
        float cx = obj->world.t[0], cz = obj->world.t[2];
        float a = 0.0055555557f * (m_fBearing * 3.1415925f) + ang[1] + 1.57079625f;
        cam->BeginLines(false);
        float p[3];
        p[0] = (float)((x87float)fastcos(a - m_fBeam) * r + cx);
        p[1] = 0.1f;
        p[2] = (float)((x87float)fastsin(a - m_fBeam) * r + cz);
        cam->MoveTo3D(p, 0xFFFF80FF);
        p[0] = cx; p[2] = cz; p[1] = 0.1f;
        cam->LineTo3D(p, 0u);
        float z = (float)((x87float)fastsin(a + m_fBeam) * r + cz);
        p[0] = (float)((x87float)fastcos(a + m_fBeam) * r + cx); p[1] = 0.1f; p[2] = z;
        cam->LineTo3D(p, 0u);
        p[0] = r * m_vDir[0] + cx; p[1] = 0.1f; p[2] = r * m_vDir[2] + cz;
        cam->MoveTo3D(p, 0xFF0000FF);
        p[0] = cx; p[2] = cz; p[1] = 0.1f;
        cam->LineTo3D(p, 0u);
        p[0] = s_Circle[29][0] * m_fNear + cx; p[1] = 0.1f; p[2] = s_Circle[29][1] * m_fNear + cz;
        cam->MoveTo3D(p, 0xFFFF80FF);
        for (int i = 0; i < 30; i++) {
            p[0] = s_Circle[i][0] * m_fNear + cx; p[1] = 0.1f; p[2] = s_Circle[i][1] * m_fNear + cz;
            cam->LineTo3D(p, 0u);
        }
        cam->EndLines();
        sCamera::LoadModelViewMatrix(0);
        char text[0x200];
        sprintf(text, "Hydrophone: %3d deg.", (360 - (int)m_fBearing) % 360);
        cam->WriteText(0xA0, 0x3C, -1, text, 0xFFFF80FF, -1);
    }
    return true;
}

template class TRuntime<SonarTarget, 948706226, sController, CRuntimeProps>;
template <> TRuntime<SonarTarget, 948706226, sController, CRuntimeProps>::RuntimeClass TRuntime<SonarTarget, 948706226, sController, CRuntimeProps>::rtClass;
template class TRuntime<SonarCtl, 947903992, sRenderController, CRuntimeProps>;
template <> TRuntime<SonarCtl, 947903992, sRenderController, CRuntimeProps>::RuntimeClass TRuntime<SonarCtl, 947903992, sRenderController, CRuntimeProps>::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> TRuntime<SonarTarget, 948706226, sController, CRuntimeProps>::RuntimeClass TRuntime<SonarTarget, 948706226, sController, CRuntimeProps>::rtClass{};
template <> TRuntime<SonarCtl, 947903992, sRenderController, CRuntimeProps>::RuntimeClass TRuntime<SonarCtl, 947903992, sRenderController, CRuntimeProps>::rtClass{};
#endif

// Header-inline members and compiler-generated functions:
// FUNCTION: SH3SOUND 0x10008d30
//   SonarCtl::IsActive
// FUNCTION: SH3SOUND 0x10008d40
//   SonarCtl::Turn
// FUNCTION: SH3SOUND 0x10008d90
//   SonarCtl::GetTargets
// FUNCTION: SH3SOUND 0x10008da0
//   TRuntime<SonarTarget>::GetClassID
// FUNCTION: SH3SOUND 0x10008db0
//   TRuntime<SonarTarget>::IsKindOf
// FUNCTION: SH3SOUND 0x10008de0
//   TRuntime<SonarTarget>::GetRuntimeClass
// FUNCTION: SH3SOUND 0x10008df0
//   TRuntime<SonarCtl>::IsKindOf
// FUNCTION: SH3SOUND 0x10008e20
//   TRuntime<SonarCtl>::GetRuntimeClass
// FUNCTION: SH3SOUND 0x10008e30
//   TRuntime<SonarCtl>::GetClassID
// FUNCTION: SH3SOUND 0x10008e40
//   SonarCtl scalar deleting destructor (ICF: every sRenderController-derived ??_G without a body)
// FUNCTION: SH3SOUND 0x10008f00
//   SonarTarget::IsKindOf
// FUNCTION: SH3SOUND 0x10008f80
//   SonarTarget scalar deleting destructor
// FUNCTION: SH3SOUND 0x100098e0
//   TRuntime<SonarTarget>::Clone
// FUNCTION: SH3SOUND 0x10009910
//   TRuntime<SonarTarget>::RuntimeClass::CreateInstance
// FUNCTION: SH3SOUND 0x10009950
//   TRuntime<SonarCtl>::Clone
// FUNCTION: SH3SOUND 0x10009980
//   TRuntime<SonarCtl>::RuntimeClass::CreateInstance
