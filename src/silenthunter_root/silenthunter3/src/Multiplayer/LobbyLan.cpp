// LobbyLan.cpp - the LAN lobby of the multiplayer controllers (Multiplayer.act, 0x10006bb0-0x10007850;
// vftable 0x1004ef20, its own "[PING_REQ]"/"[PING_ACK]" 0x1004ef04; no __FILE__: the file name and
// the names are reconstructions).  The remote lobby creates it to join a session (StartLan); it
// derives from the game-service library's LAN lobby (0x168 bytes), keeps a copy of the session
// (+0x168), answers the remote lobby's pings on its own UDP socket and keeps the sessions it hears of
// in a std::vector<SLanSession> (52-byte elements).  The try/catch(...) blocks of the vector code
// compile to EH frames without /EHsc.  No /GS, no /EHsc (docs/multiplayer.md).
//
// What it does (read from the code; the "LAN" in the names is the library class's): it logs in to
// the first ubi.com router (launcher port) with the remote lobby's account, asks for the session
// list, and then registers the session described by m_Session (CreateSession, type 6, version
// "SH3PC1.4", the 16-byte SGameData as the game blob).  Its UDP socket on game port - 3 answers
// the "[PING_REQ]" packets of players browsing the list with "[PING_ACK]" (same id and time).
// m_nState: 0 idle/failed (m_nError says why), 1 logging in, 2 logged in, 3 receiving sessions,
// 4 ready to create, 5 create sent, 7 joined and pinged, 8 session created (library lobby closed),
// 9 stop requested.  Library result codes: 0x26 success, 0x27 failure.
// Errors: 5004 Init failed, 5005 login failed, 5006 join failed, 0x10000014 lobby left unexpectedly.
#include <winsock2.h>
#include <windows.h>
#include <vector>
#include "../Kernel/Kernel.h"
#include "MultiplayerShared.h"
#include "MPStream.h"
#include "Lobbies.h"
#include "../Stability/Stability.h"
// FUNCTION: MULTIPLAYER 0x10006bb0
void CLobbyLan::Stop()
{
    Logout();
    if (m_nState <= 4) {
        Close();
        m_nState = 0;
    } else
        m_nState = 9;
}

// FUNCTION: MULTIPLAYER 0x10006be0
void CLobbyLan::OnJoin(char code, int err, int c, int d, int e, int f)
{
    if (code == 0x27) {
        m_nState = 0;
        m_nError = err;
        return;
    }
    m_Session.m_nId = c;
    if (m_nState == 9) {
        Logout();
        return;
    }
    if (!Join(d, e, 0, 0x19, 0x78)) {
        m_nState = 0;
        m_nError = 5006;
        return;
    }
    Ping(m_pInfo->m_szUser, c);
    m_nState = 7;
}

// FUNCTION: MULTIPLAYER 0x10006c80
void CLobbyLan::OnCreate(char code, int err, int c, int id)
{
    if (code == 0x26) {
        m_nState = 8;
        Close();
        m_Session.m_nLobby = c;
        return;
    }
    Logout();
    m_nState = 0;
    m_nError = err;
}

// FUNCTION: MULTIPLAYER 0x10006cd0
void CLobbyLan::OnLeave()
{
    if (m_nState != 9) {
        m_nState = 0;
        m_nError = 0x10000014;
    } else
        m_nState = 0;
}

// FUNCTION: MULTIPLAYER 0x10006cf0
void CLobbyLan::vf08(int a, int b, int c, int d, int e, int f, int g)
{
}

// FUNCTION: MULTIPLAYER 0x10006d00
void CLobbyLan::vf14(int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8,
                     int a9, int a10, int a11, int a12, int a13, int a14, int a15, int a16,
                     int a17, int a18, int a19, int a20)
{
}

// FUNCTION: MULTIPLAYER 0x10006d10
void CLobbyLan::vf12(int a, int b)
{
}

void CLobbyLan::vf13(int a, int b)
{
}

// FUNCTION: MULTIPLAYER 0x10006d20
void CLobbyLan::vf18(int a, int b, int c, int d, int e)
{
}

// The ping answer (the stream is a static object whose default constructor cl folds into .data
// 0x10058100; its empty destructor is .CRT$XCU slot 4).
static sockaddr_in s_From = { 0 };                                               // 0x10059780
static char s_Out[0x40] = { 0 };                                                  // 0x10059790
static char s_In[0x40] = { 0 };                                                  // 0x100597d0
static CMPStream s_PingStream;

// Per-frame update: answers one pending ping for this session, processes the library lobby, and in
// state 4 sends the CreateSession request (state 5 if it was sent, 8 otherwise).
// FUNCTION: MULTIPLAYER 0x10006e40
// (was STUB: the original keeps the received ID in edi for the compare and the answer; MATCH since the
// twenty-first pass's inline ReadInt below)
void CLobbyLan::Process(float dt)
{
    if (m_nSocket != -1) {
        int len = sizeof(s_From);
        if (recvfrom(m_nSocket, s_In, 0x3f, 0, (sockaddr *)&s_From, &len) == 0x13
            && !strncmp(s_In, "[PING_REQ]", 0xb)) {
            int id;
            int t;
            CMPStream *st = &s_PingStream;
            st->buffer = (unsigned char *)s_In + 0xb;
            st->size = 0x35;
            st->writing = false;
            st->pos = 0;
            *(int *)(st->_pad_0x11 + 3) = 0;
            st->error = false;
            st->SerializeInt(&id);
            st->SerializeInt(&t);
            if (id == m_Session.m_nId) {
                st->buffer = (unsigned char *)s_Out;
                st->size = 0x40;
                st->writing = true;
                st->pos = 0;
                *(int *)(st->_pad_0x11 + 3) = 0;
                st->error = false;
                st->WriteBytes("[PING_ACK]", 0xb);
                st->SerializeInt(&id);
                st->SerializeInt(&t);
                sendto(m_nSocket, s_Out, st->pos, 0, (sockaddr *)&s_From, sizeof(s_From));
            }
        }
    }
    CGSLobbyLan::Process();
    if (m_nState == 4)
        m_nState = CreateSession(0, 0, m_Session.m_szName, m_pInfo->m_szGameName, 6,
                                 m_Session.m_nMaxPlayers, m_Session.m_nPlayers,
                                 m_Session.m_szPassword, (char *)&m_Session.m_Game, 0x10, "", 1, 0, 0,
                                 m_Session.m_Game.m_nPort, "SH3PC1.4", m_Session.m_szInfo, 0, 0) == 1 ? 5 : 8;
}

// FITTED (twenty-first pass): LobbyRemote.cpp's CMPStream::ReadInt (0x10005a40) as an inline this TU
// sees.  Process keeps the received ID in edi across WriteBytes, which cl 13.10 does only when it has
// compiled the function that took the ID's address (it then knows ReadInt keeps no pointer to it).
// The link keeps LobbyRemote.obj's copy.  Defined after Process, which therefore waits for it and is
// compiled among the template instances, where the original has it.
MP_READINT_INLINE bool CMPStream::ReadInt(void *v)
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

// Connects to router 0, logs in with the account of the connection settings and opens the
// non-blocking ping socket (bound to any address, game port - 3; the lobby works without it).
// FUNCTION: MULTIPLAYER 0x10007430
CLobbyLan::CLobbyLan(CGSConnectInfo *info, SRemoteSession *s) : m_Session(*s), m_pInfo(info)
{
    m_nState = 0;
    m_nError = LOBBY_OK; STAB_DO(m_nSocket = -1)    // MP-113: Process/the destructor see no socket after a failed Init/Login
    if (!Init(m_pInfo->m_Routers[0].addr, m_pInfo->m_Routers[0].launcherPort)) {
        m_nError = 5004;
        return;
    }
    if (!Login(m_pInfo->m_szUser, m_pInfo->m_szPassword, m_pInfo->m_szGameName)) {
        Close();
        m_nError = 5005;
        return;
    }
    m_nSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if (m_nSocket != -1) {
        sockaddr_in a;
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = 0;
        a.sin_port = htons(s->m_Game.m_nPort - 3);
        u_long nb = 1;
        if (bind(m_nSocket, (sockaddr *)&a, sizeof(a)) == -1) {
            closesocket(m_nSocket);
            m_nSocket = -1;
        }
        if (ioctlsocket(m_nSocket, FIONBIO, &nb) == -1) {
            closesocket(m_nSocket);
            m_nSocket = -1;
        }
    }
    m_nState = 1;
}

// FUNCTION: MULTIPLAYER 0x100075b0
CLobbyLan::~CLobbyLan()
{
    if (m_nSocket != -1) {
        closesocket(m_nSocket);
        m_nSocket = -1;
    }
    Logout();
    if (m_nState <= 4) {
        Close();
        m_nState = 0;
    } else
        m_nState = 9;
}

// FUNCTION: MULTIPLAYER 0x10007640
void CLobbyLan::OnLogin(char code, int err, int c)
{
    if (code == 0x26) {
        m_nState = 2;
        m_Sessions.Reset();
        RequestSessions(m_pInfo->m_szGameName);
        m_nState = 3;
        return;
    }
    m_nState = 0;
    m_nError = err;
}

// The list requested after login: entries arrive one by one (count > 0) and a final call with
// count 0 ends it; a non-empty list moves to state 4 (create), an empty one is error 0x2b.  What the
// entries are (game sessions or lobby rooms of the router) is not confirmed.
// FUNCTION: MULTIPLAYER 0x10007770
void CLobbyLan::OnSession(char code, int err, int count, int id, char *name, int f, int g)
{
    if (m_nState != 3)
        return;
    if (code == 0x26) {
        if (count > 0) {
            SLanSession s;
            s.m_nPing = id;
            s.m_nId = count;
            strncpy(s.m_Name, name, sizeof(s.m_Name));
            s.m_n2C = f;
            s.m_n30 = g;
            m_Sessions.push_back(s);
            return;
        }
        if (m_Sessions.size() != 0) {
            m_nState = 4;
            return;
        }
        m_nError = 0x2b;
        m_nState = 2;
        return;
    }
    m_nState = 0;
    m_nError = err;
}

// In-class members and compiler-generated functions (bound by sh3match):
// FUNCTION: MULTIPLAYER 0x10007750
// ??_GCLobbyLan

// std::vector<SLanSession> members and helpers (header code, bound by sh3match):
// FUNCTION: MULTIPLAYER 0x10006d30
// std::vector<SLanSession>::size
// FUNCTION: MULTIPLAYER 0x10006d50
// std::fill<SLanSession *, SLanSession>
// FUNCTION: MULTIPLAYER 0x10006d80
// std::copy_backward<SLanSession *, SLanSession *>
// FUNCTION: MULTIPLAYER 0x10006db0
// std::_Construct<SLanSession, SLanSession>
// FUNCTION: MULTIPLAYER 0x10006dd0
// std::_Uninit_copy<SLanSession *> (try/catch(...))
// FUNCTION: MULTIPLAYER 0x10007050
// std::_Uninit_fill_n<SLanSession *> (try/catch(...))
// FUNCTION: MULTIPLAYER 0x100070c0
// std::vector<SLanSession>::_Ucopy
// FUNCTION: MULTIPLAYER 0x100070e0
// std::vector<SLanSession>::_Ufill
// FUNCTION: MULTIPLAYER 0x10007110
// std::vector<SLanSession>::_Insert_n (try/catch(...))
// FUNCTION: MULTIPLAYER 0x100073c0
// std::vector<SLanSession>::insert
// FUNCTION: MULTIPLAYER 0x100076c0
// std::vector<SLanSession>::push_back
