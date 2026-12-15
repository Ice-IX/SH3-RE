// test_fmt_sh3msg.cpp -- T3 list 3 (network / instant-save messages): sh3.exe's page and game messages through the
// generic stream round trip of msg_roundtrip.h (RoundTripObj, random input; g_noZero for the classes with a
// length-prefixed text):
//   * CPageNetObject (SH3/Pages/PageBarracks.cpp 0x412xxx: the barracks' instant-save state: wounded / lost, the
//     compartment damage and flooding, the crew assignment bytes);
//   * CTorpedoNet (SH3/Pages/PageTorpedo.cpp: the torpedo room's slots, counts and auto reload);
//   * CNetChat (Menu/ListModelCtl.cpp: chat line: sender, display time, text);
//   * CPNSTextMessage (SH3/Pages/PageNetSync.cpp, type 0x1a45: the sync page's text message);
//   * CGameInfoTorpedo (game/GameInfoSensor.cpp, type 0x8ca0: a torpedo's target report).
// The classes' constructors are inline in their TUs (page objects, render controllers), so each is driven through
// its real Serialize on zeroed storage (a qualified, non-virtual call: Serialize only touches the data fields).  The
// declarations below name the real member functions; their bodies are linked from the game TUs.  Built by
// run_tests.py.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "IMessageNet.h"
using namespace MsgNet;
#include "msg_roundtrip.h"

class CPageNetObject { public: virtual void Serialize(MsgNet::CMsgStream *); };
class CTorpedoNet { public: virtual void Serialize(MsgNet::CMsgStream *); };
class CNetChat { public: virtual void Serialize(MsgNet::CMsgStream *); };
class CPNSTextMessage { public: virtual void Serialize(MsgNet::CMsgStream *); };
class CGameInfoTorpedo { public: virtual void Serialize(MsgNet::CMsgStream *); };

template <class C> struct Raw {
    unsigned char mem[0x2000];          // larger than any of the classes
    void Serialize(CMsgStream *s) { ((C *)mem)->C::Serialize(s); }
};
template <class C> static Raw<C> *MakeRaw() { Raw<C> *r = new Raw<C>; memset(r, 0, sizeof *r); return r; }

int main()
{
    RoundTripObj<Raw<CPageNetObject>, CMsgStream>("CPageNetObject", MakeRaw<CPageNetObject>, 0);
    RoundTripObj<Raw<CTorpedoNet>, CMsgStream>("CTorpedoNet", MakeRaw<CTorpedoNet>, 0);
    RoundTripObj<Raw<CGameInfoTorpedo>, CMsgStream>("CGameInfoTorpedo", MakeRaw<CGameInfoTorpedo>, 0);
    g_noZero = true;
    RoundTripObj<Raw<CNetChat>, CMsgStream>("CNetChat", MakeRaw<CNetChat>, 0);
    RoundTripObj<Raw<CPNSTextMessage>, CMsgStream>("CPNSTextMessage", MakeRaw<CPNSTextMessage>, 0);
    printf("fmt_sh3msg: %d classes, %d failure(s), %d finding(s)\n", g_classes, g_fail, g_findings);
    return g_fail ? 1 : 0;
}
