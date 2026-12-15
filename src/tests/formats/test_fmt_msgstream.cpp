// test_fmt_msgstream.cpp -- T3 list 3 (network messages) and T5 (docs/modernization/TEST_PLAN.md): the message bodies
// that make up every MessageNet packet, every chunk of a .sav / .rsf / .isf (GROUNDWORK.md 2.1-2.3) and the
// multiplayer traffic.  The real SH3Sim.act messages (SH3Sim/SimMessages.cpp, SimNetEx.cpp: the 21 classes 0x96C-0x981
// and their stream helpers) with the real MessageNet (CMessage, the ID manager), built by run_tests.py.
//
// Invariant, per message class: read(R) -> write gives back the bytes R it consumed (the stream form is canonical),
// and read -> write -> read -> write is byte-identical; the read and the write consume the same length.  R is random
// (the classes' fields are filled from it, so no per-class knowledge is needed).
// Teeth: the same bytes cut by one must set the stream's sticky error flag (a short packet is reported, not read as
// garbage); a changed byte must change the second write.
// Writer-first direction for the one class whose length depends on the sender's state (sShipCmdMsg, the shaft count
// is not on the wire): a FINDING when the reader consumes fewer bytes than were written (original behaviour).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "SimMessages.h"

static int g_fail, g_findings, g_classes;
#define CHECK(c) do { if (!(c)) { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static void Finding(const char *s) { g_findings++; printf("  FINDING: %s\n", s); }

static unsigned g_seed = 99;
static unsigned char Rand8() { g_seed = g_seed * 1103515245 + 12345; return (unsigned char)(g_seed >> 16); }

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

// sShipCmdMsg (0x96F, SimMessages.cpp 0x10025a.., SH3Sim's ship command): the writer sends m_nShafts dwords of
// m_Data after the declutch byte, the reader reads as many as ITS OWN m_nShafts says; a received message is created
// by the creator with m_nShafts = 0.
static void ShipCmdWriterFirst()
{
    sShipCmdMsg *a = new sShipCmdMsg(false);
    a->m_fOrder = 0.5f;
    *(signed char *)&a->m_nShafts = 2;
    a->m_Data[0] = 0x11223344;
    a->m_Data[1] = 0x55667788;
    unsigned char buf[64];
    CMsgStream s;
    Stream(s, buf, sizeof buf, true);
    a->Serialize(&s);
    unsigned written = s.pos;
    sShipCmdMsg *b = (sShipCmdMsg *)sShipCmdMsg::s_creator.CreateObject();
    Stream(s, buf, written, false);
    b->Serialize(&s);
    CHECK(!s.error);
    if (s.pos != written || b->m_Data[0] != a->m_Data[0]) {
        char t[300];
        sprintf(t, "sShipCmdMsg::Serialize: the sender writes %u bytes (2 shafts), a received message (m_nShafts 0 "
                "from its creator) reads %u: the shaft values never arrive (m_Data[0] %#x on receipt)", written, s.pos,
                b->m_Data[0]);
        Finding(t);
    }
    delete a;
    delete b;
}

int main()
{
    RoundTrip<sObjDestroyMsg>("sObjDestroyMsg");
    RoundTrip<sObjPosMsg>("sObjPosMsg");
    RoundTrip<sHydroStatMsg>("sHydroStatMsg");
    RoundTrip<sShipCmdMsg>("sShipCmdMsg");
    RoundTrip<sAirplaneCmdMsg>("sAirplaneCmdMsg");
    RoundTrip<sSubDepthMsg>("sSubDepthMsg");
    RoundTrip<sTurretAnglesMsg>("sTurretAnglesMsg");
    RoundTrip<sCannonFireMsg>("sCannonFireMsg");
    RoundTrip<sSearchlightFireMsg>("sSearchlightFireMsg");
    RoundTrip<sDCRackFireMsg>("sDCRackFireMsg");
    RoundTrip<sKGunFireMsg>("sKGunFireMsg");
    RoundTrip<sHedgehogFireMsg>("sHedgehogFireMsg");
    RoundTrip<sOpenTubeMsg>("sOpenTubeMsg");
    RoundTrip<sFireTubeMsg>("sFireTubeMsg");
    RoundTrip<sEndFireTubeMsg>("sEndFireTubeMsg");
    RoundTrip<sBoldFireMsg>("sBoldFireMsg");
    RoundTrip<sBombFireMsg>("sBombFireMsg");
    RoundTrip<sTorpedoPosMsg>("sTorpedoPosMsg");
    RoundTrip<sTorpedoExplMsg>("sTorpedoExplMsg");
    RoundTrip<sExtensiblePosMsg>("sExtensiblePosMsg");
    RoundTrip<sContactMsg>("sContactMsg");
    ShipCmdWriterFirst();
    printf("fmt_msgstream: %d message classes, %d failure(s), %d finding(s)\n", g_classes, g_fail, g_findings);
    return g_fail ? 1 : 0;
}
