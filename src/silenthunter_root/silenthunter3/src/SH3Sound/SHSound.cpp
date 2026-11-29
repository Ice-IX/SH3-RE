// SHSound.cpp - "SHSound": the root sound controller of SH3 (SH3Sound.act; file name not attested:
// no __FILE__ of its own, between SdSubCtl.obj and SonarCtl.obj).  It loads the sound manager
// (Data/Sound/SH3.sdl), places the two listeners ("Receiver": camera and submarine interior),
// creates the sonar, music and blur controllers, applies the volume options ([SOUND] of the game
// ini) and dispatches the game's sound messages.
#include <stdio.h>
#include "SdCommon.h"
#include "../FileManager/FileManager.h"

char     *g_pListener;              // the camera receiver (its position is at +0x40)
bool      g_bShowSoundStats;
CIniFile *g_pSoundIni;

// Creates a Sound.act "SoundSource" for a library sound: file = the library name, ident = its
// identifier; "priority" >= 0 is in fact written to SoundInfo::category (+0x264), and the copy
// mask then keeps that category against the library entry's; reset: Reset(), start: create the
// DirectSound sound now (Action(-1))
// FUNCTION: SH3SOUND 0x10007bb0
__declspec(noinline) SoundSource *CreateSoundSource(sRuntimeInstance **list, void *target, unsigned int owner, char *file, char *ident,
                               int priority, bool reset, bool start)
{
    static sRuntimeClass *cls = sRuntimeClass::GetRuntimeClass("SoundSource");
    if (!cls)
        return 0;
    SoundSource *s = (SoundSource *)cls->CreateInstance(list, owner, 0);
    if (!s)
        return 0;
    if (file)
        strcpy(s->m_szName, file);
    if (ident)
        strcpy(s->m_szIdent, ident);
    if (priority >= 0) {
        s->m_nFlags = 0xFFFFEFFF;
        s->m_nPriority = priority;
    }
    if (target)
        s->Assign(target, 0, 0);
    if (reset)
        s->Reset();
    if (start)
        s->Action(-1.0f);
    return s;
}

// FUNCTION: SH3SOUND 0x10007c90
void PlaySoundSource(SoundSource *s, bool play, bool update)
{
    if (s) {
        s->Play(play, s->m_b242);
        if (update)
            s->Action(0.001f);
    }
}

// Sends a SoundSource message to every sound source on obj and below it
// FUNCTION: SH3SOUND 0x10007cd0
void MessageAll(sObject *obj, int msg, unsigned int p1, unsigned int p2)
{
    if (!obj)
        return;
    for (sController *c = obj->controllers; c; c = (sController *)c->next)
        if (c->IsKindOf(SOUNDSOURCE_CLASSID))
            c->Message(msg, p1, p2);
    for (sObject *o = obj->child; o; o = o->sibling)
        MessageAll(o, msg, p1, p2);
}

// FUNCTION: SH3SOUND 0x10007f60
inline void TransformPoint(float *out, Transform3D &t, float *v)   // inline, not inlined: SetWorld then keeps local in edi (cl assumes nothing about the callee's registers)
{
    float x = t.m[0][2] * v[2] + t.m[0][1] * v[1] + t.m[0][0] * v[0] + t.t[0];
    float y = t.m[1][2] * v[2] + t.m[1][0] * v[0] + t.m[1][1] * v[1] + t.t[1];
    out[2] = t.m[2][2] * v[2] + t.m[2][0] * v[0] + t.m[2][1] * v[1] + t.t[2];
    out[0] = x;
    out[1] = y;
}

// FUNCTION: SH3SOUND 0x10007fc0
void SetWorld(Transform3D &world, Transform3D &local, Transform3D &parent)
{
    TransformPoint(world.t, parent, local.t);
    MatrixProduct(world.m, local.m, parent.m);
}

// FUNCTION: SH3SOUND 0x10007ff0
void SetLocal(Transform3D &local, Transform3D &world, Transform3D &parent)
{
    VectorInverseTransform(local.t, parent, world.t);
    MatrixProductWithTranspose(local.m, world.m, parent.m);
}

class SHSound : public TRuntime<SHSound, 799621878, sController, sRuntimeClass>
{
public:
    sController *m_pMenu;           // +0x48  "MenuSound"
    ISoundMgr   *m_pMgr;            // +0x4C  "SoundMgr"
    sController *m_pReceiver;       // +0x50  camera
    sController *m_pReceiver2;      // +0x54  submarine interior
    sController *m_pMusic;          // +0x58  "Music"
    sObject      m_Listener;        // +0x5C   object carrying the camera receiver
    sObject      m_Listener2;       // +0x110  object carrying the interior receiver
    float        m_fFadeIn;         // +0x1C4  seconds left of the fade-in after a (re)start (2 s)
    float        m_fBlur;           // +0x1C8  seconds left of the "blur" effect (5.5 s)
    SoundSource *m_pBlur;           // +0x1CC  "Effects.Blur"
    int          m_nFrame;          // +0x1D0  g_nSoundFrame seen last

    SHSound(sRuntimeInstance **list, sObject *owner);
    virtual ~SHSound();
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual void Action(float dt);
    virtual void RenderStats();
    void ApplyVolumes(bool load);
};

template <> inline TRuntime<SHSound, 799621878, sController, sRuntimeClass>::RuntimeClass::RuntimeClass()
    : sRuntimeClass("SHSound", 0, (RuntimeCategory)0) {}

// Debug overlay (g_bShowSoundStats): the music state and Sound.act's counts and buffer memory
// FUNCTION: SH3SOUND 0x10007d40
void SHSound::RenderStats()
{
    if (m_pMgr && g_bShowSoundStats) {
        if (m_pMusic)
            ((sRenderController *)m_pMusic)->BeforeRender(sCamera::camlist, 0, 0);
        int st[8];
        char text[0x400];
        m_pMgr->GetStats(st);
        sprintf(text, "Sound Stats\n2D(PAI): %d/%d:%d\n3D(PAI): %d/%d:%d\nMem=%dKb", st[2], st[1], st[0] - st[1], st[5], st[4], st[3] - st[4], st[7] / 1024);
        sCamera::camlist->WriteText(0x78, FLD(int, sCamera::camlist, 0xD0) - 0xC, -1, text, -1, -1);
    }
}

// The volume options (percent) of the game ini, section [SOUND]: VolumeGeneral = master (255),
// VolumeMusic = category 0, VolumeFx = category 4, VolumeSpeech = category 3; load or save
// FUNCTION: SH3SOUND 0x10007e00
void SHSound::ApplyVolumes(bool load)
{
    if (g_pSoundIni && m_pMgr) {
        if (load) {
            m_pMgr->SetVolume(0xFF, g_pSoundIni->GetPrivateProfileInt("SOUND", "VolumeGeneral", 100));
            m_pMgr->SetVolume(0, g_pSoundIni->GetPrivateProfileInt("SOUND", "VolumeMusic", 100));
            m_pMgr->SetVolume(4, g_pSoundIni->GetPrivateProfileInt("SOUND", "VolumeFx", 100));
            m_pMgr->SetVolume(3, g_pSoundIni->GetPrivateProfileInt("SOUND", "VolumeSpeech", 100));
        } else {
            g_pSoundIni->SetPrivateProfileInt("SOUND", "VolumeGeneral", m_pMgr->GetVolume(0xFF), 0);
            g_pSoundIni->SetPrivateProfileInt("SOUND", "VolumeMusic", m_pMgr->GetVolume(0), 0);
            g_pSoundIni->SetPrivateProfileInt("SOUND", "VolumeFx", m_pMgr->GetVolume(4), 0);
            g_pSoundIni->SetPrivateProfileInt("SOUND", "VolumeSpeech", m_pMgr->GetVolume(3), 0);
        }
    }
}

// FUNCTION: SH3SOUND 0x10008090
SHSound::SHSound(sRuntimeInstance **list, sObject *owner)
    : TRuntime<SHSound, 799621878, sController, sRuntimeClass>(list, owner), m_Listener(0, 0, 0), m_Listener2(0, 0, 0)
{
    m_pMenu = 0; m_pReceiver2 = 0; m_pReceiver = 0; m_pMusic = 0; m_pMgr = 0;
    m_fFadeIn = 0; m_fBlur = 0; m_pBlur = 0; m_nFrame = 0;
}

// FUNCTION: SH3SOUND 0x10008100
SHSound::~SHSound()
{
    ApplyVolumes(false);
    if (m_pMusic)
        delete m_pMusic;
    if (m_pBlur)
        delete m_pBlur;
    if (m_pMgr)
        m_pMgr->Reset();
    g_pListener = 0;
}

// Per frame:
//  * listeners: the camera receiver follows the camera; the rolloff factor is 0.7 under water
//    (else 1); the interior receiver is enabled only in the interior environment.  In the
//    interior both listener objects are placed relative to the player's boat (+0x7F8) and its
//    interior (+0x7FC): at the periscope only the heading is kept, with no camera type the
//    listeners sit at the boat's origin, otherwise the camera is mapped from the interior model
//    into the boat;
//  * first update: loads the sound library Data/Sound/SH3.sdl and the volume options, creates
//    the two "Receiver"s;
//  * dt == 0 (a new scene, apparently): creates the hydrophone "SonarCtl" on the player's boat,
//    the "Music" controller (on/off from [SOUND] Music) and the blur sound; starts the fade-in;
//  * fade-in: every sound's fade factor goes from 0.6 to 1 over 2 s;
//  * blur (Message 0x67): for 5.5 s the categories 0..5 are faded to 1 - 0.13 * b and category 9
//    (the blur sound) to 0.8 + 0.2 * b, b rising to 1 and falling back.
// FUNCTION: SH3SOUND 0x10008170
void SHSound::Action(float dt)
{
    if (!m_pOwner || !m_pOwner->IsKindOf(0x775ABC28))
        return;
    sObject *owner = m_pOwner;
    if (m_nFrame != g_nSoundFrame) {
        m_nFrame = g_nSoundFrame;
        float v = g_nAmbientEnv == 2 ? 0.7f : 1.0f;
        if (m_pReceiver)
            m_pReceiver->Message(0, (unsigned int)&v, 0);
    }
    m_Listener.world = sCamera::camlist->world;
    if (FLD(sObject *, owner, 0x7FC))
        m_Listener2.world = sCamera::camlist->world;
    if (m_pReceiver2)
        m_pReceiver2->Message(1000, g_nAmbientEnv == 3, 0);
    if (g_nAmbientEnv == 3 && FLD(sObject *, owner, 0x7F8) && FLD(sObject *, owner, 0x7FC)) {
        Transform3D t = FLD(sObject *, owner, 0x7F8)->world;
        float ang[3];
        if (g_bCameraAboveWater) {
            SetLocal(m_Listener.world, m_Listener.world, t);
            m_Listener.world.ToRadAngles(ang, (AxisMode)4);
            m_Listener.world = t;
            m_Listener.world.Rotate(1, ang[0], 1);
            if (FLD(sObject *, owner, 0x7FC)) {
                SetLocal(m_Listener2.world, m_Listener.world, FLD(sObject *, owner, 0x7FC)->world);
                m_Listener2.world.ToRadAngles(ang, (AxisMode)4);
                m_Listener2.world = FLD(sObject *, owner, 0x7FC)->world;
                m_Listener2.world.Rotate(1, ang[0], 1);
            }
        } else if (g_bCameraBelow) {
            m_Listener.world = t;
            m_Listener2.world = FLD(sObject *, owner, 0x7FC)->world;
        } else {
            Transform3D r(false);
            SetLocal(r, sCamera::camlist->world, FLD(sObject *, owner, 0x7FC)->world);
            SetWorld(m_Listener.world, r, t);
        }
    }
    if (!m_bFlag) {
        m_pMgr = (ISoundMgr *)sRuntimeClass::GetRuntimeClass("SoundMgr");
        if (m_pMgr)
            m_pMgr->Load("Data/Sound/SH3.sdl");
        ApplyVolumes(true);     // called with no manager too, as in the original (it tests m_pMgr
                                // itself: no effect then)
        sController *r = (sController *)sRuntimeClass::Create("Receiver", (sRuntimeInstance **)&m_Listener.controllers, 0, 0);
        if (r && &m_Listener)
            r->Assign(&m_Listener, 0, 0);
        m_pReceiver = r;
        r = (sController *)sRuntimeClass::Create("Receiver", (sRuntimeInstance **)&m_Listener2.controllers, 0, 0);
        if (r && &m_Listener2)
            r->Assign(&m_Listener2, 0, 0);
        m_pReceiver2 = r;
        g_pListener = (char *)m_pReceiver;
        m_bFlag = true;
    }
    if (dt == 0.0f) {
        m_fFadeIn = 2.0f;
        g_nShipCount = 0;
        sObject *player = FLD(sObject *, owner, 0x7F8);
        if (player) {
            sController *s = (sController *)sRuntimeClass::Create("SonarCtl", (sRuntimeInstance **)&player->controllers, (unsigned int)m_pOwner, 0);
            if (s) {
                if (player)
                    s->Assign(player, 0, 0);
                s->Reset();
            }
        }
        bool music = g_pSoundIni && g_pSoundIni->GetPrivateProfileYesNo("SOUND", "Music", true);   // no ini: off (original)
        sController *m = (sController *)sRuntimeClass::Create("Music", 0, (unsigned int)m_pOwner, 0);
        if (m)
            m->Reset();
        m_pMusic = m;
        if (music) {
            if (m)
                m->Message(0xB0B19459, 1, 0);
        } else if (m)
            m->Message(0xB0B19459, 0, 0);
        m_pBlur = CreateSoundSource(0, 0, 0, "Effects.Blur", 0, 9, true, false);
    }
    if (m_pMenu) m_pMenu->Action(dt);
    if (m_pMusic) m_pMusic->Action(dt);
    if (m_pBlur) m_pBlur->Action(dt);
    if (m_pMgr) m_pMgr->Action(dt);
    if (m_pReceiver2) m_pReceiver2->Action(dt);
    if (m_pReceiver) m_pReceiver->Action(dt);
    if (m_pMgr && m_fFadeIn > 0.0f) {
        float v;
        if ((m_fFadeIn -= dt) <= 0.0f)
            v = 1.0f;
        else
            v = Clamp(60.0f, 100.0f, 100.0f - m_fFadeIn * 20.0f) * 0.01f;
        MessageAll(m_pOwner, 0x67, (unsigned int)&v, 0);
    }
    if (m_fBlur > 0.0f) {
        float b;
        if (!(m_fBlur < 5.0f))
            b = 5.5f - m_fBlur;
        else if (m_fBlur <= 2.0f)
            b = m_fBlur * 0.5f;
        else
            b = 1.0f;
        if ((m_fBlur -= dt) <= 0.0f) {
            if (m_pBlur)
                m_pBlur->Message(1, 0, 0);
            b = 0;
        }
        if (m_pMgr) {
            float p = 1.0f - b * 0.13f;
            m_pMgr->SetParam(0, p);
            m_pMgr->SetParam(1, p);
            m_pMgr->SetParam(2, p);
            m_pMgr->SetParam(3, p);
            m_pMgr->SetParam(4, p);
            m_pMgr->SetParam(5, p);
            m_pMgr->SetParam(9, b * 0.2f + 0.8f);
            MessageAll(m_pOwner, 8, 0, 0);
            if (m_pMusic)
                m_pMusic->Message(2, 0, 0);
        }
        float v = 100.0f;
        if (m_pBlur)
            m_pBlur->Message(2, (unsigned int)&v, 0);
    }
}

// The game's sound commands (sent by sh3.exe); the music ones are forwarded to SdMusic
// FUNCTION: SH3SOUND 0x100087b0
int SHSound::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case -1:                        // refresh every sound (SoundMgr Action(0))
        if (m_pMgr)
            m_pMgr->Action(0);
        return 0;
    case 0:                         // draw the statistics
        RenderStats();
        return 0;
    case 1:                         // stop all (sound message 7) and free music and blur
        MessageAll(m_pOwner, 7, 0, 0);
        if (m_pMusic) {
            delete m_pMusic; m_pMusic = 0;
        }
        if (m_pBlur) {
            delete m_pBlur; m_pBlur = 0;
        }
        return 0;
    case 2:                         // the game ini (CIniFile *p1)
        g_pSoundIni = (CIniFile *)p1;
        Action(0.001f);
        return 0;
    case 3:                         // music message 1, every sound message 6
        if (m_pMusic)
            m_pMusic->Message(1, 0, 0);
        MessageAll(m_pOwner, 6, 0, 0);
        return 0;
    case 4: {                       // create the interface sounds ("MenuSound")
        sController *m = (sController *)sRuntimeClass::Create("MenuSound", (sRuntimeInstance **)&controllers, 0, 0);
        if (m)
            m->Reset();
        m_pMenu = m;
        return (int)m;
    }
    case 10:                        // set category p1's volume to p2 percent, then refresh everything
        if (m_pMgr)
            m_pMgr->SetVolume(p1, p2);
        if (m_pMusic)
            m_pMusic->Message(2, 0, 0);
        if (m_pMenu)
            m_pMenu->Message(1001, 0, 0);
        MessageAll(m_pOwner, 8, 0, 0);
        return 0;
    case 11:                        // get category p1's volume
        if (m_pMgr)
            return m_pMgr->GetVolume(p1);
        return 100;
    case 12:                        // save the volume options
        ApplyVolumes(false);
        return 0;
    case 100:                       // dive sequence (SdSubCtl message 7, p1: siren)
        if (g_pSubCtl)
            g_pSubCtl->Message(7, p1, 0);
        return 0;
    case 0x6C:
        return (int)m_pMenu;
    case 0x65:                      // hydrophone toggle / on / off
        g_bUseHydrophone = !g_bUseHydrophone;
        return 0;
    case 0x6E:                      // hydrophone on with gain p1 (a float's bits; g_fMusicVolume is SonarCtl's gain)
        g_bUseHydrophone = true;
        *(unsigned int *)&g_fMusicVolume = p1;
        return 0;
    case 0x6D:
        g_bUseHydrophone = false;
        return 0;
    case 0x66:
        if (m_pMusic)
            m_pMusic->Message(0, 0, 0);
        return 0;
    case 0x68:
        if (m_pMusic)
            m_pMusic->Message(3, 0, 0);
        return 0;
    case 0x69:
        if (m_pMusic)
            m_pMusic->Message(4, 0, 0);
        return 0;
    case 0x6A:
        if (m_pMusic)
            m_pMusic->Message(6, 0, 0);
        return 0;
    case 0x6B:
        if (m_pMusic)
            m_pMusic->Message(5, 0, 0);
        return 0;
    case 0x67:                      // start (or prolong) the blur effect
        if (m_fBlur <= 0.0f) {
            SoundPlay(m_pBlur, true, true);
            m_fBlur = 5.5f;
        } else if (m_fBlur < 5.0f)
            m_fBlur = 5.0f;
        return 0;
    case 0x4A342CBD:
        if (m_pReceiver)
            m_pReceiver->Message(0x4A342CBD, p1, p2);
        return 0;
    }
    return 0;
}

template class TRuntime<SHSound, 799621878, sController, sRuntimeClass>;
template <> TRuntime<SHSound, 799621878, sController, sRuntimeClass>::RuntimeClass TRuntime<SHSound, 799621878, sController, sRuntimeClass>::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> TRuntime<SHSound, 799621878, sController, sRuntimeClass>::RuntimeClass TRuntime<SHSound, 799621878, sController, sRuntimeClass>::rtClass{};
#endif

// Header-inline members and compiler-generated functions (bound by content):
// FUNCTION: SH3SOUND 0x10008020
//   TRuntime<SHSound>::GetClassID
// FUNCTION: SH3SOUND 0x10008030
//   TRuntime<SHSound>::IsKindOf
// FUNCTION: SH3SOUND 0x10008060
//   TRuntime<SHSound>::GetRuntimeClass
// FUNCTION: SH3SOUND 0x10008070
//   TRuntime<SHSound>::RuntimeClass scalar deleting destructor
// FUNCTION: SH3SOUND 0x10008b30
//   TRuntime<SHSound>::RuntimeClass::CreateInstance
// FUNCTION: SH3SOUND 0x10008b70
//   SHSound scalar deleting destructor
// FUNCTION: SH3SOUND 0x10008b90
//   TRuntime<SHSound>::Clone
// FUNCTION: SH3SOUND 0x10008bc0
//   SHSound copy constructor (implicit)
// FUNCTION: SH3SOUND 0x1000a050
//   dynamic initializer ($E2)
