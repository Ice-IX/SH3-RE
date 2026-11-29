// PageNetSync.cpp -- the "Page net sync" menu page (id 0x53000000): the multiplayer chat
// window, and the CPNSTextMessage network message carrying its lines.
// TU name reconstructed; code 0x485420-0x48644f, .rdata 0x5256f4-0x525887, .data 0x53cc58.
// Part of sh3.exe.  Chat range: unless the session option CNetSettings::m_40[1] is set, a line
// is neither sent nor shown while the IsOutOfRange tests fail (see there).
#if _MSC_VER >= 1900   // VS2022 (no PCH): the two opt-ins PageNetSync_pch.cpp defines for the VC7.1 build's /Yu
#define NETSTREAM_OOL(body) ;
#define PAGENETSYNC_OOL(body) ;
#endif
#include <math.h>
#include "PageNetSync_ext.h"
#include "PageNetSync.h"
inline void NSY_L1(); inline void NSY_L2();  // FITTED: empty late inlines (emission order), defined on the last line
// A chat line sent to the other players (type 0x1a45, 0x12c bytes).
class CPNSTextMessage : public CMessage {
public:
    static const char* GetStaticName() { return "CPNSTextMessage"; }
    static MsgNet::TObjectCreator<CPNSTextMessage, 0x1a45> s_creator;
    CPNSTextMessage(bool owned) : CMessage(owned) {}
    virtual ~CPNSTextMessage() {}
    virtual unsigned short GetObjectType/**/();   // defined after Clear (FITTED, emission order)
    virtual unsigned int GetPhysicalDest() { return 1; }
    virtual void Serialize(CMsgStream* s);

    char m_text[0x100];         // +0x24
    unsigned char m_world;      // +0x124  sender's machine
    float m_time;               // +0x128  display time
};
#include "../../Stability/Stability.h"
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
MsgNet::TObjectCreator<CPNSTextMessage, 0x1a45> CPNSTextMessage::s_creator;   // 0x53cc58

// Page closing: leaves the "Edit" command context if the input line was open and unregisters
// the page's network object.
// FUNCTION: SH3 0x00485420
void CPageNetSync::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.1f, true);
    if (m_editing) {
        m_editing = false;
        if (SH3Commands::IsContextActive("Edit"))
            SH3Commands::PopContext();
        g_MenuInput.RestoreModal();
    }
    MsgNet::TIDManager<IBaseObject>* mgr = MsgNet::GetDefaultIDManager();
    if (!m_id.IsNil()) {
        unsigned char world = mgr->SetCrtWorld(0);
        mgr->ReleaseID(m_id); STAB_DO(m_id.id = 0xFFFF; m_id.machine = 0xFF)   // GA-10: a second Refresh released the ID again
        mgr->SetCrtWorld(world);
    }
}

// Draws the joined text (m_text) into the view's rectangle with the view's font, in white.
// FUNCTION: SH3 0x004854b0
void CPageNetSync::DrawLines(void* cam)
{
    float x, y;
    STAB_RET(!m_view) m_view->GetAbsPos(&x, &y);   // GA-15
    CFontBase* font = (CFontBase*)m_view->m_font;
    font->GetLinesFit(m_view->m_h, 1.0f);
    ((CFontBase*)m_view->m_font)->ComputeLines(x, y, m_view->m_w, m_view->m_h, m_text,
                                               m_view->m_format, 1.0f, 1.0f);
    ((CFontBase*)m_view->m_font)->Render(cam, x, y, m_view->m_w, m_view->m_h, m_text,
                                         m_view->m_format, 0xffffff, 1.0f, 1.0f,
                                         0, 0, 0, 0);
}

// FUNCTION: SH3 0x00485580
void CPageNetSync::Draw(void* cam)
{
    if (m_state == 1) {
        MenuGroup::Draw(cam);
        DrawLines(cam);
    }
}

// FUNCTION: SH3 0x004855b0
void CPageNetSync::Clear()
{
    while (m_head)
        RemoveLine(m_head->m_id);
    m_tail = 0;
    m_head = 0;
    m_count = 0;
    m_nextId = 0;
    m_dirty = true;
}
namespace MsgNet { template <> inline IObjectCreator* TObjectCreator<CPNSTextMessage, 0x1a45>::GetCreator/**/() { return &CPNSTextMessage::s_creator; } template <> inline char const* TObjectCreator<CPNSTextMessage, 0x1a45>::GetName/**/() { return "CPNSTextMessage"; } } inline MsgNet::SIDNet& CPageNetSync::GetID/**/() { return m_id; } inline void* CPageNetSync::GetInterface/**/(unsigned int iid, unsigned short role) { return 0; } inline unsigned short CPNSTextMessage::GetObjectType/**/() { return 0x1a45; }  // FITTED (emission order, codegen-recipes item 110; no code)
// FUNCTION: SH3 0x00485610 TObjectCreator<CPNSTextMessage>::GetCreator (the two bind in emission order: GetCreator first)
// FUNCTION: SH3 0x00485620 TObjectCreator<CPNSTextMessage>::GetName
// FUNCTION: SH3 0x00485630 CPageNetSync::GetID
// FUNCTION: SH3 0x00485640 CPageNetSync::GetInterface
// FUNCTION: SH3 0x00485650 CPNSTextMessage::GetObjectType
// FUNCTION: SH3 0x00485660 TObjectCreator<CPNSTextMessage>::CreateObject (IMessageNet.h found through /I ../MessageNet/ for its __FILE__)
// FUNCTION: SH3 0x004856a0 CPNSTextMessage IMessage adjustor
// FUNCTION: SH3 0x004856b0 CNetStream::WriteBytes -- not called from this TU (callers SaveMsgs 0x495f4f.., MisContacts);
//   emitted here through the FITTED reference in CPNSTextMessage::Serialize
// FUNCTION: SH3 0x00485700 CPNSTextMessage::`scalar deleting destructor'
inline bool CNetStream::Serialize/**/(MsgNet::SIDNet* id) { NSY_L2(); if (writing) { unsigned short v = id->id; if (error) return false; if (pos + 2 > size) { error = true; return false; } unsigned char* p = buffer + pos; p[0] = (unsigned char)(v >> 8); p[1] = (unsigned char)v; pos += 2; return true; } if (error) return false; if (pos + 2 > size) { error = true; return false; } unsigned short x = *(unsigned short*)(buffer + pos); ((unsigned char*)id)[1] = (unsigned char)x; ((unsigned char*)id)[0] = (unsigned char)(x >> 8); pos += 2; return true; }  // NetStream.h's body (NETSTREAM_OOL; FITTED, emission order, codegen-recipes item 110)
// FUNCTION: SH3 0x00485730
CPageNetSync::CPageNetSync(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x53000000)
{
    m_tail = 0;
    m_head = 0;
    m_text = new char[0x10000];
    m_text[0] = 0;
    Clear();
    m_editing = false;
}

// FUNCTION: SH3 0x004857e0 CPageNetSync IBaseObject adjustor

// FUNCTION: SH3 0x004857f0
CPageNetSync::~CPageNetSync()
{
    Clear();
    if (m_text)
        delete[] m_text;
}

// After the menus are loaded: gives the input line a 64-byte buffer (63 characters).
// FUNCTION: SH3 0x00485860
void CPageNetSync::SaveScrollOrigin()
{
    m_view = FindByID(0x53000002, 0, 0);
    STAB_DO(if (m_view) m_view->MenuText::SetText("")) STAB_ORIG(m_view->MenuText::SetText(""))   // GA-15
    m_edit = (MenuEditBox*)FindByID(0x53000003, 0, 0);
    if (m_edit && m_edit->m_text && strlen(m_edit->m_text) < 0x40) {
        delete m_edit->m_text;
        m_edit->m_text = new char[0x40];
        m_edit->m_text[0] = 0;
        m_edit->m_maxLen = 0x3f;
    }
    m_defaultFocus = 0x53000003;
    Clear();
}

// Page opened: empties the chat and registers the page as a MessageNet object (world 0), so
// CPNSTextMessages addressed to it arrive in HandleMessage.
// FUNCTION: SH3 0x00485910 (the object pointer through an IBaseObject* local, as in PageNetSession::ResetAlpha)
void CPageNetSync::ResetAlpha()
{ NSY_L1();  // FITTED (emission order, codegen-recipes item 110; no code)
    m_editing = false;
    m_defaultFocus = 0x53000003;
    MenuPage::ResetAlpha();
    Show(true, 0.1f, true);
    m_state = 1;
    MenuItem::SetFocus(m_edit, true);
    Clear();
    MsgNet::TIDManager<IBaseObject>* mgr = MsgNet::GetDefaultIDManager();
    unsigned char world = mgr->SetCrtWorld(0);
    IBaseObject* obj = this; SIDNet id = mgr->RegisterObject(obj);
    m_id = id;
    mgr->SetCrtWorld(world);
}

// Posts a chat line (at most 255 characters) with the local machine id and its display time
// in seconds; the sender sees it when it comes back through HandleMessage.
// FUNCTION: SH3 0x004859b0
void CPageNetSync::SendText(const char* text, float time)
{
    CPNSTextMessage* msg = new CPNSTextMessage(false);
    msg->m_Flags = 0x101;
    msg->m_To = m_id;
    msg->m_time = time;
    msg->m_world = MsgNet::GetDefaultIDManager()->GetLocalMachine();
    strncpy(msg->m_text, text, 0x100);
    msg->m_text[0xff] = 0;
    MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
}

// Appends a local line shown for `time` seconds (0: until cleared); returns its id.
// FUNCTION: SH3 0x00485a60
int CPageNetSync::AddLine(const char* text, float time)
{
    if (!m_tail) {
        m_head = m_tail = new CNetTextLine;
    } else {
        m_tail->m_next = new CNetTextLine;
        m_tail->m_next->m_prev = m_tail;
        m_tail = m_tail->m_next;
    }
    int len = strlen(text);
    m_tail->m_id = m_nextId++;
    m_tail->m_text = new char[len + 1];
    strcpy(m_tail->m_text, text);
    if (time == 0)
        m_tail->m_time = 0;
    else
        m_tail->m_time = time;
    m_count++;
    m_dirty = true;
    return m_tail->m_id;
}

// FUNCTION: SH3 0x00485b90
int CPageNetSync::AddText(const char* text, bool send, float time)
{
    if (send) {
        SendText(text, time);
        return -1;
    }
    return AddLine(text, time);
}

// FUNCTION: SH3 0x00485bc0
bool CPageNetSync::SetLineText(int id, const char* text)
{
    CNetTextLine* n;
    for (n = m_head; n; n = n->m_next)
        if (n->m_id == id)
            break;
    if (!n)
        return false;
    int len = strlen(text);
    if (n->m_text)
        delete[] n->m_text;
    n->m_text = new char[len + 1];
    strcpy(n->m_text, text);
    m_dirty = true;
    return true;
}

// The two range tests (A before sending, B on receiving): |f180 - fb4| of the player's boat
// sub-object 0x2e7a6593 against a limit from the own contact's data (+0x80 for A, +0x70 for B)
// plus 1.  What the two values measure is not identified (possibly a depth against the radio
// antenna's limit).  True also when the sub-object is missing.
// FUNCTION: SH3 0x00485c40
bool CPageNetSync::IsOutOfRangeA()
{ NSY_L1();  // FITTED (emission order, codegen-recipes item 110; no code)
    sController* ctl = utl::FindCtl(g_pGame->m_sim->m_7f8, 0x2e7a6593, false);
    if (!ctl)
        return true;
    STAB_RETV(!g_pOwnContact || !g_pOwnContact->m_114 || !*g_pOwnContact->m_114, false) return fabs(*(float*)((char*)ctl + 0x180) - *(float*)((char*)ctl + 0xb4))
        > (*g_pOwnContact->m_114)->m_80 + 1.0f;   // GA-11: no own contact yet: in range
}

// FUNCTION: SH3 0x00485cb0
bool CPageNetSync::IsOutOfRangeB()
{ NSY_L1();  // FITTED (emission order, codegen-recipes item 110; no code)
    sController* ctl = utl::FindCtl(g_pGame->m_sim->m_7f8, 0x2e7a6593, false);
    if (!ctl)
        return true;
    STAB_RETV(!g_pOwnContact || !g_pOwnContact->m_114 || !*g_pOwnContact->m_114, false) return fabs(*(float*)((char*)ctl + 0x180) - *(float*)((char*)ctl + 0xb4))
        > (*g_pOwnContact->m_114)->_f[0x1c] + 1.0f;   // GA-11: no own contact yet: in range
}

// FUNCTION: SH3 0x00485d10 TObjectCreator<CPNSTextMessage>::`scalar deleting destructor'
// FUNCTION: SH3 0x00485d50 CNetStream::Serialize(SIDNet*)
// FUNCTION: SH3 0x00485dd0 CPageNetSync::`scalar deleting destructor'

// Input line done: send it (shown 10 s), or, when out of range, show the local notice 0xc17
// (20 s); then close the input line.
// FUNCTION: SH3 0x00485df0
int CPageNetSync::Message(int msg, unsigned int a, unsigned int b)
{ NSY_L2();  // FITTED (emission order, codegen-recipes item 110; no code)
    if (msg == EDITBOX_ENDEDIT) {
        if (!g_pGame->m_net.m_40[1] && IsOutOfRangeA())
            AddLine(g_MenuStrings.GetString(0xc17), 20.0f);
        else
            AddText(m_edit->m_text, true, 10.0f);
        m_edit->SetText("");
        m_edit->m_editing = false;
        m_editing = false;
        if (SH3Commands::IsContextActive("Edit"))
            SH3Commands::PopContext();
        g_MenuInput.RestoreModal();
    }
    return MenuGroup::Message(msg, a, b);
}

// Per frame (dt in seconds): key 0x90 opens the input line in a multiplayer game ("Edit" command
// context); line times count down and expired lines go; the joined text is rebuilt when
// changed; a newly joined player is announced once (string 0xbcc, 20 s) and slot 16 of the
// 0x3420f55b controller of that player's unit is called.
// FUNCTION: SH3 0x00485ec0
void CPageNetSync::Action(float dt)
{ NSY_L2();  // FITTED (emission order, codegen-recipes item 110; no code)
    char buf[0x400];
    MenuPage::Action(dt);
    if (m_state != 1)
        return;
    if (m_editing)
        m_edit->m_state = 1;
    else {
        m_edit->m_state = 0;
        if (SH3Commands::IsContextActive("Edit"))
            SH3Commands::PopContext();
    }
    if (sInput::Input->keys[0x90] > sInput::Input->prevKeys[0x90] && !m_editing) {
        IMultiplayerSession* master = GetMultiplayerMaster();
        if (master && master->GetMode()) {
            m_editing = true;
            if (!SH3Commands::IsContextActive("Edit"))
                EnterContext("Edit");
        }
    }
    CNetTextLine* n = m_head;
    while (n) {
        CNetTextLine* next = n->m_next;
        if (n->m_time != 0) {
            n->m_time -= dt;
            if (n->m_time <= 0)
                RemoveLine(n->m_id);
        }
        n = next;
    }
    if (m_dirty) {
        m_text[0] = 0;
        bool sep = false;
        for (CNetTextLine* l = m_head; l; l = l->m_next) {
            STAB_DO(if (strlen(m_text) + 1 + strlen(l->m_text) >= 0x10000) break) if (sep)   // SH3B-44: the joined text stays inside the 64 KB buffer
                strcat(m_text, "\n");
            sep = true;
            strcat(m_text, l->m_text);
        }
        m_dirty = false;
    }
    if (m_editing && SH3Commands::IsContextActive("Edit")) {
        g_MenuInput.SetModal(m_edit);
        m_edit->m_editing = true;
    } else
        m_edit->m_editing = false;
    INetState* state = GetNetState(); STAB_RET(!state)   // SH3B-45
    int count = state->GetPlayerCount(1);
    for (int i = 0; i < count; i++) {
        CNetPlayerInfo* p = state->GetPlayer(i, 1);
        if (STAB_SEL(p && p->m_joined && !p->m_announced, p->m_joined && !p->m_announced)) {   // SH3B-45
            p->m_announced = true;
            STAB_DO(StabFmtCut(buf, sizeof(buf), g_MenuStrings.GetString(0xbcc), "s", StabSLen(p->m_name), p->m_name)) STAB_ORIG(sprintf(buf, g_MenuStrings.GetString(0xbcc), p))   // UI-12 (p: its m_name at +0)
            AddLine(buf, 20.0f);
            STAB_DO(if ((unsigned int)p->m_unit >= 32) continue) CSyncUnit* unit = ((CSyncMission*)g_pGame->m_sim->m_7ec)->m_units[p->m_unit];   // SH3B-45: the peer's unit index bounded by the 32 player slots (m_1b8[32])
            if (unit && unit->m_bc) {
                CSyncCtl* ctl = (CSyncCtl*)utl::FindCtl(unit->m_bc, 0x3420f55b, false);
                if (ctl)
                    ctl->Slot16();
            }
        }
    }
}

// FUNCTION: SH3 0x004861f0
bool CPageNetSync::RemoveLine(int id)
{ NSY_L2();  // FITTED (emission order, codegen-recipes item 110; no code)
    CNetTextLine* n;
    for (n = m_head; n; n = n->m_next)
        if (n->m_id == id)
            break;
    if (!n)
        return false;
    if (n->m_prev)
        n->m_prev->m_next = n->m_next;
    else
        m_head = n->m_next;
    if (n->m_next)
        n->m_next->m_prev = n->m_prev;
    else
        m_tail = n->m_prev;
    if (n->m_text)
        delete[] n->m_text;
    delete n;
    m_count--;
    m_dirty = true;
    return true;
}

// The session's player list (Message 0xab0550ba of the local player object).
__forceinline INetPlayersS* GetNetPlayers()
{
    IMultiplayerSession* master = GetMultiplayerMaster();
    sRuntimeInstance* local = master ? master->GetLocal() : 0;
    if (!local)
        return 0;
    return (INetPlayersS*)local->Message(0xab0550ba, 0, 0);
}

// A received chat line: shown as "(sender): text" for its display time, unless the range
// option is off and the receiver is out of range.
// FUNCTION: SH3 0x00486270
bool CPageNetSync::HandleMessage(IBaseObject* sender)
{ NSY_L2();  // FITTED (emission order, codegen-recipes item 110; no code)
    char buf[0x400];
    if (sender->GetObjectType() != 0x1a45)
        return false;
    CPNSTextMessage* msg = (CPNSTextMessage*)sender;
    if (g_pGame->m_net.m_40[1] || !IsOutOfRangeB()) {
        INetPlayersS* players = GetNetPlayers(); STAB_RETV(!players, true)   // SH3B-45: no master / local object (teardown)
        CNetPlayerName* p = players->GetPlayer(msg->m_world);
        char noPlayer[] = "NO_PLAYER";
        char* name = p ? p->m_name : 0;
        if (!name)
            name = noPlayer;
        sprintf(buf, "(%s): %s", name, msg->m_text);
        STAB_DO(while (m_count >= 64 && m_head) RemoveLine(m_head->m_id)) AddLine(buf, STAB_SEL(msg->m_time > 0.0f && msg->m_time <= 60.0f ? msg->m_time : 10.0f, msg->m_time));   // SH3B-44: at most 64 lines; a peer's display time 0 / NaN / huge becomes the stock 10 s
    }
    return true;
}

// FUNCTION: SH3 0x00486390 CNetStream::ReadStr
inline bool CNetStream::ReadStr(char* s) { NSY_L2(); unsigned char len; if (!ReadByteI(&len)) return false; if (!ReadBytes(s, len)) return false; s[len] = 0; return true; }  // NetStream.h's body (NETSTREAM_OOL; FITTED, emission order, codegen-recipes item 110)
// FUNCTION: SH3 0x0051b310 dynamic initializer of CPNSTextMessage::s_creator
// FUNCTION: SH3 0x0051c930 atexit destructor of CPNSTextMessage::s_creator

// Wire format: destination machine (byte) and object id (short), sender machine (byte),
// display time (4 bytes), text (length-prefixed string).
// FUNCTION: SH3 0x004863e0
void CPNSTextMessage::Serialize(CMsgStream* stream)
{
    CNetSyncStream* s = (CNetSyncStream*)stream;
    s->SerializeUChar(&m_To.machine);
    s->Serialize(&m_To);
    s->SerializeUChar(&m_world);
    s->SerializeInt(&m_time);
    s->SerializeStr(m_text);
    (void)&CNetStream::WriteBytes;      // FITTED: stands for the unknown reference that made this TU emit WriteBytes
}

// ICF-folded into 0x477500 (annotated in PageRadioMessages.cpp; vftable slot 31).
void CPageNetSync::Back()
{
    MenuPage::Back();
} inline void NSY_L1() { } inline void NSY_L2_1(); inline void NSY_L2() { NSY_L2_1(); } inline void NSY_L2_1() { } void NSY_Ref() { if (0) { CPNSTextMessage::s_creator.GetCreator/**/(); CPNSTextMessage::s_creator.GetName/**/(); ((CPNSTextMessage*)0)->CPNSTextMessage::GetObjectType/**/(); ((CPageNetSync*)0)->CPageNetSync::GetID/**/(); ((CPageNetSync*)0)->CPageNetSync::GetInterface/**/(0, 0); } }  // FITTED (emission order: late inlines, dead direct references in an unreferenced function; no code)
