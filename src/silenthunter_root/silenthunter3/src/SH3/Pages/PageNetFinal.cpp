#include "StdAfx.h"  // PageNetFinal.cpp -- the "Page net final" menu page (id 0x54000000).
// TU name reconstructed; code 0x486450-0x4867ff, .rdata 0x525888-0x52592f.  Part of sh3.exe.
#include "PagesG_ext.h"
#include "../../SH3Collisions/ColisionableObject.h"   // ColisionableObject (0x3420f55b)
#include "PageNetFinal.h"
#include "PageGame.h"         // CPageGame (CGame::m_pageGame)
#include "../../Stability/Stability.h"
// FUNCTION: SH3 0x00486450
CPageNetFinal::CPageNetFinal(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x54000000)
{
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x00486490
void CPageNetFinal::SaveScrollOrigin()
{
    m_continue = FindByID(0x54000001, 0, 0);
    m_quit = FindByID(0x54000002, 0, 0);
    MenuGroup::SaveScrollOrigin();
}

// Continue: leaves the "Final" command context, sets CGameInfo::m_bContinueAfterFinal
// and posts game command 0x1d; quit: leaves the multiplayer game.
// FUNCTION: SH3 0x004864d0
int CPageNetFinal::Message(int msg, unsigned int a, unsigned int b)
{
    if (msg != BUTTON_PRESSED && msg == BUTTON_RELEASED) {
        switch (a) {
        case 0x54000001:
            if (SH3Commands::IsContextActive("Final"))
                SH3Commands::PopContext();
            g_pGame->m_sim->m_gameInfo->m_bContinueAfterFinal = true;
            SH3Commands::PostCommand(0x1d, 0, 0, 0);
            break;
        case 0x54000002:
            g_pGame->LeaveGame();
            break;
        }
    }
    return MenuGroup::Message(msg, a, b);
}

// Page closing: returns to the page it was opened from and leaves the "Final" command context.
// FUNCTION: SH3 0x00486570
void CPageNetFinal::Refresh()
{
    if (g_pGame->m_sim->m_gameInfo->m_reportState == 0x4d)
        ((CPageGame*)g_pGame->m_pageGame)->m_endCmdSent = false;
    MenuPage::Refresh();
    Show(false, 0.0f, true);
    m_state = 0;
    Back();
    if (SH3Commands::IsContextActive("Final"))
        SH3Commands::PopContext();
}

// Page opened: sends Page layout (0x3f000000) its messages 0xaaaa1001 / 0xaaaa1003, hides the
// save page, enters the "Final" command context, makes the classament (0x2e000000) the page
// LeaveGame returns to when the session mode is 1, and enables "continue" only if the local
// player's ready object reports ready.
// FUNCTION: SH3 0x00486620
void CPageNetFinal::ResetAlpha()
{
    g_pGame->CanClose();
    MenuPage::ResetAlpha();
    g_MenuInput.RestoreModal();
    SendGameMessage(0x3f000000, 0xaaaa1001, 0xff, 0, 0);
    SendGameMessage(0x3f000000, 0xaaaa1003, 0x100, 0, 0);
    SendGameMessage(0x3f000000, 0xaaaa1003, 0x200, 0, 0);
    ShowGamePage(0x1a000000, false, 0);
    Show(true, 0.0f, true);
    EnterContext("Final");
    if (STAB_SEL(GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 1, GetMultiplayerMaster()->GetMode() == 1)) {   // GB-14: tested a few lines below
        g_pGame->m_returnPage = 0x2e000000;
        sController* ctl = utl::FindCtl(g_pGame->m_sim->m_player, 0x3420f55b, false);
        if (ctl)
            ((ColisionableObject*)ctl)->m_fHitPointsLeft = 0;   // the remaining hit points
    }
    IMultiplayerSession* master = GetMultiplayerMaster();
    sRuntimeInstance* local;
    sRuntimeInstance* ready;
    if (master && (local = master->GetLocal()) != 0
        && (ready = (sRuntimeInstance*)local->Message(0xab0440ba, 0, 0)) != 0
        && ((IClientConnection*)ready)->IsJoined())
        { STAB_DO(if (MenuItem* t = FindByID(0x54000001, 0, 0)) t->m_state = 1) STAB_ORIG(FindByID(0x54000001, 0, 0)->m_state = 1) }   // GB-15
    else
        { STAB_DO(if (MenuItem* t = FindByID(0x54000001, 0, 0)) t->m_state = 0) STAB_ORIG(FindByID(0x54000001, 0, 0)->m_state = 0) }   // GB-15
    g_pGame->m_sim->Action(0);
    SendGameMessage(0x22000000, 0xaaaa0022, 2, 1, 0);
}

// FUNCTION: SH3 0x004865e0 CPageNetFinal::`scalar deleting destructor'

// ICF-folded into 0x486a30 (annotated in PageNetLogin.cpp; vftable slot 9).
void CPageNetFinal::Action(float dt)
{
    MenuPage::Action(dt);
}
