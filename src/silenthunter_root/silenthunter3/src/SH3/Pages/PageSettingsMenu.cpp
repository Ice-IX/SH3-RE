#include "StdAfx.h"  // PageSettingsMenu.cpp -- "Page settings menu" (id 0x05000000).
// TU name reconstructed; code 0x451c80-0x4520cf, .rdata 0x5218cc-0x52197f.
#include "PageSettingsMenu.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_LW(v)                           v
#endif
#include "../../Stability/Stability.h"   // (in front of #line 4: no line moves)
#line 4

// FUNCTION: SH3 0x00451c80
CPageSettingsMenu::CPageSettingsMenu(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x05000000)
{
    m_escPage = 0x04000000;
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x00451cd0
void CPageSettingsMenu::SaveScrollOrigin()
{
    m_back = FindByID(0x500001c, 0, 0);
    m_highlight = FindByID(0x500001d, 0, 0);
    STAB_DO(if (m_highlight) m_highlight->m_state = 0) STAB_ORIG(m_highlight->m_state = 0)   // GB-15
    m_gameplay = FindByID(0x5000024, 0, 0);
    STAB_DO(if (m_gameplay) ((MenuButton*)m_gameplay)->m_124 = 13) STAB_ORIG(((MenuButton*)m_gameplay)->m_124 = 13)   // GB-15
    m_10c = FindByID(0x500000a, 0, 0);
    STAB_DO(if (m_10c) ((MenuButton*)m_10c)->m_124 = 13) STAB_ORIG(((MenuButton*)m_10c)->m_124 = 13)   // GB-15
    m_title = FindByID(0x5000009, 0, 0);
    m_214 = FindByID(0x5000008, 0, 0);
    LinkMenuItemsV(3, true, m_gameplay, m_10c, m_back);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00451da0
int CPageSettingsMenu::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("SettingsMenu", msg, id, p);
    switch (msg) {
    case 0xaaaa0002:
        if (STAB_SEL(id - 0x500001c == 0 && m_highlight && m_back, id - 0x500001c == 0)) {   // GB-15
            m_highlight->m_state = 1;
            float x, y;
            m_back->GetAbsPos(&x, &y);
            m_highlight->MoveTo(x - 2.0f, y + 2.0f, m_back->m_w + 4.0f, m_back->m_h + 4.0f, 0);
        } else if (STAB_SEL(id - 0x5000020 == 0 && m_highlight, id - 0x5000020 == 0)) {   // GB-15
            m_highlight->m_state = 0;
        }
        break;
    case 0xaaaa0004:
        if (STAB_SEL(id - 0x5000024 == 0 && GetGameObject(0x6d000000), id - 0x5000024 == 0)) {   // GB-15
            ((MenuPage*)FindGameObjectC(0x6d000000))->m_escPage = 0x5000000;
            Open(0x6d000000, 0);
        } else if (STAB_SEL(id - 0x500000a == 0 && GetGameObject(0x1d000000), id - 0x500000a == 0)) {   // GB-15
            ((MenuPage*)GetGameObject(0x1d000000))->m_escPage = 0x5000000;
            Open(0x1d000000, 0);
        }
        if (id == 0x500001c)
            Open(0x4000000, 0);
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// FUNCTION: SH3 0x00451f30
void CPageSettingsMenu::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.1f, true);
}

// FUNCTION: SH3 0x00451f50 CPageSettingsMenu::`scalar deleting destructor'

// FUNCTION: SH3 0x00451f90 (title-bar width: one expression, the font read for each call)
void CPageSettingsMenu::ResetAlpha()
{
    MenuPage::ResetAlpha();
    g_pGame->m_7a0 = 0x5000000;
    STAB_DO(if (m_highlight) m_highlight->m_state = 0) STAB_ORIG(m_highlight->m_state = 0)   // GB-15
    sRuntimeInstance* game = FindGameObjectL(0x62000000);
    PageItem108(game)->MoveTo(MOD_LW(1024.0f), 50.0f, 0, 32.0f, 0);   // (modernization build: the layout's right edge)
    PageItem108(game)->m_state = 1;
    MenuItem* t = PageItem108(game);
    *(int*)((char*)game + 0x10c) = 0;
    float w = (float)(((MenuFontMetrics*)t->m_font)->GetTextWidth(t->m_text, 1.0f)
                      - ((MenuFontMetrics*)t->m_font)->GetTextWidth(t->m_text + 1, 1.0f));
    PageItem108(game)->MoveTo(MOD_LW(1024.0f) - w, 50.0f, w, 32.0f, 0.16f);
    int rank = g_PlayerRank + 0xa0;
    sprintf(m_titleText, "%s: %s", g_MenuStrings.GetString(rank), g_PlayerName);
    STAB_DO(if (m_title) m_title->MenuText::SetText(m_titleText)) STAB_ORIG(m_title->MenuText::SetText(m_titleText))   // GB-15
    Show(true, 0, true);
}
