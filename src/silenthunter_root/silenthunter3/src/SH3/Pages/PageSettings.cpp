#include "StdAfx.h"  // PageSettings.cpp -- the "Page settings" menu page (language settings, 0x4532d0-0x453b60).
// TU and class names reconstructed.
#include "PagesE_ext.h"   // not PagesD_ext.h: its <math.h> after the PCH compiles the PCH operators first (TU_MAP "PCH users, 2026-11-10")
#include "PageSettings.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_LW(v)                           v
#endif
#include "../../Stability/Stability.h"   // (in front of #line 5: no line moves)
#line 5
MenuItem* CreateMenuButton(MenuItem* parent, unsigned id, int strIndex);   void SetTextLanguage(int lang);   // PagesD_ext.h (0x4966d0, 0x440cb0)
MenuItem* CreateMenuText(MenuItem* parent, unsigned id, char* text);   MenuItem* CreateMenuTextID(MenuItem* parent, unsigned id, int strIndex);   // (0x4968c0, 0x496930)
// The career object reached through g_pGame->m_sim (layout from sh3.exe).
// (CCareer: ../GameShared.h)
extern bool g_5449b4;   // 0x5449b4 (PagesD_ext.h)


inline CCareer* CareerD()
{
    return *(CCareer**)((char*)g_pGame->m_sim + 0x83c);
}

// FUNCTION: SH3 0x004532d0
CPageSettings::CPageSettings(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x6c000000)
{
    m_escPage = 0x63000000;
    m_closeOnFadeOut = true;
    m_210 = 0;
    CareerD()->m_281834 = 0;
    if (!g_5449b4) {
        m_title = CreateMenuText(this, 0x6c000003, "");
        m_title->MoveTo(0, 760.0f, 456.0f, 30.0f, 0);
        m_subtitle = CreateMenuTextID(this, 0x6c000004, 7);
        m_subtitle->MoveTo(830.0f, 755.0f, 192.0f, 32.0f, 0);
        ColorToQuat(0xe26522ff, *(Quat*)m_subtitle->m_tint, true);
        m_logo = CreateMenuButton(this, 0x6c000023, 0xc);
        m_logo->MoveTo(88.0f, 150.0f, 64.0f, 64.0f, 0);
        ((MenuButton*)m_logo)->m_124 = 13;
        m_logo->m_state = 0;
    }
}

// FUNCTION: SH3 0x00453420
void CPageSettings::SaveScrollOrigin()
{
    m_backButton = FindByID(0x6c00001c, NULL, false);
    m_backHighlight = FindByID(0x6c00001d, NULL, false);
    STAB_DO(if (m_backHighlight) m_backHighlight->m_state = 0) STAB_ORIG(m_backHighlight->m_state = 0)   // GB-15
    m_textLang = (MenuListBox*)FindByID(0x6c000005, NULL, false);
    m_voiceLang = (MenuListBox*)FindByID(0x6c000008, NULL, false);
    m_subLang = (MenuListBox*)FindByID(0x6c00000c, NULL, false);
    MenuControl* c = (MenuControl*)FindByID(0x6c000002, NULL, false);
    if (c)
        c->m_focusable = 0;
    c = (MenuControl*)FindByID(0x6c000001, NULL, false);
    if (c)
        c->m_focusable = 0;
    c = (MenuControl*)FindByID(0x6c00000b, NULL, false);
    if (c)
        c->m_focusable = 0;
    m_title = FindByID(0x6c000003, NULL, false);
    m_subtitle = FindByID(0x6c000004, NULL, false);
    m_logo = FindByID(0x6c000023, NULL, false);
    m_22c = FindByID(0x6c000024, NULL, false);
    m_230 = FindByID(0x6c00000a, NULL, false);
    STAB_DO(if (m_logo) ((MenuButton*)m_logo)->m_124 = 13) STAB_ORIG(((MenuButton*)m_logo)->m_124 = 13)   // GB-15
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00453560
void CPageSettings::Refresh()
{
    STAB_DO(if (m_textLang) m_textLang->Clear()) STAB_ORIG(m_textLang->Clear())   // GB-15
    STAB_DO(if (m_voiceLang) m_voiceLang->Clear()) STAB_ORIG(m_voiceLang->Clear())
    STAB_DO(if (m_subLang) m_subLang->Clear()) STAB_ORIG(m_subLang->Clear())
    MenuPage::Refresh();
    Show(false, 0.1f, true);
}

// Scalar deleting destructor (the destructor is implicit):
// FUNCTION: SH3 0x004535b0 CPageSettings::`scalar deleting destructor'

// List selections are only remembered (m_lang); the accept button 0x6c000023 asks for
// confirmation, then applies voices, texts (reloading the menu strings when changed) and the
// keyboard layout (also given to the command system), and returns to the main menu.
// 0x6c000024 / 0x6c00000a open the audio / video settings with this page as their Escape target.
// FUNCTION: SH3 0x004535f0
int CPageSettings::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("Settings", msg, id, p);
    switch (msg) {
    case LISTBOX_CURRENT_SELECTION_CHANGED:
        switch (id) {
        case 0x6c000005:
            m_lang[0] = p;
            break;
        case 0x6c000008:
            m_lang[1] = p;
            break;
        case 0x6c00000c:
            m_lang[2] = p;
            break;
        }
        break;
    case BUTTON_RELEASED:
        switch (id) {
        case 0x6c000023: {
            if (g_pExitPrompt_r3->Ask(0, MenuStr(0x3b), 1) == 1)
                return MenuGroup::Message(msg, id, p);
            SetLanguage(1, m_lang[1]);
            int lang = m_lang[0];
            if (lang != GetLanguage(0)) {
                SetLanguage(0, lang);
                SetTextLanguage(GetLanguage(0));
            }
            SetLanguage(2, m_lang[2]);
            SH3Commands::SetLanguage(m_lang[2]);
            Open(0x63000000, 0.1f);
            break;
        }
        case 0x6c000024:
            ((MenuPage*)GetGameObject(0x6d000000))->m_escPage = 0x6c000000;
            Open(0x6d000000, 0.1f);
            break;
        case 0x6c00000a:
            ((MenuPage*)GetGameObject(0x1d000000))->m_escPage = 0x6c000000;
            Open(0x1d000000, 0.1f);
            break;
        case 0x6c00001c:
            Open(0x63000000, 0.1f);
            break;
        }
        break;
    case FOCUS_RECEIVED:
        if (id - 0x6c00001c == 0) {
            m_backHighlight->m_state = 1;
            float x, y;
            m_backButton->GetAbsPos(&x, &y);
            m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
        } else if (id - 0x6c000029 == 0)
            m_backHighlight->m_state = 0;
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// FUNCTION: SH3 0x004538e0
void CPageSettings::Action(float dt)
{
    if (m_state == 1) {
        int rank = g_PlayerRank + 0xa0;
        sprintf(m_titleText, "%s: %s", MenuStr(rank), g_PlayerName);
        m_title->MenuText::SetText(m_titleText);
        MenuPage::Action(dt);
    }
}

// FUNCTION: SH3 0x00453940 (title-bar width: one expression, the font read for each call)
void CPageSettings::ResetAlpha()
{
    MenuPage::ResetAlpha();
    m_backHighlight->m_state = 0;
    m_lang[0] = GetLanguage(0);
    m_lang[1] = GetLanguage(1);
    m_lang[2] = GetLanguage(2);
    MenuPage* game = (MenuPage*)FindGameObjectL(0x62000000);
    MenuItem** gameTitle = (MenuItem**)((char*)game + 0x108);
    (*gameTitle)->MoveTo(MOD_LW(1024.0f), 50.0f, 0, 32.0f, 0);   // (modernization build: the layout's right edge)
    (*gameTitle)->m_state = 1;
    MenuItem* t = *gameTitle;
    *(int*)((char*)game + 0x10c) = 0;
    float w = (float)(((MenuFontMetrics*)t->m_font)->GetTextWidth(t->m_text, 1.0f)
                      - ((MenuFontMetrics*)t->m_font)->GetTextWidth(t->m_text + 1, 1.0f));
    (*gameTitle)->MoveTo(MOD_LW(1024.0f) - w, 50.0f, w, 32.0f, 0.16f);
    int rank = g_PlayerRank + 0xa0;
    sprintf(m_titleText, "%s: %s", g_MenuStrings.GetString(rank), g_PlayerName);
    m_title->MenuText::SetText(m_titleText);
    CIniFile ini("data/cfg/Localization.cfg", false);
    int n = ini.GetPrivateProfileInt("NbLang", "Nb", 0);
    for (int i = 0; i < n; i++) {
        m_textLang->AddItemID(i + 0x76d);
        m_voiceLang->AddItemID(i + 0x74f);
        m_subLang->AddItemID(i + 0x759);
    }
    m_textLang->m_sel = GetLanguage(0);
    m_voiceLang->m_sel = GetLanguage(1);
    m_subLang->m_sel = GetLanguage(2);
    Show(true, 0.1f, true);
}
