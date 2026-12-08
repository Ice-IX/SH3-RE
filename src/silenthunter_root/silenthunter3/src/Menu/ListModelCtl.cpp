// ListModelCtl.cpp -- sh3.exe 0x4af200-0x4afdcf (TU boundaries: Menu/TU_MAP.md).
// CListModelCtl (list box bound to a model) and the multiplayer chat controller CNetChat.
#include "menucontrols.h"           // ../Menubase/ via /I
#include "../Stability/Stability.h"
#include "ListModelCtl.h"
#include "../SH3/Pages/NetSettings.h"
#include "../SH3/Pages/PageNetSync.h"
#include "ListModelCtl_ext.h"
inline void LM_L1(); inline void LM_L2(); inline void LM_L2b(); inline void LM_L3(); inline void LM_L3b(); inline void LM_L3c();  // FITTED (emission order, fableL14): empty late inlines, defined on the last line. sh3.exe's object is in place up to Clear 0x4af640; then TSaveMsg's GetObjectType + thunk, ConfigObject .. SetLineText (sweep 1), the TSaveNetMsg group, the constructor, the destructor, OnReceive, RemoveLine (sweep 2), ??_GCNetChat, Serialize (sweep 3). The functions use the header inlines a /Yu compile releases behind the TU's text (SIDNet::IsNil, operator new / delete[], GetMultiplayerMaster, the NetStream helpers); these stand in for that unknown precompiled header.



























// FUNCTION: SH3 0x004af200
CListModelCtl::CListModelCtl(MenuListBox* list, void* model)
    : sController((sRuntimeInstance**)&list->controllers)
{
    m_model = (IListModel*)model;
    list->SetType(0, 0);
    sController::Assign(list, 0, 0);
    sController::Reset();
    m_version = model ? ((IListModel*)model)->GetVersion() : 0;
}

// FUNCTION: SH3 0x004af270
//   = CListModelCtl::GetClassID (in-class)

// FUNCTION: SH3 0x004af280
//   = CListModelCtl::IsKindOf (in-class)

// FUNCTION: SH3 0x004af2b0
//   = CListModelCtl::Clone / GetRuntimeClass (in-class, ICF-folded; also other `return 0' slots)

// FUNCTION: SH3 0x004af2c0
//   = CListModelCtl::`scalar deleting destructor'

// FUNCTION: SH3 0x004af2f0
void CListModelCtl::Action(float dt)   // per frame: refill the list when the model's version changed, else push the list's selection to the model; then refresh the visible rows' text
{
    MenuListBox* list = (MenuListBox*)target;
    if (!list && !m_model)
        return;
    if (m_version != m_model->GetVersion()) {
        list->Clear();
        m_model->Rebuild();
        for (int i = 0; i < m_model->GetRowCount(); i++)
            list->AddItem((char*)m_model->GetRowText(i));
        int sel = m_model->GetSelection();
        if (sel != -1)
            list->SetSelection(sel);
        m_version = m_model->GetVersion();
    } else
        m_model->SetSelection(list->m_sel);
    for (int i = 0; i < list->m_visible; i++) {
        int row = list->m_top + i;
        if (row < m_model->GetRowCount())
            list->SetItem((char*)m_model->GetRowText(row), row);
    }
}

// FUNCTION: SH3 0x004af3e0
void CNetChat::Assign(void* t, bool* a, bool* b)   // attach to the chat text item: it shows m_buf (the joined lines), 5 px line spacing
{
    if (t) {
        ((MenuItem*)t)->SetText(m_buf);
        ((MenuScrollText*)t)->m_lineSpacing = 5;
    }
    sController::Assign(t, a, b);
}

// FUNCTION: SH3 0x004af420 (fableS13: the join in source order (clear, sep, l = m_head), and the timed and the untimed line each advance with their own `n = prev` (the too-long arm has none, as in sh3.exe): prev is then coloured before `this`'s region webs are made, so `this` keeps ebx only up to the m_buf[0] store and is re-read into eax for m_head; codegen-recipes item 202)
void CNetChat::Action(float dt)
{
    int len = 0;   // newest line first: drop lines whose display time ran out (seconds) or that no longer fit the 64 KB buffer
    CNetTextLine* n = m_tail;
    while (n) {
        CNetTextLine* prev = n->m_prev;
        int total = strlen(n->m_text) + len + 1;
        if (total >= 0x10000)
            { RemoveLine(n->m_id); STAB_DO(n = prev) }     // UI-01: n is freed; the original loops on it
        else if (n->m_time != 0) {
            n->m_time -= dt;
            if (n->m_time <= 0)
                RemoveLine(n->m_id);
            else
                len = total;
            n = prev;
        } else {
            len = total;
            n = prev;
        }
    }
    MenuScrollText* text = 0;
    if (((MenuItem*)target)->IsKindOf(MCID_SCROLL_TEXT)) {
        text = (MenuScrollText*)target;
        if (text && m_atEnd) {
            text->m_firstLine = text->m_textLine - text->m_numLines;
            m_atEnd = false;
        }
    }
    if (m_dirty) {   // rebuild the joined text; keep the view scrolled to the end if it was there
        m_buf[0] = 0;
        bool sep = false;
        for (CNetTextLine* l = m_head; l; l = l->m_next) {
            if (sep)
                strcat(m_buf, "\n");
            sep = true;
            strcat(m_buf, l->m_text);
        }
        m_dirty = false;
        if (text)
            m_atEnd = text->m_textLine - text->m_numLines == text->m_firstLine;
    }
}

// FUNCTION: SH3 0x004af5b0
bool CNetChat::BeforeRender(sCamera* cam, Transform3D* tr, bool b)   // a static text target: draw m_buf in white with the item's font
{
    if (target && ((MenuItem*)target)->IsKindOf(MCID_STATIC_TEXT)) {
        MenuItem* it = (MenuItem*)target;
        float x, y;
        it->GetAbsPos(&x, &y);
        ((CChatFont*)it->m_font)->Render(cam, x, y, it->m_w, it->m_h, m_buf,
                                         (unsigned short)it->m_format, 0xffffff, 1.0f, 1.0f,
                                         0, 0, 0, 0);
        return true;
    }
    return false;
}

// FUNCTION: SH3 0x004af640
void CNetChat::Clear()
{
    while (m_head)
        RemoveLine(m_head->m_id);
    m_tail = 0;
    m_head = 0;
    m_count = 0;
    m_nextId = 0;
    m_dirty = true;
}

// FUNCTION: SH3 0x004af690
//   = TSaveMsg<0x1a55>::GetObjectType

// FUNCTION: SH3 0x004af6a0
//   = TSaveMsg<0x1a55> IMessage adjustor of the scalar deleting destructor

// FUNCTION: SH3 0x004af6b0
void CNetChat::ConfigObject(unsigned int cfg)   // ISaveLoad: give the chat a network id on first use
{   LM_L1();  // FITTED: empty late inline (emission order, see line 9)
    if (m_netID.IsNil()) {
        SIDNet id = GetDefaultIDManager()->RegisterObject(static_cast<IBaseObject*>(this));
        m_netID = id;
    }
}

// FUNCTION: SH3 0x004af700
int CNetChat::AddLine(const char* text, float time)   // append a local line (time: seconds on screen, 0 = forever); returns its id
{   LM_L1();  // FITTED: empty late inline (emission order, see line 9)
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

// FUNCTION: SH3 0x004af830
int CNetChat::AddText(const char* text, bool send, float time)   // send: post the text (max 255 chars) to all players as message 0x1a55, the line appears on receipt; else add it locally
{
    if (send) {
        m_To = m_netID;
        m_time = time;
        STAB_RETV(!GetMultiplayerMaster(), -1) m_world = (unsigned char)GetMultiplayerMaster()->GetState()->GetLocalPlayer()->m_id;   // SH3A-15: no Multiplayer.Master (act not loaded): nothing sent
        strncpy(m_text, text, 0x100);
        m_text[0xff] = 0;
        GetDefaultMessenger()->Post(static_cast<IMessage*>(this), 0, 0);
        return -1;
    }
    return AddLine(text, time);
}

// FUNCTION: SH3 0x004af900
bool CNetChat::SetLineText(int id, const char* text)
{   LM_L1();  // FITTED: empty late inline (emission order, see line 9)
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

// FUNCTION: SH3 0x004af980
//   = TSaveNetMsg<TSaveMsg<0x1a55>, 1> IMessage adjustor of the scalar deleting destructor

// FUNCTION: SH3 0x004af990
//   = TSaveNetMsg<TSaveMsg<0x1a55>, 1>::~TSaveNetMsg

// FUNCTION: SH3 0x004afa00
//   = TSaveNetMsg<TSaveMsg<0x1a55>, 1>::`scalar deleting destructor'

// FUNCTION: SH3 0x004afa20
//   = TSaveMsg<0x1a55>::`scalar deleting destructor'

// FUNCTION: SH3 0x004afa70
CNetChat::CNetChat(int list)
    : sRenderController((sRuntimeInstance**)list), Base(true)
{
    m_tail = 0;
    m_head = 0;
    m_buf[0] = 0;
    Clear();
    m_atEnd = false;
    m_Flags = 0x105;
}

// FUNCTION: SH3 0x004afb10
//   = CNetChat::GetClassID (in-class)

// FUNCTION: SH3 0x004afb20
//   = CNetChat::IsKindOf (in-class)

// FUNCTION: SH3 0x004afb50
//   = CNetChat::Query (in-class, slot 16)

// FUNCTION: SH3 0x004afb60
//   = CNetChat IBaseObject adjustor of the scalar deleting destructor

// FUNCTION: SH3 0x004afb70
//   = CNetChat IMessage adjustor of the scalar deleting destructor

// FUNCTION: SH3 0x004afb80
//   = CNetChat ISaveLoad adjustor of the scalar deleting destructor

// FUNCTION: SH3 0x004afb90
CNetChat::~CNetChat()
{
    if (target)
        ((MenuItem*)target)->SetText(0);
    Clear();
}

// FUNCTION: SH3 0x004afc00
bool CNetChat::OnReceive(IMessenger* messenger)   // a chat message arrived: show it as "(player): text"
{   LM_L2();  // FITTED: two-level late chain (emission order, see line 9)
    char buf[0x400];
    INetState* state = STAB_SEL(GetMultiplayerMaster() ? GetMultiplayerMaster()->GetState() : 0, GetMultiplayerMaster()->GetState());   // SH3A-15: no Multiplayer.Master (act not loaded): as without a state
    CNetPlayerInfo* p;
    if (state && (p = state->FindPlayer(m_world, 0)) != 0)
        sprintf(buf, "(%s): %s", p, m_text);
    else
        sprintf(buf, ": %s", m_text);
    AddLine(buf, m_time);
    return true;
}

// FUNCTION: SH3 0x004afcc0
bool CNetChat::RemoveLine(int id)
{   LM_L2();  // FITTED: two-level late chain (emission order, see line 9)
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

// FUNCTION: SH3 0x004afd50
//   = CNetChat::`scalar deleting destructor'

// FUNCTION: SH3 0x004afd70
void CNetChat::Serialize(CMsgStream* stream)   // wire format: sender byte, display time, text
{   LM_L3();  // FITTED: three-level late chain (emission order, see line 9)
    CChatStream* s = (CChatStream*)stream;
    s->SerializeUChar(&m_world);
    s->SerializeInt(&m_time);
    s->SerializeStr(m_text);
}
inline void LM_L1() {} inline void LM_L2() { LM_L2b(); } inline void LM_L2b() {} inline void LM_L3() { LM_L3b(); } inline void LM_L3b() { LM_L3c(); } inline void LM_L3c() {}  // FITTED (emission order, see line 9)
