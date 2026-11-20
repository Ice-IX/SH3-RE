#include "StdAfx.h"  // PageGuiReplay.cpp -- the "Page Gui Replay" menu page (id 0x5f000000).
// TU name reconstructed; code 0x4804e0-0x4805ef, .rdata 0x524e88-0x524f2f.
#include "PageGuiReplay.h"


// FUNCTION: SH3 0x004804e0
CPageGuiReplay::CPageGuiReplay(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x5f000000)
{
}

// Shown: enter the "Replay" command context.
// FUNCTION: SH3 0x00480520
void CPageGuiReplay::ResetAlpha()
{
    if (!SH3Commands::IsContextActive("Replay"))
        EnterContext("Replay");
    MenuPage::ResetAlpha();
    Show(true, 0.0f, true);
    SendCommand(9, 0, 0, 0);
}

// Hidden: leave the "Replay" command context.
// FUNCTION: SH3 0x00480570
void CPageGuiReplay::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.0f, true);
    Back();
    if (SH3Commands::IsContextActive("Replay"))
        SH3Commands::PopContext();
}

// Scalar deleting destructor, emitted with the vtable:
// FUNCTION: SH3 0x004805b0 CPageGuiReplay::`scalar deleting destructor'

// Folded (ICF) with CPageFore::Action (0x476980): the vftable slot 9 points there.
void CPageGuiReplay::Action(float dt)
{
    if (m_state == 1)
        MenuPage::Action(dt);
}

// Folded (ICF) with CPageTDC::Draw (0x47fab0): the vftable slot 12 points there.
void CPageGuiReplay::Draw(void* cam)
{
    if (m_state == 1)
        MenuGroup::Draw(cam);
}
