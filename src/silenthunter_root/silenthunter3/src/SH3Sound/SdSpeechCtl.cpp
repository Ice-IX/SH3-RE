// SdSpeechCtl.cpp - "Speech": crew voices on two alternating sources (SH3Sound.act).
#include "SdCommon.h"
#include "../Utils/Utils.h"
sRuntimeClass *g_pSoundSourceClass;
class SdSpeechCtl : public TRuntime<SdSpeechCtl, 804616214, sController, CRuntimeProps>
{
public:
    char         m_szBaseFolder[0x100]; // +0x48  "BaseFolder"
    bool m_bInit; int m_nCur;       // +0x148, +0x14C
    SoundSourceCtl *m_pVoice[2];       // +0x150
    SdSpeechCtl(sRuntimeInstance **list, sObject *owner);
    SdSpeechCtl(SdSpeechCtl &other); virtual ~SdSpeechCtl();
    virtual void Action(float dt); virtual void Speak(char *file);
    virtual bool IsSpeaking() { return m_pVoice[0] || m_pVoice[1]; }
};
// FUNCTION: SH3SOUND 0x10006260
template <> TRuntime<SdSpeechCtl, 804616214, sController, CRuntimeProps>::RuntimeClass::RuntimeClass() { ExportClass("Speech", "Speech Action Controller.", (RuntimeCategory)1000, new(__FILE__, __LINE__) CStrProp("BaseFolder", "Folder used as a base for voices", (void *)offsetof(SdSpeechCtl, m_szBaseFolder), 0x100, NULL)); }
ENG_ASSERT_OFFSET(SdSpeechCtl, m_szBaseFolder, 0x48);

// Takes the voice folder from Utils (GetVoiceShortPath) once; frees each voice when it stops playing
// FUNCTION: SH3SOUND 0x100062d0
void SdSpeechCtl::Action(float dt)
{
    if (!m_bInit) {
        strcpy(m_szBaseFolder, GetVoiceShortPath());
        m_bInit = true;
    }
    SoundSourceCtl **v = m_pVoice;
    for (int i = 2; i; i--, v++) {
        if (*v) {
            (*v)->Action(dt);
            if (!(*v)->m_bPlaying) {
                if (*v)
                    delete *v;
                *v = 0;
            }
        }
    }
}

// Stiebler's smoke-on-horizon / Fido speech (CPSound.cpp): the file name Speak plays instead of `file`.
#ifdef SH3SOUND_CP
extern void *g_cpSndLive;
char *CPSnd_SpeechName(char *file);
#define CPSND_NAME(file) (g_cpSndLive ? CPSnd_SpeechName(file) : (file))
#else
#define CPSND_NAME(file) (file)
#endif
// Plays <BaseFolder><file>.ogg on the next of two alternating sources (so a new line may start
// while the previous one ends): library sound "Speech.Voice" (its volume and min/max radius:
// mask 0x320), category 3 (SPEECH), positioned at the target only in the interior environment
// (+0x241 is SoundInfo::is3D; the local is called "underwater", but env 3 is the interior)
// FUNCTION: SH3SOUND 0x10006340
void SdSpeechCtl::Speak(char *file)
{
    SoundSourceCtl **v = &m_pVoice[m_nCur];
    if (*v)
        delete *v;
    *v = g_pSoundSourceClass ? (SoundSourceCtl *)g_pSoundSourceClass->CreateInstance(0, 0, 0) : 0;
    if (*v) {
        bool underwater = g_nAmbientEnv == 3;   // evaluated before the priority store
        (*v)->category = 3;
        (*v)->is3D = target && underwater ? 1 : 0;
        char path[0x200];
        strcpy(path, m_szBaseFolder);
        strcat(strcat(path, CPSND_NAME(file)), ".ogg")[0xFF] = 0;   // the second strcat writes to the first one's result

        strcpy((*v)->waveName, path);
        strcpy((*v)->SoundInfo::name, "Speech.Voice");
        (*v)->m_nFlags = 0x320;
        (*v)->Assign(target, 0, 0);
        (*v)->Action(0.001f);
        (*v)->Play(1, 0);
        m_nCur = 1 - m_nCur;        // only when a voice was created
    }
}

// FUNCTION: SH3SOUND 0x10006550
SdSpeechCtl::SdSpeechCtl(sRuntimeInstance **list, sObject *owner) : TRuntime<SdSpeechCtl, 804616214, sController, CRuntimeProps>(list, owner)
{
    m_bInit = false;
    if (!g_pSoundSourceClass)
        g_pSoundSourceClass = sRuntimeClass::GetRuntimeClass("SoundSource");
    m_nCur = 0; m_pVoice[1] = 0; m_pVoice[0] = 0; m_szBaseFolder[0] = 0;
}

// FUNCTION: SH3SOUND 0x10006600
SdSpeechCtl::SdSpeechCtl(SdSpeechCtl &other) : TRuntime<SdSpeechCtl, 804616214, sController, CRuntimeProps>(other)
{
    m_bInit = false; m_nCur = 0; m_pVoice[1] = 0; m_pVoice[0] = 0;
    strcpy(m_szBaseFolder, other.m_szBaseFolder);
}

SdSpeechCtl::~SdSpeechCtl()
{
    if (m_pVoice[0])
        delete m_pVoice[0];
    if (m_pVoice[1])
        delete m_pVoice[1];
}

template class TRuntime<SdSpeechCtl, 804616214, sController, CRuntimeProps>;
template <> TRuntime<SdSpeechCtl, 804616214, sController, CRuntimeProps>::RuntimeClass TRuntime<SdSpeechCtl, 804616214, sController, CRuntimeProps>::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> TRuntime<SdSpeechCtl, 804616214, sController, CRuntimeProps>::RuntimeClass TRuntime<SdSpeechCtl, 804616214, sController, CRuntimeProps>::rtClass{};
#endif

// Header-inline members and compiler-generated functions:
// FUNCTION: SH3SOUND 0x100064e0
//   SdSpeechCtl::IsSpeaking
// FUNCTION: SH3SOUND 0x10006500
//   TRuntime<SdSpeechCtl>::GetClassID
// FUNCTION: SH3SOUND 0x10006510
//   TRuntime<SdSpeechCtl>::IsKindOf
// FUNCTION: SH3SOUND 0x10006540
//   TRuntime<SdSpeechCtl>::GetRuntimeClass
// FUNCTION: SH3SOUND 0x100065b0
//   SdSpeechCtl scalar deleting destructor
// FUNCTION: SH3SOUND 0x10006660
//   TRuntime<SdSpeechCtl>::Clone
// FUNCTION: SH3SOUND 0x10006690
//   TRuntime<SdSpeechCtl>::RuntimeClass::CreateInstance
