// PageNetSync.h -- "Page net sync" (id 0x53000000): the multiplayer chat window shown while
// the players synchronise.  Lines arrive as CPNSTextMessage network messages.  Part of sh3.exe.
// In a multiplayer game this is the in-game chat overlay: a key opens the edit line, typed lines
// go to every player, and each line disappears after its display time.
#pragma once
#include "menucontrols.h"
#include "IMessageNet.h"      // ../MessageNet/ via /I (its __FILE__ must be "../MessageNet/IMessageNet.h")
#ifndef PAGENETSYNC_OOL   // FITTED opt-in (emission order, codegen-recipes item 110): PageNetSync.cpp's PCH source
#define PAGENETSYNC_OOL(body) body   // defines it as `;` and that TU defines GetInterface/GetID itself (same code)
#endif
class INetTextSink { public:   // the chat line interface of the page (vtable 0x5256f4: three _purecall slots)
    virtual int AddText(const char* text, bool send, float time) = 0;   // [0]
    virtual bool RemoveLine(int id) = 0;                                // [1]
    virtual bool SetLineText(int id, const char* text) = 0;             // [2]
    ~INetTextSink() {}
};

// One chat line (doubly linked list, 0x14 bytes).
struct CNetTextLine {
    char* m_text;               // +0x00
    int m_id;                   // +0x04
    float m_time;               // +0x08  seconds left (0: forever)
    CNetTextLine* m_prev;       // +0x0c
    CNetTextLine* m_next;       // +0x10
    CNetTextLine()
    {
        m_text = 0;
        m_next = 0;
        m_prev = 0;
        m_id = 0;
        m_time = 0;
    }
};

class CPageNetSync : public MenuPage, public INetTextSink, public MsgNet::IBaseObject {
public:
    CPageNetSync(MenuItem* parent, const char* name);
    virtual ~CPageNetSync();
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void Back();             // ICF-folded into 0x477500 (CPageRadioMessages::Back): vftable slot 31
    // INetTextSink
    virtual int AddText(const char* text, bool send, float time);
    virtual bool RemoveLine(int id);
    virtual bool SetLineText(int id, const char* text);
    // IBaseObject
    virtual void* GetInterface(unsigned int iid, unsigned short role) PAGENETSYNC_OOL({ return 0; })
    virtual unsigned short GetObjectType() { return 0; }
    virtual MsgNet::SIDNet& GetID() PAGENETSYNC_OOL({ return m_id; })
    virtual bool HandleMessage(MsgNet::IBaseObject* sender);

    void DrawLines(void* cam);
    void Clear();
    void SendText(const char* text, float time);
    int AddLine(const char* text, float time);
    bool IsOutOfRangeA();
    bool IsOutOfRangeB();

    char* m_text;               // +0x110  all lines joined (0x10000 bytes)
    bool m_dirty;               // +0x114  m_text must be rebuilt
    bool m_editing;             // +0x115  the edit box has the "Edit" context
    MsgNet::SIDNet m_id;        // +0x116  the page's MessageNet object id (registered while open)
    MenuEditBox* m_edit;        // +0x11c  0x53000003 the input line (63 characters)
    MenuItem* m_view;           // +0x120  0x53000002 the text area the lines are drawn into
    CNetTextLine* m_head;       // +0x124  oldest line
    CNetTextLine* m_tail;       // +0x128  newest line
    int m_count;                // +0x12c  lines in the list
    int m_nextId;               // +0x130  id of the next line (AddLine's return value)
};
