// PageNetSession.cpp -- the "Page NetSession" menu page (id 0x52000000): the session room.
// TU name reconstructed; code 0x482460-0x48541f, .rdata 0x525294-0x5256f3 (string-id tables,
// CListBinder/CGameSettingsMessage/page/model vtables), .data 0x53cc54 (message creator),
// .bss 0x55407c (TListModel<CNetPlayerInfo*>::s_sorting).  The TU's opt-ins PAGENETSESSION_EMIT_ORDER and LISTMODEL_NO_CTOR_SORT (both FITTED) are defined by its precompiled header.
// CListBinder (0x482460) belongs to this TU: the TU's string-id tables 0x525294-0x5252c7 directly precede its vtable 0x5252c8, and the page passes 0x5252bc to it.
// Part of sh3.exe.  What the page does: every player who hosts or joins a session lands here.
// It lists the players (name, ping, boat, side, ready), shows the session settings and the
// briefing, carries the chat, and lets each player pick a boat and a side.  Clients press
// "ready"; the host can kick a player and, once every other player is ready, start the game.
// Settings and player choices travel as CGameSettingsMessage (MessageNet type 0x8106); the
// session itself (connection, loading, start) is run by Multiplayer.act.
// Some member names are older guesses: m_chatList is the boat list (0x52000005), m_lines its
// entries, m_gameType the local player's side (list box m_128, 0x5200000f).
#include "PageNetSession_pch.h"   // the TU is a /Yu user of this header (SH3/build.json): everything through PagesH_ext.h precompiled; the header's dead <string> COMDATs are PageNetSession_pch.obj's (evidence in the header)
#include "PagesH_ext.h"
#include "PageNetSession.h"
#include "../../Stability/Stability.h"
// Menu/MapTools.cpp 0x4a9d50 (the sub type list fill; m_lines has its layout).
class CSubTypeListCtl;
class CMission;
struct CSubTypeList {
    void Fill(CSubTypeListCtl* list, CMission* mission);
};
#include "ListBinder.h"
#include "PageStatus.h"

using MsgNet::SIDNet;
using MsgNet::CMessage;
using MsgNet::CMsgStream;
using MsgNet::IBaseObject;
using MsgNet::IMessage;

// Menu string ids: option values shown in the settings text, and the three sides of the side list.
static const int s_yesNoStr[2] = { 0xb, 0xa };                   // 0x525294
static const int s_gameTypeStr[2] = { 0xbf5, 0xbf6 };            // 0x52529c
static const int s_a4Str[2] = { 0xbf8, 0xbf7 };                  // 0x5252a4
static const int s_acStr[4] = { 0x8fe, 0x8ff, 0x900, 0x901 };    // 0x5252ac
static const int s_sideStr[3] = { 0xcab, 0xcac, 0xcad };         // 0x5252bc

// A player of the session: CNetPlayerInfo (NetSettings.h).
// NS_L1 .. NS_L9 below are chains of empty inlines defined at the end of the TU; the call at the
// top of each function changes only the order in which cl emits the functions (no code).
inline void NS_L1(); inline void NS_L2(); inline void NS_L3(); inline void NS_L4(); inline void NS_L5(); inline void NS_L6(); inline void NS_L7(); inline void NS_L8(); inline void NS_L9();  // FITTED: empty late inlines (emission order), defined after ~CPageNetSession










// The session state: INetState (NetSettings.h).
#define NetStateS() GetNetState()















// ---- other TUs
struct IChatInput {
    virtual void Send(char* text, int a, int b);    // slot 0
};
struct IChatInput2 {
    virtual void Reset(int a);                      // slot 0
};
struct IMasterInstS {                               // the "Multiplayer.Master" instance
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08();
    virtual void Update(float dt);                  // slot 9 (+0x24)
};
class CNetChat {                                    // 0x1018c bytes, ctor 0x4afa70 (Menu/ListModelCtl_ext.h)
public:
    CNetChat(int a);
    virtual ~CNetChat();
    virtual void _v01(); virtual void _v02(); virtual void _v03(); virtual void _v04();
    virtual void _v05(); virtual void _v06(); virtual void _v07(); virtual void _v08();
    virtual void Update(float dt);                  // slot 9 (+0x24)
    virtual void _v10(); virtual void _v11(); virtual void _v12();
    virtual void Attach(MenuItem* edit, int a, int b);  // slot 13 (+0x34)
    char _04[0x68 - 4];
    IChatInput m_input;         // +0x68
    IChatInput2 m_input2;       // +0x6c
    char _70[0x1018c - 0x70];
};
struct ISavePrompt {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10();
    virtual int IsDirty();                          // slot 11 (+0x2c)
};
int GetMultiplayerValue(sVirtual* obj);             // 0x44c160 (PageGame.cpp; the session's 0xab0550ba value is its save prompt object)
struct CMissionEntry {                              // CChatLines::Get (PageReplay.h CReplayEntry)
    char _00[0xc];
    int m_campaign;             // +0x0c
    int m_date;                 // +0x10
};
extern int g_CampaignMode;                                                      // 0x5f603c
extern int g_subVersion;                                                      // 0x5f6040
extern int g_startYear;                                                         // 0x5f5fb4
void SetCampaignDate(int a);                                                    // 0x445b60
// CCareer::SetCrewConfig (0x4f8af0): ../GameShared.h
// (the master's local object: MPMaster.h IMultiplayerSession::GetLocal)





struct INetGameS {                                  // interface 0xab0550ba
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08();
    virtual int GetLocalID();                       // slot 9 (+0x24)
    virtual void _v10();
    virtual int IsServer();                         // slot 11 (+0x2c)
    virtual void _v12(); virtual void _v13();
    virtual struct CNetGameInfoS* GetInfo();        // slot 14 (+0x38)
    virtual void _v15(); virtual void _v16(); virtual void _v17();
    virtual void Kick(int id);                      // slot 18 (+0x48)
};
struct INetSyncS {                                  // interface 0xab0440ba
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05();
    virtual void Begin(int a, unsigned int seed);   // slot 6 (+0x18)
    virtual void _v07();
    virtual void Stop(int a);                       // slot 8 (+0x20)
    virtual void _v09();
    virtual void Start();                           // slot 10 (+0x28)
};
struct CNetGameInfoS {
    char _000[0x1b8];
    int m_starting;             // +0x1b8
};
struct IMessengerS {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04();
    virtual void Dispatch();                        // slot 5 (+0x14)
};
// The master's local object answering interface iid (a macro: one more inline level
// changes cl's block layout).
__forceinline sRuntimeInstance* GetLocalObjectF(unsigned int iid)
{
    IMultiplayerSession* m = GetMultiplayerMaster();
    sRuntimeInstance* local = m ? m->GetLocal() : 0;
    if (!local) return 0;
    return (sRuntimeInstance*)local->Message(iid, 0, 0);
}
#define GetLocalObject(iid) GetLocalObjectF(iid)

// ---- MessageNet stream helpers first instantiated here (16-bit big-endian).
class CNetStreamS : public CNetStream {
public:
    __declspec(noinline) bool WriteShort(unsigned short v);  // defined after Serialize (FITTED, emission order)













    __declspec(noinline) bool ReadShort(void* v);  // defined after Serialize (FITTED, emission order)













    __forceinline bool SerializeShort(void* v)
    {
        if (writing)
            return WriteShort(*(unsigned short*)v);
        return ReadShort(v);
    }
};

// ---- the message layers (same pattern as Mission/MisNet.h TMisNetMsg/TNetMessage)
template <unsigned short ID> class TNetSessMsg;  // FITTED (emission order): the one instance is an explicit specialisation (ordinary inline members; same names and code)
template <> class TNetSessMsg<0x8106> : public CMessage {
public: enum { ID = 0x8106 };
    SIDNet m_netID;                              // +24
    TNetSessMsg(bool owned);   // defined after GetInterface (FITTED)
    static void operator delete(void* p) { EngFree(p); NS_L3(); }  // FITTED (emission order, codegen-recipes item 108; no code)
    virtual ~TNetSessMsg();    // defined after GetInterface (FITTED)




    virtual unsigned short GetObjectType/**/() { return ID; }   // (sh3match: bound by its line-320 mention)
    virtual SIDNet& GetID() { return m_netID; }
    virtual void Serialize(CMsgStream* s) = 0;
};

template <class BASE, unsigned int DEST>
class TNetSessSend : public BASE {
public: static void operator delete(void* p) { EngFree(p); NS_L5(); }  // FITTED (emission order, codegen-recipes item 108; no code)
    TNetSessSend(bool owned) : BASE(owned) {}
    virtual ~TNetSessSend()
    {
        if (this->m_bStatic && (this->m_Flags & 0x84))
            MsgNet::GetDefaultMessenger()->CancelMessage(this);
    }
    virtual void* GetInterface(unsigned int iid, unsigned short cls)
    {
        if (iid == 0xef92d140 && cls == 0)
            return static_cast<IMessage*>(this);
        return 0;
    }
    virtual unsigned short GetRole() { return 0; }
    virtual unsigned int GetPhysicalDest() { return DEST; }
};
class CGameSettingsMessage; namespace MsgNet { template <> inline void TObjectCreator<CGameSettingsMessage, 0x8106>::operator delete/**/(void* p) { EngFree(p); NS_L3(); } template <> TObjectCreator<CGameSettingsMessage, 0x8106>::TObjectCreator(); template <> TObjectCreator<CGameSettingsMessage, 0x8106>::~TObjectCreator(); }  // FITTED (emission order): IMessageNet.h body
// The session settings sent by the host / the ready flags sent by the clients (0x8106).
class CGameSettingsMessage : public TNetSessSend<TNetSessMsg<0x8106>, 1> {
public:
    typedef TNetSessSend<TNetSessMsg<0x8106>, 1> Base;
    static const char* GetStaticName() { return "CGameSettingsMessage"; }
    static MsgNet::TObjectCreator<CGameSettingsMessage, 0x8106> s_creator;
    CGameSettingsMessage(bool owned);   CGameSettingsMessage();  static void operator delete(void* p) { EngFree(p); NS_L5(); }  // the creator's ctor / the page's (FITTED, see SendSettings); operator delete: FITTED (emission order, no code)
    // (implicit virtual destructor, as in sh3.exe: ??_GCGameSettingsMessage is then byte-identical to TNetSessSend's and ICF-folded into 0x4832b0, which both vftables reach through the one thunk 0x482f00)
    virtual void Serialize(CMsgStream* s);

    int m_type;                 // +0x28  0 session settings (CNetSettings), 1 "send me the settings"
                                //        (posted by a page that opens), 2 one player's boat / side /
                                //        ready, 3 a client is ready, 4 the briefing text
    int m_value;                // +0x2c  types 2 and 3: the player id
};

MsgNet::TObjectCreator<CGameSettingsMessage, 0x8106> CGameSettingsMessage::s_creator;   // .data 0x53cc54

// (the page default ctor: defined after CGameSettingsMessage(bool); FITTED, emission order)




// ---- a list box bound to a byte setting: ListBinder.h

// The players of the session.  Sort columns: 0 ping, 1 boat, 2 side, 3 CNetPlayerInfo::m_21.
class CNetSessionModel : public TListModel<CNetPlayerInfo*> {
public:
    CNetSessionModel(INetState* state) { m_state = state; }
    virtual int GetKey(int i) { return m_state->GetPlayer(i, 0)->m_id; }
    virtual int GetCount() { return m_state->GetPlayerCount(0); }
    virtual CNetPlayerInfo* GetItem(int i) { return m_state->GetPlayer(i, 0); }
    virtual bool Compare(CNetPlayerInfo* a, CNetPlayerInfo* b, int col)
    {
        switch (col) {
        case 0:
            return a->m_ping < b->m_ping;
        case 1:
            return strcmp(a->m_10, b->m_10) == -1;
        case 2:
            return a->m_side < b->m_side;
        case 3:
            return a->m_21 < b->m_21;
        }
        return false;
    }
    virtual void FormatRow(CNetPlayerInfo* p, std::string& text);
    virtual int GetSourceVersion()
    {
        if (!m_state)
            m_state = NetStateS();
        if (m_state)
            return m_state->GetVersion();
        return 0;
    }

    INetState* m_state;        // +0x24
};

// CListBinder (ListBinder.h): fills a horizontal list box with the given menu strings and keeps
// it in step with a byte setting (Action copies the selection into *value, or a changed *value
// into the selection).  The constructor selects the setting's current value.
// FUNCTION: SH3 0x00482460
CListBinder::CListBinder(MenuHorizListBox* list, const int* strIDs, int count, char* value)
    : sController((sRuntimeInstance**)((char*)list + 0x24))
{ NS_L1();  // FITTED (emission order; no code)
    m_value = value;
    Assign(list, 0, 0);
    Reset();
    list->SetType(0, 0);
    list->m_160 = true;
    list->Clear();
    for (int i = 0; i < count; i++)
        list->AddItemID(strIDs[i]);
    if (m_value) {
        m_sel = *m_value;
        list->SetSelection(m_sel);
    }
}
namespace MsgNet { template <> inline IObjectCreator* TObjectCreator<CGameSettingsMessage, 0x8106>::GetCreator/**/() { NS_L1(); return &CGameSettingsMessage::s_creator; } template <> inline char const* TObjectCreator<CGameSettingsMessage, 0x8106>::GetName/**/() { NS_L1(); return "CGameSettingsMessage"; } }  // FITTED (emission order, codegen-recipes item 107)
// FUNCTION: SH3 0x00482500 CListBinder::GetClassID
// FUNCTION: SH3 0x00482510 CListBinder::IsKindOf
// FUNCTION: SH3 0x00482550 TObjectCreator<CGameSettingsMessage>::GetName
// FUNCTION: SH3 0x00482540 TObjectCreator<CGameSettingsMessage>::GetCreator
// FUNCTION: SH3 0x00482560
void* CPageNetSession::GetInterface(unsigned int iid, unsigned short role)
{ NS_L1();   CGameSettingsMessage::s_creator.GetCreator(); CGameSettingsMessage::s_creator.GetName/**/();  // FITTED: dead direct references (item 107: the creator pair compiles above)
    if (iid == 0x6905)
        return static_cast<CNetPageObject*>(this);
    return 0;
}
#ifdef PAGENETSESSION_EMIT_ORDER
// FUNCTION: SH3 0x00482580 CNetPageObject::GetObjectType
// FUNCTION: SH3 0x00482590 CNetPageObject::GetID
// FUNCTION: SH3 0x004825a0 CGameSettingsMessage::GetObjectType (folded with the creator's GetType)
// FUNCTION: SH3 0x004825b0 TNetSessMsg<0x8106> adjustor
inline CNetPageObject::~CNetPageObject() { NS_L1(); if (!m_netID.IsNil()) MsgNet::GetDefaultIDManager()->ReleaseID(m_netID); } inline CNetPageObject::CNetPageObject() { NS_L1(); } inline void CNetPageObject::operator delete(void* p) { EngFree(p); NS_L2(); }  // FITTED: PageNetSession.h's body, its vftable here (emission order)
#endif
#include "PagesL_ext.h"   // CListBoxH (ItemAt, GetSelText 0x4825c0, SelText)
inline TNetSessMsg<0x8106>::TNetSessMsg(bool owned) : CMessage(owned) { NS_L1(); } inline TNetSessMsg<0x8106>::~TNetSessMsg() { NS_L1(); if (!m_netID.IsNil()) MsgNet::GetDefaultIDManager()->ReleaseID(m_netID); }  // FITTED: TNetSessMsg's members, its vftable here (GetObjectType() follows); the text of the selected item ("" if none) below
namespace MsgNet { template <> inline TObjectCreator<CGameSettingsMessage, 0x8106>::TObjectCreator() { NS_L1(); Register(this); } template <> inline TObjectCreator<CGameSettingsMessage, 0x8106>::~TObjectCreator() { NS_L1(); UnRegister(0x8106); } }  // FITTED (import order, fableL18; declared with the operator delete above): IMessageNet.h bodies + the late call, defined here.  sh3.exe loads Register / ~IObjectCreator / UnRegister behind GetInterface@CMessage of the TNetSessMsg constructor, so the constructor and destructor of the creator were compiled behind it; as members of the header template they come out in front of every function of this TU (every COMDAT byte-identical either way)
//
// FUNCTION: SH3 0x004825c0
char* CListBoxH::GetSelText()
{ NS_L1();   CGameSettingsMessage::s_creator.GetName();  // FITTED: dead direct reference (sh3match binds GetName by its first `GetName(` line, after the GetCreator one; no code)
    return ItemAt(m_sel);
}

// FUNCTION: SH3 0x004825e0
void CListBinder::Action(float dt)
{ NS_L1();  // FITTED (emission order; no code)
    if (!m_value)
        return;
    MenuListBox* list = (MenuListBox*)target;
    int sel = list->m_sel;
    if (sel != m_sel) {
        m_sel = sel;
        *m_value = (char)sel;
    } else if (*m_value != sel)
        list->SetSelection(*m_value);
}

// FUNCTION: SH3 0x00482620
CPageNetSession::CPageNetSession(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x52000000)
{ NS_L1();  // FITTED (emission order; no code)
    m_140[0] = 0;
    m_header[0] = 0;
    m_info[0] = 0;
    m_114 = 0;
    m_118 = 0;
    m_ready = 0;
    m_model = 0;
    m_chat = 0;
    m_chatList = 0;
    m_gameType = 0;
    m_startFailed = false;      // GB-07
    m_defaultFocus = 0x52000007;
    m_escPage = 0x51000000;
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x004826f0 CPageNetSession adjustor (CNetPageObject deleting destructor)

// FUNCTION: SH3 0x00482700
void CPageNetSession::RemapText(char** from)
{ NS_L1();  // FITTED (emission order; no code)
    if (from)
        MenuText::RemapText(from);
    MenuItem* header = FindByID(0x52000002, 0, 0);
    if (header) {
        char* s34 = g_MenuStrings.GetString(0x34);
        char* s33 = g_MenuStrings.GetString(0x33);
        char* sbfb = g_MenuStrings.GetString(0xbfb);
        char* scf1 = g_MenuStrings.GetString(0xcf1);
        sprintf(m_header, "%s `T220`%s `T300`%s `T400`%s `T500`%s", scf1, sbfb, s33, s34,
                g_MenuStrings.GetString(0xbe1));
        header->SetText(m_header);
    }
}

// The session settings text (0x52000004): mission (the file name, or the generated-mission type),
// realism preset, option m_40[1], option m_40[4] and the briefing, values highlighted in orange.
STAB_SWITCH(FixNetMissionLine, 1)       // GB-12
// FUNCTION: SH3 0x004827c0 (int locals for the string ids: codegen-recipes item 21)
void CPageNetSession::UpdateInfo(bool reset)
{ NS_L1();  // FITTED (emission order; no code)
    if (reset)
        m_info[0] = 0;
    CNetSettings* net = &g_pGame->m_net;
    char* lan;
    // GB-12 (B, FixNetMissionLine): m_3c (session type) is set only on the host's settings page and is not
    // sent; use the mission file name that is sent (m_45), and "Generated" (string 3062) when it is empty
    // (the generated path clears it).  Same text on host and clients; nothing on the wire changes.
    if (STAB_FIX(FixNetMissionLine))
        lan = net->m_45[0] ? net->m_45 : g_MenuStrings.GetString(s_gameTypeStr[1]);
    else if (!net->m_3c)
        lan = net->m_45;
    else
        { int t = s_gameTypeStr[net->m_3c]; lan = g_MenuStrings.GetString(t); }
    int len = strlen(m_info);
    int yesNo = s_yesNoStr[STAB_SEL((unsigned char)net->m_40[4] > 1 ? 0 : (unsigned char)net->m_40[4], (unsigned char)net->m_40[4])];   // GB-03: the host's byte indexes a 2-entry table
    char* sbf4 = g_MenuStrings.GetString(0xbf4);
    int a4 = s_a4Str[STAB_SEL((unsigned char)net->m_40[1] > 1 ? 0 : (unsigned char)net->m_40[1], (unsigned char)net->m_40[1])]; char* sa4 = g_MenuStrings.GetString(a4);
    char* sbfa = g_MenuStrings.GetString(0xbfa);
    int ac = s_acStr[STAB_SEL((unsigned char)net->m_40[0] > 3 ? 0 : net->m_40[0], net->m_40[0])]; char* sac = g_MenuStrings.GetString(ac);
    char* sbd4 = g_MenuStrings.GetString(0xbd4);
    char* s8 = g_MenuStrings.GetString(8);
    sprintf(m_info + len,
            "%s: `C0xE26522FF`%s\n`C0x00000000`%s: `C0xE26522FF`%s\n`C0x00000000`%s: `C0xE26522FF`%s\n`C0x00000000`%s: `C0xE26522FF`%s\n`C0x00000000`\n%s",
            s8, lan, sbd4, sac, sbfa, sa4, sbf4,
            g_MenuStrings.GetString(yesNo), net->m_text.m_text);
}
void CChatLines::Clear() { while (m_head) delete m_head; m_count = 0; }   // this object's own copy of the list's Clear (sh3.exe: folded into 0x456f80, PageUboat's instance; no address of its own. fableL20, alias-decisions.md)
// Page closing.  Ignored while the session is busy (status 6..8).  The first close in a live
// session (status 4/5) only leaves the session (Command 0), after asking when the save prompt
// object reports unsaved changes; the page itself closes on the next call.
// FUNCTION: SH3 0x00482910
void CPageNetSession::Refresh()
{ NS_L1();  // FITTED (emission order; no code)
    INetState* state = NetStateS();
    STAB_DO(if (!state) { if (m_chat) { delete m_chat; m_chat = 0; } if (m_chatList) m_chatList->Clear(); m_lines.Clear(); MenuPage::Refresh(); Show(false, 0.001f, true); return; }) if (state->GetStatus() == 7 || state->GetStatus() == 8 || state->GetStatus() == 6)
        return;
    if (m_open && (state->GetStatus() == 5 || state->GetStatus() == 4)) {
        ISavePrompt* prompt = (ISavePrompt*)GetMultiplayerValue(0);
        if (prompt && prompt->IsDirty()
            && g_pExitPrompt_r3->Ask("", g_MenuStrings.GetString(0xbef), 0) == 1)
            return;
        state->Command(0, 0);
        return;
    }
    if (m_chat) {
        delete m_chat;
        m_chat = 0;
    }
    m_chatList->Clear();
    m_lines.Clear();
    MenuPage::Refresh();
    Show(false, 0.001f, true);
}

// Session events (b event, a state, c error): the session failed or ended (event 5 state 6,
// event 6 state 0/1, events 7/8 state 1): error box where there is one, back to the lobby.
// FUNCTION: SH3 0x00482a50
void CPageNetSession::OnNetEvent(int b, int a, int c)
{ NS_L1();  // FITTED (emission order; no code)
    switch (b) {
    case 5:
        if (a == 6) {
            ShowNetError(c);
            Open(m_escPage, 0);
        }
        break;
    case 6:
        if (a >= 0 && a <= 1) {
            g_pGame->m_page2a->Close();
            Open(m_escPage, 0);
        }
        break;
    case 7:
    case 8:
        if (a == 1) {
            ShowNetError(c);
            Open(m_escPage, 0);
        }
        break;
    }
}
CMissionEntry* CChatLines::Get(int i) { if (i < m_count && m_count) { int j = 0; sAutoList* p = (sAutoList*)m_head; while (j < i && p) { p = p->next; j++; } return j == i ? (CMissionEntry*)p : NULL; } return NULL; }   // this object's own copy of the list's Get (sh3.exe: folded into 0x471420; fableL20)
// The game starts (the host's game info says so): the chosen boat entry gives the campaign
// type, boat version and year (game date set from it), the crew is configured for the player's
// side (side + 1), the session's realism preset is loaded, the sync object started and the
// mission loaded through the session (Command 6).
// FUNCTION: SH3 0x00482b10
void CPageNetSession::StartGame()
{ NS_L1();  // FITTED (emission order; no code)
    STAB_RET(!GetLocalObject(0xab0550ba)) if (!((INetGameS*)GetLocalObject(0xab0550ba))->GetInfo())   // GB-14
        return;
    int sel;
    if (m_chatList->m_state != 1 || (sel = m_chatList->m_sel) == -1)
        sel = 0;
    CMissionEntry* e = m_lines.Get(sel); STAB_DO(if (!e || (unsigned int)e->m_campaign >= 12 || !NetStateS()->GetLocalPlayer() || !GetLocalObject(0xab0440ba)) { g_pExitPrompt_r3->ShowOK(g_MenuStrings.GetString(0xbc2), g_MenuStrings.GetString(0xcb7)); m_startFailed = true; return; })   // GB-08: no boat entry / local player / sync object (GB-07: once)
    g_CampaignMode = g_subAmmoCfg[e->m_campaign].m_type;
    g_subVersion = g_subAmmoCfg[e->m_campaign].m_version;
    g_startYear = e->m_date;
    SetCampaignDate(0);
    ((CCareer*)g_pGame->m_sim->m_career)->SetCrewConfig(NetStateS()->GetLocalPlayer()->m_side + 1);
    GetGameplaySettings()->LoadDefaultSettings((EDefaultSettings)STAB_SEL((unsigned char)g_pGame->m_net.m_40[0] > 3 ? 0 : g_pGame->m_net.m_40[0], g_pGame->m_net.m_40[0]));   // GB-03: the host's byte indexes the 4-entry s_szDifficulty (out of range: Easy)
    ((INetSyncS*)GetLocalObject(0xab0440ba))->Start();
    void* mission = (char*)g_pGame->m_sim->m_7ec + 0x2c18;
    if (!NetStateS()->Command(6, mission)) {
        char* title = g_MenuStrings.GetString(0xbc2);
        g_pExitPrompt_r3->ShowOK(title, g_MenuStrings.GetString(0xcb7));
        STAB_DO(m_startFailed = NetStateS()->GetStatus() == 5)   // GB-07: Action does not run a start that failed in the room state (5) again; a refusal in another state (Request6 wants 5) is retried as before
        return;
    }
    m_netID.SetNil();
    m_open = false;
}

// FUNCTION: SH3 0x00482d60 TNetSessSend::GetPhysicalDest<1>
// FUNCTION: SH3 0x00482d70 TNetSessSend<TNetSessMsg<0x8106>,1>::~TNetSessSend
// FUNCTION: SH3 0x00482de0 CNetPageObject scalar deleting destructor
// FUNCTION: SH3 0x00482e30 TNetSessMsg<0x8106> scalar deleting destructor
// FUNCTION: SH3 0x00482e80 TObjectCreator<CGameSettingsMessage> scalar deleting destructor
// FUNCTION: SH3 0x00482ec0 CGameSettingsMessage::CGameSettingsMessage
CGameSettingsMessage::CGameSettingsMessage(bool owned) : Base(owned) { NS_L4(); m_Flags = 0x100; } __forceinline CGameSettingsMessage::CGameSettingsMessage() : Base(false) { NS_L4(); m_Flags = 0x100; }  // FITTED (emission order, codegen-recipes item 108; no code)
// FUNCTION: SH3 0x00482f00 CGameSettingsMessage adjustor
// Posts a CGameSettingsMessage of `type` to the page's peer object (m_netID).  Type 3 (ready)
// also marks the local player ready; types 2 and 3 carry the local player id.
// FUNCTION: SH3 0x00482f10
void CPageNetSession::SendSettings(int type)   // (sh3match binding hint, no code: 0x482f00 above is CGameSettingsMessage's own thunk, ??_ECGameSettingsMessage(W3) = ??_ECGameSettingsMessage@@W3AEPAXI@Z; it is emitted right after CGameSettingsMessage(bool), as in sh3.exe; TNetSessSend's byte-identical one was ICF-folded into it)
{ NS_L4();  // FITTED (emission order; no code)
    CGameSettingsMessage* msg = new CGameSettingsMessage;
    msg->m_To = m_netID;
    msg->m_type = type;
    STAB_DO(if ((type == 2 || type == 3) && !NetStateS()->GetLocalPlayer()) { delete msg; return; }) switch (type) {   // GB-04
    case 3:
        msg->m_value = NetStateS()->GetLocalPlayer()->m_id;
        NetStateS()->GetLocalPlayer()->m_ready = true;
        break;
    case 2:
        msg->m_value = NetStateS()->GetLocalPlayer()->m_id;
        break;
    }
    MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
}

// A received CGameSettingsMessage (already deserialised into the settings / player records):
// 0 / 4 refresh the settings text; 1 (a page asks) answer with the settings and the briefing
// when the save prompt object reports changes, then with the local player's record; 2 if it is
// the local player's own record and the session fixes the boat (m_40[2] == 0) or the side
// (m_40[3] == 0), adopt the received choice and echo it; 3 mark that player ready.
// FUNCTION: SH3 0x004830a0
bool CPageNetSession::HandleMessage(IBaseObject* sender)
{ NS_L4();  // FITTED (emission order; no code)
    CGameSettingsMessage* msg = (CGameSettingsMessage*)sender;
    switch (msg->m_type) {
    case 0:
    case 4:
        UpdateInfo(true);
        return true;
    case 1:
        if (((ISavePrompt*)GetMultiplayerValue(0))->IsDirty()) {
            SendSettings(0);
            SendSettings(4);
        }
        SendSettings(2);
        return true;
    case 2:
        if (msg->m_value == NetStateS()->GetLocalID(0)
            && (!g_pGame->m_net.m_40[2] || !g_pGame->m_net.m_40[3])) {
            CNetPlayerInfo* src = ((INetState*)GetSessionState(0))->FindPlayer(msg->m_value, 0);
            CNetPlayerInfo* dst = ((INetState*)GetSessionState(0))->GetLocalPlayer(); STAB_RETV(!src || !dst, true)   // SH3B-46
            if (!g_pGame->m_net.m_40[2]) {
                strcpy(dst->m_10, src->m_10);
                m_chatList->SelectItem(dst->m_10);
            }
            if (!g_pGame->m_net.m_40[3]) {
                char side = src->m_side;
                dst->m_side = side;
                m_gameType = side;
            }
            SendSettings(2);
        }
        return true;
    case 3: {
        CNetPlayerInfo* p = NetStateS()->FindPlayer(msg->m_value, 0);
        if (p)
            p->m_ready = true;
        return true;
    }
    }
    return true;
}
// FUNCTION: SH3 0x00483280 TObjectCreator<CGameSettingsMessage>::CreateObject -- calls the out-of-line CGameSettingsMessage(bool) 0x482ec0; the page's sites inline a FITTED __forceinline default ctor (Pages TU_MAP, netpg2 pass)
// FUNCTION: SH3 0x004832b0 CGameSettingsMessage scalar deleting destructor

// Page opened.  Back leads to the lobby the player came from.  Without a game object or a
// local player the session failed: back with its error.  Otherwise: host-only controls follow
// IsServer, the chat is attached to edit box 0x52000009, the boat list filled, the page
// registered as a MessageNet object (world 0) and a type 1 message posted to get the settings.
// FUNCTION: SH3 0x004832d0
void CPageNetSession::ResetAlpha()
{ NS_L6();  // FITTED (emission order; no code)
    m_escPage = GetSessionGame() ? 0x2c000000 : 0x51000000;
    IMasterInstS* inst = (IMasterInstS*)sRuntimeClass::GetRuntimeClass("Multiplayer.Master");
    if (inst)
        inst = (IMasterInstS*)((sRuntimeClass*)inst)->CreateInstance(NULL, 0, 0);
    STAB_DO(if (!inst || !NetStateS()) { Open(m_escPage, 0); return; }) inst->Update(0);   // GB-14
    INetGameS* game = (INetGameS*)GetLocalObject(0xab0550ba);
    if (game && NetStateS()->GetLocalPlayer()) {
        MenuPage::ResetAlpha();
        Show(true, 0.001f, true);
        bool server = game->IsServer() != 0;
        if (m_ready)
            m_ready->m_state = !server;
        MenuItem* item = FindByID(0x52010000, 0, 0);
        if (STAB_SEL(!server && item, !server))   // GB-15
            item->Refresh();
        STAB_DO(if (m_chatList) m_chatList->m_focusable = 0) STAB_ORIG(m_chatList->m_focusable = 0)   // GB-15
        STAB_DO(if (m_128) ((MenuControl*)m_128)->m_focusable = 0) STAB_ORIG(((MenuControl*)m_128)->m_focusable = 0)   // GB-15
        MenuItem* edit = FindByID(0x52000009, 0, 0);
        if (edit && !m_chat) {
            m_chat = new CNetChat(0);
            m_chat->Attach(edit, 0, 0);
        }
        UpdateInfo(true);
        STAB_DO(if (m_chatList) ((CSubTypeList*)&m_lines)->Fill((CSubTypeListCtl*)m_chatList, 0)) STAB_ORIG(((CSubTypeList*)&m_lines)->Fill((CSubTypeListCtl*)m_chatList, 0))   // GB-15 / A2-EXE-17: Fill clears the list first
        MsgNet::IIDManager* idm = MsgNet::GetDefaultIDManager();
        unsigned char world = idm->SetCrtWorld(0);
        if (m_chat)
            m_chat->m_input2.Reset(0);
        CNetPageObject* obj = this;
        SIDNet id = idm->RegisterObject(obj);
        m_netID = id;
        idm->SetCrtWorld(world);
        m_gameType = NetStateS()->GetLocalPlayer()->m_side;
        CGameSettingsMessage* msg = new CGameSettingsMessage;
        msg->m_To = m_netID;
        msg->m_type = 1;
        MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
        Message(0xaaaa000e, 0x52000005, 0);
        m_open = true;
        m_startFailed = false;  // GB-07: a new visit of the room
        return;
    }
    Open(m_escPage, 0);
    int err = NetStateS()->GetError();
    if (err != 0x29a && !g_pExitPrompt_r3->m_running) {
        char* title = g_MenuStrings.GetString(0xbc2);
        g_pExitPrompt_r3->ShowOK(title, GetNetErrorText(err));
    }
}

// Wire format (NetStream.h): destination id (short) and machine (byte), type (int), then
// type 4 the briefing, type 0 the session settings, type 2 the player id and that player's
// boat name, side and ready flag (read straight into the session's record), type 3 the id.
// FUNCTION: SH3 0x004836d0
void CGameSettingsMessage::Serialize(CMsgStream* s)
{ NS_L6();  // FITTED (emission order; no code)
    CNetStreamS* st = (CNetStreamS*)s;
    st->SerializeShort(&m_To.id);
    st->SerializeByte(&m_To.machine);
    st->SerializeInt(&m_type);
    switch (m_type) {
    case 4:
        g_pGame->m_net.m_text.Serialize(st);
        break;
    case 0:
        g_pGame->m_net.Serialize(st);
        break;
    case 2: {
        st->SerializeInt(&m_value);
        CNetPlayerInfo* p = NetStateS()->FindPlayer(m_value, 0);
        if (p) {
            STAB_DO(char t[0x100]; if (st->writing) st->SerializeString(p->m_10); else if (st->ReadString(t)) StabCopy(p->m_10, t, sizeof(p->m_10))) STAB_ORIG(st->SerializeString(p->m_10))   // GB-01: a peer's boat name cut to the 16-byte field
            st->SerializeByte(&p->m_side); STAB_DO(if ((unsigned char)p->m_side > 2) p->m_side = 0)   // GB-03: side indexes 3-entry tables
            st->SerializeByte(&p->m_ready);
        }
        break;
    }
    case 3:
        st->SerializeInt(&m_value);
        break;
    }
}
inline bool CNetStreamS::WriteShort(unsigned short v) { if (0) ((CGameSettingsMessage*)0)->CGameSettingsMessage::Serialize(0); if (error) return false; if (pos + 2 > size) { error = true; return false; } unsigned char* p = buffer + pos; p[0] = (unsigned char)(v >> 8); p[1] = (unsigned char)v; pos += 2; return true; }  // FITTED (emission order: the dead reference makes Serialize's call a DFS back edge, so WriteShort follows it; no code)
// FUNCTION: SH3 0x00483890 CNetStreamS::WriteShort
// FUNCTION: SH3 0x004838d0 CNetStreamS::ReadShort
inline bool CNetStreamS::ReadShort(void* v) { if (0) WriteShort(0); if (error) return false; if (pos + 2 > size) { error = true; return false; } unsigned short x = *(unsigned short*)(buffer + pos); ((unsigned char*)v)[1] = (unsigned char)x; ((unsigned char*)v)[0] = (unsigned char)(x >> 8); pos += 2; return true; }  // FITTED (emission order: dead reference, ReadShort follows WriteShort; no code)
// Chat edit box done (0xaaaa0009): send the line.  Boat list selection (0xaaaa000e), while not
// ready: take the boat and send the player record; the case then falls through into the button
// cases (no button id matches).  Buttons: back; ready (clients); kick the selected player
// (host, not oneself); start (host; refused while another player is not ready): begins the
// synchronised start with a fresh random seed.  0x1a463f73: the net event sink.
// FUNCTION: SH3 0x00483910
int CPageNetSession::Message(int msg, unsigned int a, unsigned int b)
{ NS_L6();  // FITTED (emission order; no code)
    INetState* state = NetStateS();
    switch (msg) {
    case 0xaaaa0009:
        if (a == 0x5200000a) {
            MenuEditBox* edit = (MenuEditBox*)FindByID(0x5200000a, 0, 0); STAB_DO(if (!edit) break)   // GB-15
            if (m_chat)
                m_chat->m_input.Send(edit->m_text, 1, 0);
            edit->SetText("");
            edit->m_editing = false;
        }
        break;
    case 0xaaaa000e:
        if (a == 0x52000005 && STAB_SEL(NetStateS()->GetLocalPlayer() && !NetStateS()->GetLocalPlayer()->m_ready, !NetStateS()->GetLocalPlayer()->m_ready)) {   // GB-04
            char* text = ((CListBoxH*)m_chatList)->GetSelText();
            STAB_DO(StabCopy(NetStateS()->GetLocalPlayer()->m_10, text ? text : "", sizeof(NetStateS()->GetLocalPlayer()->m_10))) STAB_ORIG(strcpy(NetStateS()->GetLocalPlayer()->m_10, text))   // SH3B-46: boat class text cut to the 16-byte field
            SendSettings(2);
        }
    case BUTTON_RELEASED: {
        INetGameS* game = (INetGameS*)GetLocalObject(0xab0550ba);
        switch (a) {
        case 0x5200001c:
            Open(m_escPage, 0);
            break;
        case 0x52000007:
            if (!game)
                return 0;
            if (!game->IsServer())
                SendSettings(3);
            break;
        case 0x52010005: {
            CNetPlayerInfo* p = STAB_SEL(m_model && state && m_model->m_selKey != -1 ? state->FindPlayer(m_model->m_selKey, 0) : 0, m_model->GetSelectedItem());   // GB-16 / GB-15: the selection looked up by key (the record may just have been freed)
            if (!game || !p)
                return 0;
            int id = p->m_id;
            if (id != game->GetLocalID())
                game->Kick(id);
            return 0;
        }
        case 0x52010023:
            if (!game)
                return 0;
            if (!game->IsServer())
                break;
            STAB_DO(if (!state) return 0)   // GB-04: no net state (1.4b 0x483bb7 dereferences it at once): no start (A2-EXE-17: the local player is tested in the loop; the sync object behind it, as 1.4b reaches it only there)
            for (int i = 0; i < state->GetPlayerCount(0); i++) {
                CNetPlayerInfo* p = state->GetPlayer(i, 0);
                STAB_RETV(p && !state->GetLocalPlayer(), 0) if (p && p->m_id != state->GetLocalPlayer()->m_id && !p->m_ready) {   // A2-EXE-17: no local player at 1.4b's dereference: no start
                    g_pExitPrompt_r3->ShowOK("", g_MenuStrings.GetString(0xbe0));
                    return 0;
                }
            }
            STAB_DO(if (!GetLocalObject(0xab0440ba)) return 0) m_open = false;   // GB-04: no sync object (1.4b faults at 0x483c89, after the ready loop and its "not ready" box): no start
            ((INetSyncS*)GetLocalObject(0xab0440ba))->Begin(1, Random32());
            STAB_DO(if (m_118) ((MenuControl*)m_118)->m_focusable = 0) STAB_ORIG(((MenuControl*)m_118)->m_focusable = 0)   // GB-15 / A2-EXE-17
            break;
        }
        break;
    }
    case 0x1a463f73:
        return (int)static_cast<INetEventSink*>(this);
    }
    return MenuGroup::Message(msg, a, b);
}
// Per frame: updates the chat and the Multiplayer.Master instance, follows the session status
// (7 / 8: title texts 0xcaf / 0xcb0; 9: the game is loaded, open Page game 0x6b000000; 2, 4, 6:
// status line texts; 5: in the room; any other: error and back), dispatches the queued network
// messages, enables the controls for the client or the host role (the host's start button only
// when every other player is ready; boat and side lists locked once ready or when the session
// fixes them), sends the side when it changed, and starts the game when the host's game info
// reports it.
// FUNCTION: SH3 0x00483cf0
void CPageNetSession::Action(float dt)
{ NS_L6();  // FITTED (emission order; no code)
    MenuPage::Action(dt);
    if (m_state != 1)
        return;
    if (m_chat)
        m_chat->Update(dt);
    sRuntimeClass* cls = sRuntimeClass::GetRuntimeClass("Multiplayer.Master"); STAB_RET(!cls || !NetStateS())   // GB-14
    ((IMasterInstS*)(!cls ? NULL : cls->CreateInstance(NULL, 0, 0)))->Update(dt);
    INetSyncS* sync = (INetSyncS*)GetLocalObject(0xab0440ba);
    switch (NetStateS()->GetStatus()) {
    case 7:
        STAB_DO(if (m_12c) m_12c->SetTextID(0xcaf)) STAB_ORIG(m_12c->SetTextID(0xcaf))   // GB-15
        return;
    case 8:
        STAB_DO(if (m_12c) m_12c->SetTextID(0xcb0)) STAB_ORIG(m_12c->SetTextID(0xcb0))   // GB-15
        return;
    case 9:
        STAB_DO(if (m_12c) m_12c->SetTextID(0xbe1)) STAB_ORIG(m_12c->SetTextID(0xbe1))   // GB-15
        Open(0x6b000000, 0);
        return;
    case 2:
        g_pGame->m_page2a->SetStatusTextID(0xce7);
        break;
    case 4:
        g_pGame->m_page2a->SetStatusTextID(0xccb);
        break;
    case 6:
        g_pGame->m_page2a->SetStatusTextID(0xbf0);
        break;
    case 5:
        g_pGame->m_page2a->Close();
        break;
    default:
        ShowNetError(NetStateS()->GetError());
        Open(m_escPage, 0);
        break;
    }
    ((IMessengerS*)MsgNet::GetDefaultMessenger())->Dispatch();
    INetGameS* game = (INetGameS*)GetLocalObject(0xab0550ba);
    if (!game)
        return;
    STAB_RET(!NetStateS()->GetLocalPlayer() || !m_12c || !m_114 || !m_ready || !m_chatList || !m_128 || (game->IsServer() && (!m_118 || !m_model))) if (!game->IsServer()) {   // GB-04 / GB-15: the original faults below on any of these
        m_12c->SetTextID(0xcae);
        if (m_114->m_state == 1)
            m_114->Refresh();
        m_ready->m_state = 1;
        CNetPlayerInfo* me = NetStateS()->GetLocalPlayer();
        if (me && !me->m_ready)
            ((MenuControl*)m_ready)->m_focusable = 1;
        else
            ((MenuControl*)m_ready)->m_focusable = 0;
        m_chatList->m_focusable = g_pGame->m_net.m_40[2] != 0;
        ((MenuControl*)m_128)->m_focusable = g_pGame->m_net.m_40[3] != 0;
    } else {
        m_12c->SetTextID(0xc9f);
        if (m_114->m_state == 0)
            m_114->ResetAlpha();
        m_ready->m_state = 0;
        CNetPlayerInfo* sel = STAB_SEL(m_model->m_selKey != -1 ? NetStateS()->FindPlayer(m_model->m_selKey, 0) : 0, m_model->GetSelectedItem());   // GB-16
        if (STAB_SEL(sel && m_120, sel))   // GB-15
            ((MenuControl*)m_120)->m_focusable = sel->m_id != game->GetLocalID();
        bool allReady = true;
        for (int i = 0; i < NetStateS()->GetPlayerCount(0); i++) {
            CNetPlayerInfo* p = NetStateS()->GetPlayer(i, 0);
            if (p && p->m_id != NetStateS()->GetLocalPlayer()->m_id && !p->m_ready) {
                allReady = false;
                break;
            }
        }
        ((MenuControl*)m_118)->m_focusable = allReady != 0;
        m_chatList->m_focusable = 1;
        ((MenuControl*)m_128)->m_focusable = 1;
    }
    if (NetStateS()->GetLocalPlayer()->m_ready) {
        m_chatList->m_focusable = 0;
        ((MenuControl*)m_128)->m_focusable = 0;
    }
    if (NetStateS()->GetLocalPlayer()->m_side != m_gameType) {
        NetStateS()->GetLocalPlayer()->m_side = m_gameType;
        SendSettings(2);
    }
    CNetGameInfoS* info = game->GetInfo();
    if (info) {
        // GB-07: the client keeps m_starting (its session state, Multiplayer Client.cpp OnStartGame) set
        // until the host stops the game or the session ends, so a failed StartGame ran again every frame
        // (the error box closed and reopened each frame, the session's start request repeated); with the
        // fixes it runs once per start, the error box stays, and the room can be left as usual.
        if (info->m_starting && STAB_SEL(!m_startFailed, true)) {
            if (g_pExitPrompt_r3 && g_pExitPrompt_r3->m_running)
                g_pExitPrompt_r3->m_done = true;
            StartGame();
        }
        STAB_DO(if (!info->m_starting) m_startFailed = false)   // GB-07: the next start is tried again
        sync->Stop(0);
    }
}


// FUNCTION: SH3 0x00484380 TListModel<CNetPlayerInfo*>::GetRowCount (also the lobby model's)
// FUNCTION: SH3 0x004843a0 TListModel<CNetPlayerInfo*>::Rebuild
// FUNCTION: SH3 0x00484420 TListModel<CNetPlayerInfo*>::Sort
// FUNCTION: SH3 0x00484480 TListModel<CNetPlayerInfo*>::SortPred
// FUNCTION: SH3 0x004844a0 std::_Sort<Row*>
// FUNCTION: SH3 0x00484610 std::_Unguarded_partition<Row*> (STL instance of _Sort)
// FUNCTION: SH3 0x004847d0 std::_Pop_heap_0<Row*> (STL instance of _Sort)
// FUNCTION: SH3 0x00484810 std::_Pop_heap<Row*> (STL instance of _Sort)
// FUNCTION: SH3 0x00484890 std::_Insertion_sort<Row*>
// FUNCTION: SH3 0x00484930 std::vector<Row>::push_back
// FUNCTION: SH3 0x004849c0 std::_Uninit_fill_n<Row>
// FUNCTION: SH3 0x00484a60 std::vector<Row>::insert
// FUNCTION: SH3 0x00484ad0 std::vector<Row>::_Insert_n
// FUNCTION: SH3 0x00484e90 std::_Uninit_copy<Row>
// FUNCTION: SH3 0x00484f40 CNetSessionModel::GetKey
// FUNCTION: SH3 0x00484f60 CNetSessionModel::GetCount
// FUNCTION: SH3 0x00484f70 CNetSessionModel::GetItem
// FUNCTION: SH3 0x00484f90 CNetSessionModel::Compare
// FUNCTION: SH3 0x00485070 CNetSessionModel::GetSourceVersion (also the lobby model's)

// One player row: name, ping (green below 15, else red), boat, side, ready mark.
// FUNCTION: SH3 0x004850d0 (int local for the side string id: codegen-recipes item 21; `inline` (FITTED, NetLobby evidence): emitted after the in-class model virtuals, as in sh3.exe)
inline void CNetSessionModel::FormatRow(CNetPlayerInfo* p, std::string& text)
{   NS_L1();  // FITTED: empty late inline (emission order, fableL14): with PagesH_ext.h precompiled GetSourceVersion 0x485070 waits for the PCH inline NetStateS, and FormatRow stays behind it
    char buf[0x400];
    const char* ready = p->m_ready ? "`C0x00FF00FF`x" : "`C0xFF0000FF`-";
    const char* color = p->m_ping < 0xf ? "`C0x00FF00FF`" : "`C0xFF0000FF`";
    int side = s_sideStr[STAB_SEL(StabClamp(p->m_side, 0, 2), p->m_side)]; sprintf(buf, "%s`T220`%s%u `C0x0``T280`%s `T380`%s `T500`%s", p->m_name, color, p->m_ping, p->m_10,
            g_MenuStrings.GetString(side), ready);   // GB-03: side clamped to the 3-entry table
    text = buf;
}

// After the menus are loaded: finds the controls, binds the player list to its model and the
// side list box to m_gameType.
// FUNCTION: SH3 0x00485160 (sh3.exe keeps `players` in ebp and calls EngAlloc through the IAT: one more `players` reference after the last allocation, here the FITTED identical-arm LinkMenuItemsV call; netpg3)
void CPageNetSession::SaveScrollOrigin()
{
    m_114 = FindByID(0x52010000, 0, 0);
    m_118 = FindByID(0x52010023, 0, 0);
    m_ready = FindByID(0x52000007, 0, 0);
    m_120 = FindByID(0x52010005, 0, 0);
    STAB_DO(if (MenuItem* t = FindByID(0x52000004, 0, 0)) t->SetText(m_info)) STAB_ORIG(FindByID(0x52000004, 0, 0)->SetText(m_info))   // GB-15
    MenuListBox* players = (MenuListBox*)FindByID(0x52000040, 0, 0);
    m_chatList = (MenuListBox*)FindByID(0x52000005, 0, 0);
    m_128 = FindByID(0x5200000f, m_parent, 0);
    m_12c = FindByID(0x5200000b, 0, 0);
    RemapText(0);
    if (players) {
        m_model = new CNetSessionModel(NetStateS());
        new CListModelCtl(players, m_model);
    }
    MenuHorizListBox* gameType = (MenuHorizListBox*)FindByID(0x5200000f, 0, 0);
    if (gameType)
        new CListBinder(gameType, s_sideStr, 3, &m_gameType);
    if (m_chatList)
        m_chatList->SetType(1, 0x14);
    if (m_118)
        if (players == m_118) LinkMenuItemsV(2, true, players, m_118); else LinkMenuItemsV(2, true, players, m_118);   // FITTED: identical arms (cl merges them after register allocation; no code), the one more `players` IL reference that gives sh3.exe's players-in-ebp allocation
    m_open = true;
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x00485350
CPageNetSession::~CPageNetSession()
{
    delete m_model;
    if (m_chat)
        delete m_chat;
}

// FUNCTION: SH3 0x00485400 CPageNetSession::`scalar deleting destructor'
inline void NS_L2_1(); inline void NS_L3_1(); inline void NS_L3_2(); inline void NS_L4_1(); inline void NS_L4_2(); inline void NS_L4_3(); inline void NS_L5_1(); inline void NS_L5_2(); inline void NS_L5_3(); inline void NS_L5_4(); inline void NS_L6_1(); inline void NS_L6_2(); inline void NS_L6_3(); inline void NS_L6_4(); inline void NS_L6_5(); inline void NS_L7_1(); inline void NS_L7_2(); inline void NS_L7_3(); inline void NS_L7_4(); inline void NS_L7_5(); inline void NS_L7_6(); inline void NS_L8_1(); inline void NS_L8_2(); inline void NS_L8_3(); inline void NS_L8_4(); inline void NS_L8_5(); inline void NS_L8_6(); inline void NS_L8_7(); inline void NS_L9_1(); inline void NS_L9_2(); inline void NS_L9_3(); inline void NS_L9_4(); inline void NS_L9_5(); inline void NS_L9_6(); inline void NS_L9_7(); inline void NS_L9_8(); inline void NS_L1() { } inline void NS_L2() { NS_L2_1(); } inline void NS_L2_1() { } inline void NS_L3() { NS_L3_1(); } inline void NS_L3_1() { NS_L3_2(); } inline void NS_L3_2() { } inline void NS_L4() { NS_L4_1(); } inline void NS_L4_1() { NS_L4_2(); } inline void NS_L4_2() { NS_L4_3(); } inline void NS_L4_3() { } inline void NS_L5() { NS_L5_1(); } inline void NS_L5_1() { NS_L5_2(); } inline void NS_L5_2() { NS_L5_3(); } inline void NS_L5_3() { NS_L5_4(); } inline void NS_L5_4() { } inline void NS_L6() { NS_L6_1(); } inline void NS_L6_1() { NS_L6_2(); } inline void NS_L6_2() { NS_L6_3(); } inline void NS_L6_3() { NS_L6_4(); } inline void NS_L6_4() { NS_L6_5(); } inline void NS_L6_5() { } inline void NS_L7() { NS_L7_1(); } inline void NS_L7_1() { NS_L7_2(); } inline void NS_L7_2() { NS_L7_3(); } inline void NS_L7_3() { NS_L7_4(); } inline void NS_L7_4() { NS_L7_5(); } inline void NS_L7_5() { NS_L7_6(); } inline void NS_L7_6() { } inline void NS_L8() { NS_L8_1(); } inline void NS_L8_1() { NS_L8_2(); } inline void NS_L8_2() { NS_L8_3(); } inline void NS_L8_3() { NS_L8_4(); } inline void NS_L8_4() { NS_L8_5(); } inline void NS_L8_5() { NS_L8_6(); } inline void NS_L8_6() { NS_L8_7(); } inline void NS_L8_7() { } inline void NS_L9() { NS_L9_1(); } inline void NS_L9_1() { NS_L9_2(); } inline void NS_L9_2() { NS_L9_3(); } inline void NS_L9_3() { NS_L9_4(); } inline void NS_L9_4() { NS_L9_5(); } inline void NS_L9_5() { NS_L9_6(); } inline void NS_L9_6() { NS_L9_7(); } inline void NS_L9_7() { NS_L9_8(); } inline void NS_L9_8() { } // FITTED (emission order)
// FUNCTION: SH3 0x0051b2f0 dynamic initializer of CGameSettingsMessage::s_creator
// FUNCTION: SH3 0x0051c900 atexit destructor of CGameSettingsMessage::s_creator
