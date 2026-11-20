// LobbyRemote.cpp - the ubi.com (remote) lobby controller (Multiplayer.act, 0x10005350-0x10006bb0;
// no __FILE__ string: the file name and the names are reconstructions).  The lobby derives from the
// game-service library's remote lobby (CGSLobbyRemote at +0x260, seven vptrs) and from its connection
// settings (CGSConnectInfo at +4); it downloads GSDownload.ini (the router list) from the gsconnect
// URL, logs in, lists the sessions it is told of, pings them over UDP and joins one through a LAN
// lobby (CLobbyLan, LobbyLan.cpp).  No /GS, no /EHsc (docs/multiplayer.md).  /YuStdAfx.h: c_str and
// find are called through their MSVCP71 imports (GetURL, the constructor).
//
// Flow (m_nState): the constructor reads the [Ubi.Com] keys of the given ini (ConnectURL, GameName,
// Username, GamePort), fills the URL's user=/dp= placeholders and downloads GSDownload.ini into the
// data directory (1); LoadServers reads the three routers from it (2); Login (5) -> OnLogin (6, in
// the lobby); Refresh (7) collects the sessions announced through OnSession until OnRefreshDone (6);
// Join (8) -> OnJoined (9).  In state 6 every listed session is pinged over UDP every 3 seconds;
// the round trip (GetTickCount, milliseconds) of the answer is stored as the session's ping.
// Error codes left in m_nError: LOBBY_OK (666) none, LOBBY_ERR_STATE (667) call in the wrong
// state, 5000 bad/missing URL, 5001 InternetOpen failed, 5002 URL not reachable, 5004 login
// refused, 5007 joining the session just hosted failed; others come from the library.
#include "StdAfx.h"
#include <winsock2.h>
#include <windows.h>
#include <wininet.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "MultiplayerShared.h"
#include "MPStream.h"
#include "Lobbies.h"

// Memory callbacks of the game-service library.
// FUNCTION: MULTIPLAYER 0x10005350
void *__stdcall GSAlloc(unsigned int size)
{
    return malloc(size);
}

// FUNCTION: MULTIPLAYER 0x10005370
void __stdcall GSFree(void *p)
{
    free(p);
}

// FUNCTION: MULTIPLAYER 0x10005380
void *__stdcall GSRealloc(void *p, unsigned int size)
{
    return realloc(p, size);
}

// The game-service library's configuration reader (FITTED declarations, 0x100100e0-0x10010330).
void __stdcall GSConfigOpen(char *path);                                    // 0x100100e0
void __stdcall GSConfigGetRouter(int type, int index, char *addr, char *name);  // 0x10010130
short __stdcall GSConfigGetInt(char *section, char *key, int def);          // 0x10010310
void __stdcall GSConfigClose();                                             // 0x10010330

// --- the game-service library's remote lobby (FITTED view: 0x120 bytes, seven vptrs; ctor
// 0x10012440, dtor 0x10012780; the controller overrides the callbacks of the primary vftable) ---
class IGSRemoteCallbacks
{
public:
    virtual void vf00() = 0;
    virtual void vf01() = 0;
    virtual void vf02() = 0;
    virtual void vf03() = 0;
    virtual void vf04(int a, int b) {}
    virtual void vf05() = 0;
    virtual void vf06() = 0;
    virtual void vf07() = 0;
    virtual void vf08() = 0;
    virtual ~IGSRemoteCallbacks() {}                                        // 9
    virtual void OnSession(int lobby, int id, short type, char *name, int e, char *host,
                           int g, int h, char *version, char *info, void *data, unsigned int size,
                           int maxPlayers, int c0, int players, int c4, char *addr,
                           char *altAddr, int s) = 0;                       // 10
    virtual void OnLogout(int err, int flag, int c) = 0;                    // 11
    virtual void OnLogin(char code, int err, int c) = 0;                    // 12
    virtual void OnDisconnect() = 0;                                        // 13
    virtual void OnLobbyLost() = 0;                                         // 14
    virtual void OnRefreshDone() = 0;                                       // 15
    virtual void OnJoined(int lobby, int id, int c, int d, int e, int f, int g) = 0; // 16
    virtual void vf17(int a, int b, int c, int d) = 0;
    virtual void OnLeft(char code, int err) = 0;                            // 18
    virtual void OnCreated(char code, int err) = 0;                         // 19
    virtual void vf20(int a, int b, int c) = 0;
    virtual void vf21(int a, int b, int c) = 0;
    virtual void vf22(int a, int b, int c, int d) = 0;
};

class IGSRemoteBase1
{
public:
    virtual void b1_13(int a, int b, int c, int d, int e, int f) {}
    virtual void b1_14(int a, int b, int c, int d, int e) {}
};

class IGSRemoteBase2
{
public:
    virtual void b2_12(int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8,
                       int a9, int a10, int a11) {}
};

class IGSRemoteBase3 { public: virtual void b3_00(int a, int b) {} };
class IGSRemoteBase4 { public: virtual void b4_00(int a, int b, int c) {} };
class IGSRemoteBase5 { public: virtual void b5_00(int a, int b, int c) {} };
class IGSRemoteBase6 { public: virtual void b6_00() {} };

class CGSLobbyRemote : public IGSRemoteCallbacks, public IGSRemoteBase1, public IGSRemoteBase2,
                       public IGSRemoteBase3, public IGSRemoteBase4, public IGSRemoteBase5,
                       public IGSRemoteBase6
{
public:
    CGSLobbyRemote();                                                       // 0x10012440
    virtual ~CGSLobbyRemote();                                              // 0x10012780
    bool Login(SRouter *routers, unsigned short port, char *user, char *password, char *version); // 0x10012560
    void Process(int a, int b);                                             // 0x10012650
    void Logout();                                                          // 0x100126f0
    bool Connect(SRouter *routers, unsigned short port, char *version, char *name, char *b,
                 char *c, char *d, char *e, char *f);                       // 0x100129d0
    bool JoinLobby(char *b, char *c, char *d, char *e, char *f);            // 0x10012a20
    void LeaveSession(int lobby, int id);                                   // 0x10012d00
    bool Refresh(char *game);                                               // 0x10012f80
    void JoinSession(int lobby, int id, char *password, char *info, char *game, char *x, int y); // 0x10013060

    char m_GSData[0x120 - 0x1c];
};

// --- the controller's interface (vftable 0x1004ed00: destructor + 18 pure slots) ---
// What the session pages use to drive the ubi.com lobby: log in, enter the lobby, list and ping the
// sessions, join one (Join) or host one through a CLobbyLan (StartLan), and read back state/error.
class IRemoteLobby
{
public:
    virtual ~IRemoteLobby() {}
    virtual void Login(char *user, char *password) = 0;                     // 1
    virtual void Connect(char *name) = 0;                                   // 2
    virtual void JoinLobby(char *name) = 0;                                 // 3
    virtual void Logout(bool quit) = 0;                                     // 4
    virtual int StartLan(SRemoteSession *s) = 0;                            // 5
    virtual int Disconnect() = 0;                                           // 6
    virtual int Join(SRemoteSession *s, char *password) = 0;                // 7
    virtual int Leave() = 0;                                                // 8
    virtual CGSConnectInfo *GetConnectInfo() = 0;                           // 9
    virtual bool IsInLan() = 0;                                             // 10
    virtual bool Refresh() = 0;                                             // 11
    virtual unsigned int GetSessionCount() = 0;                             // 12
    virtual SRemoteSession *GetSession(unsigned int i) = 0;                 // 13
    virtual SRemoteSession *FindSession(int id) = 0;                        // 14
    virtual int GetRefreshCount() = 0;                                      // 15
    virtual int GetState() = 0;                                             // 16
    virtual int GetError() = 0;                                             // 17
    virtual void ClearError() = 0;                                          // 18
};

// The ubi.com lobby (0x5fc bytes; vftables 0x1004ee58, 0x1004ee54 (+4), 0x1004eea8 (+0x260)).
class CLobbyRemote : public IRemoteLobby, public CGSConnectInfo, public CGSLobbyRemote
{
public:
    int             m_nState;           // +0x380  1: downloaded, 2: routers loaded, 5: logged in, 6: in the lobby, 7: refreshing, 8: joining, 9: joined
    int             m_nError;           // +0x384 last error (LOBBY_OK = none; see the file header)
    int             m_nRefreshCount;    // +0x388 bumped per refresh and per session received
    int             m_nSocket;          // +0x38C non-blocking UDP socket for the session pings
    CLobbyLan      *m_pLan;             // +0x390 the hosting/joining helper lobby while one runs
    CRemoteSessions m_Sessions;         // +0x394 sessions of the last refresh
    std::string     m_URL;              // +0x3A4 the gsconnect URL with user and game filled in
    SRemoteSession  m_Session;          // +0x3C0 the session being joined / hosted

    CLobbyRemote(char *ini);
    virtual ~CLobbyRemote();

    bool LoadServers();
    int Download(char *url);
    void SendPing(SRemoteSession *s);

    // IRemoteLobby
    virtual void Login(char *user, char *password);
    virtual void Connect(char *name);
    virtual void JoinLobby(char *name);
    virtual void Logout(bool quit);
    virtual int StartLan(SRemoteSession *s);
    virtual int Disconnect();
    virtual int Join(SRemoteSession *s, char *password);
    virtual int Leave();
    virtual CGSConnectInfo *GetConnectInfo() { return this; }
    virtual bool IsInLan() { return m_pLan != 0; }
    virtual bool Refresh();
    virtual unsigned int GetSessionCount() { return m_Sessions.size(); }
    virtual SRemoteSession *GetSession(unsigned int i)
    {
        if (i < m_Sessions.size())
            return &m_Sessions[i];
        return 0;
    }
    virtual SRemoteSession *FindSession(int id);
    virtual int GetRefreshCount() { return m_nRefreshCount; }
    virtual int GetState() { return m_nState; }
    virtual int GetError() { return m_nError; }
    virtual void ClearError() { m_nError = LOBBY_OK; }
    virtual void Action(float dt);                                          // 19

    // CGSConnectInfo
    virtual const char *GetURL();

    // CGSLobbyRemote callbacks
    virtual void OnSession(int lobby, int id, short type, char *name, int e, char *host,
                           int g, int h, char *version, char *info, void *data, unsigned int size,
                           int maxPlayers, int c0, int players, int c4, char *addr,
                           char *altAddr, int s);
    virtual void OnLogout(int err, int flag, int c);
    virtual void OnLogin(char code, int err, int c);
    virtual void OnDisconnect() { m_nState = 2; }
    virtual void OnLobbyLost() { m_nState = 2; }
    virtual void OnRefreshDone();
    virtual void OnJoined(int lobby, int id, int c, int d, int e, int f, int g);
    virtual void vf17(int a, int b, int c, int d) {}
    virtual void OnLeft(char code, int err);
    virtual void OnCreated(char code, int err);
    virtual void vf20(int a, int b, int c) {}
    virtual void vf21(int a, int b, int c) {}
    virtual void vf22(int a, int b, int c, int d) {}
};

// Reads the three ubi.com routers (address and port) and their launcher ports (key
// RouterLauncherPort0..2 of [Servers], default 41005) from the downloaded GSDownload.ini.
// FUNCTION: MULTIPLAYER 0x100053a0
bool CLobbyRemote::LoadServers()
{
    char key[0x20];
    char path[0x500];
    if (m_nState != 1)
        return false;
    sprintf(path, "%s\\%s", GetDataPath(), "GSDownload.ini");
    GSConfigOpen(path);
    for (int i = 0; i < 3; i++) {
        GSConfigGetRouter(0, i, m_Routers[i].addr, m_Routers[i].addr + 0x82);
        sprintf(key, "RouterLauncherPort%d", i);
        m_Routers[i].launcherPort = GSConfigGetInt("Servers", key, 0xa02d);
    }
    GSConfigClose();
    m_nState = 2;
    m_nError = LOBBY_OK;
    return true;
}

// Fetches the URL over HTTP (WinINet) in 1 KB blocks into <data path>\GSDownload.ini, then loads
// the router list from it.
// STUB: MULTIPLAYER 0x10005460
// (the original keeps this in ebp and the session handle in edi; this source the reverse)
int CLobbyRemote::Download(char *url)
{
    char path[0x500];
    char buf[0x400];
    DWORD n;
    if (!url) {
        m_nError = 5000;
        return 0;
    }
    HINTERNET net = InternetOpenA("", 0, 0, 0, 0);
    if (!net) {
        m_nError = 5001;
        return 0;
    }
    HINTERNET file = InternetOpenUrlA(net, url, 0, 0, 0x400, 0);
    m_nState = 1;
    if (!file) {
        m_nError = 5002;
        InternetCloseHandle(net);
        return 0;
    }
    n = 0;
    sprintf(path, "%s\\%s", GetDataPath(), "GSDownload.ini");
    FILE *f = fopen(path, "w");
    while (InternetReadFile(file, buf, 0x400, &n) && n)
        fwrite(buf, 1, n, f);
    fclose(f);
    InternetCloseHandle(net);
    LoadServers();
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100055d0
void CLobbyRemote::Login(char *user, char *password)
{
    if (!user)
        return;
    strncpy(m_szUser, user, 0x10);
    strncpy(m_szPassword, password, 0x11);
    if (!CGSLobbyRemote::Login(m_Routers, m_Routers[0].port, user, password, "SH3PC1.0")) {
        m_nError = 5004;
        return;
    }
    m_nState = 5;
}

// FUNCTION: MULTIPLAYER 0x10005650
void CLobbyRemote::Logout(bool quit)
{
    CGSLobbyRemote::Logout();
    m_nState = quit ? 0 : 2;
}

// FUNCTION: MULTIPLAYER 0x10005680
void CLobbyRemote::Connect(char *name)
{
    bool ok = m_nState == 2 && CGSLobbyRemote::Connect(m_Routers, m_Routers[0].port, "SH3PC1.4", name, name + 0x10, "", "", name + 0x21, "");
    if (!ok) {
        m_nError = LOBBY_ERR_STATE;
        return;
    }
    m_nState = 3;
}

// FUNCTION: MULTIPLAYER 0x100056f0
void CLobbyRemote::JoinLobby(char *name)
{
    if (m_nState != 6) {
        m_nError = 2250;
        return;
    }
    if (!CGSLobbyRemote::JoinLobby(name + 0x10, "", "", name + 0x21, "")) {
        m_nError = LOBBY_ERR_STATE;
        return;
    }
    m_nState = 4;
}

// FUNCTION: MULTIPLAYER 0x10005750
int CLobbyRemote::Join(SRemoteSession *s, char *password)
{
    if (m_nState == 7)
        m_nState = 6;
    if (m_nState != 6) {
        m_nError = 7;
        return 7;
    }
    m_Session = *s;
    strncpy(m_Session.m_szPassword, password, 0x11);
    JoinSession(m_Session.m_nLobby, m_Session.m_nId, password, m_Session.m_szInfo, m_szGameName, "", 0);
    m_nState = 8;
    return LOBBY_OK;
}

// FUNCTION: MULTIPLAYER 0x100057f0
int CLobbyRemote::Leave()
{
    LeaveSession(m_Session.m_nLobby, m_Session.m_nId);
    m_nState = 6;
    if (!m_pLan)
        return LOBBY_OK;
    return Disconnect();
}

// FUNCTION: MULTIPLAYER 0x10005830
SRemoteSession *CLobbyRemote::FindSession(int id)
{
    for (unsigned int i = 0; i < GetSessionCount(); i++)
        if (GetSession(i)->m_nId == id)
            return GetSession(i);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10005880
int CLobbyRemote::Disconnect()
{
    if (m_pLan)
        m_pLan->Stop();
    return LOBBY_OK;
}

// FUNCTION: MULTIPLAYER 0x100058a0
void CLobbyRemote::OnLogin(char code, int err, int c)
{
    if (code == 0x26) {
        m_nState = 6;
        m_nError = LOBBY_OK;
        return;
    }
    m_nState = 2;
    m_nError = err;
}

// FUNCTION: MULTIPLAYER 0x100058e0
void CLobbyRemote::OnLogout(int err, int flag, int c)
{
    m_nState = m_nState != 6 ? 6 : 2;
    if (flag) {
        m_nError = err | 0x10000000;
        return;
    }
    m_nError = err;
}

// FUNCTION: MULTIPLAYER 0x10005930
// CLobbyRemote::OnDisconnect (ICF: also OnLobbyLost)

// FUNCTION: MULTIPLAYER 0x10005940
void CLobbyRemote::OnRefreshDone()
{
    if (m_nState == 7)
        m_nState = 6;
}

// FUNCTION: MULTIPLAYER 0x10005960
void CLobbyRemote::OnJoined(int lobby, int id, int c, int d, int e, int f, int g)
{
    if (id == m_Session.m_nId && m_nState == 8)
        m_nState = 9;
}

// FUNCTION: MULTIPLAYER 0x10005990
void CLobbyRemote::OnLeft(char code, int err)
{
    m_nState = 2;
    if (code == 0x26) {
        m_nError = LOBBY_OK;
        return;
    }
    m_nError = err;
}

// FUNCTION: MULTIPLAYER 0x100059c0
void CLobbyRemote::OnCreated(char code, int err)
{
    m_nState = 6;
    if (code == 0x26) {
        m_nError = LOBBY_OK;
        return;
    }
    m_nError = err;
}

// Hosting: a CLobbyLan logs in to the first router with the same account and registers the session
// (see LobbyLan.cpp); Action joins it once the helper reports it created (its state 8).
// FUNCTION: MULTIPLAYER 0x10005b00
int CLobbyRemote::StartLan(SRemoteSession *s)
{
    if (m_nState == 7)
        m_nState = 6;
    m_pLan = new CLobbyLan(GetConnectInfo(), s);
    m_Session = m_pLan->m_Session;
    if (m_pLan->m_nError != LOBBY_OK)
        return m_pLan->m_nError;
    return m_pLan->m_nError;
}

// FUNCTION: MULTIPLAYER 0x10005bc0
SRemoteSession::SRemoteSession(int port)
{
    m_nPlayers = 0;
    m_nLobby = 0;
    m_nId = 0;
    strcpy(m_szVersion, "SH3PC1.4");
    m_nC0 = 0;
    m_nC4 = 0;
    m_szC8[0] = 0;
    m_szName[0] = 0;
    m_szAddr[0] = 0;
    m_szAltAddr[0] = 0;
    m_szPassword[0] = 0;
    *(int *)&m_fPingTimer = 0;
    strcpy(m_szInfo, "2.0");
    m_n12C = 1;
    m_nPing = -1;
    m_Game.m_nPort = port;
}

// FUNCTION: MULTIPLAYER 0x10005a40
// (inline: LobbyLan.cpp has the same definition; FITTED, twenty-first pass)
inline bool CMPStream::ReadInt(void *v)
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

// The ping packet: "[PING_REQ]", the session ID and the send time (the stream is a static object
// whose default constructor cl folds into .data 0x100580dc; its empty destructor is .CRT$XCU slot 3).
static char s_PingBuf[0x40];                                                // 0x10059740
static sockaddr_in s_PingAddr;                                              // 0x10059730
static CMPStream s_PingStream;

// Sends the 19-byte ping (tag, session id, tick count; integers big-endian) to the session host's
// public and alternate (LAN) address, on the host's game port minus 3.
// FUNCTION: MULTIPLAYER 0x10005cf0
void CLobbyRemote::SendPing(SRemoteSession *s)
{
    CMPStream *st = &s_PingStream;
    st->buffer = (unsigned char *)s_PingBuf;
    st->size = 0x40;
    st->writing = true;
    st->pos = 0;
    *(int *)(st->_pad_0x11 + 3) = 0;
    st->error = false;
    st->WriteBytes("[PING_REQ]", 0xb);
    st->SerializeInt(&s->m_nId);
    int t = GetTickCount();
    st->SerializeInt(&t);
    memset(&s_PingAddr, 0, sizeof(s_PingAddr));
    s_PingAddr.sin_family = AF_INET;
    s_PingAddr.sin_port = htons(s->m_Game.m_nPort - 3);
    s_PingAddr.sin_addr.s_addr = inet_addr(s->m_szAddr);
    sendto(m_nSocket, s_PingBuf, st->pos, 0, (sockaddr *)&s_PingAddr, sizeof(s_PingAddr));
    s_PingAddr.sin_addr.s_addr = inet_addr(s->m_szAltAddr);
    sendto(m_nSocket, s_PingBuf, st->pos, 0, (sockaddr *)&s_PingAddr, sizeof(s_PingAddr));
}

// Per-frame update (dt in seconds): runs the helper lobby, pings the listed sessions every 3 s while
// in the lobby, reads the ping answers, and lets the library process its traffic.  The case labels
// fall through on purpose (6 pings and reads, 7 only reads, the rest only processes).
// FUNCTION: MULTIPLAYER 0x10005eb0
void CLobbyRemote::Action(float dt)
{
    if (m_pLan) {
        m_pLan->Process(dt);
        if (m_pLan->m_nState == 0) {
            m_nError = m_pLan->m_nError;
            delete m_pLan;
            m_pLan = 0;
        } else if (m_pLan->m_nState == 8 && m_nState == 6) {
            if (Join(&m_pLan->m_Session, m_pLan->m_Session.m_szPassword) != LOBBY_OK) {
                m_pLan->Stop();
                m_nError = 5007;
                m_nState = 2;
            }
        }
    }
    switch (m_nState) {
    case 6:
        for (unsigned int i = 0; i < m_Sessions.size(); i++) {
            if ((m_Sessions[i].m_fPingTimer += dt) > 3.0f) {
                m_Sessions[i].m_fPingTimer -= 3.0f;
                SendPing(&m_Sessions[i]);
            }
        }
    case 7:
        if (m_nSocket != -1 && recv(m_nSocket, s_PingBuf, 0x3f, 0) == 0x13
            && !strncmp(s_PingBuf, "[PING_ACK]", 0xb)) {
            int id;
            unsigned int t;
            CMPStream *st = &s_PingStream;
            st->buffer = (unsigned char *)s_PingBuf + 0xb;
            st->size = 0x35;
            st->writing = false;
            st->pos = 0;
            *(int *)(st->_pad_0x11 + 3) = 0;
            st->error = false;
            st->SerializeInt(&id);
            st->SerializeInt((int *)&t);
            for (unsigned int i = 0; i < m_Sessions.size(); i++)
                if (m_Sessions[i].m_nId == id)
                    m_Sessions[i].m_nPing = GetTickCount() - t;
        }
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 8:
    case 9:
        break;
    default:
        return;
    }
    Process(500, 800);
}

// (with the PCH the string calls are the imports; left: the original stores the IRemoteLobby vptr
// before `push edi` and the CGSConnectInfo vptr before `lea edi, [esi+0x260]`, ours after; base
// ctor forms, CGSConnectInfo store orders, an SRouter ctor and 63 ordinal pins change nothing)
// Reads [Ubi.Com] from the ini (ConnectURL, GameName default "SILENTHUNTER3", Username, GamePort
// default 18800), builds the gsconnect URL and starts the GSDownload.ini download (synchronous).
// STUB: MULTIPLAYER 0x10006510
CLobbyRemote::CLobbyRemote(char *ini)
{
    m_nState = 0;
    m_nError = LOBBY_OK;
    m_nRefreshCount = 0;
    m_pLan = 0;
    if (!ini)
        return;
    CIniFile file(ini, false);
    char user[0x10];
    char url[0x401];
    file.GetPrivateProfileString("Ubi.Com", "ConnectURL",
                                 "http://gsconnect.ubisoft.com/gsinit.php?user=%s&dp=%s", url, 0x401);
    file.GetPrivateProfileString("Ubi.Com", "GameName", "SILENTHUNTER3", m_szGameName, 0x21);
    file.GetPrivateProfileString("Ubi.Com", "Username", "", user, 0x10);
    m_Session.m_Game.m_nPort = m_nGamePort = file.GetPrivateProfileInt("Ubi.Com", "GamePort", 0x4970);
    m_URL = url;
    unsigned int pos = m_URL.find("user=%s");
    if (pos != -1) {
        m_URL.replace(pos + 5, 2, user);
        pos = m_URL.find("dp=%s");
    }
    if (pos == -1) {
        m_nError = 5000;
        return;
    }
    m_URL.replace(pos + 3, 2, m_szGameName);
    m_nSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if (m_nSocket != -1) {
        u_long nb = 1;
        if (ioctlsocket(m_nSocket, FIONBIO, &nb) == -1) {
            closesocket(m_nSocket);
            m_nSocket = -1;
        }
    }
    Download((char *)m_URL.c_str());
}

// c_str through its import: the PCH (StdAfx.h; seventh pass, the old inline_depth(0) is gone).
// FUNCTION: MULTIPLAYER 0x100067c0
const char *CLobbyRemote::GetURL()
{
    return m_URL.c_str();
}

// FUNCTION: MULTIPLAYER 0x10006810
CLobbyRemote::~CLobbyRemote()
{
    if (m_pLan) {
        m_pLan->Stop();
        delete m_pLan;
    }
    if (m_nSocket != -1)
        closesocket(m_nSocket);
    if (m_nState >= 6) {
        CGSLobbyRemote::Logout();
        m_nState = 2;
    }
    Process(500, 800);
}

// FUNCTION: MULTIPLAYER 0x10006920
bool CLobbyRemote::Refresh()
{
    bool ok = m_nState == 6 && CGSLobbyRemote::Refresh(m_szGameName);
    if (!ok)
        return false;
    m_nState = 7;
    m_Sessions.Reset();
    m_nRefreshCount++;
    return true;
}

// A session announced during a refresh: only type-6 sessions (the type CLobbyLan registers when
// hosting) are kept.  The 16-byte
// game data blob is copied into SGameData, out-of-range type/mode values are reset to 0, and the
// host is pinged at once.
// FUNCTION: MULTIPLAYER 0x10006a40
void CLobbyRemote::OnSession(int lobby, int id, short type, char *name, int e, char *host,
                             int g, int h, char *version, char *info, void *data, unsigned int size,
                             int maxPlayers, int c0, int players, int c4, char *addr,
                             char *altAddr, int s)
{
    if (type != 6 || m_nState != 7)
        return;
    SRemoteSession rs(0);
    rs.m_nId = id;
    rs.m_nLobby = lobby;
    strcpy(rs.m_szName, name);
    strcpy(rs.m_szHost, host);
    strcpy(rs.m_szVersion, version);
    strcpy(rs.m_szInfo, info);
    if (size > 0x10)
        size = 0x10;
    memcpy(&rs.m_Game, data, size);
    if (rs.m_Game.m_nType >= 4)
        rs.m_Game.m_nType = 0;
    if (rs.m_Game.m_nMode >= 2)
        rs.m_Game.m_nMode = 0;
    rs.m_nMaxPlayers = maxPlayers;
    rs.m_nC0 = c0;
    rs.m_nPlayers = players;
    rs.m_nC4 = c4;
    strcpy(rs.m_szAddr, addr);
    strcpy(rs.m_szAltAddr, altAddr);
    SendPing(&rs);
    m_Sessions.push_back(rs);
    m_nRefreshCount++;
}

// In-class members and compiler-generated functions (bound by sh3match):
// FUNCTION: MULTIPLAYER 0x10005aa0
// ??_GIRemoteLobby
// FUNCTION: MULTIPLAYER 0x10005ac0
// CLobbyRemote::ClearError
// FUNCTION: MULTIPLAYER 0x10005ad0
// CLobbyRemote::GetSessionCount
// FUNCTION: MULTIPLAYER 0x10006130
// CLobbyRemote::GetSession
// FUNCTION: MULTIPLAYER 0x10006770
// adjustor thunk of ??_GCLobbyRemote (CGSLobbyRemote)
// FUNCTION: MULTIPLAYER 0x10006780
// IGSRemoteBase2::b2_12 (empty)
// FUNCTION: MULTIPLAYER 0x10006790
// IGSRemoteBase1::b1_13 (empty)
// FUNCTION: MULTIPLAYER 0x100067a0
// CLobbyRemote::vf17 (empty; ICF: also vf22)
// FUNCTION: MULTIPLAYER 0x100067b0
// CLobbyRemote::GetConnectInfo
// FUNCTION: MULTIPLAYER 0x100067d0
// CLobbyRemote::IsInLan
// FUNCTION: MULTIPLAYER 0x100067e0
// CLobbyRemote::GetRefreshCount
// FUNCTION: MULTIPLAYER 0x100067f0
// CLobbyRemote::GetState
// FUNCTION: MULTIPLAYER 0x10006800
// CLobbyRemote::GetError
// FUNCTION: MULTIPLAYER 0x10006990
// std::vector<SRemoteSession>::push_back
// FUNCTION: MULTIPLAYER 0x10006a20
// ??_GCLobbyRemote

// std::vector<SRemoteSession> members and helpers (header code):
// FUNCTION: MULTIPLAYER 0x100059f0
// std::vector<SRemoteSession>::size
// FUNCTION: MULTIPLAYER 0x10005a10
// std::fill<SRemoteSession *>
// FUNCTION: MULTIPLAYER 0x10005b80
// std::_Copy_backward_opt<SRemoteSession *>
// FUNCTION: MULTIPLAYER 0x10005c50
// std::allocator<SRemoteSession>::construct
// FUNCTION: MULTIPLAYER 0x10005c70
// std::_Uninit_copy<SRemoteSession *> (try/catch(...))
// FUNCTION: MULTIPLAYER 0x10005e30
// std::_Uninit_fill_n<SRemoteSession *> (try/catch(...))
// FUNCTION: MULTIPLAYER 0x10006180
// vector::_Ucopy
// FUNCTION: MULTIPLAYER 0x100061a0
// vector::_Ufill
// FUNCTION: MULTIPLAYER 0x100061d0
// vector::_Insert_n (try/catch(...))
// FUNCTION: MULTIPLAYER 0x100064a0
// vector::insert
