// SdMenu.cpp - "MenuSound": the interface sounds (menu music, clicks, periscope, TDC) of SH3Sound.act (file name not attested: no __FILE__ of its own; between SdDetect.obj and SdMusic.obj by the code, .data and .bss order).  The game plays them with Message(1000, index, play), finds an index by name with Message(0xB24B5D19, name) and mutes the music with Message(0xF2024D29, on).
#include "SdCommon.h"
#include "../Stability/Stability.h"
// The sound identifiers by index (the index is what the game passes; "" = unused slot)
char g_aszMenuSounds[35][64] = {
    "Menu.Music.Track1", "", "Menu.Click", "Menu.Periscope.RotClickUp", "Menu.Periscope.RotClickDn",
    "Menu.Periscope.RotClickTorp", "Menu.Periscope.Move", "Menu.Periscope.Chrono", "Menu.Periscope.Fire",
    "Menu.Arrows_Up-Down", "Menu.Arrows_Left-Right", "Menu.OutLine", "Menu.Click", "Menu.Check_ON",
    "Menu.Check_OFF", "Menu.Snd_Mute", "Menu.Snd_UnMute", "Menu.TypeWriter", "Menu.Scroll", "Menu.Back",
    "Menu.Confirm", "Menu.Echolot_ping", "Menu.TDC.AngleOnBow", "Menu.TDC.Bearing", "Menu.TDC.Off",
    "Menu.TDC.On", "Menu.TDC.Pistol_I", "Menu.TDC.Pistol_M", "Menu.TDC.Range", "Menu.TDC.Speed",
    "Menu.TDC.Speed_F", "Menu.TDC.Speed_M", "Menu.TDC.Speed_S", "Menu.TDC.TorpedoSalvo_S", "Menu.TDC.TorpedoSalvo_T",
};
int g_anSubDistances[4] = { 10, 100, 150, 200 };     // used by SdSubCtl.cpp: depths (m) of the hull-creak bands

void PlaySoundSource(SoundSource *s, bool play, bool update);   // SHSound.cpp

struct MenuSounds
{
    int          m_nCount;          // 0x23
    SoundSource *m_pSound[35];
    MenuSounds();
};

class SdMenu : public TRuntime<SdMenu, 45599138, sController, sRuntimeClass>
{
public:
    MenuSounds m_Sounds;            // +0x48
    bool       m_bMusic;            // +0xD8  menu music allowed (Message 0xF2024D29)

    SdMenu(sRuntimeInstance **list, sObject *owner) : TRuntime<SdMenu, 45599138, sController, sRuntimeClass>(list, owner) { m_bMusic = true; }
    virtual ~SdMenu();
    virtual void Action(float dt);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
};

template <> inline TRuntime<SdMenu, 45599138, sController, sRuntimeClass>::RuntimeClass::RuntimeClass()
    : sRuntimeClass("MenuSound", 0, (RuntimeCategory)0) {}

// FUNCTION: SH3SOUND 0x10003660
MenuSounds::MenuSounds()
{
    m_nCount = 35;
    for (int i = 0; i < 35; i++)
        m_pSound[i] = 0;
}

// FUNCTION: SH3SOUND 0x100036e0
SdMenu::~SdMenu()
{
    for (int i = 0; i < 35; i++)
        if (m_Sounds.m_pSound[i])
            delete m_Sounds.m_pSound[i];
}

// First update: creates every sound (2D, category FXMAIN; the music track 0 in category MUSIC and
// exempt from the global pause and the time-compression check); then only the music is updated
// FUNCTION: SH3SOUND 0x10003710
void SdMenu::Action(float dt)
{
    if (!m_bFlag) {
        for (int i = 0; i < 35; i++) {
            if (g_aszMenuSounds[i][0]) {
                SoundSource *s = CreateSoundSource(0, 0, 0, g_aszMenuSounds[i], 0, i <= 0 ? 0 : 4, true, false);
                STAB_DO(if (!s) continue) if (i == 0) {     // GE-11: no "SoundSource" class (Sound.act not loaded): the slot stays NULL
                    FLD(bool, s, 0x29A) = false;
                    FLD(bool, s, 0x299) = false;
                }
                s->Action(-1.0f);
                m_Sounds.m_pSound[i] = s;
            }
        }
        m_bFlag = true;
    }
    sRefTarget::Action(dt);
    if (m_Sounds.m_pSound[0])
        m_Sounds.m_pSound[0]->Action(dt);
}

// FUNCTION: SH3SOUND 0x100037a0
int SdMenu::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (!m_bFlag)
        Action(0);
    switch (msg) {
    case 0xF2024D29:
        m_bMusic = p1 != 0;
        if (!m_bMusic)
            PlaySoundSource(m_Sounds.m_pSound[0], 0, true);
        return 0;
    case 0xB24B5D19: {
        for (int i = 0; i < 35; i++)
            if (!strcmpi((char *)p1, g_aszMenuSounds[i]))
                return i;
        return -1;
    }
    case 1:
        return 0;
    case 1000:                      // play (p2) / stop sound p1; the music (0) only when allowed
        if (m_bMusic || p1)
            PlaySoundSource(m_Sounds.m_pSound[p1], p2 != 0, true);
        break;
    case 1001: {                    // volumes changed: every sound re-reads its category volume
        SoundSource **s = m_Sounds.m_pSound;
        for (int i = 35; i; i--, s++)
            if (*s)
                (*s)->Message(8, 0, 0);
        return 0;
    }
    }
    return 0;
}

template class TRuntime<SdMenu, 45599138, sController, sRuntimeClass>;
template <> TRuntime<SdMenu, 45599138, sController, sRuntimeClass>::RuntimeClass TRuntime<SdMenu, 45599138, sController, sRuntimeClass>::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> TRuntime<SdMenu, 45599138, sController, sRuntimeClass>::RuntimeClass TRuntime<SdMenu, 45599138, sController, sRuntimeClass>::rtClass{};
#endif

// Header-inline members and compiler-generated functions (bound by content):
// FUNCTION: SH3SOUND 0x10003610
//   TRuntime<SdMenu>::IsKindOf
// FUNCTION: SH3SOUND 0x10003640
//   TRuntime<SdMenu>::GetRuntimeClass
// FUNCTION: SH3SOUND 0x10003650
//   TRuntime<SdMenu>::GetClassID
// FUNCTION: SH3SOUND 0x100038b0
//   TRuntime<SdMenu>::RuntimeClass::CreateInstance (TRuntime.h line 38)
// FUNCTION: SH3SOUND 0x10003930
//   SdMenu scalar deleting destructor
// FUNCTION: SH3SOUND 0x10003950
//   TRuntime<SdMenu>::Clone (TRuntime.h line 28)
// FUNCTION: SH3SOUND 0x10003980
//   SdMenu copy constructor (implicit)
// FUNCTION: SH3SOUND 0x10009f00
//   dynamic initializer ($E1)
