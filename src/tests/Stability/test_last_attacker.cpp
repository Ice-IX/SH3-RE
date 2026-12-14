// test_last_attacker.cpp -- native tests of AI-03 ([Stability] FixSaveLastAttacker): the save entry that keeps a
// ship's last attacker (Mission/LastAttacker.h), run through MessageNet's real CMessenger, compiled from
// MessageNet's own sources into this exe as test_msgnet_save.cpp does.  The message class below is the test's
// copy of sh3.exe's CUnitAttackerISMsg (Mission/MisUnits.cpp): its Serialize is the header's LastAttackerMessage.
// Built by run_tests.py with STAB_ENABLED; test_last_attacker_off.cpp builds the same file with the switch off.
#define MESSAGENET_EXPORTS
#pragma comment(lib, "shlwapi.lib")     // PathStripPathA (IDManager.cpp)
#include <string.h>
#include <vector>
#include "../../silenthunter_root/silenthunter3/src/MessageNet/StdAfx.h"
#include "../../silenthunter_root/silenthunter3/src/MessageNet/MessageNet.cpp"
#include "../../silenthunter_root/silenthunter3/src/MessageNet/IDManager.cpp"
#include "../../silenthunter_root/silenthunter3/src/MessageNet/Message.cpp"
#include "../../silenthunter_root/silenthunter3/src/MessageNet/DefaultIDManager.cpp"
#include "../../silenthunter_root/silenthunter3/src/Mission/LastAttacker.h"

using namespace MsgNet;

static int g_checks = 0, g_failed = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_failed++; printf("FAILED line %d: %s\n", __LINE__, #c); } } while (0)

#ifdef TEST_SWITCHES_OFF
static const int kSwitch = 0;
#else
static const int kSwitch = 1;
#endif

extern "C" __declspec(dllexport) int __cdecl SH3_StabilityEnabled(void) { return 1; }
extern "C" __declspec(dllexport) int __cdecl SH3_StabilitySwitch(const char *name, int def)
{
    if (!strcmp(name, "FixSaveLastAttacker"))
        return kSwitch;
    return def;
}
STAB_SWITCH(FixSaveLastAttacker, 0)

// --- a transport that records what is sent and hands out injected packets (as test_msgnet_save.cpp) ---
typedef std::vector<unsigned char> Bytes;
class TestTransport : public INetTransport
{
public:
    std::vector<Bytes> sent, inbox;
    Bytes cur;
    virtual float GetTime() { return 1.0f; }
    virtual int SendNetChunk(void *buf, unsigned int size, bool, unsigned char)
    {
        sent.push_back(Bytes((unsigned char *)buf, (unsigned char *)buf + size));
        return 1;
    }
    virtual void GetChunk(void **buf, unsigned int *size, unsigned char *machine)
    {
        *buf = 0;
        *size = 0;
        if (inbox.empty())
            return;
        cur = inbox.front();
        inbox.erase(inbox.begin());
        *buf = &cur[0];
        *size = (unsigned int)cur.size();
        *machine = 0;
    }
};

// --- the entry's message, as CUnitAttackerISMsg ---
static std::vector<SLastAttackerRec> g_recs;    // the valid records received
static unsigned int g_atkSeen = 0;              // messages of the type delivered, valid or not
class AtkMsg : public CMessage
{
public:
    SLastAttackerRec rec;
    bool valid;
    AtkMsg() : CMessage(false), valid(false) { memset(&rec, 0, sizeof rec); }
    virtual unsigned short GetObjectType() { return LASTATTACKER_NETTYPE; }
    virtual unsigned int GetPhysicalDest() { return 2; }
    virtual void Serialize(CMsgStream *s)
    {
        bool ok = LastAttackerMessage(s, m_To.id, rec);
        if (!s->writing)
            valid = ok;
    }
    virtual bool OnReceive(IMessenger *)
    {
        g_atkSeen++;
        if (valid)
            g_recs.push_back(rec);
        return true;
    }
};
class AtkCreator : public IObjectCreator
{
public:
    virtual unsigned short GetType() { return LASTATTACKER_NETTYPE; }
    virtual IBaseObject *CreateObject() { return new AtkMsg; }
    virtual void OnUnRegister() {}
};

// --- an ordinary message of the save (the stand-in for the mission's own 0x7B-0x7D): the net id and one int ---
static const unsigned short kNextType = 0x7d;
static std::vector<unsigned int> g_next;
class NextMsg : public CMessage
{
public:
    unsigned short hi, lo;
    NextMsg(unsigned int v = 0) : CMessage(false), hi((unsigned short)(v >> 16)), lo((unsigned short)v) {}
    virtual unsigned short GetObjectType() { return kNextType; }
    virtual unsigned int GetPhysicalDest() { return 2; }
    virtual void Serialize(CMsgStream *s)
    {
        CNetStream *ns = (CNetStream *)s;
        ns->Serialize(m_To.id);
        ns->Serialize(hi);
        ns->Serialize(lo);
    }
    virtual bool OnReceive(IMessenger *)
    {
        g_next.push_back(((unsigned int)hi << 16) | lo);
        return true;
    }
};
class NextCreator : public IObjectCreator
{
public:
    virtual unsigned short GetType() { return kNextType; }
    virtual IBaseObject *CreateObject() { return new NextMsg; }
    virtual void OnUnRegister() {}
};

static unsigned int Word(const Bytes &b, unsigned int at) { return (b[at] << 8) | b[at + 1]; }
static void PutWord(Bytes &b, unsigned int v) { b.push_back((unsigned char)(v >> 8)); b.push_back((unsigned char)v); }

static SLastAttackerRec Rec(unsigned short victim, unsigned short attacker, unsigned char kind)
{
    SLastAttackerRec r;
    r.m_nVictim = victim;
    r.m_nAttacker = attacker;
    r.m_nKind = kind;
    r.m_nVictimCheck = LastAttackerCheck("KLSLiberty", 102);
    r.m_nAttackerCheck = LastAttackerCheck("SSTypeVIIC", 200);
    return r;
}
static bool Same(const SLastAttackerRec &a, const SLastAttackerRec &b)
{
    return a.m_nVictim == b.m_nVictim && a.m_nAttacker == b.m_nAttacker && a.m_nKind == b.m_nKind
        && a.m_nVictimCheck == b.m_nVictimCheck && a.m_nAttackerCheck == b.m_nAttackerCheck;
}

// one message of the wire format: header (destination 2, type addressing, 10-bit length), type, the net id, body
static void PutMsg(Bytes &p, unsigned short type, const Bytes &body)
{
    unsigned int len = 2 + 2 + 2 + (unsigned int)body.size();
    PutWord(p, (2u << 10) | len);
    PutWord(p, type);
    PutWord(p, 0x0005);                 // the mission's net id
    p.insert(p.end(), body.begin(), body.end());
}
static Bytes Body(const SLastAttackerRec &r)
{
    Bytes b(LASTATTACKER_BODY);
    LastAttackerPack(r, &b[0]);
    return b;
}
static void Resum(Bytes &b)             // a body whose fields were changed: a valid checksum again
{
    unsigned int sum = LastAttackerFnv(&b[4], 14);
    b[18] = (unsigned char)(sum >> 24); b[19] = (unsigned char)(sum >> 16);
    b[20] = (unsigned char)(sum >> 8); b[21] = (unsigned char)sum;
}
static Bytes NextBody(unsigned int v)
{
    Bytes b;
    PutWord(b, v >> 16);
    PutWord(b, v & 0xFFFF);
    return b;
}

static TestTransport g_tr;
static CMessenger *g_m;
// feeds one packet (the machine byte + the messages) to the messenger, as the load does with a chunk of the .isf
static void Feed(const Bytes &messages)
{
    Bytes p;
    p.push_back(0);
    p.insert(p.end(), messages.begin(), messages.end());
    g_recs.clear();
    g_next.clear();
    g_atkSeen = 0;
    g_tr.inbox.push_back(p);
    g_m->Update();
    g_tr.sent.clear();
}
// a damaged entry followed by an ordinary message: no record, and the message behind it is still read
static void CheckRejected(const Bytes &body, int line)
{
    Bytes msgs;
    PutMsg(msgs, LASTATTACKER_NETTYPE, body);
    PutMsg(msgs, kNextType, NextBody(0x11223344));
    Feed(msgs);
    g_checks++;
    if (!(g_recs.empty() && g_next.size() == 1 && g_next[0] == 0x11223344)) {
        g_failed++;
        printf("FAILED line %d: a damaged entry was accepted, or the next message was lost\n", line);
    }
}

int main()
{
    NextCreator nextCreator;
    IObjectCreator::Register(&nextCreator);
    CMessenger *m = new CMessenger;
    g_m = m;
    m->SetIDManager((IIDManager *)GetDefaultIDManager());
    m->SetTransport(&g_tr);

    const SLastAttackerRec rec = Rec(0x0123, 0x0045, LASTATTACKER_PLAYER);

    // 1. the save: an ordinary message, then (only with the switch on, on the server, in single player) the
    //    entry, then another ordinary message
    CHECK(LastAttackerWrites(true, true, 0));
    CHECK(!LastAttackerWrites(false, true, 0));
    CHECK(!LastAttackerWrites(true, false, 0));         // not the machine that runs the mission
    CHECK(!LastAttackerWrites(true, true, 1));          // a multiplayer mission
    {
        NextMsg *a = new NextMsg(0xAABBCCDD);
        a->Set_To(SIDNet(5, 0));
        m->Post(a, 0.0f, 0);
        if (LastAttackerWrites(STAB_FIX(FixSaveLastAttacker), true, 0)) {
            AtkMsg *x = new AtkMsg;
            x->Set_To(SIDNet(5, 0));
            x->rec = rec;
            m->Post(x, 0.0f, 0);
        }
        NextMsg *b = new NextMsg(0x01020304);
        b->Set_To(SIDNet(5, 0));
        m->Post(b, 0.0f, 0);
        m->Update();
    }
    Bytes saved;                        // the messages of the one non-empty packet, without the machine byte
    {
        int packets = 0;
        for (size_t i = 0; i < g_tr.sent.size(); i++)
            if (g_tr.sent[i].size() > 1) {
                packets++;
                saved.assign(g_tr.sent[i].begin() + 1, g_tr.sent[i].end());
            }
        CHECK(packets == 1);
        g_tr.sent.clear();
    }
    // what an older save, or one made with the switch off, holds: the two ordinary messages and nothing else
    Bytes plain;
    PutMsg(plain, kNextType, NextBody(0xAABBCCDD));
    PutMsg(plain, kNextType, NextBody(0x01020304));
    // and a save with the entry, byte by byte (the format of LastAttacker.h)
    Bytes withEntry;
    PutMsg(withEntry, kNextType, NextBody(0xAABBCCDD));
    PutMsg(withEntry, LASTATTACKER_NETTYPE, Body(rec));
    PutMsg(withEntry, kNextType, NextBody(0x01020304));
    CHECK(Body(rec).size() == 22);
    CHECK(withEntry.size() == 10 + 28 + 10);
    CHECK(Word(withEntry, 10) == ((2u << 10) | 28));    // destination 2 (the save file only), length 28
    CHECK(Word(withEntry, 12) == 0x007e);
    CHECK(withEntry[16] == 'L' && withEntry[17] == 'A' && withEntry[18] == 'T' && withEntry[19] == 'K');
    CHECK(withEntry[20] == 1);                          // version
    CHECK(Word(withEntry, 21) == 0x0123 && Word(withEntry, 23) == 0x0045 && withEntry[25] == LASTATTACKER_PLAYER);
    if (kSwitch)
        CHECK(saved == withEntry);
    else
        CHECK(saved == plain);          // the switch off: the save is the original's, byte for byte

    // 2. a reader that does not know the type (the original game, v1.3: no creator for 0x7E; the same
    //    CMessenger::Update path, original MessageNet.dll 0x1000473e -> 0x100049c0) skips the entry by its
    //    length and reads the messages around it
    Feed(withEntry);
    CHECK(g_atkSeen == 0 && g_recs.empty());
    CHECK(g_next.size() == 2 && g_next[0] == 0xAABBCCDD && g_next[1] == 0x01020304);

    // from here on: this build's reader (the creator is registered whatever the switch says)
    AtkCreator atkCreator;
    CHECK(IObjectCreator::Register(&atkCreator));       // (false = the type is already taken)

    // 3. a save with the entry: the record comes back, with the switch on and with it off
    Feed(withEntry);
    CHECK(g_atkSeen == 1 && g_recs.size() == 1 && Same(g_recs[0], rec));
    CHECK(g_next.size() == 2 && g_next[0] == 0xAABBCCDD && g_next[1] == 0x01020304);

    // 4. an older save (no entry), read with the switch on (and off): nothing to restore, nothing else changes
    Feed(plain);
    CHECK(g_atkSeen == 0 && g_recs.empty());
    CHECK(g_next.size() == 2 && g_next[0] == 0xAABBCCDD && g_next[1] == 0x01020304);

    // 5. what this build wrote is what it reads (the round trip of step 1's own bytes)
    Feed(saved);
    CHECK(g_recs.size() == (size_t)kSwitch);
    CHECK(g_next.size() == 2);

    // 6. several entries, every kind
    {
        Bytes msgs;
        SLastAttackerRec r1 = Rec(1, 2, LASTATTACKER_UNIT), r2 = Rec(0x7FFF, 0, LASTATTACKER_PLAYER),
                         r3 = Rec(0xFFFE, 0xFFFE, LASTATTACKER_UNIT);
        PutMsg(msgs, LASTATTACKER_NETTYPE, Body(r1));
        PutMsg(msgs, LASTATTACKER_NETTYPE, Body(r2));
        PutMsg(msgs, kNextType, NextBody(7));
        PutMsg(msgs, LASTATTACKER_NETTYPE, Body(r3));
        Feed(msgs);
        CHECK(g_recs.size() == 3 && Same(g_recs[0], r1) && Same(g_recs[1], r2) && Same(g_recs[2], r3));
        CHECK(g_next.size() == 1 && g_next[0] == 7);
    }

    // 7. garbage: nothing but a complete, valid record of this version is taken, and the message behind a
    //    damaged entry is read as usual
    {
        Bytes b = Body(rec);
        b[0] ^= 0x01;                   // the magic
        CheckRejected(b, __LINE__);
        b = Body(rec);
        b[6] ^= 0x10;                   // a field changed, the checksum not
        CheckRejected(b, __LINE__);
        b = Body(rec);
        b[21] ^= 0x80;                  // the checksum itself
        CheckRejected(b, __LINE__);
        b = Body(rec);
        b[4] = 2;                       // another version, with a valid checksum
        Resum(b);
        CheckRejected(b, __LINE__);
        b = Body(rec);
        b[9] = 0;                       // kind 0
        Resum(b);
        CheckRejected(b, __LINE__);
        b = Body(rec);
        b[9] = 3;                       // an unknown kind
        Resum(b);
        CheckRejected(b, __LINE__);
        b = Body(rec);
        b[5] = b[6] = 0xFF;             // a nil victim
        Resum(b);
        CheckRejected(b, __LINE__);
        b = Body(rec);
        b[7] = b[8] = 0xFF;             // a nil attacker
        Resum(b);
        CheckRejected(b, __LINE__);
        b = Body(rec);
        b.pop_back();                   // one byte short: the read must not run into the next message
        CheckRejected(b, __LINE__);
        b = Body(rec);
        b.push_back(0);                 // one byte long
        CheckRejected(b, __LINE__);
        b.clear();                      // an empty body
        CheckRejected(b, __LINE__);
        b.assign(22, 0);                // zeros
        CheckRejected(b, __LINE__);
        b.assign(22, 0xFF);
        CheckRejected(b, __LINE__);
        for (unsigned int seed = 1; seed <= 200; seed++) {      // pseudo-random bodies of every length up to 60
            unsigned int x = seed * 2654435761u;
            b.clear();
            for (unsigned int i = 0; i < seed % 61; i++) {
                x = x * 1664525u + 1013904223u;
                b.push_back((unsigned char)(x >> 24));
            }
            CheckRejected(b, __LINE__);
        }
        // every single-bit damage of a valid body
        for (unsigned int bit = 0; bit < 22 * 8; bit++) {
            b = Body(rec);
            b[bit / 8] ^= (unsigned char)(1 << (bit % 8));
            CheckRejected(b, __LINE__);
        }
        // the entry cut off by the end of the packet (a truncated file): no record, no fault
        Bytes msgs;
        PutMsg(msgs, LASTATTACKER_NETTYPE, Body(rec));
        msgs.resize(msgs.size() - 5);
        Feed(msgs);
        CHECK(g_recs.empty());
        // a stream that carries no message length (not MessageNet's reader): refused
        unsigned char raw[64];
        memset(raw, 0, sizeof raw);
        LastAttackerPack(rec, raw + 6);
        CMsgStream s;
        memset(&s, 0, sizeof s);
        s.buffer = raw;
        s.size = sizeof raw;
        s.pos = 6;
        SLastAttackerRec out;
        CHECK(!LastAttackerSerialize(&s, 4, out) && s.pos == 6);
        s._vtbl_or_unk = (void *)28;    // with it: read
        CHECK(LastAttackerSerialize(&s, 4, out) && s.pos == 28 && Same(out, rec));
        s.pos = 6;
        s.size = 27;                    // the buffer ends inside the record
        CHECK(!LastAttackerSerialize(&s, 4, out) && s.pos == 6);
    }

    // 8. writing into a stream that is too small sets the error flag (MessageNet then retries in an empty
    //    stream) and writes nothing
    {
        unsigned char raw[21];
        CMsgStream s;
        memset(&s, 0, sizeof s);
        s.buffer = raw;
        s.size = sizeof raw;
        s.writing = true;
        SLastAttackerRec r = rec;
        CHECK(!LastAttackerSerialize(&s, 0, r) && s.error && s.pos == 0);
    }

    // 9. Pack / Unpack
    {
        unsigned char b[22];
        SLastAttackerRec out;
        LastAttackerPack(rec, b);
        CHECK(LastAttackerUnpack(b, out) && Same(out, rec));
        CHECK(LastAttackerCheck("KLSLiberty", 102) != LastAttackerCheck("KLSLiberty", 103));
        CHECK(LastAttackerCheck("KLSLiberty", 102) != LastAttackerCheck("KLSLibertz", 102));
        CHECK(LastAttackerCheck(0, 5) == LastAttackerCheck("", 5));
    }

    // 10. the save's choice of what to store
    CHECK(LastAttackerKindOf(LASTATTACKER_NONE, 7, false) == 0);           // nobody: no entry
    CHECK(LastAttackerKindOf(7, 7, true) == LASTATTACKER_PLAYER);          // the player's own boat
    CHECK(LastAttackerKindOf(7, 7, false) == LASTATTACKER_PLAYER);
    CHECK(LastAttackerKindOf(9, 7, true) == LASTATTACKER_UNIT);            // an escort, an aircraft, a battery
    CHECK(LastAttackerKindOf(9, 7, false) == 0);                           // the attacker no longer exists: no entry
    CHECK(LastAttackerKindOf(9, LASTATTACKER_NONE, true) == LASTATTACKER_UNIT);
    CHECK(LastAttackerKindOf(LASTATTACKER_NONE, LASTATTACKER_NONE, true) == 0);

    // 11. the load's choice of what to put back
    {
        const unsigned int vc = LastAttackerCheck("KLSLiberty", 102), ac = LastAttackerCheck("SSTypeVIIC", 200);
        SLastAttackerRec p = Rec(0x0123, 0x0045, LASTATTACKER_PLAYER);
        // the player's kill goes to the player's boat as it is now, whatever its id was in the session
        CHECK(LastAttackerResolve(p, vc, 0x0045, true, ac) == 0x0045);
        CHECK(LastAttackerResolve(p, vc, 0x0999, false, 0) == 0x0999);
        CHECK(LastAttackerResolve(p, vc, 0x0999, true, 12345) == 0x0999);
        CHECK(LastAttackerResolve(p, vc, LASTATTACKER_NONE, true, ac) == LASTATTACKER_NONE);   // no player unit
        // the id names another ship now (another class or type): nothing
        CHECK(LastAttackerResolve(p, vc + 1, 0x0045, true, ac) == LASTATTACKER_NONE);
        SLastAttackerRec u = Rec(0x0123, 0x0060, LASTATTACKER_UNIT);
        CHECK(LastAttackerResolve(u, vc, 0x0045, true, ac) == 0x0060);         // another unit, still the same
        CHECK(LastAttackerResolve(u, vc, 0x0045, false, ac) == LASTATTACKER_NONE);     // its id is free now
        CHECK(LastAttackerResolve(u, vc, 0x0045, true, ac + 1) == LASTATTACKER_NONE);  // or names another class
        CHECK(LastAttackerResolve(u, vc + 1, 0x0045, true, ac) == LASTATTACKER_NONE);
        // a kill that was another unit's never becomes the player's because the ids moved
        CHECK(LastAttackerResolve(u, vc, 0x0060, true, ac) == LASTATTACKER_NONE);
        SLastAttackerRec bad = u;
        bad.m_nKind = 0;
        CHECK(LastAttackerResolve(bad, vc, 0x0045, true, ac) == LASTATTACKER_NONE);
    }

    printf("test_last_attacker%s: %d checks, %d failed\n", kSwitch ? "" : "_off", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
