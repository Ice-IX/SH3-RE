// PageNetLogin.cpp -- the "Page net login" menu page (id 0x56000000).
// TU name reconstructed; code 0x486970-0x486eaf, .rdata 0x5259e4-0x525abf.  Part of sh3.exe.
#include "PagesG_ext.h"
#include "PageNetLogin.h"
#include "NetSessionInfo.h"   // CNetSessionInfo (SetLogin's session)
#include "../../Stability/Stability.h"
// FUNCTION: SH3 0x00486970
CPageNetLogin::CPageNetLogin(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x56000000)
{
    m_password = 0;
    m_login = 0;
    m_join = 0;
    m_escPage = 0x51000000;
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x004869d0
void CPageNetLogin::SaveScrollOrigin()
{
    m_password = (MenuEditBox*)FindByID(0x56000004, 0, 0);
    STAB_DO(if (m_password) m_password->m_password = true) STAB_ORIG(m_password->m_password = true)   // GB-15
    STAB_DO(if (m_password) m_password->SetText("")) STAB_ORIG(m_password->SetText(""))   // GB-15
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00486a10
void CPageNetLogin::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0.001f, true);
}

// FUNCTION: SH3 0x00486a30
void CPageNetLogin::Action(float dt)
{
    MenuPage::Action(dt);
}

// FUNCTION: SH3 0x00486a40
CPageNetLogin::~CPageNetLogin()
{
    INetState* state = NetStateG();
    if (m_login)
        state->FreeLogin(m_login);
    if (m_join)
        state->FreeJoin(m_join);
}

// Prepares a LAN join request for `session` (a CNetSessionInfo; +0x1a4 is its id) with the
// player's LAN name; the password is filled in from the edit box on OK.
// FUNCTION: SH3 0x00486ad0
void CPageNetLogin::SetLogin(char* session)
{
    if (!session)
        return;
    INetState* state = NetStateG();
    if (m_login)
        state->FreeLogin(m_login);
    m_login = state->NewLogin();
    m_login->m_session = ((CNetSessionInfo*)session)->m_id;
    strcpy(m_login->m_name, g_pGame->m_net.m_lanName);
    m_login->m_password[0] = 0;
}

// The same for an Ubi.com session (`id` is the CUbiSession pointer) with the Ubi.com name.
// FUNCTION: SH3 0x00486b80
void CPageNetLogin::SetJoin(intptr_t id)
{
    if (!id)
        return;
    INetState* state = NetStateG();
    if (m_join)
        state->FreeJoin(m_join);
    m_join = state->NewJoin();
    m_join->m_session = (int)id;   // x64: truncated (see NetSettings.h m_session)
    strcpy(m_join->m_name, GetSessionGame()->GetLocalPlayer()->m_name);
    m_join->m_password[0] = 0;
}

// OK (0x56000023) sends the pending request with the typed password; cancel (0x56000001) and a
// sent request close the box.
// FUNCTION: SH3 0x00486c70 (0x56000023 falls through into the 0x56000001 Refresh)
intptr_t CPageNetLogin::Message(int msg, uintptr_t a, uintptr_t b)
{
    INetState* state = NetStateG();
    if (msg == BUTTON_RELEASED) {
        switch (a) {
        case 0x56000023:
            if (m_login) {
                strcpy(m_login->m_password, m_password->m_text);
                if (!state->Command(2, m_login)) {
                    char* t = g_MenuStrings.GetString(0xbc2); g_pExitPrompt_r3->ShowOK(t, g_MenuStrings.GetString(0xc13));
                    break;
                }
            } else if (m_join) {
                strcpy(m_join->m_password, m_password->m_text);
                if (!state->Command(3, m_join))
                    { char* t = g_MenuStrings.GetString(0xbc2); g_pExitPrompt_r3->ShowOK(t, GetNetErrorText(state->GetError())); }
                else
                    Refresh();
                break;
            }
            // fall through: a successful login and the no-login/no-join case refresh like 0x56000001
        case 0x56000001:
            Refresh();
            break;
        }
    }
    return MenuGroup::Message(msg, a, b);
}

// Closing: the pending requests go back to the session.
// FUNCTION: SH3 0x00486df0
void CPageNetLogin::Refresh()
{
    INetState* state = NetStateG();
    if (m_login) {
        state->FreeLogin(m_login);
        m_login = 0;
    }
    if (m_join) {
        state->FreeJoin(m_join);
        m_join = 0;
    }
    MenuPage::Refresh();
    Show(false, 0.001f, true);
}

// FUNCTION: SH3 0x00486e90 CPageNetLogin::`scalar deleting destructor'
