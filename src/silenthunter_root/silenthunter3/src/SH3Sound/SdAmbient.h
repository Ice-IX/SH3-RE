// SdAmbient.h - the ambient sound controller (SdAmbient.cpp; its NextSoundFrame is SdAlgo.cpp's).  Ours
// (cleanup C5).  The includer includes SdCommon.h first.
#ifndef SH3SOUND_SDAMBIENT_H
#define SH3SOUND_SDAMBIENT_H

// The ambient loops (constructed before m_Gust: the original stores them ahead of the Gust ctor call)
struct AmbientSounds
{
    int          m_nSounds;         // +0x48  8
    SoundSourceCtl *m_pSound[8];       // +0x4C  [1] skyline .. [6] wind, [7] rain
    AmbientSounds() { m_nSounds = 8; for (int i = 0; i < 8; i++) m_pSound[i] = 0; }
};

class SdAmbient : public TRuntime<SdAmbient, 812080808, sRenderController, CRuntimeProps>
{
public:
    AmbientSounds m_Snd;            // +0x48
    sVirtual    *m_pCamMode;        // +0x6C  the camera's parameter object (answers the camera type)
    bool         m_bInterior;       // +0x70  camera type is not exterior
    Gust         m_Gust;            // +0x74  the wind gust envelope
    int          m_nFade;           // +0x108 updates left in an environment cross-fade (4..0)
    EnvSim      *m_pSky;            // +0x10C the weather below the sky (m_mgr.m_nPrecipitation: raining)

    SdAmbient(sRuntimeInstance **list, sObject *owner);
    SdAmbient(SdAmbient &other); virtual ~SdAmbient() {}
    virtual bool IsKindOf(unsigned int id) { return id == SOUNDCTL_CLASSID || TRuntime<SdAmbient, 812080808, sRenderController, CRuntimeProps>::IsKindOf(id); }
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool);
    __declspec(noinline) void SetVolume(int env, float volume); void NextSoundFrame();   // SetVolume: never inlined in the original (approximation); NextSoundFrame: SdAlgo.cpp, a member (Action passes ecx = this)
};

#endif
