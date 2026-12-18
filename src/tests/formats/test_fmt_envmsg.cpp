// test_fmt_envmsg.cpp -- T3 list 3 (network / save messages): EnvSim.act's weather and time messages
// (CNSEnvMgrMsg, CNSEnvMgrTimeMsg, CNSEnvMgrDateTimeMsg; EnvSim/SEnvMgr.cpp) and Utils.dll's time compression manager
// (CTimeComprManager, Utils/TimeCompr.cpp: a static CMessage singleton, reached through GetTimeComprManager) through
// the generic stream round trip of msg_roundtrip.h, with the real MessageNet.  Built by run_tests.py.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "EnvSim/SEnvMgr.h"
using namespace MsgNet;
#include "msg_roundtrip.h"

#include "Utils/TimeComprManager.h"      // CTimeComprManager: its CMessage base by a cast (x86: -0x24; X4: x64 too)

// CTimeComprManager (local to TimeCompr.cpp): CMessage at +0, ITimeComprManager at +0x24 (after CMessage's 0x24
// bytes; m_fPrevCompr is +0x28).  Its Serialize is CMessage's virtual: read random -> write gives the same bytes;
// read -> write -> read -> write identical; one byte short sets the error.
static void TimeCompr()
{
    g_classes++;
    CMessage *m = static_cast<CTimeComprManager *>(GetTimeComprManager());
    for (int pass = 0; pass < 8; pass++) {
        unsigned char r[64], w1[64], w2[64];
        for (unsigned i = 0; i < sizeof r; i++)
            r[i] = Rand8();
        CMsgStream s;
        Stream(s, r, sizeof r, false);
        m->Serialize(&s);
        unsigned n = s.pos;
        CHECK(!s.error && n == 8);                      // two ints: the compression and the limit
        Stream(s, w1, sizeof w1, true);
        m->Serialize(&s);
        CHECK(!s.error && s.pos == n && memcmp(r, w1, n) == 0);
        Stream(s, w1, n, false);
        m->Serialize(&s);
        Stream(s, w2, sizeof w2, true);
        m->Serialize(&s);
        CHECK(memcmp(w1, w2, n) == 0);
        Stream(s, w1, n - 1, false);
        m->Serialize(&s);
        CHECK(s.error);
        w1[n - 1] ^= 1;
        Stream(s, w1, n, false);
        m->Serialize(&s);
        Stream(s, w2, sizeof w2, true);
        m->Serialize(&s);
        CHECK(memcmp(w1, w2, n) == 0);                  // (teeth: the changed byte comes back changed)
        CHECK(memcmp(r, w2, n) != 0 || n == 0);
    }
}

int main()
{
    RoundTrip<CNSEnvMgrMsg>("CNSEnvMgrMsg");
    RoundTrip<CNSEnvMgrTimeMsg>("CNSEnvMgrTimeMsg");
    RoundTrip<CNSEnvMgrDateTimeMsg>("CNSEnvMgrDateTimeMsg");
    TimeCompr();
    printf("fmt_envmsg: %d message classes, %d failure(s), %d finding(s)\n", g_classes, g_fail, g_findings);
    return g_fail ? 1 : 0;
}
