#include "StdAfx.h"  // PageComLobby.cpp -- the "Page ComLobby" menu page (id 0x2c000000): the Ubi.com session list.
// TU name reconstructed; code 0x48b5e0-0x48d1cf, .rdata 0x52606c-0x5261cb, .bss 0x554080
// (TListModel<SRemoteSession*>::s_sorting).  Several of its list-model / vector COMDATs were
// folded by /OPT:ICF with identical copies of other TUs (see the annotations).  Part of sh3.exe.
#include "PagesL_ext.h"
#include "ListModel.h"
#include "PageComLobby.h"
#include "PageNetLogin.h"
#include "PageStatus.h"

typedef char size_check_CPageComLobby[sizeof(void *) != 4 || sizeof(CPageComLobby) == 0x1a0 ? 1 : -1];

// Menu string ids of the session type (CNetSettings::m_sessionType) and of the realism preset (m_options[0]).
static const int s_gameTypeStr[2] = { 0xbf5, 0xbf6 };           // 0x52606c
static const int s_difficultyStr[4] = { 0x8fe, 0x8ff, 0x900, 0x901 };   // 0x526074

// A session of the Ubi.com lobby (IRemoteLobby::GetSession).
// (the sessions of the list: SRemoteSession, Multiplayer/RemoteSession.h)

// The Ubi.com game object of the session: IRemoteLobby (NetSettings.h).

#define LobbyGame() GetSessionGame()
#define LobbyState() GetNetState()

// The game object of a session (the current one when NULL).
inline IRemoteLobby* GetLobbyGame(IMaster* master)
{
    if (!master)
        master = GetMultiplayerMaster();
    if (!master)
        return NULL;
    return master->GetRemoteLobby();
}

// The sessions of the Ubi.com lobby.
class CComLobbyModel : public TListModel<SRemoteSession*> {
public:
    CComLobbyModel(IRemoteLobby* lobby) { m_lobby = lobby; }
    virtual int GetKey(int i) { return m_lobby->GetSession(i)->m_nId; }
    virtual int GetCount()
    {
        if (m_lobby)
            return m_lobby->GetSessionCount();
        return 0;
    }
    virtual SRemoteSession* GetItem(int i) { return m_lobby->GetSession(i); }
    virtual bool Compare(SRemoteSession* a, SRemoteSession* b, int col);
    virtual void FormatRow(SRemoteSession* s, std::string& text);
    virtual int GetSourceVersion()
    {
        m_lobby = LobbyGame();
        if (m_lobby)
            return m_lobby->GetRefreshCount();
        return 0;
    }

    IRemoteLobby* m_lobby;        // +0x24
};

// Sort columns: 0 ping, 1 difficulty, 2 game type (ascending).
// FUNCTION: SH3 0x0048b5e0
bool CComLobbyModel::Compare(SRemoteSession* a, SRemoteSession* b, int col)
{
    switch (col) {
    case 0:
        return a->m_nPing < b->m_nPing;
    case 1:
        return a->m_Game.m_nRealism < b->m_Game.m_nRealism;
    case 2:
        return a->m_Game.m_nSessionType < b->m_Game.m_nSessionType;
    }
    return false;
}

// Page opened: asks the service for a fresh list (as if the refresh button were pressed).
// FUNCTION: SH3 0x0048b650
void CPageComLobby::ResetAlpha()
{
    m_leave = true;
    MenuPage::ResetAlpha();
    Show(true, 0.001f, true);
    Message(BUTTON_RELEASED, 0x2c000009, 0);
}

// FUNCTION: SH3 0x0048b690 TListModel<SRemoteSession*>::SortPred
// FUNCTION: SH3 0x0048b6b0 std::swap<Row>

// One list row: name, "*" if password protected, host, players/max, type/difficulty, ping
// (`Tnnn` are the menu text's tab stops in pixels).
// FUNCTION: SH3 0x0048b720
void CComLobbyModel::FormatRow(SRemoteSession* s, std::string& text)
{
    char ping[32];
    char buf[1024];
    if (s->m_nPing < 0)
        strcpy(ping, "-");
    else
        sprintf(ping, "%d", s->m_nPing);
    const char* lock = s->m_Game.m_bPassword ? "*" : " ";
    int diff = s_difficultyStr[s->m_Game.m_nRealism];
    int type = s_gameTypeStr[s->m_Game.m_nSessionType];
    char* typeStr = MenuStr(type);
    // 1.4b reads the host's name from +0x81 and the players from +0xc0: five bytes into the version string and
    // the remote lobby's other count (Multiplayer writes the host's name at +0x50, SRemoteSession::m_szHost).
    sprintf(buf, "%s `T250`%s `T340`%s `T420`%d/%d `T500`%s/%s `T670`%s", s->m_szName, lock, s->m_szVersion + 5,
            s->m_nC0, s->m_nMaxPlayers, typeStr, MenuStr(diff), ping);
    text = buf;
}

// FUNCTION: SH3 0x0048b7f0
CPageComLobby::CPageComLobby(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x2c000000)
{
    m_defaultFocus = 0x2c000002;
    m_escPage = 0x29000000;
    m_closeOnFadeOut = true;
    m_model = 0;
    m_header[0] = 0;
    m_leave = true;
}

// FUNCTION: SH3 0x0048b870
void CPageComLobby::RemapText(char** from)
{
    MenuItem* header = FindByID(0x2c000003, 0, 0);
    if (header) {
        char* bd4 = MenuStr(0xbd4);
        char* bd3 = MenuStr(0xbd3);
        char* bee = MenuStr(0xbee);
        char* bbf = MenuStr(0xbbf);
        char* bc0 = MenuStr(0xbc0);
        char* be9 = MenuStr(0xbe9);
        sprintf(m_header, "%s `T240`%s `T340`%s `T420`%s `T500`%s/%s `T670`%s", be9, bc0, bbf, bee, bd3, bd4,
                MenuStr(0xbfb));
        header->SetText(m_header);
    }
}

// Page closing.  Unless the player went on to a session (m_leave false), a pending session
// request is cancelled and a logged-in player (service status >= 6) is logged out first: the
// page then stays until the logout completes.
// FUNCTION: SH3 0x0048b960
void CPageComLobby::Refresh()
{
    if (m_leave) {
        IPage* state = LobbyState();
        if (state->GetState())
            state->Command(0, 0);
        IRemoteLobby* game = LobbyGame();
        if (game) {
            if (game->GetState() >= 6) {
                g_pGame->m_page2a->SetStatusTextID(0xbf1);
                game->Logout(0);
                return;
            }
            if (game->GetState() > 2)
                return;
        }
    }
    g_pGame->m_page2a->Close();
    MenuPage* login = (MenuPage*)FindGameObjectL(0x56000000);
    if (login->IsActive())
        login->Refresh();
    MenuPage::Refresh();
    Show(false, 0.001f, true);
}

// Session events (event a, state b, error c): event 3 in state 0/1 is an error box; event 2 with
// state 5 means the join succeeded (open Page NetSession), any other state is a failed join.
// FUNCTION: SH3 0x0048bab0
void CPageComLobby::OnNetEvent(int a, int b, int c)
{
    if (!IsActive())
        return;
    switch (a) {
    case 3:
        if (b == 1 || b == 0) {
            char* title = MenuStr(0xbc2);
            g_pExitPrompt_r3->ShowOK(title, GetNetErrorText(c));
        }
        break;
    case 2:
        if (b == 5) {
            m_leave = false;
            Open(0x52000000, 0);
        } else
            ShowNetError(c);
        break;
    }
}

// Per frame: follows the service status (0 logged out: back to Page NetMain; 2 failed: error and
// back; 6 list ready / 7 refreshing: refresh button on / off) and the session status (3 joining:
// status line text 0xce7; 5 joined: Page NetSession).
// FUNCTION: SH3 0x0048bb50
void CPageComLobby::Action(float dt)
{
    MenuPage::Action(dt);
    if (m_state != 1)
        return;
    IRemoteLobby* game = LobbyGame();
    if (!game) {
        if (!m_prevPage)
            Open(m_escPage, 0.001f);
        return;
    }
    if (game->GetState() == 0) {
        Open(0x50000000, 0.001f);
        return;
    }
    switch (game->GetState()) {
    case 7:
        m_refresh->m_focusable = 0;
        break;
    case 6:
        m_refresh->m_focusable = 1;
        break;
    case 2:
        if (!m_leave)
            ShowNetError(game->GetError());
        Open(m_escPage, 0);
        return;
    }
    switch (LobbyState()->GetState()) {
    case 5:
        g_pGame->m_page2a->Close();
        Open(0x52000000, 0);
        return;
    case 3:
        g_pGame->m_page2a->SetStatusTextID(0xce7);
        return;
    case 0:
        g_pGame->m_page2a->Close();
        return;
    }
}

// FUNCTION: SH3 0x0048bd20 std::vector<Row>::_Xlen (ICF: shared with later TUs)
// FUNCTION: SH3 0x0048bd70
// FUNCTION: SH3 0x0048bdd0 TListModel<SRemoteSession*>::GetSelectedItem
// FUNCTION: SH3 0x0048bdf0
// FUNCTION: SH3 0x0048c300
// FUNCTION: SH3 0x0048c390
// FUNCTION: SH3 0x0048c4e0 TListModel<SRemoteSession*>::Sort

// Buttons: create (become host, Page net session settings), join (a session without a ping is
// refused; a password-protected one goes through Page net login, otherwise a join request
// (Command 3) is sent with the player's Ubi.com name), refresh, back, and the three column
// headers (sort).  Message 0x1a463f73 returns the page's net event sink (CNetListener::Broadcast).
// FUNCTION: SH3 0x0048c540
intptr_t CPageComLobby::Message(int msg, uintptr_t a, uintptr_t b)
{
    IMaster* master = GetMultiplayerMaster();
    IRemoteLobby* game = GetLobbyGame(master);
    switch (msg) {
    case BUTTON_RELEASED:
        switch (a) {
        case 0x2c000001:
            if (game) {
                master->SetMode(1);
                m_leave = false;
                Open(0x57000000, 0);
            }
            break;
        case 0x2c000002: {
            SRemoteSession* s = m_model->GetSelectedItem();
            if (!s)
                break;
            if (s->m_nPing < 0) {
                g_pExitPrompt_r3->ShowOK("", g_MenuStrings.GetString(0xcfd));
                return 0;
            }
            master->SetMode(1);
            if (s->m_Game.m_bPassword) {
                CPageNetLogin* login = (CPageNetLogin*)GetGameObject(0x56000000);
                login->SetJoin((intptr_t)s);
                login->ResetAlpha();
                break;
            }
            IPage* state = (IPage*)GetSessionState(master);
            SPageEntry* r = state->NewJoin();
            r->m_nValue = (intptr_t)s;
            strcpy(r->m_Name, game->GetConnectInfo()->m_szUser);
            strcpy(r->m_Text, s->m_szPassword);
            if (!state->Command(3, (intptr_t)r)) {
                state->DeleteJoin(r);
                char* title = g_MenuStrings.GetString(0xbc2);
                g_pExitPrompt_r3->ShowOK(title, GetNetErrorText(state->GetError()));
            } else
                state->DeleteJoin(r);
            break;
        }
        case 0x2c000009:
            if (game && game->GetState() == 6)
                game->Refresh();
            break;
        case 0x2c00001c:
            Open(m_escPage, 0);
            break;
        case 0x2c000008:
            m_model->Sort(0);
            break;
        case 0x2c000007:
            m_model->Sort(1);
            break;
        case 0x2c000006:
            m_model->Sort(2);
            break;
        }
        break;
    case 0x1a463f73:
        return (intptr_t)static_cast<INetEventSink*>(this);
    }
    return MenuGroup::Message(msg, a, b);
}

// FUNCTION: SH3 0x0048c800 TListModel<SRemoteSession*>::GetVersion (ICF: shared with later TUs)
// FUNCTION: SH3 0x0048c810 TListModel<SRemoteSession*>::GetRowText
// FUNCTION: SH3 0x0048c880 TListModel<SRemoteSession*>::GetSelection (ICF: shared with later TUs)
// FUNCTION: SH3 0x0048c8e0 TListModel<SRemoteSession*>::Rebuild
// FUNCTION: SH3 0x0048c9a0 std::vector<Row>::push_back
// FUNCTION: SH3 0x0048ca30 std::_Uninit_fill_n<Row>
// FUNCTION: SH3 0x0048cac0 std::vector<Row>::insert
// FUNCTION: SH3 0x0048cb30 std::vector<Row>::_Insert_n
// FUNCTION: SH3 0x0048cee0 std::_Uninit_copy<Row>
// FUNCTION: SH3 0x0048cf80 CComLobbyModel::GetKey
// FUNCTION: SH3 0x0048cfa0 CComLobbyModel::GetCount
// FUNCTION: SH3 0x0048cfc0 CComLobbyModel::GetItem
// FUNCTION: SH3 0x0048cfd0 CComLobbyModel::GetSourceVersion

// Binds the page's controls once the menus are loaded (CGame calls SaveScrollOrigin on every
// group after loading the menu files): the session list box gets its model.
// FUNCTION: SH3 0x0048d030
void CPageComLobby::SaveScrollOrigin()
{
    m_create = FindByID(0x2c000001, 0, 0);
    m_join = FindByID(0x2c000002, 0, 0);
    m_refresh = (MenuControl*)FindByID(0x2c000009, 0, 0);
    MenuListBox* list = (MenuListBox*)FindByID(0x2c000040, 0, 0);
    if (list) {
        m_model = new CComLobbyModel(LobbyGame());
        new CListModelCtl(list, m_model);
    }
    RemapText(0);
    LinkMenuItemsV(3, true, m_join, m_create, m_refresh);
    MenuGroup::SaveScrollOrigin();
}


inline CPageComLobby::~CPageComLobby()
{
    delete m_model;
}

// FUNCTION: SH3 0x0048d170 CPageComLobby::`scalar deleting destructor'
