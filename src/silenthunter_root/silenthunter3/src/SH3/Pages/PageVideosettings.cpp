#include "StdAfx.h"  // PageVideosettings.cpp -- the "Page Videosettings" menu page (0x471ad0-0x472370).
// TU and class names reconstructed.
// ORDINAL PIN (not original source; decomp-guide.md "Ordinal pins"; emits nothing): Message 0x471cd0's tie depends
// only on the ordinals of its 9 literals, so they are pinned here, before all headers; header edits cannot move it.
// Typedef count window (2026-11-10, /Yu): 1-2, 4-6, 36, 54..59, 61..63 match; 56 = middle of 54..59.  TU_MAP_465a00-473d00.md.
typedef int VsOrdPin0,VsOrdPin1,VsOrdPin2,VsOrdPin3,VsOrdPin4,VsOrdPin5,VsOrdPin6,VsOrdPin7,VsOrdPin8,VsOrdPin9,VsOrdPin10,VsOrdPin11,VsOrdPin12,VsOrdPin13,VsOrdPin14,VsOrdPin15,VsOrdPin16,VsOrdPin17,VsOrdPin18,VsOrdPin19,VsOrdPin20,VsOrdPin21,VsOrdPin22,VsOrdPin23,VsOrdPin24,VsOrdPin25,VsOrdPin26,VsOrdPin27,VsOrdPin28,VsOrdPin29,VsOrdPin30,VsOrdPin31,VsOrdPin32,VsOrdPin33,VsOrdPin34,VsOrdPin35,VsOrdPin36,VsOrdPin37,VsOrdPin38,VsOrdPin39,VsOrdPin40,VsOrdPin41,VsOrdPin42,VsOrdPin43,VsOrdPin44,VsOrdPin45,VsOrdPin46,VsOrdPin47,VsOrdPin48,VsOrdPin49,VsOrdPin50,VsOrdPin51,VsOrdPin52,VsOrdPin53,VsOrdPin54,VsOrdPin55; inline void VsLiteralPin(const char** p) { p[0] = "Settings"; p[1] = "SETTINGS"; p[2] = "EventCamera"; p[3] = "VIDEO"; p[4] = "FullScreen"; p[5] = "Synchronized"; p[6] = "TextureResolutionHigh"; p[7] = "ParticleDensity"; p[8] = "%d"; }
#include "PagesE_ext.h"
#include "PageMessage.h"
#include "../../FileManager/FileManager.h"
#include "../../Utils/Utils.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md): SHOW_GAME_TITLE (PagesE_ext.h)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_LW(v)                           v
#endif
#line 11

extern CPageMessage* g_pExitPrompt_r3;  // Game.cpp, 0x54499c
extern CIniFile g_MainCfg;              // Main.cpp, 0x544698
extern int g_gameMode;                  // 0x5fd914 (name from game/gameinfo.cpp)
// The video settings (game library .data, owner unknown; names reconstructed).
extern bool g_FullScreen;               // 0x541c5c  [VIDEO] FullScreen
extern bool g_Synchronized;             // 0x541c5d  [VIDEO] Synchronized
extern bool g_EventCamera;              // 0x541c5e  [SETTINGS] EventCamera
extern bool g_TextureResHigh;           // 0x541c64  [VIDEO] TextureResolutionHigh
extern float g_ParticleDensity;         // 0x541c68  [VIDEO] ParticleDensity

class CPageVideosettings : public MenuPage {
public:
    CPageVideosettings(MenuItem* parent, const char* name);
    virtual ~CPageVideosettings() {} virtual void Refresh();   // == CPageSettingsMenu::Refresh (0x451f30) (ICF)
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void SaveScrollOrigin();

    MenuItem* m_title;                  // +0x108  0x1d000003
    MenuItem* m_10c;                    // +0x10c  0x1d000004
    char m_titleText[0x100];            // +0x110
    MenuCheckBox* m_eventCamera;        // +0x210  0x1d000020
    MenuCheckBox* m_fullScreen;         // +0x214  0x1d000022
    MenuCheckBox* m_synchronized;       // +0x218  0x1d000021
    MenuCheckBox* m_textureResHigh;     // +0x21c  0x1d000001
    MenuItem* m_backButton;             // +0x220  0x1d00001c
    MenuItem* m_backHighlight;          // +0x224  0x1d00001d
    MenuItem* m_228;                    // +0x228  0x1d000002
    MenuItem* m_22c;                    // +0x22c  0x1d000005
    MenuSlider* m_density;              // +0x230  0x1d000006
    MenuItem* m_densityLabel;           // +0x234  0x1d00000c
    char m_densityText[0x14];           // +0x238
    bool m_eventCameraOn;               // +0x24c
    bool m_fullScreenOn;                // +0x24d
    bool m_synchronizedOn;              // +0x24e
    bool m_textureResHighOn;            // +0x24f
    int _250;
    int m_densityValue;                 // +0x254
};

// FUNCTION: SH3 0x00471ad0
CPageVideosettings::CPageVideosettings(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x1d000000)
{
    m_escPage = 0x6c000000;
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x00471b20
void CPageVideosettings::SaveScrollOrigin()
{
    m_backButton = FindByID(0x1d00001c, NULL, false);
    m_backHighlight = FindByID(0x1d00001d, NULL, false);
    m_backHighlight->m_state = 0;
    m_textureResHigh = (MenuCheckBox*)FindByID(0x1d000001, NULL, false);
    m_title = FindByID(0x1d000003, NULL, false);
    m_10c = FindByID(0x1d000004, NULL, false);
    m_eventCamera = (MenuCheckBox*)FindByID(0x1d000020, NULL, false);
    m_fullScreen = (MenuCheckBox*)FindByID(0x1d000022, NULL, false);
    m_synchronized = (MenuCheckBox*)FindByID(0x1d000021, NULL, false);
    m_228 = FindByID(0x1d000002, NULL, false);
    m_22c = FindByID(0x1d000005, NULL, false);
    m_228->m_state = 0;
    m_22c->m_state = 0;
    m_density = (MenuSlider*)FindByID(0x1d000006, NULL, false);
    m_densityLabel = FindByID(0x1d00000c, NULL, false);
    m_densityText[0] = 0;
    m_densityLabel->m_text = m_densityText;
    LinkMenuItemsV(4, true, m_eventCamera, m_synchronized, m_fullScreen, m_backButton);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00471c90 CPageVideosettings::`scalar deleting destructor'

// The video options: event camera, full screen, vertical sync ("Synchronized"), high texture
// resolution and the particle density slider.  Changes are only applied by the apply button
// (with confirmation): they are written to main.cfg ([SETTINGS] EventCamera, [VIDEO]
// FullScreen / Synchronized / TextureResolutionHigh / ParticleDensity); if any of the four
// video options changed, an information box is shown (string 0x775 for one change, 0x776 for
// several) -- these options are read at start-up (Main.cpp), so they take effect next time.
// FUNCTION: SH3 0x00471cd0
int CPageVideosettings::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("Settings", msg, id, p);
    switch (msg) {
    case 0xaaaa0005:                    // BUTTON_CHECKED
        switch (id - 0x1d000020) {
        case 0:
            m_eventCameraOn = m_eventCamera->m_checked ? true : false;
            break;
        case 1:
            m_synchronizedOn = m_synchronized->m_checked ? true : false;
            break;
        case 2:
            m_fullScreenOn = m_fullScreen->m_checked ? true : false;
            break;
        default:
            if (id - 0x1d000001 == 0)
                m_textureResHighOn = m_textureResHigh->m_checked ? true : false;
            break;
        }
        break;
    case 0xaaaa0004:                    // BUTTON_RELEASED
        switch (id) {
        case 0x1d00001c:                // back
            if (g_gameMode == 1 || g_gameMode == 7)
                Open(0x05000000, 0.1f);
            else
                Open(0x6c000000, 0.1f);
            break;
        case 0x1d000023: {              // apply
            if (g_pExitPrompt_r3->Ask(NULL, MenuStr(0x3b), 1) == 1)
                return MenuGroup::Message(msg, id, p);
            g_EventCamera = m_eventCameraOn;
            int changes = (g_ParticleDensity != m_densityValue) + (g_FullScreen != m_fullScreenOn)
                + (g_Synchronized != m_synchronizedOn) + (g_TextureResHigh != m_textureResHighOn);
            if (changes)
                g_pExitPrompt_r3->ShowOK(NULL, g_MenuStrings.GetString(0x775 + (changes != 1)));
            g_FullScreen = m_fullScreenOn;
            g_Synchronized = m_synchronizedOn;
            g_TextureResHigh = m_textureResHighOn;
            g_ParticleDensity = (float)m_densityValue;
            GetGameplaySettings()->SaveCurrentSettings();
            g_MainCfg.SetPrivateProfileYesNo("SETTINGS", "EventCamera", g_EventCamera, NULL);
            g_MainCfg.SetPrivateProfileYesNo("VIDEO", "FullScreen", g_FullScreen, NULL);
            g_MainCfg.SetPrivateProfileYesNo("VIDEO", "Synchronized", g_Synchronized, NULL);
            g_MainCfg.SetPrivateProfileYesNo("VIDEO", "TextureResolutionHigh", g_TextureResHigh, NULL);
            g_MainCfg.SetPrivateProfileFloat("VIDEO", "ParticleDensity", g_ParticleDensity, NULL);
            break;
        }
        }
        break;
    case 0xaaaa0006:                    // SLIDER_UPDATE
        if (id == 0x1d000006)
            sprintf(m_densityText, "%d", m_densityValue = m_density->m_100);
        break;
    case 0xaaaa0002:                    // FOCUS_RECEIVED
        if (id - 0x1d00001c == 0) {
            m_backHighlight->m_state = 1;
            float x, y;
            m_backButton->GetAbsPos(&x, &y);
            m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
        } else if (id - 0x1d000029 == 0)
            m_backHighlight->m_state = 0;
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// Every frame (even while hidden): without the event camera option the NoEventCamera realism
// switch (GameplaySettings +0x30, m_bSwitch[12]) is forced on and the unnamed flag at +0x94 set;
// with it, the +0x94 flag is cleared.
// FUNCTION: SH3 0x00472100
void CPageVideosettings::Action(float dt)
{
    if (!g_EventCamera) {
        *(int*)((char*)GetGameplaySettings() + 0x30) = 1;
        *(bool*)((char*)GetGameplaySettings() + 0x94) = true;
    } else
        *(bool*)((char*)GetGameplaySettings() + 0x94) = false;
    if (m_state == 1) {
        int rank = g_PlayerRank + 0xa0;
        sprintf(m_titleText, "%s: %s", MenuStr(rank), g_PlayerName);
        m_title->MenuText::SetText(m_titleText);
        MenuPage::Action(dt);
    }
}

// FUNCTION: SH3 0x00472190 (SHOW_GAME_TITLE: width as one expression, the 0x10c store before the title read)
void CPageVideosettings::ResetAlpha()
{
    MenuPage::ResetAlpha();
    m_eventCamera->m_checked = g_EventCamera;
    m_eventCameraOn = g_EventCamera;
    m_fullScreen->m_checked = g_FullScreen;
    m_fullScreenOn = g_FullScreen;
    m_synchronized->m_checked = g_Synchronized;
    m_synchronizedOn = g_Synchronized;
    m_backHighlight->m_state = 0;
    m_textureResHigh->m_checked = g_TextureResHigh;
    m_textureResHighOn = g_TextureResHigh;
    sprintf(m_densityText, "%d", m_densityValue = (int)g_ParticleDensity);
    m_density->m_100 = m_densityValue;
    SHOW_GAME_TITLE();
    int rank = g_PlayerRank + 0xa0;
    sprintf(m_titleText, "%s: %s", g_MenuStrings.GetString(rank), g_PlayerName);
    m_title->MenuText::SetText(m_titleText);
    Show(true, 0.1f, true);
}

// Folded (ICF) with CPageSettingsMenu::Refresh (0x451f30): the vftable slot points there.
void CPageVideosettings::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.1f, true);
}
