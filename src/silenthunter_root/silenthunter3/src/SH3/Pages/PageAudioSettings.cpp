// PageAudioSettings.cpp -- the "Page audio settings" menu page (0x453b60-0x4543d0): four
// volume knobs (angles -140..140 degrees) and the music check box.
// TU and class names reconstructed.
#include "PagesD_ext.h"
#include "PageAudioSettings.h"

extern bool g_Music;                   // 0x541c5a  music on (Game.cpp declares it unsigned char: request bool)
extern int g_gameMode; inline sVirtual* GameSound();   // 0x5fd914  game mode; GameSound: FITTED (emission order), defined behind Refresh
extern CIniFile g_MainCfg;              // Main.cpp, 0x544698


// FUNCTION: SH3 0x00453b60
CPageAudioSettings::CPageAudioSettings(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x6d000000)
{
    for (int i = 0; i < 4; i++) {
        m_knobs[i] = NULL;
        strcpy(m_volText[i], "0");
    }
    m_escPage = 0x6c000000;
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x00453be0
void CPageAudioSettings::SaveScrollOrigin()
{
    MenuGroup::SaveScrollOrigin();
    m_backButton = FindByID(0x6d00001c, NULL, false);
    m_backHighlight = FindByID(0x6d00001d, NULL, false);
    m_backHighlight->m_state = 0;
    for (int i = 0; i < 4; i++) {
        m_knobs[i] = (MenuStatBmpArray*)FindByID(0x6d010001 + i * 0x10000, NULL, false);
        MenuItem* text = FindByID(0x6d010004 + i * 0x10000, NULL, false);
        if (text)
            text->SetText(m_volText[i]);
    }
    m_music = (MenuCheckBox*)FindByID(0x6d000022, NULL, false);
    m_apply = FindByID(0x6d000010, NULL, false);
    LinkMenuItemsV(2, true, m_apply, m_backButton);
}

// FUNCTION: SH3 0x00453cc0
void CPageAudioSettings::SetVolume(sVirtual* sound, int which, int volume)
{
    if (!sound)
        return;
    switch (which) {
    case 0:
        sound->Message(10, 0xff, volume);
        break;
    case 1:
        sound->Message(10, 0, volume);
        break;
    case 3:
        sound->Message(10, 3, volume);
        break;
    case 2:
        sound->Message(10, 4, volume);
        break;
    }
}

// Scalar deleting destructor:
// FUNCTION: SH3 0x00453d40 CPageAudioSettings::`scalar deleting destructor'

// Volume <-> knob angle.  Volumes are 20..100 (shown as volume - 100 dB, i.e. -80..0 dB); the
// knob turns from -140 to +140 degrees (+-2.4434609 rad) linearly in amplitude:
//   angle = 280 deg * (1.0101 * (10^((volume - 100) / 20) - 0.01)) - 140 deg,
// and AngleToVolume is its inverse.
// FUNCTION: SH3 0x00453d80
static float VolumeToAngle(int volume)
{
    if (volume < 20)
        volume = 20;
    else if (volume > 100)
        volume = 100;
    return (float)(4.8869219f * (1.010101f * (pow(10.0f, (volume - 100) * 0.050000001f) - 0.0099999998f)) - 2.4434609f);
}

// FUNCTION: SH3 0x00453dd0
static int AngleToVolume(float angle)
{
    if (angle < -2.4434609f)
        angle = -2.4434609f;
    else if (angle > 2.4434609f)
        angle = 2.4434609f;
    return 100 - (int)(log10(0.99000001f * ((angle - -2.4434609f) * 0.20462778f) + 0.0099999998f) * -20.0f);
}

// FUNCTION: SH3 0x00453e40
void CPageAudioSettings::ResetAlpha()
{
    if (g_pGame->m_sound) {
        m_knobs[0]->m_angle = VolumeToAngle(g_pGame->m_sound->Message(11, 0xff, 0));
        m_angle[0] = m_knobs[0]->m_angle;
        m_knobs[1]->m_angle = VolumeToAngle(g_pGame->m_sound->Message(11, 0, 0));
        m_angle[1] = m_knobs[1]->m_angle;
        m_knobs[2]->m_angle = VolumeToAngle(g_pGame->m_sound->Message(11, 4, 0));
        m_angle[2] = m_knobs[2]->m_angle;
        m_knobs[3]->m_angle = VolumeToAngle(g_pGame->m_sound->Message(11, 3, 0));
        m_angle[3] = m_knobs[3]->m_angle;
    }
    m_backHighlight->m_state = 0;
    m_music->m_checked = g_Music;
    m_musicOn = g_Music;
    MenuPage::ResetAlpha();
    Show(true, 0.1f, true);
}

// FUNCTION: SH3 0x00453f80
void CPageAudioSettings::Refresh()
{
    sVirtual* snd = GameSound();
    if (snd)
        snd->Message(12, 0, 0);
    if (g_gameMode == 1 || g_gameMode == 7)
        m_escPage = 0x5000000;
    else
        m_escPage = 0x6c000000;
    MenuPage::Refresh();
    Show(false, 0.1f, true);
}
inline sVirtual* GameSound() { return g_pGame->m_sound; }   // FITTED (emission order): an inline defined behind its user defers Refresh into the end phase, behind ResetAlpha as in sh3.exe (0x453f80); same code
// FUNCTION: SH3 0x00453fe0
void CPageAudioSettings::Action(float dt)
{
    if (m_state == 1) {
        MenuPage::Action(dt);
        for (int i = 0; i < 4; i++) {
            if (m_knobs[i])
                sprintf(m_volText[i], "%ddb", AngleToVolume(m_knobs[i]->m_angle) - 100);
        }
    }
}

// Dragging a knob (BUTTON_PRESSED on it) follows the mouse within +-140 degrees; nothing is
// applied until the apply button 0x6d000010 (with confirmation): then the volumes are set, the
// music switch is stored in main.cfg [SOUND] Music and sent to the menu sound sink.  Back /
// apply return to the career settings menu in game modes 1 and 7, else to the settings page.
// FUNCTION: SH3 0x00454050
int CPageAudioSettings::Message(int msg, unsigned int id, unsigned int p)
{
    switch (msg) {
    case BUTTON_PRESSED: {
        int i;
        switch (id) {
        case 0x6d010001: i = 0; break;
        case 0x6d020001: i = 1; break;
        case 0x6d030001: i = 2; break;
        case 0x6d040001: i = 3; break;
        default: goto done;
        }
        if (m_knobs[i] && m_knobs[i]->HitTest(&m_angle[i], (float)g_MenuInput.m_mouseX,
                                              (float)g_MenuInput.m_mouseY, 8.0f, true)) {
            m_knobs[i]->m_angle = __max(-2.4434609f, __min(2.4434609f, m_angle[i]));
        }
        break;
    }
    case BUTTON_CHECKED:
        // One id: sh3.exe tests it as `lea edx,[ebp-0x6d000022] / test edx,edx`, the
        // `id - X == 0` form (SH3/Pages/WORKER_RULES.md idioms); a single-case switch
        // compiles to `cmp ebp, imm`.
        if (id - 0x6d000022 == 0)
            m_musicOn = m_music->m_checked != 0;

        
        break;
    case BUTTON_RELEASED:
        switch (id) {
        case 0x6d00001c:
            if (g_gameMode == 1 || g_gameMode == 7) {
                Open(0x5000000, 0.1f);
                break;
            }
            Open(0x6c000000, 0.1f);
            break;
        case 0x6d000010: {
            if (g_pExitPrompt_r3->Ask(0, g_MenuStrings.GetString(0x3b), 1) == 1)
                return MenuGroup::Message(msg, id, p);
            for (int i = 0; i < 4; i++) {
                m_knobs[i]->m_angle = __max(-2.4434609f, __min(2.4434609f, m_angle[i]));
                SetVolume(g_pGame->m_sound, i, AngleToVolume(m_knobs[i]->m_angle));
            }
            g_Music = m_musicOn;
            g_MainCfg.SetPrivateProfileYesNo("SOUND", "Music", g_Music, 0);
            if (g_MenuEventSink) {
                g_MenuEventSink->Message(0xf2024d29, m_musicOn, 0);
                g_MenuEventSink->Message(1000, 0, 1);
            }
            // The page is left as in the back case; the code is written out a second time (c2 merges the two
            // copies late, behind the block layout, which is why back lies in front of apply in sh3.exe).
            if (g_gameMode == 1 || g_gameMode == 7) {
                Open(0x5000000, 0.1f);
                break;
            }
            Open(0x6c000000, 0.1f);
            break;
        }
        }
        break;
    case FOCUS_RECEIVED:
        if (id - 0x6d00001c == 0) {
            m_backHighlight->m_state = 1;
            float x, y;
            m_backButton->GetAbsPos(&x, &y);
            m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
        } else if (id - 0x6d000020 == 0)
            m_backHighlight->m_state = 0;
        break;
    }
done:
    return MenuGroup::Message(msg, id, p);
}

// Folded (ICF) with CPageTDC::Draw (0x47fab0): the vftable slot points there.
void CPageAudioSettings::Draw(void* cam)
{
    if (m_state == 1)
        MenuGroup::Draw(cam);
}
