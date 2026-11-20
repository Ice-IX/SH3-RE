// PageStatus.cpp -- the "Page status" menu group (id 0x2a000000).
// TU name reconstructed; code 0x4805f0-0x48077f, .rdata 0x524f30-0x524fdf.
#include "PageStatus.h"

// FUNCTION: SH3 0x004805f0
void CPageStatus::SaveScrollOrigin()
{
    m_textItem = FindByID(0x2a000003, 0, 0);
    m_textItem->SetText(m_text);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00480620
void CPageStatus::ResetAlpha()
{
    MenuGroup::ResetAlpha();
    MenuItem::Show(true, 0.001f, true);
}

// FUNCTION: SH3 0x00480640
void CPageStatus::Refresh()
{
    MenuGroup::Refresh();
    MenuItem::Show(false, 0.001f, true);
}

// FUNCTION: SH3 0x00480660
void CPageStatus::Action(float dt)
{
    MenuGroup::Action(dt);
}

// FUNCTION: SH3 0x00480670
CPageStatus::CPageStatus(MenuItem* parent, const char* name)
    : MenuGroup(parent, name, 0x2a000000)
{
    m_textItem = 0;
    m_text[0] = 0;
    m_state = 0;
}

// FUNCTION: SH3 0x004806c0
void CPageStatus::SetStatusTextID(int id)
{
    m_textItem->SetTextID(id);
    if (!m_state)
        ResetAlpha();
}

// FUNCTION: SH3 0x004806f0
void CPageStatus::SetStatusText(const char* text)
{
    m_textItem->SetText(m_text);
    strncpy(m_text, text, strlen(text) + 1 > 0x400 ? 0x400 : strlen(text) + 1);
    if (!m_state)
        ResetAlpha();
}

// FUNCTION: SH3 0x00480760
void CPageStatus::Close()
{
    if (0) this->CPageStatus::~CPageStatus();   // FITTED (no code; see below)
    if (m_state == 1) {
        Refresh();
        g_MenuInput.RestoreModal();
    }
}

// The scalar deleting destructor is folded (ICF) with MenuGroup's at 0x48d590 (the vftable 0x524f58, slot 0): it IS
// MenuGroup's code, i.e. ~MenuGroup is expanded in it.  cl expands a base destructor inside an implicit destructor
// inside ??_G only when the implicit destructor has been compiled on its own first, which needs one direct use of it
// in a compiled function (sh3exe-link.md, fableL13).  FITTED: the dead reference in Close stands in for that use
// (unknown in the original); without it ??_G is the 31-byte `call ~MenuGroup' form, which sh3.exe does not have.
