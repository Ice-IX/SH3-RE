// msg_roundtrip.h -- the generic stream round trip of a MessageNet message class (test_fmt_msgstream.cpp,
// test_fmt_colmsg.cpp): read(R) -> write gives back the R it consumed, read -> write -> read -> write is
// byte-identical, read and write consume the same length; teeth: one byte short sets the stream's error flag, a changed
// byte changes the result.  R is random, so no per-class knowledge is needed.  Include after the message classes.
#ifndef FORMATS_MSG_ROUNDTRIP_H
#define FORMATS_MSG_ROUNDTRIP_H
#include <stdio.h>
#include <string.h>

static int g_fail, g_findings, g_classes;
#define CHECK(c) do { if (!(c)) { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static void Finding(const char *s) { g_findings++; printf("  FINDING: %s\n", s); }

static unsigned g_seed = 99;
static unsigned char Rand8() { g_seed = g_seed * 1103515245 + 12345; return (unsigned char)(g_seed >> 16); }
// the random input of RoundTripType / RoundTripObj: with g_noZero, bytes 1..0x7f (for classes with length-prefixed
// strings: no character is a terminator and the length stays within any text field of 0x80 or more)
static bool g_noZero;
static unsigned char RandIn() { return g_noZero ? (unsigned char)(1 + Rand8() % 0x7f) : Rand8(); }

static void Stream(CMsgStream &s, unsigned char *buf, unsigned size, bool writing)
{
    memset(&s, 0, sizeof s);
    s.buffer = buf;
    s.size = size;
    s.pos = 0;
    s.writing = writing;
    s.error = false;
}

template <class T> static void RoundTrip(const char *name)
{
    g_classes++;
    unsigned char r[512], w1[512], w2[512], w3[512];
    for (int pass = 0; pass < 8; pass++) {
        for (unsigned i = 0; i < sizeof r; i++)
            r[i] = Rand8();
        // the messages' bool fields read a raw byte; the game's senders only write 0 / 1 into them (no per-class
        // knowledge here: the bytes stay random, the comparison is of bytes)
        T *a = new T(false);
        CMsgStream s;
        Stream(s, r, sizeof r, false);
        a->Serialize(&s);
        unsigned nRead = s.pos;
        CHECK(!s.error);
        Stream(s, w1, sizeof w1, true);
        a->Serialize(&s);
        unsigned nWrite = s.pos;
        CHECK(!s.error);
        if (nRead != nWrite || memcmp(r, w1, nRead)) {
            g_fail++;
            printf("FAIL %s: read %u bytes, wrote %u, %s\n", name, nRead, nWrite,
                   nRead == nWrite ? "different bytes" : "different lengths");
        }
        T *b = new T(false);
        Stream(s, w1, nWrite, false);
        b->Serialize(&s);
        CHECK(!s.error && s.pos == nWrite);
        Stream(s, w2, sizeof w2, true);
        b->Serialize(&s);
        CHECK(!s.error && s.pos == nWrite && memcmp(w1, w2, nWrite) == 0);
        // teeth: one byte short sets the error flag; a changed byte changes the result
        if (nWrite > 0) {
            T *c = new T(false);
            Stream(s, w1, nWrite - 1, false);
            c->Serialize(&s);
            CHECK(s.error);
            delete c;
            w1[nWrite - 1] ^= 0x01;
            T *d = new T(false);
            Stream(s, w1, nWrite, false);
            d->Serialize(&s);
            Stream(s, w3, sizeof w3, true);
            d->Serialize(&s);
            CHECK(memcmp(w2, w3, nWrite) != 0);
            delete d;
        }
        delete a;
        delete b;
    }
}


// The same through MessageNet's registry: the class of net type `type` created by its registered creator
// (MsgNet::IObjectCreator::Create, as a receiving machine does), so classes local to their TU need no declaration here.
static MsgNet::IMessage *NewByType(unsigned short type)
{
    MsgNet::IBaseObject *o = MsgNet::IObjectCreator::Create(type);
    return o ? (MsgNet::IMessage *)o->GetInterface(0xef92d140, 0) : 0;      // MSGNET_IMESSAGE_IID, role 0
}

static void RoundTripType(unsigned short type)
{
    g_classes++;
    MsgNet::IObjectCreator *cr = MsgNet::IObjectCreator::GetCreator(type);
    const char *name = cr ? cr->GetName() : "?";
    if (!NewByType(type)) {
        g_fail++;
        printf("FAIL type %#x: no creator / not a message\n", type);
        return;
    }
    unsigned char r[512], w1[512], w2[512];
    for (int pass = 0; pass < 8; pass++) {
        for (unsigned i = 0; i < sizeof r; i++)
            r[i] = RandIn();
        MsgNet::IMessage *a = NewByType(type), *b = NewByType(type), *c = NewByType(type);
        CMsgStream s;
        Stream(s, r, sizeof r, false);
        a->Serialize(&s);
        unsigned nRead = s.pos;
        CHECK(!s.error);
        Stream(s, w1, sizeof w1, true);
        a->Serialize(&s);
        unsigned nWrite = s.pos;
        CHECK(!s.error);
        if (nRead != nWrite || memcmp(r, w1, nRead)) {
            g_fail++;
            printf("FAIL %s (%#x): read %u bytes, wrote %u\n", name, type, nRead, nWrite);
        }
        Stream(s, w1, nWrite, false);
        b->Serialize(&s);
        CHECK(!s.error && s.pos == nWrite);
        Stream(s, w2, sizeof w2, true);
        b->Serialize(&s);
        CHECK(!s.error && s.pos == nWrite && memcmp(w1, w2, nWrite) == 0);
        if (nWrite > 0) {
            Stream(s, w1, nWrite - 1, false);
            c->Serialize(&s);
            CHECK(s.error);
        }
        a->DeleteMe();
        b->DeleteMe();
        c->DeleteMe();
    }
}


// The same for any class with a Serialize(S *) over a CMsgStream-shaped stream S (helper structs, managers, the
// Multiplayer CMPStream classes): `make` creates one; `fill`, when given, sets plausible fields (strings, counts) and
// the input is that object's own written form, else the input is random bytes as above.
template <class T, class S> static void RoundTripObj(const char *name, T *(*make)(), void (*fill)(T *, int))
{
    g_classes++;
    unsigned char r[1024], w1[1024], w2[1024], w3[1024];
    for (int pass = 0; pass < 8; pass++) {
        CMsgStream s;
        unsigned nIn = sizeof r;
        if (fill) {
            T *src = make();
            fill(src, pass);
            Stream(s, r, sizeof r, true);
            src->Serialize((S *)&s);
            CHECK(!s.error);
            nIn = s.pos;
            delete src;
        } else
            for (unsigned i = 0; i < sizeof r; i++)
                r[i] = RandIn();
        T *a = make();
        Stream(s, r, nIn, false);
        a->Serialize((S *)&s);
        unsigned nRead = s.pos;
        CHECK(!s.error);
        if (fill)
            CHECK(nRead == nIn);
        Stream(s, w1, sizeof w1, true);
        a->Serialize((S *)&s);
        unsigned nWrite = s.pos;
        CHECK(!s.error);
        if (nRead != nWrite || memcmp(r, w1, nRead)) {
            g_fail++;
            printf("FAIL %s: read %u bytes, wrote %u, %s\n", name, nRead, nWrite,
                   nRead == nWrite ? "different bytes" : "different lengths");
        }
        CHECK(nWrite > 0);                  // (every class writes something: the teeth below need a byte)
        T *b = make();
        Stream(s, w1, nWrite, false);
        b->Serialize((S *)&s);
        CHECK(!s.error && s.pos == nWrite);
        Stream(s, w2, sizeof w2, true);
        b->Serialize((S *)&s);
        CHECK(!s.error && s.pos == nWrite && memcmp(w1, w2, nWrite) == 0);
        if (nWrite > 0) {
            T *c = make();
            Stream(s, w1, nWrite - 1, false);
            c->Serialize((S *)&s);
            CHECK(s.error);
            delete c;
            w1[nWrite - 1] ^= 0x01;
            T *d = make();
            Stream(s, w1, nWrite, false);
            d->Serialize((S *)&s);
            Stream(s, w3, sizeof w3, true);
            d->Serialize((S *)&s);
            CHECK(memcmp(w2, w3, nWrite) != 0);
            delete d;
        }
        delete a;
        delete b;
    }
}

#endif
