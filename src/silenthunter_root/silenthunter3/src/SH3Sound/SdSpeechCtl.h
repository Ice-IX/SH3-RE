// SdSpeechCtl.h - the "Speech" controller of SH3Sound.act (SdSpeechCtl.cpp; header name not attested): crew voices
// on two alternating sources.  LipsSync.act creates it below a face object and calls Speak (slot 14).
#ifndef SH3SOUND_SDSPEECHCTL_H
#define SH3SOUND_SDSPEECHCTL_H
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/TRuntime.h"

#define SDSPEECHCTL_CLASSID 0x2FF57816      // 804616214

class SoundSourceCtl;
class SdSpeechCtl : public TRuntime<SdSpeechCtl, 804616214, sController, CRuntimeProps>
{
public:
    char         m_szBaseFolder[0x100]; // +0x48  "BaseFolder"
    bool m_bInit; int m_nCur;       // +0x148, +0x14C
    SoundSourceCtl *m_pVoice[2];       // +0x150
    SdSpeechCtl(sRuntimeInstance **list, sObject *owner);
    SdSpeechCtl(SdSpeechCtl &other); virtual ~SdSpeechCtl();
    virtual void Action(float dt); virtual void Speak(char *file);   // 14 Speak
    virtual bool IsSpeaking() { return m_pVoice[0] || m_pVoice[1]; }
};

#endif
