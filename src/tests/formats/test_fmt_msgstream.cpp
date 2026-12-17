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
// is not on the wire): a FINDING when the reader consumes fewer bytes than were written (original behaviour: this build
// runs 1.4b's code; TD-10 / [Stability] FixShipCmdShafts takes the count from the message length, tested against the
// emulated 1.4b in Stability/t7cases_fixa_dec.py).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "SimMessages.h"

#include "msg_roundtrip.h"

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
