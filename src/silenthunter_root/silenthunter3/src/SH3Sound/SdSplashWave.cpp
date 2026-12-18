// SdSplashWave.cpp - "SplashWave": the bow wave splash of a ship (SH3Sound.act; file name not
// attested: no __FILE__, between SdSpeechCtl.obj and SdSubCtl.obj by code, .bss and .CRT$XCU).
#include "SdCommon.h"

class SdSplashWave : public TRuntime<SdSplashWave, 1033720690, sController, CRuntimeProps>
{
public:
    FastGenHeightControl *m_pWave;  // +0x48  sub-object FASTGENHEIGHTCONTROL_CLASSID (m_bStopped false: the bow is splashing)
    FastGenSpeedControl *m_pBow;    // +0x4C  sub-object FASTGENSPEEDCONTROL_CLASSID (m_fSpeedFactor: splash strength, 0..1)
    SoundSourceCtl *m_pSound;          // +0x50  "SplashWave"
    float        m_fStrength;       // +0x54  0..1, taken when a splash starts
    float        m_fLength;         // +0x58  length of the sound (seconds)
    bool         m_bOn;             // +0x5C
    float        m_fTimer;          // +0x60  seconds of sound left (the whole sound, or a 3.2 s tail)

    SdSplashWave(sRuntimeInstance **list, sObject *owner) : TRuntime<SdSplashWave, 1033720690, sController, CRuntimeProps>(list, owner)
        { m_pWave = 0; m_pBow = 0; m_pSound = 0; m_bOn = false; m_fLength = 0; m_fStrength = 0; m_fTimer = 0; }
    SdSplashWave(SdSplashWave &other);
    virtual bool IsKindOf(unsigned int id) { return id == SOUNDCTL_CLASSID || TRuntime<SdSplashWave, 1033720690, sController, CRuntimeProps>::IsKindOf(id); }
    virtual void Action(float dt);
};

template <> inline TRuntime<SdSplashWave, 1033720690, sController, CRuntimeProps>::RuntimeClass::RuntimeClass()
    { ExportClass("SplashWave", "SplashWave Action Controller.", (RuntimeCategory)1000, 0); }

// FUNCTION: SH3SOUND 0x10006750
SdSplashWave::SdSplashWave(SdSplashWave &other) : TRuntime<SdSplashWave, 1033720690, sController, CRuntimeProps>(other)
{
    m_pWave = 0; m_pBow = 0; m_pSound = 0; m_fLength = 0;
    m_bOn = other.m_bOn; m_fStrength = other.m_fStrength; m_fTimer = other.m_fTimer;
}

// Each splash restarts the sound at (80 + 20 * strength) %; the volume then decays to 60 % of that
// over the last 2 s (* 0.8 with the camera under water, silent in the interior / on the hydrophone)
// FUNCTION: SH3SOUND 0x100067a0
void SdSplashWave::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    if (!m_bFlag) {
        m_pWave = (FastGenHeightControl *)obj->FindSubObjectByID(0, FASTGENHEIGHTCONTROL_CLASSID, 0);
        m_pBow = (FastGenSpeedControl *)obj->FindSubObjectByID(0, FASTGENSPEEDCONTROL_CLASSID, 0);
        m_pSound = FindSound(obj, "SplashWave");
        m_bFlag = true;
        return;
    }
    if (!m_pWave || !m_pBow || !m_pSound)
        return;
    if (m_fLength <= 0.0f)
        m_fLength = m_pSound->GetPlaySize();
    bool on = !m_pWave->m_bStopped;
    if (on != m_bOn) {
        if (on) {
            m_fStrength = Clamp(0.0f, 1.0f, m_pBow->m_fSpeedFactor);
            m_pSound->Play(0, 0);
            m_pSound->Action(0.001f);
            m_pSound->Play(1, 0);
            m_pSound->SetVolume(m_fStrength * 20.0f + 80.0f);
            m_fTimer = m_fLength;
        } else
            m_fTimer = 3.2f;
        m_bOn = on;
    }
    if (m_fTimer > 0.0f) {
        float v = (float)((x87float)Clamp(0.0f, 1.0f, m_fTimer * 0.5f) * 0.4f + 0.6f) * (m_fStrength * 20.0f + 80.0f);
        if (g_nAmbientEnv == 2)
            v = v * 0.8f;
        else if (g_nAmbientEnv == 4 || g_nAmbientEnv == 3)
            v = 0;
        m_pSound->SetVolume(v);
        if ((m_fTimer -= dt) <= 0.0f) {
            m_fStrength = 0;
            m_pSound->Play(0, 0);
            m_pSound->Action(0.001f);
        }
    }
}

template class TRuntime<SdSplashWave, 1033720690, sController, CRuntimeProps>;
template <> TRuntime<SdSplashWave, 1033720690, sController, CRuntimeProps>::RuntimeClass TRuntime<SdSplashWave, 1033720690, sController, CRuntimeProps>::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> TRuntime<SdSplashWave, 1033720690, sController, CRuntimeProps>::RuntimeClass TRuntime<SdSplashWave, 1033720690, sController, CRuntimeProps>::rtClass{};
#endif

// Header-inline members and compiler-generated functions:
// FUNCTION: SH3SOUND 0x100066d0
//   TRuntime<SdSplashWave>::IsKindOf
// FUNCTION: SH3SOUND 0x10006700
//   TRuntime<SdSplashWave>::GetRuntimeClass
// FUNCTION: SH3SOUND 0x10006710
//   TRuntime<SdSplashWave>::GetClassID
// FUNCTION: SH3SOUND 0x10006720
//   SdSplashWave::IsKindOf
// FUNCTION: SH3SOUND 0x10006980
//   TRuntime<SdSplashWave>::Clone
// FUNCTION: SH3SOUND 0x100069b0
//   TRuntime<SdSplashWave>::RuntimeClass::CreateInstance
// FUNCTION: SH3SOUND 0x10009fd0
//   dynamic initializer ($E1)
