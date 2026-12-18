#include "StdAfx.h"  // PageIngameOptions.cpp -- the "Page ingame options" menu page (0x472fc0-0x4732c0).
// TU and class names reconstructed.
#include "PagesE_ext.h"
#include "../MPMaster.h"
#include "../../Stability/Stability.h"
class CPageIngameOptions : public MenuPage {
public:
    CPageIngameOptions(MenuItem* parent, const char* name);
    virtual ~CPageIngameOptions() {} virtual void Refresh();   // == CPageCareerHist::Refresh (0x48f060) (ICF)
    virtual intptr_t Message(int msg, uintptr_t id, uintptr_t p);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void SaveScrollOrigin();

    MenuCheckBox* m_showNames;          // +0x108  0x3d020003
    MenuCheckBox* m_showNamesOnTorpedos;// +0x10c  0x3d020004
};

// FUNCTION: SH3 0x00472fc0
CPageIngameOptions::CPageIngameOptions(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x3d000000)
{
    m_escPage = 0;
    m_showNames = NULL;
    m_showNamesOnTorpedos = NULL;
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x00473010
void CPageIngameOptions::SaveScrollOrigin()
{
    m_showNames = (MenuCheckBox*)FindByID(0x3d020003, NULL, false);
    m_showNamesOnTorpedos = (MenuCheckBox*)FindByID(0x3d020004, NULL, false);
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00473050
void CPageIngameOptions::Action(float dt)
{
    MenuPage::Action(dt);
    if (m_state == 1) {
        MenuPage* game = (MenuPage*)FindGameObject(0x1a000000);
        if (!game || !game->IsActive())
            Refresh();
    }
}

// FUNCTION: SH3 0x004730a0 CPageIngameOptions::`scalar deleting destructor'

// The in-game options box (opened over the save page 0x1a000000 and closed with it): in a
// multiplayer game the "show player names" / "show names on torpedoes" switches of the net
// settings (0x3d030002 = OK: stored and saved; 0x3d030001 = cancel); 0x3d010001 clears the
// five "always" answers of the contact prompt (GameplaySettings m_nAutoTargeting, ints 40..44).
// FUNCTION: SH3 0x004730e0
intptr_t CPageIngameOptions::Message(int msg, uintptr_t id, uintptr_t p)
{
    IMultiplayerSession* mp = GetMultiplayerMaster();
    if (mp)
        mp->GetState();
    if (msg == 0xaaaa0004) {            // BUTTON_RELEASED
        switch (id) {
        case 0x3d030002:
            STAB_DO(if (m_showNames) g_pGame->m_net.m_showPlayersNames = m_showNames->m_checked) STAB_ORIG(g_pGame->m_net.m_showPlayersNames = m_showNames->m_checked)   // GB-15
            STAB_DO(if (m_showNamesOnTorpedos) g_pGame->m_net.m_showNamesOnTorpedos = m_showNamesOnTorpedos->m_checked) STAB_ORIG(g_pGame->m_net.m_showNamesOnTorpedos = m_showNamesOnTorpedos->m_checked)   // GB-15
            g_pGame->m_net.Save();
            // fall through
        case 0x3d030001:
            Refresh();
            break;
        case 0x3d010001:
            for (int i = 40; i < 45; i++)
                ((int*)GetGameplaySettings())[i] = 0;
            break;
        }
    }
    return MenuGroup::Message(msg, id, p);
}

// FUNCTION: SH3 0x004731e0
void CPageIngameOptions::ResetAlpha()
{
    STAB_DO(if (!m_showNames || !m_showNamesOnTorpedos) { MenuPage::ResetAlpha(); Show(true, 0.001f, true); return; }) if (STAB_SEL(GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 1, GetMultiplayerMaster()->GetMode() == 1)) {   // GB-14 / GB-15
        m_showNames->m_focusable = 1;
        m_showNames->m_checked = g_pGame->m_net.m_showPlayersNames;
        m_showNamesOnTorpedos->m_focusable = 1;
        m_showNamesOnTorpedos->m_checked = g_pGame->m_net.m_showNamesOnTorpedos;
    } else {
        m_showNames->m_focusable = 0;
        m_showNames->m_checked = false;
        m_showNamesOnTorpedos->m_focusable = 0;
        m_showNamesOnTorpedos->m_checked = false;
    }
    MenuPage::ResetAlpha();
    Show(true, 0.001f, true);
}

// Folded (ICF) with CPageCareerHist::Refresh (0x48f060): the vftable slot points there.
void CPageIngameOptions::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.001f, true);
}
ENG_X64(MenuItem* CPageIngameOptions_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageIngameOptions(parent, name); })   // D11: the x64 factory (MenuPages.h)
