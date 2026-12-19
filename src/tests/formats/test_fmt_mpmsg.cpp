// test_fmt_mpmsg.cpp -- T3 list 3 (network messages): Multiplayer.act's session records and messages through the
// generic stream round trip of msg_roundtrip.h, with the real MessageNet and Multiplayer TUs.  Built by run_tests.py.
//   * SPlayerId (Multiplayer/SessionInfo.cpp 0x1000a7b0): a player of the session (id, slot, master, ping, name);
//   * SStartInfo (Client.cpp 0x10002350, local to the TU: declared here as there): the start-of-game record with up to
//     8 players;
//   * CNTMessage (NetworkTester.cpp, type 0x1a4e): the network tester's message, created through the registry.
// The records carry strings and counts, so their input is a filled record's own written form (RoundTripObj's fill).
// Corrupted inputs: a name longer than the record's 0x11 bytes, a player count above 8 (MP-102 / MP-103: refused in the
// stability builds only) are reported (FINDING) when the plain build accepts them.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "MPStream.h"
#include "PlayerId.h"
using namespace MsgNet;
#include "msg_roundtrip.h"

// the empty destructor (Multiplayer.act 0x100085e0, an ICF-folded ret of another TU)
SPlayerId::~SPlayerId() {}

struct SStartInfo
{
    unsigned int m_nTime;
    int   m_nParam;
    unsigned short m_nPlayers;
    SPlayerId m_Players[8];
    SStartInfo() {}
    void Serialize(CMPStream *s);
};

static void FillPlayer(SPlayerId *p, int pass)
{
    p->m_nId = (unsigned short)(Rand8() | Rand8() << 8);
    p->m_nSlot = Rand8();
    p->m_nPing = (int)(Rand8() | Rand8() << 8 | Rand8() << 16 | Rand8() << 24);
    p->m_unused_18 = (int)(Rand8() | Rand8() << 8);
    p->m_bMaster = Rand8() & 1;
    int n = (pass * 3 + Rand8()) % 17;                       // 0..16 characters: the name field holds 0x11 bytes
    for (int i = 0; i < n; i++)
        p->m_Name[i] = (char)('A' + Rand8() % 26);
    p->m_Name[n] = 0;
}
static SPlayerId *MakePlayer() { return new SPlayerId(); }
static SStartInfo *MakeStart() { SStartInfo *s = new SStartInfo(); memset(s, 0, sizeof *s); return s; }
static void FillStart(SStartInfo *s, int pass)
{
    s->m_nTime = (unsigned)(Rand8() << 24 | Rand8());
    s->m_nParam = Rand8();
    s->m_nPlayers = (unsigned short)(pass % 9);
    for (int i = 0; i < s->m_nPlayers; i++)
        FillPlayer(&s->m_Players[i], pass + i);
}

static void Corrupted()
{
    // a name of 40 characters where the record holds 0x11
    unsigned char buf[256];
    CMsgStream s;
    SPlayerId *p = new SPlayerId();
    strcpy(p->m_Name, "0123456789abcdef");
    Stream(s, buf, sizeof buf, true);
    p->Serialize((CMPStream *)&s);
    unsigned n = s.pos;
    // the name is the last field: rewrite it longer (the string form is the one WriteString wrote: find its start)
    unsigned at = n - (unsigned)strlen(p->m_Name) - 1;
    for (unsigned k = at; k < n; k++)
        if (buf[k] == 16) { at = k; break; }
    buf[at] = 40;
    for (unsigned k = 0; k < 40; k++)
        buf[at + 1 + k] = 'X';
    struct Guarded { SPlayerId id; char guard[64]; } *g = new Guarded;
    memset(g->guard, 0x5a, sizeof g->guard);
    Stream(s, buf, at + 41, false);
    g->id.Serialize((CMPStream *)&s);
    bool smashed = g->guard[0] != 0x5a;
    if (!s.error) {
        Finding(smashed ? "SPlayerId: a 40-character name is read into the 0x11-byte field, past the record (MP-103; "
                          "refused only with the stability fix)"
                        : "SPlayerId: a 40-character name is accepted without an error (MP-103)");
    } else
        printf("SPlayerId: a 40-character name is refused (MP-103 fix)\n");
    // a player count of 9
    struct GuardedS { SStartInfo si; char guard[0x100]; };
    GuardedS *ws = new GuardedS;            // the writer too reads a ninth player, past the 8 slots: padding of
    memset(ws, 0, sizeof *ws);              // zeros behind them (the guarded heap faults on a bare SStartInfo)
    SStartInfo *si = &ws->si;
    si->m_nPlayers = 9;
    Stream(s, buf, sizeof buf, true);
    si->Serialize((CMPStream *)&s);       // (the writer writes 9 empty players: only the count matters here)
    GuardedS *gs = new GuardedS;
    Stream(s, buf, s.pos, false);
    gs->si.Serialize((CMPStream *)&s);
    if (!s.error)
        Finding("SStartInfo: a player count of 9 (8 slots) is read without an error, the ninth player past the array "
                "(MP-102; refused only with the stability fix)");
    else
        printf("SStartInfo: a player count of 9 is refused (MP-102 fix)\n");
}

int main()
{
    RoundTripObj<SPlayerId, CMPStream>("SPlayerId", MakePlayer, FillPlayer);
    RoundTripObj<SStartInfo, CMPStream>("SStartInfo", MakeStart, FillStart);
    RoundTripType(0x1a4e);                          // CNTMessage
    Corrupted();
    printf("fmt_mpmsg: %d classes, %d failure(s), %d finding(s)\n", g_classes, g_fail, g_findings);
    return g_fail ? 1 : 0;
}
