#include "StdAfx.h"  // PageUboatUpgr.cpp -- the "Page UboatUpgr" menu page (0x472d50-0x472fc0).
// TU and class names reconstructed.  Part of sh3.exe.
#include "PagesE_ext.h"

// Page id 0x2f000000, opened from the U-boat page (its button 0x0700002f).  The code only
// handles the back button (back to the U-boat page 0x07000000) and its hover frame; whatever
// the page shows comes from its menu layout file.  (The trace name "Campaign" is the
// original's.)
class CPageUboatUpgr : public MenuPage {
public:
    CPageUboatUpgr(MenuItem* parent, const char* name);
    virtual ~CPageUboatUpgr() {} virtual void Refresh();   // == CPageSettingsMenu::Refresh (0x451f30) (ICF)
    virtual intptr_t Message(int msg, uintptr_t id, uintptr_t p);
    virtual void ResetAlpha();
    virtual void SaveScrollOrigin();

    MenuItem* m_backButton;         // +0x108  0x2f00001c
    MenuItem* m_backHighlight;      // +0x10c  0x2f00001d
    MenuItem* m_pageName;           // +0x110  0x2f000008  "U-Boot Waffe" (string 78); looked up only
};

// FUNCTION: SH3 0x00472d50
CPageUboatUpgr::CPageUboatUpgr(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x2f000000)
{
    m_closeOnFadeOut = true;
    m_escPage = 0x07000000;
}

// FUNCTION: SH3 0x00472da0
void CPageUboatUpgr::SaveScrollOrigin()
{
    m_backButton = FindByID(0x2f00001c, NULL, false);
    m_backHighlight = FindByID(0x2f00001d, NULL, false);
    m_backHighlight->m_state = 0;
    m_pageName = FindByID(0x2f000008, NULL, false);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00472e00
intptr_t CPageUboatUpgr::Message(int msg, uintptr_t id, uintptr_t p)
{
    TraceMenuMessage("Campaign", msg, id, p);
    switch (msg) {
    case 0xaaaa0004:                    // BUTTON_RELEASED
        if (id == 0x2f00001c)
            Open(0x07000000, 0);
        break;
    case 0xaaaa0002:                    // FOCUS_RECEIVED
        if (id - 0x2f00001c == 0) {
            m_backHighlight->m_state = 1;
            float x, y;
            m_backButton->GetAbsPos(&x, &y);
            m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
        } else if (id - 0x2f000020 == 0)
            m_backHighlight->m_state = 0;
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// FUNCTION: SH3 0x00472f20
void CPageUboatUpgr::ResetAlpha()
{
    ((CPageFore*)FindGameObject(0x62000000))->m_title->m_state = 0;
    m_backHighlight->m_state = 0;
    MenuPage::ResetAlpha();
    Show(true, 0, true);
}

// FUNCTION: SH3 0x00472f80 CPageUboatUpgr::`scalar deleting destructor'

// Folded (ICF) with CPageSettingsMenu::Refresh (0x451f30): the vftable slot points there.
void CPageUboatUpgr::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.1f, true);
}
ENG_X64(MenuItem* CPageUboatUpgr_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageUboatUpgr(parent, name); })   // D11: the x64 factory (MenuPages.h)
