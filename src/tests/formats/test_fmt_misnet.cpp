// test_fmt_misnet.cpp -- T3 list 3 (network messages) and T5 (the .isf content): sh3.exe's mission messages
// (Mission/MisNet.cpp, MisNet.h: 0x6f-0x7d; the instant save posts CMissLogicSaveMsg, CUnitsReportTimeISMsg,
// CEventsStateISMsg and C3DUnitsDataMsg, GROUNDWORK.md 2.3) through the generic stream round trip of msg_roundtrip.h,
// with the real MessageNet; built by run_tests.py.  Also Menu/SaveMsgs.cpp's three instant-save messages (0x1eb2-0x1eb4),
// created through MessageNet's registry.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "MisNet.h"
#include "msg_roundtrip.h"

int main()
{
    RoundTrip<CUpdateLogicMsg>("CUpdateLogicMsg");
    RoundTrip<CCreateRndGrpInstMsg>("CCreateRndGrpInstMsg");
    RoundTrip<CRemove3DInstMsg>("CRemove3DInstMsg");
    RoundTrip<CCreate3DInstMsg>("CCreate3DInstMsg");
    RoundTrip<CDisbandGroupMsg>("CDisbandGroupMsg");
    RoundTrip<CDetachFromGroupMsg>("CDetachFromGroupMsg");
    RoundTrip<CSetGroupLeaderMsg>("CSetGroupLeaderMsg");
    RoundTrip<CWPReachedMsg>("CWPReachedMsg");
    RoundTrip<CUnitDestroyedMsg>("CUnitDestroyedMsg");
    RoundTrip<CLocationReachedMsg>("CLocationReachedMsg");
    RoundTrip<CCreateAirStrikeMsg>("CCreateAirStrikeMsg");
    RoundTrip<CMissLogicSaveMsg>("CMissLogicSaveMsg");
    RoundTrip<CUnitsReportTimeISMsg>("CUnitsReportTimeISMsg");
    RoundTrip<CEventsStateISMsg>("CEventsStateISMsg");
    RoundTrip<C3DUnitsDataMsg>("C3DUnitsDataMsg");
    // Menu/SaveMsgs.cpp's instant-save messages (classes local to the TU): game date/time, AI officers', difficulty
    for (unsigned short t = 0x1eb2; t <= 0x1eb4; t++)
        RoundTripType(t);
    printf("fmt_misnet: %d message classes, %d failure(s), %d finding(s)\n", g_classes, g_fail, g_findings);
    return g_fail ? 1 : 0;
}
