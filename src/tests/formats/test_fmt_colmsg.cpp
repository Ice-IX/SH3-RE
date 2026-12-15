// test_fmt_colmsg.cpp -- T3 list 3 (network messages): SH3Collisions.act's damage messages (SH3Collisions/
// DamageMessages.cpp, SH3ColMessages.h: 0x4A-0x52), which travel in multiplayer packets and in the .sav / .isf logs,
// through the generic stream round trip of msg_roundtrip.h, with the real MessageNet; built by run_tests.py.
// CSaveDamageMessage (0x53) is not here: its Serialize looks the damaged object up in the live world (a reason in
// status/formats.tsv).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "SH3ColMessages.h"
#include "../../silenthunter_root/silenthunter3/src/SH3Collisions/DamageEffects.h"
#include "msg_roundtrip.h"

int main()
{
    RoundTrip<CDamageMessage>("CDamageMessage");
    RoundTrip<CDamageObjMessage>("CDamageObjMessage");
    RoundTrip<CDamageObjMessage2>("CDamageObjMessage2");
    RoundTrip<CShipDiedMessage>("CShipDiedMessage");
    RoundTrip<CObjectDestroyedMessage>("CObjectDestroyedMessage");
    RoundTrip<CShipBrakeMessage>("CShipBrakeMessage");
    RoundTrip<CAmmoDamageMessage>("CAmmoDamageMessage");
    RoundTrip<CExplosionMessage>("CExplosionMessage");
    printf("fmt_colmsg: %d message classes, %d failure(s), %d finding(s)\n", g_classes, g_fail, g_findings);
    return g_fail ? 1 : 0;
}
