#include "StdAfx.h"  // PageNetLobby.cpp -- the "Page NetLobby" menu page (id 0x51000000): the LAN session list.
// TU name reconstructed; code 0x480f70-0x48245f, .rdata 0x525098-0x525293, .bss 0x554078.
// Also emits the std::logic_error/length_error and vector<Row> COMDATs (first user of
// <vector> in link order).  Part of sh3.exe.
#include "PagesH_ext.h"
#include "PageNetLobby.h"
#include "PageNetLogin.h"
#include "PageStatus.h"
#include "../../Stability/Stability.h"
// Menu string ids of the session type and of the realism preset (as in PageComLobby.cpp).
static const int s_gameTypeStr[2] = { 0xbf5, 0xbf6 };           // 0x525098
static const int s_198Str[4] = { 0x8fe, 0x8ff, 0x900, 0x901 };   // 0x5250a0

// The sessions of the LAN lobby, read from the session state.  Sort columns: 0 ping, 1 realism
// preset, 2 session type.
class CNetLobbyModel : public TListModel<CNetSessionInfo*> {
public:
    CNetLobbyModel(INetState* state) { m_state = state; }
    virtual int GetKey(int i) { return m_state->GetSession(i)->m_id; }
    virtual int GetCount() { return m_state->GetSessionCount(); }
    virtual CNetSessionInfo* GetItem(int i) { return m_state->GetSession(i); }
    virtual bool Compare(CNetSessionInfo* a, CNetSessionInfo* b, int col)
    {
        switch (col) {
        case 0:
            return a->m_ping < b->m_ping;
        case 1:
            return a->m_198 < b->m_198;
        case 2:
            return a->m_gameType < b->m_gameType;
        }
        return false;
    }
    virtual void FormatRow(CNetSessionInfo* s, std::string& text);
    virtual int GetSourceVersion()
    {
        if (!m_state)
            m_state = NetStateH();
        if (m_state)
            return m_state->GetVersion();
        return 0;
    }

    INetState* m_state;        // +0x24
};

// FUNCTION: SH3 0x00480f70
void CPageNetLobby::ResetAlpha()
{
    m_leave = true;
    MenuPage::ResetAlpha();
    Show(true, 0.001f, true);
}

// FUNCTION: SH3 0x00480fa0 TListModel<CNetSessionInfo*>::SortPred
// FUNCTION: SH3 0x00480fc0 TListModel<CNetSessionInfo*>::Row copy constructor
// FUNCTION: SH3 0x00480ff0 std::logic_error::~logic_error
// FUNCTION: SH3 0x00481010 std::logic_error::what (matches as a /Yu PCH user with <string> in StdAfx.h: c_str through the msvcp71 import)
// FUNCTION: SH3 0x00481020 std::logic_error scalar deleting destructor
// FUNCTION: SH3 0x00481060 std::length_error scalar deleting destructor

// A list box with the vertical arrows (DATA/Menu/Data/vtarrow*.tga) and font 5.
// FUNCTION: SH3 0x00481090
MenuListBox* CreateArrowListBox(MenuItem* parent, unsigned int id, int maxItems, int visible)
{
    MenuListBox* list = new MenuListBox(parent, 0, id, 1, maxItems, visible, 1, 0x40, false);
    list->SetScrollBitmap(0, "DATA/Menu/Data/vtarrow0.tga", 1, 9);
    list->SetScrollBitmap(1, "DATA/Menu/Data/vtarrow1.tga", 1, 9);
    list->SetScrollBitmap(2, "DATA/Menu/Data/vtarrow2.tga", 1, 9);
    list->SetScrollBitmap(3, "DATA/Menu/Data/vtarrow3.tga", 1, 9);
    list->m_sounds[0] = 0x505050ff;
    list->m_sounds[1] = 0xffffffff;
    list->m_sounds[2] = 0xffa000ff;
    list->m_sounds[3] = 0xff0000ff;
    list->m_font = g_pMenuFonts->GetFont(5);
    list->m_format = 4;
    return list;
}

// When g_5449b4 is clear (the flag's meaning is unknown) the constructor creates the page's
// controls in code: create / join buttons, the header and a label, the session list.
// FUNCTION: SH3 0x00481170
CPageNetLobby::CPageNetLobby(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x51000000)
{
    m_defaultFocus = 0x51000002;
    m_escPage = 0x50000000;
    m_closeOnFadeOut = true;
    m_model = 0;
    m_header[0] = 0;
    m_status = 0;
    if (!g_5449b4) {
        MenuItem* item = CreateMenuButtonB(this, 0x51000001, 0xbc3);
        ColorToQuat(0xe26522ff, *(Quat*)item->m_tint, true);
        m_create = item;
        item->MoveTo(128.0f, 128.0f, 256.0f, 32.0f, 0);
        item = CreateMenuButtonB(this, 0x51000002, 0xbc4);
        ColorToQuat(0xe26522ff, *(Quat*)item->m_tint, true);
        m_join = item;
        item->MoveTo(750.0f, 128.0f, 256.0f, 32.0f, 0);
        item = CreateMenuTextID(this, 0x51000003, 0xbc5);
        ColorToQuat(0xe26522ff, *(Quat*)item->m_tint, true);
        item->MoveTo(840.0f, 755.0f, 180.0f, 32.0f, 0);
        item = CreateMenuTextID(this, 0x51000004, 0xbc6);
        ColorToQuat(0xe26522ff, *(Quat*)item->m_tint, true);
        item->MoveTo(128.0f, 556.0f, 280.0f, 32.0f, 0);
        MenuListBox* list = CreateArrowListBox(this, 0x51000040, 0x80, 10);
        list->MoveTo(128.0f, 512.0f, 512.0f, 300.0f, 0);
        LinkMenuItemsV(3, true, list, m_create, m_join);
    }
}

// Builds the list header from menu strings (language change; `Tnnn` are tab stops).
// FUNCTION: SH3 0x00481360
void CPageNetLobby::RemapText(char** from)
{
    if (from)
        MenuText::RemapText(from);
    MenuItem* header = FindByID(0x51000003, 0, 0);
    if (header) {
        char* bd4 = MenuStr(0xbd4);
        char* bd3 = MenuStr(0xbd3);
        char* bee = MenuStr(0xbee);
        char* be9 = MenuStr(0xbe9);
        sprintf(m_header, "%s `T280`%s `T400`%s/%s `T650`%s", be9, bee, bd3, bd4, MenuStr(0xbfb));
        header->SetText(m_header);
    }
}

// Session events (a event, b state, c error): state 5 = joined, open Page NetSession; event 2
// in state 1 = the join failed.
// FUNCTION: SH3 0x00481420
void CPageNetLobby::OnNetEvent(int a, int b, int c)
{
    if (!IsActive())
        return; (void)&MenuStr;    // FITTED (no code): defers OnNetEvent as in sh3.exe (TU_MAP "Network pages")
    switch (b) {
    case 1:
        if (a == 2)
            ShowNetError(c);
        break;
    case 5:
        m_leave = false;
        Open(0x52000000, 0);
        break;
    }
}

// Page closing: unless going on to a session, cancels the LAN browse/join (state 1).
// FUNCTION: SH3 0x00481480
void CPageNetLobby::Refresh()
{
    if (m_leave) {
        INetState* state = NetStateH();
        if (state && state->GetStatus() == 1)
            state->Command(0, 0);
    }
    g_pGame->m_page2a->Close();
    MenuPage* login = (MenuPage*)FindGameObjectL(0x56000000);
    if (STAB_SEL(login && login->IsActive(), login->IsActive()))   // GB-15
        login->Refresh();
    MenuPage::Refresh();
    Show(false, 0.001f, true);
}

// Per frame: the status line shows text 0xce7 in session state 2 and is closed in states 1, 5.
// FUNCTION: SH3 0x00481550
void CPageNetLobby::Action(float dt)
{
    MenuPage::Action(dt);
    if (m_state != 1)
        return;
    INetState* state = NetStateH();
    if (!state)
        { Open(m_escPage, 0); STAB_DO(return) }   // GB-09: no state, back without using it
    switch (state->GetStatus()) {
    case 1:
    case 5:
        g_pGame->m_page2a->Close();
        break;
    case 2:
        g_pGame->m_page2a->SetStatusTextID(0xce7);
        break;
    }
    m_status = state->GetStatus();
}

// FUNCTION: SH3 0x00481630 std::logic_error copy constructor
// FUNCTION: SH3 0x00481660 std::length_error copy constructor
// FUNCTION: SH3 0x00481690 std::_Sort<Row*, int, bool (*)(const Row&, const Row&)>
// FUNCTION: SH3 0x004817e0 TListModel<CNetSessionInfo*>::Sort

// Buttons: create (become host, Page net session settings); join (a started game is refused,
// a password session goes through Page net login, else a join request, Command 2, with the LAN
// name); back; the three column headers sort.  0x1a463f73: the net event sink.
// FUNCTION: SH3 0x00481840
int CPageNetLobby::Message(int msg, unsigned int a, unsigned int b)
{
    switch (msg) {
    case BUTTON_RELEASED:
        switch (a) {
        case 0x51000001: {
            IMultiplayerSession* master = GetMultiplayerMaster();
            if (master) {
                master->SetHost(1);
                m_leave = false;
                Open(0x57000000, 0);
            }
            break;
        }
        case 0x51000002: {
            CNetSessionInfo* s = STAB_SEL(0, m_model->GetSelectedItem()); STAB_DO(if (m_model && m_model->m_selKey != -1 && NetStateH()) for (int k = 0; k < NetStateH()->GetSessionCount(); k++) if (NetStateH()->GetSession(k)->m_id == m_model->m_selKey) { s = NetStateH()->GetSession(k); break; })   // GB-16 / GB-15: the selection looked up by key (the record may just have been freed)
            if (!s)
                break;
            if (s->m_inProgress) {
                ShowNetError(0x1391);
                break;
            }
            IMultiplayerSession* master = GetMultiplayerMaster(); STAB_DO(if (!master) break)   // GB-14
            master->SetHost(1);
            if (s->m_locked) {
                CPageNetLogin* login = (CPageNetLogin*)GetGameObject(0x56000000);
                login->SetLogin((char*)s);
                m_leave = false;
                login->ResetAlpha();
                break;
            }
            INetState* state = (INetState*)GetSessionState(master);
            CNetRequest* r = state->NewLogin();
            r->m_200 = s->m_id;
            strcpy(r->m_name, g_pGame->m_net.m_lanName);
            strcpy(r->m_password, s->m_password);
            if (!state->Command(2, r)) {
                state->FreeLogin(r);
                char* title = g_MenuStrings.GetString(0xbc2);
                g_pExitPrompt_r3->ShowOK(title, g_MenuStrings.GetString(0xc13));
            } else
                state->FreeLogin(r);
            break;
        }
        case 0x5100001c:
            Open(m_escPage, 0);
            break;
        case 0x51000008:
            STAB_DO(if (m_model) m_model->Sort(0)) STAB_ORIG(m_model->Sort(0))   // GB-15
            break;
        case 0x51000007:
            STAB_DO(if (m_model) m_model->Sort(1)) STAB_ORIG(m_model->Sort(1))   // GB-15
            break;
        case 0x51000006:
            STAB_DO(if (m_model) m_model->Sort(2)) STAB_ORIG(m_model->Sort(2))   // GB-15
            break;
        }
        break;
    case 0x1a463f73:
        return (int)static_cast<INetEventSink*>(this);
    }
    return MenuGroup::Message(msg, a, b);
}

// FUNCTION: SH3 0x00481ad0 TListModel<CNetSessionInfo*>::Rebuild
// FUNCTION: SH3 0x00481b90 std::vector<Row>::push_back
// FUNCTION: SH3 0x00481c20 std::_Uninit_fill_n<Row>
// FUNCTION: SH3 0x00481cb0 std::vector<Row>::insert
// FUNCTION: SH3 0x00481d20 std::vector<Row>::_Insert_n
// FUNCTION: SH3 0x004820d0 std::_Uninit_copy<Row>
// FUNCTION: SH3 0x00482170 CNetLobbyModel::GetKey
// FUNCTION: SH3 0x00482190 CNetLobbyModel::GetCount
// FUNCTION: SH3 0x004821a0 CNetLobbyModel::GetItem
// FUNCTION: SH3 0x004821b0 CNetLobbyModel::Compare
// One row: name, players/max, type/realism, ping (or an error marker if the session's
// description was unreadable).
// FUNCTION: SH3 0x00482220 (int locals for the string ids: codegen-recipes item 21)
inline void CNetLobbyModel::FormatRow(CNetSessionInfo* s, std::string& text)
{
    char buf[0x400];
    if (!s->m_infoError) {
        int i198 = s_198Str[STAB_SEL((unsigned int)s->m_198 < 4 ? s->m_198 : 0, s->m_198)]; char* str198 = g_MenuStrings.GetString(i198);
        int it = s_gameTypeStr[STAB_SEL((unsigned int)s->m_gameType < 2 ? s->m_gameType : 0, s->m_gameType)]; char* type = g_MenuStrings.GetString(it);
        sprintf(buf, "%s `T300`%d/%d `T400`%s/%s `T650`%d", s->m_name, s->m_players, s->m_maxPlayers,
                type, str198, s->m_ping);   // GB-02: the host's preset / type indices clamped to the 4- and 2-entry tables
    } else
        sprintf(buf, "%s(Session Info Error!)  `T200`%d/%d  `T650`%d", s->m_name, s->m_players,
                s->m_maxPlayers, s->m_ping);
    text = buf;
}

// FUNCTION: SH3 0x004822e0
void CPageNetLobby::SaveScrollOrigin()
{
    m_create = FindByID(0x51000001, 0, 0);
    m_join = FindByID(0x51000002, 0, 0);
    MenuListBox* list = (MenuListBox*)FindByID(0x51000040, 0, 0);
    if (list) {
        m_model = new CNetLobbyModel(NetStateH());
        new CListModelCtl(list, m_model);
    }
    LinkMenuItemsV(3, true, list, m_join, m_create);
    RemapText(0);
    MenuGroup::SaveScrollOrigin();
}

__forceinline CPageNetLobby::~CPageNetLobby()
{
    delete m_model;
}

// FUNCTION: SH3 0x00482400 CPageNetLobby::`scalar deleting destructor'
