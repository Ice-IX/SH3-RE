#include "StdAfx.h"  // PageSelMission.cpp -- the "Page sel mission" menu page (0x472940-0x472d50).
// TU and class names reconstructed.  Image: sh3.exe.
// The single-mission menu (id 0x1f000000, from the main menu): new single mission (0x1f000005,
// -> "Page single mission" 0x66000000) or load a saved mission (0x1f000002, -> "Page
// LoadInMission" 0x1c000000; the member name m_career is a misnomer kept from the first pass).
#include "PagesE_ext.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_LW(v)                           v
#endif

class CPageSelMission : public MenuPage {
public:
    CPageSelMission(MenuItem* parent, const char* name);
    virtual ~CPageSelMission() {} virtual void Refresh();   // == CPageSettingsMenu::Refresh (0x451f30) (ICF)
    virtual intptr_t Message(int msg, uintptr_t id, uintptr_t p);
    virtual void ResetAlpha();
    virtual void SaveScrollOrigin();

    MenuButton* m_singleMission;    // +0x108  0x1f000005
    MenuButton* m_career;           // +0x10c  0x1f000002
    MenuItem* m_title;              // +0x110  0x1f000003
    int _114;
    char m_titleText[0x100];        // +0x118
    MenuItem* m_pageName;           // +0x218  0x1f000004  "SINGLE MISSION"; looked up only
    MenuItem* m_backButton;         // +0x21c  0x1f00001c
    MenuItem* m_backHighlight;      // +0x220  0x1f00001d
};

// FUNCTION: SH3 0x00472940
CPageSelMission::CPageSelMission(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x1f000000)
{
    m_escPage = 0x63000000;
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x00472990
void CPageSelMission::SaveScrollOrigin()
{
    m_backButton = FindByID(0x1f00001c, NULL, false);
    m_backHighlight = FindByID(0x1f00001d, NULL, false);
    m_backHighlight->m_state = 0;
    m_singleMission = (MenuButton*)FindByID(0x1f000005, NULL, false);
    m_singleMission->m_hotKey = 13;
    m_career = (MenuButton*)FindByID(0x1f000002, NULL, false);
    m_career->m_hotKey = 13;
    LinkMenuItemsV(3, true, m_singleMission, m_career, m_backButton);
    m_title = FindByID(0x1f000003, NULL, false);
    m_pageName = FindByID(0x1f000004, NULL, false);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00472a60
intptr_t CPageSelMission::Message(int msg, uintptr_t id, uintptr_t p)
{
    TraceMenuMessage("SelMission", msg, id, p);
    switch (msg) {
    case 0xaaaa0004:                    // BUTTON_RELEASED
        switch (id) {
        case 0x1f00001c:
            Open(0x63000000, 0);
            break;
        case 0x1f000005:
            Open(0x66000000, 0);
            break;
        case 0x1f000002:
            Open(0x1c000000, 0);
            break;
        }
        break;
    case 0xaaaa0002:                    // FOCUS_RECEIVED
        if (id - 0x1f00001c == 0) {
            m_backHighlight->m_state = 1;
            float x, y;
            m_backButton->GetAbsPos(&x, &y);
            m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
        } else if (id - 0x1f000020 == 0)
            m_backHighlight->m_state = 0;
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// FUNCTION: SH3 0x00472bd0 CPageSelMission::`scalar deleting destructor'

// FUNCTION: SH3 0x00472c10
void CPageSelMission::ResetAlpha()
{
    MenuPage::ResetAlpha();
    g_pGame->m_returnPage = 0x1f000000;
    m_backHighlight->m_state = 0;
    MenuPage* game = (MenuPage*)FindGameObjectL(0x62000000);
    MenuItem** gameTitle = &((CPageFore*)game)->m_title;
    (*gameTitle)->MoveTo(MOD_LW(1024.0f), 50.0f, 0, 32.0f, 0);   // (modernization build: the layout's right edge)
    (*gameTitle)->m_state = 1;
    MenuItem* t = *gameTitle;
    ((CPageFore*)game)->m_scroll = 0;
    float w = (float)(t->m_font->GetTextWidth(t->m_text, 1.0f)
                      - t->m_font->GetTextWidth(t->m_text + 1, 1.0f));
    (*gameTitle)->MoveTo(MOD_LW(1024.0f) - w, 50.0f, w, 32.0f, 0.16f);
    int rank = g_PlayerRank + 0xa0;
    sprintf(m_titleText, "%s: %s", g_MenuStrings.GetString(rank), g_PlayerName);
    m_title->MenuText::SetText(m_titleText);
    Show(true, 0, true);
}

// Folded (ICF) with CPageSettingsMenu::Refresh (0x451f30): the vftable slot points there.
void CPageSelMission::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.1f, true);
}
ENG_X64(MenuItem* CPageSelMission_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageSelMission(parent, name); })   // D11: the x64 factory (MenuPages.h)
