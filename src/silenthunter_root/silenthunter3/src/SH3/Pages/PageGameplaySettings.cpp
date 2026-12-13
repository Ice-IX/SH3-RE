#include "StdAfx.h"  // PageGameplaySettings.cpp -- "Page gameplay settings" (id 0x6e000000).
// TU name reconstructed; code 0x4520d0-0x45254d, .rdata 0x521980-0x521a27.
#include "PageGameplaySettings.h"
#include "PageMessage.h"
#include "../../Stability/Stability.h"
STAB_SWITCH(FixRealismEscape, 1)        // A3-G1-08

// FUNCTION: SH3 0x004520d0
CPageGameplaySettings::CPageGameplaySettings(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x6e000000)
{
    *(short*)m_realism = '0';
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x00452120
void CPageGameplaySettings::SaveScrollOrigin()
{
    MenuItem* text = FindByID(0x6e000003, 0, 0);
    if (text)
        text->SetText(m_realism);
    m_highlight = FindByID(0x6e00001d, 0, 0);
    m_highlight->m_state = 0;
    m_back = FindByID(0x6e00001c, 0, 0);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00452190
void CPageGameplaySettings::Action(float dt)
{
    if (m_state != 1)
        return;
    // A3-G1-08 (B, FixRealismEscape): Escape leaves through MenuPage::Action (Open(m_escPage)) without a call into
    // this page; it now discards the unconfirmed changes as "Back" does (they stayed in force for the session).
    // MenuPage::Action clears the key's released flag when it takes that way.
    bool esc = STAB_FIX(FixRealismEscape) && m_escPage && g_MenuInput.m_released[VK_ESCAPE];
    MenuPage::Action(dt);
    if (esc && !g_MenuInput.m_released[VK_ESCAPE])
        GetGameplaySettings()->LoadCurrentSettings();
    sprintf(m_realism, "%d %%", GetGameplaySettings()->GetCurrentRealismPercentage());
    MenuItem* tip = FindByID(0x6e000004, 0, 0);
    if (g_MenuFocus_p3 && g_MenuFocus_p3->ID[0] >= 0x6e020001 && g_MenuFocus_p3->ID[0] < 0x6e020012)
        tip->SetTextID(g_MenuFocus_p3->ID[0] - 0x6e020001 + 0x924);
    else
        tip->SetTextID(-1);
}

// FUNCTION: SH3 0x004522d0
int CPageGameplaySettings::Message(int msg, unsigned int id, unsigned int p)
{
    switch (msg) {
    case 0xaaaa0002:
        if (id - 0x6e00001c == 0) {
            m_highlight->m_state = 1;
            float x, y;
            m_back->GetAbsPos(&x, &y);
            m_highlight->MoveTo(x - 2.0f, y + 2.0f, m_back->m_w + 4.0f, m_back->m_h + 4.0f, 0);
        } else if (id - 0x6e000005 == 0) {
            m_highlight->m_state = 0;
        }
        break;
    case 0xaaaa0004:
        switch (id) {
        case 0x6e00001c:
            GetGameplaySettings()->LoadCurrentSettings();
            Open(m_escPage, 0.01f);
            break;
        case 0x6e000020:
            if (g_pMessageBox->Ask(0, g_MenuStrings.GetString(0x947), 1) != 1) {
                GetGameplaySettings()->SaveCurrentSettings();
                Open(m_escPage, 0.01f);
            }
            break;
        case 0x6e010001:
        case 0x6e010002:
        case 0x6e010003:
        case 0x6e010004:
            GetGameplaySettings()->LoadDefaultSettings((EDefaultSettings)(id - 0x6e010001));
            UpdateChecks();
            break;
        }
        break;
    case 0xaaaa0005:
        if (id >= 0x6e020001 && id < 0x6e020012)
            GetGameplaySettings()->m_bSwitch[id - 0x6e020001] = p;
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// FUNCTION: SH3 0x004524e0
void CPageGameplaySettings::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0.01f, true);
    m_highlight->m_state = 0;
    UpdateChecks();
    for (int i = 0; i < 0x11; i++) {
        MenuControl* check = (MenuControl*)FindByID(0x6e020001 + i, 0, 0);
        if (check)
            check->m_focusable = GetGameplaySettings()->m_bLocked[i] == 0;
    }
}

// FUNCTION: SH3 0x00452220
void CPageGameplaySettings::UpdateChecks()
{
    for (unsigned int id = 0x6e020001, i = 0; id < 0x6e020012; id++, i++) {
        MenuCheckBox* check = (MenuCheckBox*)FindByID(id, 0, 0);
        check->m_checked = GetGameplaySettings()->m_bSwitch[i] == 1;
    }
}

// FUNCTION: SH3 0x00452270
void CPageGameplaySettings::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.01f, true);
}

// FUNCTION: SH3 0x00452290 CPageGameplaySettings::`scalar deleting destructor'
