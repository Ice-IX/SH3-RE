// PageNetMain.cpp -- the "Page NetMain" menu page (id 0x50000000).
// TU name reconstructed; code 0x480780-0x480f6f, .rdata 0x524fe0-0x5250af, .bss 0x554074.
// Part of sh3.exe.
#include "PagesG_ext.h"
#include "PageNetMain.h"
#include "PageStatus.h"
#include "../../Stability/Stability.h"
static CNetListener* s_listener;    // 0x554074  the session's event listener while the multiplayer menus are in use

__forceinline CPageNetMain::~CPageNetMain()
{
    if (s_listener) {
        delete s_listener;
        s_listener = 0;
    }
}

// Creates `count` buttons below each other (ids id.., strings str..) into items[].
// FUNCTION: SH3 0x00480780
void CreateButtonColumn(MenuItem* parent, int count, MenuItem** items, unsigned int id, int str,
                               float x, float y, float w, float dx, float dy)
{
    for (int i = 0; i < count; i++) {
        MenuItem* item = CreateMenuButtonB(parent, id + i, str + i);
        ColorToQuat(0xe26522ff, *(Quat*)item->m_tint, true);
        items[i] = item;
        item->MoveTo(x + i * dx, y - i * dy, w, 40.0f, 0);
    }
}

// FUNCTION: SH3 0x00480820
CPageNetMain::CPageNetMain(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x50000000)
{
    m_defaultFocus = 0x50000001;
    m_escPage = 0x63000000;
    m_closeOnFadeOut = true;
    m_connect = 0;
    m_shutdown = true;
    m_lanGroup = 0;
    if (!g_5449b4) {
        CreateButtonColumn(this, 3, m_buttons, 0x50000001, 0xbb9, 64.0f, 320.0f, 256.0f, 0, 46.0f);
        MenuItem* text = CreateMenuTextID(this, 0x50000004, 5);
        ColorToQuat(0xe26522ff, *(Quat*)text->m_tint, true);
        text->MoveTo(840.0f, 755.0f, 180.0f, 32.0f, 0);
        LinkMenuItemsV(3, true, m_buttons[0], m_buttons[1], m_buttons[2]);
    }
}

// FUNCTION: SH3 0x00480930
void CPageNetMain::SaveScrollOrigin()
{
    m_buttons[0] = FindByID(0x50000001, 0, 0);
    m_buttons[1] = FindByID(0x50000003, 0, 0);
    m_buttons[2] = FindByID(0x5000001c, 0, 0);
    m_lanGroup = FindByID(0x50010000, 0, 0);
    MenuEditBox* edit = (MenuEditBox*)FindByID(0x50010004, 0, 0);
    if (edit)
        edit->SetBuffer(g_pGame->m_net.m_lanName, 0x10);
    LinkMenuItemsV(3, true, m_buttons[0], m_buttons[1], m_buttons[2]);
    MenuGroup::SaveScrollOrigin();
}

// All buttons are refused while the session is busy.  LAN shows the name group; its OK
// (0x50010023) needs a name of at least 3 characters, sends the session Command 1 (connect), saves the
// name and opens the LAN lobby.  Ubi.com starts the connection (see Action).
// FUNCTION: SH3 0x004809e0 -- a switch on msg (single case) puts the MenuGroup::Message tail after the case bodies; the error title string is fetched first (as in Action)
int CPageNetMain::Message(int msg, unsigned int a, unsigned int b)
{
    TraceMenuMessage("sPageNetMain", msg, a, b);
    if (!GetMultiplayerMaster())
        return 0;
    INetState* state = (INetState*)GetSessionState(GetMultiplayerMaster());
    switch (msg) { case BUTTON_RELEASED: {
        if (!state || state->GetStatus()) {
            char* t = g_MenuStrings.GetString(0xbc2); g_pExitPrompt_r3->ShowOK(t, g_MenuStrings.GetString(0xcb7));
            return 0;
        }
        switch (a) {
        case 0x50000001:
            if (m_lanGroup)
                m_lanGroup->m_state = 1;
            break;
        case 0x50000003:
            if (m_lanGroup)
                m_lanGroup->m_state = 0;
            m_shutdown = false;
            if (!m_connect)
                m_connect = 1;
            break;
        case 0x5000001c:
            Open(m_escPage, 0);
            break;
        case 0x50010001:
            if (m_lanGroup)
                m_lanGroup->m_state = 0;
            break;
        case 0x50010023:
            if (strlen(g_pGame->m_net.m_lanName) < 3) {
                ShowNetError(0x8000000b);
                return 0;
            }
            if (!state->Command(1, 0)) {
                char* t = g_MenuStrings.GetString(0xbc2); g_pExitPrompt_r3->ShowOK(t, g_MenuStrings.GetString(0xcb7));
                return 0;
            }
            m_shutdown = false;
            g_pGame->m_net.Save();
            Open(0x51000000, 0);
            break;
        }
    } }
    return MenuGroup::Message(msg, a, b);
}

// The Ubi.com connection, spread over two frames so the status text is drawn before the
// blocking Connect (with main.cfg's path).  Result -1101 (0xfbb3) shows a message and retries
// once; on success the service must report status 2, else its error (as menu string
// error + 0x2041) is shown and the session shut down.
// FUNCTION: SH3 0x00480c00 (the error title string is fetched first; the status test is `!= 2' with Open in the else arm)
void CPageNetMain::Action(float dt)
{
    MenuPage::Action(dt);
    if (m_state != 1)
        return;
    IMultiplayerSession* master = GetMultiplayerMaster(); STAB_RET(!master)   // GB-14
    switch (m_connect) {
    case 1:
        g_pGame->m_page2a->SetStatusTextID(0xcb8);
        m_connect = 2;
        break;
    case 2: {
        m_connect = 0;
        g_pGame->m_page2a->Close();
        short r = master->Connect(g_MainCfg.m_szFileName);
        if (r < 0) { STAB_DO(m_shutdown = true)   // GB-13: a failed connect: Back shuts the session down again
            if (r != (short)0xfbb3)
                ShowNetError(GetNetGame(master)->GetError());
            else {
                g_pExitPrompt_r3->ShowOK("", GetNetErrorText(GetNetGame(master)->GetError()));
                if (master->Connect(g_MainCfg.m_szFileName) >= 0)
                    { STAB_DO(m_shutdown = false) Open(0x29000000, 0); }   // GB-13: the retry connected
            }
            return;
        }
        INetGame* game = GetNetGame(master);
        if (game->GetStatus() != 2) {
            int code = game->GetError() + 0x2041;
            char* t = g_MenuStrings.GetString(0xbc2); g_pExitPrompt_r3->ShowOK(t, g_MenuStrings.GetString(code));
            master->Shutdown(); STAB_DO(m_shutdown = true)   // GB-13
        } else
            Open(0x29000000, 0);

        break;
    }
    }
}

// Page opened: reloads the multiplayer options, resets the session (shut down, host role) and
// installs the net event listener.
// FUNCTION: SH3 0x00480da0
void CPageNetMain::ResetAlpha()
{
    g_pGame->m_net.Load();
    IMultiplayerSession* master = GetMultiplayerMaster();
    if (master) {
        master->_v02();
        master->Shutdown();
    }
    STAB_DO(if (master) master->SetHost(1)) STAB_ORIG(master->SetHost(1))   // GB-14: tested just above
    if (!s_listener)
        s_listener = new CNetListener;
    m_connect = 0;
    m_shutdown = true;
    MenuPage::ResetAlpha();
    Show(true, 0.1f, true);
    if (m_lanGroup)
        m_lanGroup->m_state = 0;
}

// Page closing: back to the main menu shuts the session down and drops the listener; going on
// to a lobby keeps them.
// FUNCTION: SH3 0x00480e80
void CPageNetMain::Refresh()
{
    if (m_shutdown) {
        STAB_DO(if (GetMultiplayerMaster()) GetMultiplayerMaster()->Shutdown()) STAB_ORIG(GetMultiplayerMaster()->Shutdown())   // GB-14
        if (s_listener) {
            delete s_listener;
            s_listener = 0;
        }
    }
    MenuPage::Refresh();
    Show(false, 0.1f, true);
}

// FUNCTION: SH3 0x00480f10 CPageNetMain::`scalar deleting destructor' (FITTED: the dtor is __forceinline, codegen-recipes item 3 fallback; the original's other use of the dtor is unknown)
