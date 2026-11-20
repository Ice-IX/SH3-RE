#include "StdAfx.h"  // PageSpectator.cpp -- the "Page Spectator" menu page (id 0x55000000).
// TU name reconstructed; code 0x486800-0x48696f, .rdata 0x525930-0x5259e3.  Part of sh3.exe.
#include "PagesG_ext.h"
#include "PageSpectator.h"

// FUNCTION: SH3 0x00486800
CPageSpectator::CPageSpectator(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x55000000)
{
}

// Page opened / closed: enters / leaves the "Spectator" command context (closing also returns
// to the previous page and hides the system cursor).
// FUNCTION: SH3 0x00486840
void CPageSpectator::ResetAlpha()
{
    if (!SH3Commands::IsContextActive("Spectator"))
        EnterContext("Spectator");
    MenuPage::ResetAlpha();
    Show(true, 0.0f, true);
}

// FUNCTION: SH3 0x00486880
void CPageSpectator::Refresh()
{
    if (SH3Commands::IsContextActive("Spectator"))
        SH3Commands::PopContext();
    MenuPage::Refresh();
    Show(false, 0.0f, true);
    Back();
    g_MenuInput.ShowSystemCursor(false);
}

// ICF-folded with CPageTDC::Draw (0x47fab0).
void CPageSpectator::Draw(void* cam)
{
    if (m_state == 1)
        MenuGroup::Draw(cam);
}

// Per frame: input event 0 hides a visible system cursor, or shows it when no menu item has the
// focus.
// FUNCTION: SH3 0x00486910
void CPageSpectator::Action(float dt)
{
    MenuPage::Action(dt);
    if (m_state == 1 && g_MenuInput.HasEvent(0)) {
        if (g_MenuInput.IsSystemCursorVisible())
            g_MenuInput.ShowSystemCursor(false);
        else if (!g_MenuFocus_p3)
            g_MenuInput.ShowSystemCursor(true);
    }
}

// FUNCTION: SH3 0x004868d0 CPageSpectator::`scalar deleting destructor'
