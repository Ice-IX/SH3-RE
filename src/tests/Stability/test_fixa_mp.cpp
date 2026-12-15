// test_fixa_mp.cpp -- round 2 slice fix_a, part mp: Multiplayer.act's message structures with the stability fixes
// (STAB_ENABLED; SessionInfo.cpp, Client.cpp and Replay.cpp are included below, so the test sets s_stabEnabled:
// 0 = the original paths, 1 = the fixes).  The streams are CMPStream over the test's own buffers (the byte helpers
// as FileTransfer.cpp / LobbyRemote.cpp / NetworkTester.cpp define them, copied below: those TUs are not linked);
// the Kernel / MessageNet / GameService functions the three TUs call are stubs (test_fixa_mp_stubs.h).
//   MP-102: SStartInfo::Serialize fails the stream for a player count of 9 (1.4b reads 9 SPlayerIds into
//       m_Players[8]: the ninth overwrites what follows the struct); CClient::OnStartGame of such a message changes
//       nothing (the stream error); 8 players are read as before;
//   MP-103: SPlayerId::Serialize fails the stream for a name length byte >= 0x11 (1.4b reads up to 255 bytes into
//       m_Name[0x11]); SReplayFileHead::Serialize likewise for a tag length >= 0x20; the longest names that fit
//       (16 / 31 characters) are read as before.
// Built and run by run_fixa_native.py.
// LINK:
// INCLUDE: ../../lib/include MessageNet Multiplayer Utils
#define MULTIPLAYER_EXPORTS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../silenthunter_root/silenthunter3/src/Multiplayer/SessionInfo.cpp"
#include "../../silenthunter_root/silenthunter3/src/Multiplayer/Client.cpp"
#include "../../silenthunter_root/silenthunter3/src/Multiplayer/Replay.cpp"
#include "test_fixa_mp_stubs.h"

// --- the stream helpers of the TUs not linked (FileTransfer.cpp, LobbyRemote.cpp, NetworkTester.cpp)
bool CMPStream::WriteBytes(char *data, unsigned int n)
{
    for (unsigned int i = 0; i < n; i++) {
        char c = data[i];
        if (!Check(1))
            return false;
        buffer[pos] = c;
        pos++;
    }
    return true;
}
bool CMPStream::ReadBytes(char *data, unsigned int n)
{
    for (unsigned int i = 0; i < n; i++) {
        if (!Check(1))
            return false;
        data[i] = buffer[pos];
        pos++;
    }
    return true;
}
bool CMPStream::WriteString(char *s)
{
    if (error)
        return false;
    unsigned int len = strlen(s);
    if (len > 0xff) {
        error = true;
        return false;
    }
    if (!Check(1))
        return false;
    buffer[pos] = (unsigned char)len;
    pos++;
    return WriteBytes(s, len);
}
bool CMPStream::SerializeByte(unsigned char *v)
{
    if (writing) {
        unsigned char x = *v;
        if (!Check(1))
            return false;
        buffer[pos] = x;
        pos++;
        return true;
    }
    if (!Check(1))
        return false;
    *v = buffer[pos];
    pos++;
    return true;
}
bool CMPStream::ReadString(char *s)
{
    if (!Check(1))
        return false;
    unsigned char len = buffer[pos];
    pos++;
    if (!ReadBytes(s, len))
        return false;
    s[len] = 0;
    return true;
}
bool CMPStream::ReadInt(void *v)
{
    if (error)
        return false;
    if (pos + 4 > size) {
        error = true;
        return false;
    }
    unsigned int x = *(unsigned int *)(buffer + pos);
    ((unsigned char *)v)[0] = ((unsigned char *)&x)[3];
    ((unsigned char *)v)[1] = ((unsigned char *)&x)[2];
    ((unsigned char *)v)[2] = ((unsigned char *)&x)[1];
    ((unsigned char *)v)[3] = ((unsigned char *)&x)[0];
    pos += 4;
    return true;
}
bool CMPStream::WriteInt(unsigned int v)
{
    if (!Check(4))
        return false;
    unsigned char *p = buffer + pos;
    p[0] = ((unsigned char *)&v)[3];
    p[1] = ((unsigned char *)&v)[2];
    p[2] = ((unsigned char *)&v)[1];
    p[3] = ((unsigned char *)&v)[0];
    pos += 4;
    return true;
}

static int g_fail = 0;
#define CHECK(c, what) do { if (!(c)) { printf("FAIL %s (line %d)\n", what, __LINE__); g_fail++; } } while (0)

// --- message builders (big-endian dwords / shorts as the helpers write them)
struct SBuf
{
    unsigned char b[0x800];
    unsigned int n;
    SBuf() : n(0) { memset(b, 0, sizeof b); }
    void Int(unsigned int v) { b[n++] = (unsigned char)(v >> 24); b[n++] = (unsigned char)(v >> 16); b[n++] = (unsigned char)(v >> 8); b[n++] = (unsigned char)v; }
    void Short(unsigned short v) { b[n++] = (unsigned char)(v >> 8); b[n++] = (unsigned char)v; }
    void Byte(unsigned char v) { b[n++] = v; }
    void Str(const char *s, unsigned int len) { b[n++] = (unsigned char)len; for (unsigned int i = 0; i < len; i++) b[n++] = (unsigned char)s[i]; }
    // an SPlayerId as SPlayerId::Serialize reads it: id, slot, master, ping, +0x18, name
    void Player(unsigned short id, const char *name, unsigned int len)
    {
        Short(id); Byte(0); Int(0); Int(7); Int(0); Str(name, len);
    }
};

static const char LONGNAME[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";

// a SStartInfo with `players` entries (ids 100 + i) in a guarded block: the guard after the struct shows a write past it
struct SGuardedStart
{
    SStartInfo info;
    unsigned char guard[0x100];
};

static void test_start_info()
{
    for (int on = 0; on <= 1; on++) {
        s_stabEnabled = on;
        for (int players = 8; players <= 9; players++) {
            SBuf m;
            m.Int(1234); m.Int(5); m.Short((unsigned short)players);
            for (int i = 0; i < players; i++)
                m.Player((unsigned short)(100 + i), "Kaleun", 6);
            SGuardedStart *g = new SGuardedStart;
            memset(g->guard, 0xCC, sizeof g->guard);
            CMPStream s(m.b, m.n, false);
            g->info.Serialize(&s);
            bool guardOk = true;
            for (unsigned int i = 0; i < sizeof g->guard; i++)
                if (g->guard[i] != 0xCC)
                    guardOk = false;
            char what[160];
            if (players == 8) {
                sprintf(what, "MP-102 (on=%d): 8 players read, no error", on);
                CHECK(!s.error && g->info.m_nPlayers == 8 && g->info.m_Players[7].m_nId == 107 && guardOk, what);
            } else if (on) {
                sprintf(what, "MP-102 (on=1): 9 players fail the stream, nothing past m_Players written");
                CHECK(s.error && guardOk, what);
            } else {
                // 1.4b's path: the ninth SPlayerId lands past m_Players[8] (the FINDING the fix addresses)
                sprintf(what, "MP-102 (on=0, 1.4b): 9 players are read, the ninth past m_Players");
                CHECK(!s.error && !guardOk, what);
            }
            delete g;
        }
    }
}

// CClient::OnStartGame on a zeroed client (only the members it reads: m_Players, m_nPlayers, m_Session, m_bChanged)
static void test_on_start_game()
{
    s_stabEnabled = 1;
    SBuf m;
    m.Int(1234); m.Int(5); m.Short(9);
    for (int i = 0; i < 9; i++)
        m.Player((unsigned short)(100 + i), "Kaleun", 6);
    CClient *c = (CClient *)calloc(1, sizeof(CClient) + 0x100);
    c->m_nPlayers = 1;
    c->m_Players[0].m_nId = 100;
    c->m_Session.m_nState = 0;
    c->OnStartGame(1, 0x65, m.b, (short)m.n);
    CHECK(c->m_nPlayers == 1 && c->m_Session.m_nState == 0 && c->m_bChanged == 0,
          "MP-102: OnStartGame of a 9-player message changes nothing (the stream error)");
    // a valid 8-player start goes through
    SBuf m8;
    m8.Int(1234); m8.Int(5); m8.Short(8);
    for (int i = 0; i < 8; i++)
        m8.Player((unsigned short)(100 + i), "Kaleun", 6);
    c->OnStartGame(1, 0x65, m8.b, (short)m8.n);
    CHECK(c->m_nPlayers == 8 && c->m_Session.m_nState == 1 && c->m_nStartParam == 5 && c->m_Players[7].m_nId == 107,
          "MP-102: OnStartGame of an 8-player message takes the list");
    free(c);
}

struct SGuardedPlayer
{
    SPlayerId p;
    unsigned char guard[0x100];
};
struct SGuardedHead
{
    SReplayFileHead h;
    unsigned char guard[0x100];
};

static void test_names()
{
    for (int on = 0; on <= 1; on++) {
        s_stabEnabled = on;
        char what[160];
        // SPlayerId: 16 characters fit m_Name[0x11]; 40 do not
        for (int k = 0; k < 2; k++) {
            unsigned int len = k ? 40 : 16;
            SBuf m;
            m.Player(42, LONGNAME, len);
            SGuardedPlayer *g = new SGuardedPlayer;
            memset(g->guard, 0xCC, sizeof g->guard);
            CMPStream s(m.b, m.n, false);
            g->p.Serialize(&s);
            bool guardOk = g->guard[0] == 0xCC && g->guard[0x20] == 0xCC;
            if (!k) {
                sprintf(what, "MP-103 (on=%d): a 16-character player name is read", on);
                CHECK(!s.error && strlen(g->p.m_Name) == 16 && !memcmp(g->p.m_Name, LONGNAME, 16) && guardOk, what);
            } else if (on) {
                sprintf(what, "MP-103 (on=1): a 40-character player name fails the stream, nothing past m_Name written");
                CHECK(s.error && guardOk && g->p.m_nPing == 7, what);
            } else {
                sprintf(what, "MP-103 (on=0, 1.4b): a 40-character name is read past m_Name");
                CHECK(!s.error && !guardOk, what);
            }
            delete g;
        }
        // SReplayFileHead: 31 characters fit m_szTag[0x20]; 48 do not
        for (int k = 0; k < 2; k++) {
            unsigned int len = k ? 48 : 31;
            SBuf m;
            m.Str(LONGNAME, len); m.Int(1); m.Int(9);
            SGuardedHead *g = new SGuardedHead;
            memset(g->guard, 0xCC, sizeof g->guard);
            CMPStream s(m.b, m.n, false);
            g->h.Serialize(&s);
            bool guardOk = g->guard[0] == 0xCC && g->guard[0x20] == 0xCC;
            if (!k) {
                sprintf(what, "MP-103 (on=%d): a 31-character replay tag is read", on);
                CHECK(!s.error && strlen(g->h.m_szTag) == 31 && g->h.m_nValue == 9 && guardOk, what);
            } else if (on) {
                sprintf(what, "MP-103 (on=1): a 48-character replay tag fails the header, nothing past m_szTag written");
                CHECK(s.error && !strcmp(g->h.m_szTag, "SH3/REP/FLE") && g->h.m_nVersion == 1 && guardOk, what);
            } else {
                sprintf(what, "MP-103 (on=0, 1.4b): a 48-character tag is read past m_szTag");
                CHECK(!s.error && (g->h.m_nVersion != 1 || g->h.m_nValue != 0 || !guardOk), what);
            }
            delete g;
        }
    }
}

int main()
{
    test_start_info();
    test_on_start_game();
    test_names();
    printf("test_fixa_mp: %s (%d failed)\n", g_fail ? "FAIL" : "ok", g_fail);
    return g_fail ? 1 : 0;
}
