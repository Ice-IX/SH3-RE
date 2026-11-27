// PageNetSession.h -- "Page NetSession" (id 0x52000000): the session room (players, chat,
// game settings) before a multiplayer game starts.  Part of sh3.exe; see PageNetSession.cpp's
// header for how the page works.
#pragma once
#include "menucontrols.h"
#include "IMessageNet.h"      // ../MessageNet/ via /I (its __FILE__ must be "../MessageNet/IMessageNet.h")

#include "NetSettings.h"         // INetEventSink (vtable 0x51f630, OnNetEvent pure)

// The page's network identity (message object type 0x6905; vtable 0x525318): the page registers
// itself with MessageNet's ID manager so the session's CGameSettingsMessages reach it.
class CNetPageObject : public MsgNet::IBaseObject {
public:
#ifndef PAGENETSESSION_EMIT_ORDER
    virtual ~CNetPageObject() { if (!m_netID.IsNil()) MsgNet::GetDefaultIDManager()->ReleaseID(m_netID); }
#else
    virtual ~CNetPageObject(); CNetPageObject(); static void operator delete(void* p);  // FITTED (emission order): defined in PageNetSession.cpp
#endif
    virtual unsigned short GetObjectType() { return 0x6905; }
    virtual MsgNet::SIDNet& GetID() { return m_netID; }

    MsgNet::SIDNet m_netID;     // +0x04
};

// The session's sub type list (+0x138; Clear 0x456f80): the boats a player can choose, each
// entry with its campaign type and year (StartGame).  It has the layout of Menu/MapTools.cpp
// CSubTypeList {count, head}; its fill 0x4a9d50 is CSubTypeList::Fill (called from the .cpp).
struct CChatLine {
    virtual ~CChatLine();
};
struct CChatLines {
    CChatLines()
    {
        m_head = 0;
        m_count = 0;
    }
    ~CChatLines()
    {
        while (m_head)
            delete m_head;
    }
    void Clear();                                   // 0x456f80
    struct CMissionEntry* Get(int i);               // 0x471420

    int m_count;                // +0x00
    CChatLine* m_head;          // +0x04
};

class CNetChat;
class CNetSessionModel;
class CPageNetSession : public MenuPage, public CNetPageObject, public INetEventSink {
public:
    CPageNetSession(MenuItem* parent, const char* name);
    virtual ~CPageNetSession();
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void RemapText(char** from);
    virtual void* GetInterface(unsigned int iid, unsigned short role);
    virtual bool HandleMessage(MsgNet::IBaseObject* sender);
    virtual void OnNetEvent(int a, int b, int c);

    void UpdateInfo(bool reset);                    // 0x4827c0
    void StartGame();                               // 0x482b10
    void SendSettings(int type);                    // 0x482f10

    MenuItem* m_114;            // +0x114  0x52010000 the host's control group (shown for the host only)
    MenuItem* m_118;            // +0x118  0x52010023 host: start the game
    MenuItem* m_ready;          // +0x11c  0x52000007 client: "ready"
    MenuItem* m_120;            // +0x120  0x52010005 host: kick the selected player
    MenuListBox* m_chatList;    // +0x124  0x52000005 (despite the name) the boat type list
    MenuItem* m_128;            // +0x128  0x5200000f the side list box
    MenuItem* m_12c;            // +0x12c  0x5200000b title / state text
    CNetSessionModel* m_model;  // +0x130  the players (list box 0x52000040)
    CNetChat* m_chat;           // +0x134  the chat, attached to edit box 0x52000009
    CChatLines m_lines;         // +0x138  (despite the name) the boat list's entries
    char m_140[0x100];          // +0x140
    char m_header[0x100];       // +0x240  player list header (0x52000002)
    char m_info[0x800];         // +0x340  session settings text (0x52000004)
    bool m_open;                // +0xb40  the page is in the room (cleared when the game starts)
    char m_gameType;            // +0xb41  (despite the name) the local player's side, 0..2
    bool m_startFailed;         // +0xb42  stage 2 (GB-07): StartGame failed for the current start; not retried
};
