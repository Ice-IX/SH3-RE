// ListModelCtl_ext.h -- the multiplayer chat controller CNetChat (ListModelCtl.cpp, sh3.exe
// 0x4af3e0-0x4afdcf, ctor 0x4afa70, created by SH3/Pages/PageNetSession.cpp).  It is a render
// controller of a text item, a network message (type 0x1a55, built like SaveMsgs.cpp's
// messages), the INetTextSink of SH3/Pages/PageNetSync.h and an ISaveLoad (ConfigObject
// registers its net id).  Only ListModelCtl.cpp includes this; needs NetSettings.h and
// PageNetSync.h first.
#pragma once
#include <stdio.h>

using MsgNet::SIDNet;
using MsgNet::CMessage;
using MsgNet::CMsgStream;
using MsgNet::IBaseObject;
using MsgNet::IMessage;
using MsgNet::IMessenger;
using MsgNet::ISaveLoad;
using MsgNet::GetDefaultIDManager;
using MsgNet::GetDefaultMessenger;

// ---- the message layers (same templates as Menu/SaveMsgs.cpp): TSaveMsg gives a CMessage its type
// id and a net id released on destruction; TSaveNetMsg adds the IMessage interface and the destination
template <unsigned short ID>
class TSaveMsg : public CMessage {
public:
    SIDNet m_netID;                              // +24
    TSaveMsg(bool owned) : CMessage(owned) {}
    static void operator delete(void* p) { EngFree(p); }
    virtual ~TSaveMsg()
    {
        if (!m_netID.IsNil())
            GetDefaultIDManager()->ReleaseID(m_netID);
    }
    virtual unsigned short GetObjectType() { return ID; }
    virtual SIDNet& GetID() { return m_netID; }
    virtual void Serialize(CMsgStream* s) = 0;
};

template <class BASE, unsigned int DEST>
class TSaveNetMsg : public BASE {
public:
    TSaveNetMsg(bool owned) : BASE(owned) {}
    virtual ~TSaveNetMsg()
    {
        if (this->m_bStatic && (this->m_Flags & 0x84))
            GetDefaultMessenger()->CancelMessage(this);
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

// ---- the MessageNet stream helpers: SH3/Pages/NetStream.h CNetStream.
typedef CNetStream CChatStream;

// ---- the font of a menu item (game/font.h CFontBase; only Render).
class CChatFont {
public:
    virtual void _v00(); virtual void _v01();
    virtual int Render(void* cam, float x, float y, float w, float h, char* text,
                       unsigned short flags, unsigned int color, float sx, float sy,
                       bool additive, int* lines, int* drawn, int firstLine);   // [2]
};

#define NETCHAT_CLASSID 0x3e589803

class CNetChat : public sRenderController, public TSaveNetMsg<TSaveMsg<0x1a55>, 1>,
                 public INetTextSink, public ISaveLoad {
public:
    typedef TSaveNetMsg<TSaveMsg<0x1a55>, 1> Base;
    CNetChat(int list);                                                     // 0x4afa70
    virtual ~CNetChat();                                                    // 0x4afb90
    static void operator delete(void* p) { EngFree(p); }
    // sRenderController
    virtual unsigned int GetClassID() { return NETCHAT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == NETCHAT_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass* GetRuntimeClass() { return 0; }
    virtual void Action(float dt);                                          // 0x4af420
    virtual void Assign(void* target, bool* a, bool* b);                    // 0x4af3e0
    virtual bool BeforeRender(sCamera* cam, Transform3D* tr, bool b);       // 0x4af5b0
    virtual void* Query(unsigned int a, unsigned int b, unsigned int c) { return 0; }   // slot 16
    // IMessage
    virtual void Serialize(CMsgStream* s);                                  // 0x4afd70
    virtual bool OnReceive(IMessenger* messenger);                          // 0x4afc00
    // INetTextSink
    virtual int AddText(const char* text, bool send, float time);           // 0x4af830
    virtual bool RemoveLine(int id);                                        // 0x4afcc0
    virtual bool SetLineText(int id, const char* text);                     // 0x4af900
    // ISaveLoad
    virtual void ConfigObject(unsigned int cfg);                            // 0x4af6b0

    void Clear();                                                           // 0x4af640
    int AddLine(const char* text, float time);                              // 0x4af700

    char m_text[0x100];             // +0x70   the message: text
    unsigned char m_world;          // +0x170  sender's machine
    float m_time;                   // +0x174  display time [s], 0 = until removed
    CNetTextLine* m_head;           // +0x178  oldest line (doubly linked list)
    CNetTextLine* m_tail;           // +0x17c  newest line
    int m_count;                    // +0x180  number of lines
    int m_nextId;                   // +0x184  id handed to the next AddLine
    char m_buf[0x10000];            // +0x188  all lines joined
    bool m_dirty;                   // +0x10188
    bool m_atEnd;                   // +0x10189  the text item shows the last line
};
