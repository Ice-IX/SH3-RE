// test_msgnet_save.cpp -- native tests of MP-20 ([Stability] FixLargeMessages) and MP-13 (FixSaveWindowMessages)
// in MessageNet's CMessenger, compiled from MessageNet's own sources into this exe (one TU).  The exe exports
// SH3_StabilityEnabled and SH3_StabilitySwitch as sh3.exe does.  Built by run_tests.py with STAB_ENABLED;
// test_msgnet_save_off.cpp builds the same file with both switches off (TEST_SWITCHES_OFF).
#define MESSAGENET_EXPORTS
#pragma comment(lib, "shlwapi.lib")     // PathStripPathA (IDManager.cpp)
#include <string.h>
#include <vector>
#include "../../silenthunter_root/silenthunter3/src/MessageNet/StdAfx.h"
#include "../../silenthunter_root/silenthunter3/src/MessageNet/MessageNet.cpp"
#include "../../silenthunter_root/silenthunter3/src/MessageNet/IDManager.cpp"
#include "../../silenthunter_root/silenthunter3/src/MessageNet/Message.cpp"
#include "../../silenthunter_root/silenthunter3/src/MessageNet/DefaultIDManager.cpp"

using namespace MsgNet;

static int g_checks = 0, g_failed = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_failed++; printf("FAILED line %d: %s\n", __LINE__, #c); } } while (0)

#ifdef TEST_SWITCHES_OFF
static const int kSwitches = 0;
#else
static const int kSwitches = 1;
#endif

extern "C" __declspec(dllexport) int __cdecl SH3_StabilityEnabled(void) { return 1; }
extern "C" __declspec(dllexport) int __cdecl SH3_StabilitySwitch(const char *name, int def)
{
    if (!strcmp(name, "FixLargeMessages") || !strcmp(name, "FixSaveWindowMessages"))
        return kSwitches;
    return def;
}

// --- a transport that records what is sent and hands out injected packets ---
struct Packet { std::vector<unsigned char> b; bool reliable; };
class TestTransport : public INetTransport
{
public:
    std::vector<Packet> sent, inbox;
    int receives;
    std::vector<unsigned char> cur;
    TestTransport() : receives(0) {}
    virtual float GetTime() { return 1.0f; }
    virtual int SendNetChunk(void *buf, unsigned int size, bool reliable, unsigned char)
    {
        Packet p;
        p.b.assign((unsigned char *)buf, (unsigned char *)buf + size);
        p.reliable = reliable;
        sent.push_back(p);
        return 1;
    }
    virtual void GetChunk(void **buf, unsigned int *size, unsigned char *machine)
    {
        receives++;
        *buf = 0;
        *size = 0;
        if (inbox.empty())
            return;
        cur = inbox.front().b;
        inbox.erase(inbox.begin());
        *buf = &cur[0];
        *size = (unsigned int)cur.size();
        *machine = 0;
    }
};

// --- a message of type 0x777 with an n-byte body (n first, as a 16-bit word, then the pattern) ---
static const unsigned short kType = 0x777;
static unsigned int g_received = 0, g_receivedLen = 0;
static bool g_receivedOk = false;
class TestMsg : public CMessage
{
public:
    unsigned short n;
    explicit TestMsg(unsigned short len = 0) : CMessage(false), n(len) {}
    virtual unsigned short GetObjectType() { return kType; }
    virtual void Serialize(CMsgStream *s)
    {
        CNetStream *ns = (CNetStream *)s;
        ns->Serialize(n);
        for (unsigned int i = 0; i < n; i++) {
            unsigned char c = (unsigned char)(i * 7 + 3);
            ns->Serialize(c);
            if (!ns->m_writing && c != (unsigned char)(i * 7 + 3))
                g_receivedOk = false;
        }
    }
};
class TestCreator : public IObjectCreator
{
public:
    virtual unsigned short GetType() { return kType; }
    virtual IBaseObject *CreateObject() { return new TestMsg; }
    virtual void OnUnRegister() {}
};

// the handler of type 0x777: counts deliveries; with g_followUp set it posts a remote message (a reaction)
static CMessenger *g_m;
static bool g_followUp = false;
class TestHandler : public IBaseObject
{
public:
    SIDNet id;
    virtual void *GetInterface(unsigned int, unsigned short) { return 0; }
    virtual unsigned short GetObjectType() { return 0x999; }
    virtual SIDNet &GetID() { return id; }
    virtual bool HandleMessage(IBaseObject *sender)
    {
        g_received++;
        g_receivedLen = ((TestMsg *)sender)->n;
        if (g_followUp) {
            g_followUp = false;
            TestMsg *f = new TestMsg(5);
            f->SetFlags(0x100);         // remote only, reliable
            g_m->Post(f, 0.0f, 0);
        }
        return true;
    }
};

static TestMsg *Make(unsigned short len, unsigned short flags)
{
    TestMsg *m = new TestMsg(len);
    m->SetFlags(flags);
    return m;
}
static unsigned int Word(const std::vector<unsigned char> &b, unsigned int at) { return (b[at] << 8) | b[at + 1]; }

int main()
{
    TestTransport tr;
    TestCreator creator;
    IObjectCreator::Register(&creator);
    TestHandler handler;
    CMessenger *m = new CMessenger;
    g_m = m;
    m->SetIDManager((IIDManager *)GetDefaultIDManager());
    m->SetTransport(&tr);
    m->AddHandler(kType, &handler);

    // 1. a small message: one normal packet (machine byte, 10-bit length = 2 + 2 + 2 + 10)
    m->Post(Make(10, 0x100), 0.0f, 0);
    m->Update();
    CHECK(tr.sent.size() == 1);
    CHECK(tr.sent.size() == 1 && tr.sent[0].b.size() == 1 + 16 && (Word(tr.sent[0].b, 1) & 0x3FF) == 16);
    tr.sent.clear();

    // 2. MP-20: a 2000-byte message
    m->Post(Make(2000, 0x100), 0.0f, 0);
    m->Update();
    if (kSwitches) {
        // its own packet: escape 0x3FF, then the whole message's length (2 + 2 + 2 + 2 + 2000)
        CHECK(tr.sent.size() >= 1);
        bool found = false;
        for (size_t i = 0; i < tr.sent.size(); i++) {
            const std::vector<unsigned char> &b = tr.sent[i].b;
            if (b.size() == 1 + 2008 && (Word(b, 1) & 0x3FF) == 0x3FF && Word(b, 3) == 2008 && Word(b, 5) == kType
                && tr.sent[i].reliable)
                found = true;
        }
        CHECK(found);
        CHECK(m->GetStat(3) == 0);
        // the receiver reads it back (Update's escape) and delivers it whole
        for (size_t i = 0; i < tr.sent.size(); i++)
            if (tr.sent[i].b.size() > 1)
                tr.inbox.push_back(tr.sent[i]);
        g_received = 0;
        g_receivedOk = true;
        tr.sent.clear();
        m->Update();
        CHECK(g_received == 1 && g_receivedLen == 2000 && g_receivedOk);
    } else {
        // the original behaviour: dropped and counted, nothing but empty streams sent
        for (size_t i = 0; i < tr.sent.size(); i++)
            CHECK(tr.sent[i].b.size() == 1);
        CHECK(m->GetStat(3) == 1);
    }
    tr.sent.clear();

    // 3. a message bigger than 0xE00 is still dropped (and counted) with the fix
    unsigned int drops = m->GetStat(3);
    m->Post(Make(4000, 0x100), 0.0f, 0);
    m->Update();
    CHECK(m->GetStat(3) == drops + 1);
    for (size_t i = 0; i < tr.sent.size(); i++)
        CHECK(tr.sent[i].b.size() == 1);
    tr.sent.clear();

    // 4. the escape is read whenever Enabled=1, also with the switch off (a save made with it)
    {
        Packet p;
        p.reliable = true;
        unsigned int len = 8 + 1200;
        p.b.push_back(0);                                                   // machine
        p.b.push_back((unsigned char)(0x3FF >> 8)); p.b.push_back(0xFF);    // header: length field 0x3FF
        p.b.push_back((unsigned char)(len >> 8)); p.b.push_back((unsigned char)len);
        p.b.push_back((unsigned char)(kType >> 8)); p.b.push_back((unsigned char)kType);
        p.b.push_back((unsigned char)(1200 >> 8)); p.b.push_back((unsigned char)(1200 & 0xFF));
        for (unsigned int i = 0; i < 1200; i++)
            p.b.push_back((unsigned char)(i * 7 + 3));
        tr.inbox.push_back(p);
        g_received = 0;
        g_receivedOk = true;
        m->Update();
        CHECK(g_received == 1 && g_receivedLen == 1200 && g_receivedOk);
        // a damaged escape (length < 4) ends the packet instead of looping
        Packet q;
        q.reliable = true;
        unsigned char bad[] = {0, 0x03, 0xFF, 0x00, 0x02, 0x07, 0x77};
        q.b.assign(bad, bad + sizeof bad);
        tr.inbox.push_back(q);
        g_received = 0;
        m->Update();
        CHECK(g_received == 0);
        // A2-MP-14: an escape whose length runs past the packet ends it too (as the replay mux)
        Packet r;
        r.reliable = true;
        unsigned char longer[] = {0, 0x03, 0xFF, 0x01, 0x00, 0x07, 0x77, 0x00, 0x00};
        r.b.assign(longer, longer + sizeof longer);
        tr.inbox.push_back(r);
        g_received = 0;
        m->Update();
        CHECK(g_received == 0);
    }
    tr.sent.clear();

    // A2-MP-03: an unreliable large message also travels on the reliable stream (GameService's UDP path holds 0x400)
    if (kSwitches) {
        m->Post(Make(2000, 0), 0.0f, 0);
        m->Update();
        bool found = false;
        for (size_t i = 0; i < tr.sent.size(); i++)
            if (tr.sent[i].b.size() == 1 + 2008 && (Word(tr.sent[i].b, 1) & 0x3FF) == 0x3FF && tr.sent[i].reliable)
                found = true;
        CHECK(found);
        tr.sent.clear();
    }

    // A2-MP-09: GetStat 6 counts messages, not send passes (flag 0x800 makes a second pass)
    {
        unsigned int passes = m->GetSendStats(true).count, msgs = m->GetStat(6);
        m->Post(Make(10, 0x100 | 0x800), 0.0f, 0);
        m->Update();
        CHECK(m->GetSendStats(true).count - passes == 2);
        CHECK(m->GetStat(6) - msgs == 1);
        tr.sent.clear();
    }

    // 5. MP-13: the save window
    CHECK(m->GetStat(0x1301) == (unsigned int)kSwitches);
    // a local message (dest 2) whose handler posts a remote reaction, during the save's Update
    g_followUp = true;
    g_received = 0;
    m->Post(Make(3, 2), 0.0f, 0);
    int receivesBefore = tr.receives;
    tr.inbox.push_back(Packet());       // something on the network
    tr.inbox.back().b.push_back(0);
    m->Update();
    CHECK(g_received == 1);
    size_t inWindow = 0;
    for (size_t i = 0; i < tr.sent.size(); i++)
        if (tr.sent[i].b.size() > 1)
            inWindow++;
    if (kSwitches) {
        CHECK(inWindow == 0);                       // the reaction is held back
        CHECK(tr.receives == receivesBefore);       // and the network is not read
        CHECK(m->GetStat(0x1300) == 1);             // closing the window queues it
    } else {
        CHECK(inWindow == 1);                       // the original: sent in the same Update (into the .isf)
        CHECK(m->GetStat(0x1300) == 0);
    }
    tr.sent.clear();
    m->Update();
    size_t after = 0;
    for (size_t i = 0; i < tr.sent.size(); i++)
        if (tr.sent[i].b.size() == 1 + 2 + 2 + 2 + 5)
            after++;
    CHECK(after == (kSwitches ? 1u : 0u));          // the held reaction goes out with the next Update
    CHECK(m->GetStat(0x1300) == 0);                 // closed: a second close does nothing

    // 6. a held message can be cancelled; Reset with the window open releases the held ones
    if (kSwitches) {
        CHECK(m->GetStat(0x1301) == 1);
        g_followUp = true;
        m->Post(Make(3, 2), 0.0f, 0);
        m->Update();
        CHECK(s_stabHeld.size() == 1);
        IMessage *held = s_stabHeld.front();
        CHECK(m->CancelMessage(held));
        CHECK(s_stabHeld.empty());
        g_followUp = true;
        m->Post(Make(3, 2), 0.0f, 0);
        m->Update();
        CHECK(s_stabHeld.size() == 1);
        m->SetIDManager((IIDManager *)GetDefaultIDManager());   // Reset
        CHECK(s_stabHeld.empty() && s_stabWindow == 0);
    }

    printf("test_msgnet_save%s: %d checks, %d failed\n", kSwitches ? "" : "_off", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
