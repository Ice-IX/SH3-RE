// Lobbies.h - the ubi.com (remote) lobby and the LAN lobby of the multiplayer controllers
// (LobbyRemote.cpp, LobbyLan.cpp).  Reconstruction: the original header is not attested.  FITTED:
// the file name and every class, member and slot name; the views of the game-service library's
// classes (CGSConnectInfo, CGSLobbyRemote, CGSLobbyLan) give only what the controllers' code
// needs (sizes, the vptr layout, the members the controllers read and write).
#ifndef LOBBIES_H
#define LOBBIES_H

#include <string>
#include <vector>
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

#define LOBBY_OK            666         // the "no error" code of the lobbies
#define LOBBY_ERR_STATE     667

// --- the game-service library's connection settings (our view; vftable 0x10050004, one pure
// slot; 0x25c bytes; the remote lobby's base at +4) ---
// One ubi.com router as listed in GSDownload.ini (three are kept).
struct SRouter
{
    char           addr[0x82];          // +0x00 host name or dotted address
    unsigned short port;                // +0x82 router port (written by GSConfigGetRouter)
    unsigned short launcherPort;        // +0x84 [Servers] RouterLauncherPort<n>
};

// The account and server settings shared by the lobbies: routers, the ubi.com game name, the
// local game port, user name, password and CD key.

class CGSConnectInfo
{
public:
    CGSConnectInfo() { m_szUser[0] = 0; m_szPassword[0] = 0; m_szCDKey[0] = 0; }
    virtual const char *GetURL() = 0;

    SRouter        m_Routers[3];        // +0x004
    char           m_szGameName[0x21];  // +0x196
    char           _pad1B7;
    unsigned short m_nGamePort;         // +0x1B8
    char           m_szUser[0x10];      // +0x1BA
    char           m_szPassword[0x11];  // +0x1CA
    char           m_szCDKey[0x81];     // +0x1DB
};

#include "RemoteSession.h"     // SGameData, SRemoteSession

typedef std::vector<SRemoteSession> CRemoteSessionVector;

// the session list (FITTED: Reset stands for the inlined vector _Tidy of the original)
class CRemoteSessions : public CRemoteSessionVector
{
public: SH3_STL_PAD
#if _MSC_VER >= 1900    // msvcp140's _Tidy is private: the same (elements destroyed, storage freed, the three pointers 0)
    void Reset() { CRemoteSessionVector().swap(*this); }
#else
    void Reset() { _Tidy(); }
#endif
};

// --- a session heard on the LAN (0x34 bytes) ---
struct SLanSession
{
    int  m_nId;                         // +0x00
    int  m_nPing;                       // +0x04
    char m_Name[0x21];                  // +0x08
    char _pad29[3];
    int  m_n2C;                         // +0x2C
    int  m_n30;                         // +0x30
};

typedef std::vector<SLanSession> CLanSessionVector;

class CLanSessions : public CLanSessionVector
{
public: SH3_STL_PAD
#if _MSC_VER >= 1900    // as CRemoteSessions::Reset
    void Reset() { CLanSessionVector().swap(*this); }
#else
    void Reset() { _Tidy(); }
#endif
};

// --- the game-service library's LAN lobby (our view: 0x168 bytes, one vptr; ctor 0x10031560,
// dtor 0x100322a0) ---
class CGSLobbyLan
{
public:
    CGSLobbyLan();                                                          // 0x10031560
    virtual ~CGSLobbyLan();                                                 // 0x100322a0 (slot 0)
    bool Init(char *addr, int port);                             // 0x100324e0
    bool Login(char *user, char *password, char *game);                     // 0x100327b0
    void Close();                                                           // 0x100316a0
    void Logout();                                                          // 0x100319e0
    bool Join(int lobby, int session, int a, int b, int c);                 // 0x10031900
    void Ping(char *user, int id);                                          // 0x10032d70
    void RequestSessions(char *password);                                   // 0x10032880
    unsigned char CreateSession(int a, int b, char *name, char *game, int type, int max,   // FITTED: GSbool (unsigned char; Process tests == 1)
                       int players, char *password, char *data, int dataSize, char *x,
                       int y, int z, int w, unsigned short port, char *ver, char *info, int u,
                       int v);                                              // 0x10032920
    void Process();                                                         // 0x10033a30

    virtual void OnLogin(char code, int err, int c) = 0;                    // 1
    virtual void vf02() = 0;
    virtual void OnJoin(char code, int err, int c, int d, int e, int f) = 0; // 3
    virtual void OnSession(char code, int err, int count, int id, char *name, int f, int g) = 0; // 4
    virtual void OnCreate(char code, int err, int c, int id) = 0;           // 5
    virtual void vf06(int a, int b, int c) = 0;
    virtual void OnLeave() = 0;                                             // 7
    virtual void vf08(int a, int b, int c, int d, int e, int f, int g) = 0;
    virtual void vf09(int a, int b, int c) = 0;
    virtual void vf10(int a) = 0;
    virtual void vf11(int a, int b, int c) = 0;
    virtual void vf12(int a, int b) = 0;
    virtual void vf13(int a, int b) = 0;
    virtual void vf14(int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8,
                      int a9, int a10, int a11, int a12, int a13, int a14, int a15, int a16,
                      int a17, int a18, int a19, int a20) = 0;
    virtual void vf15(int a, int b, int c) = 0;
    virtual void vf16(int a, int b, int c) = 0;
    virtual void vf17(int a) = 0;
    virtual void vf18(int a, int b, int c, int d, int e) = 0;

    char m_GSData[0x168 - 4];
};

// The LAN lobby (0x3c4 bytes, vftable 0x1004ef20).
class CLobbyLan : public CGSLobbyLan
{
public:
    SRemoteSession  m_Session;          // +0x168
    int             m_nError;           // +0x3A4
    int             m_nState;           // +0x3A8
    int             m_nSocket;          // +0x3AC
    CGSConnectInfo *m_pInfo;            // +0x3B0
    CLanSessions    m_Sessions;         // +0x3B4

    CLobbyLan(CGSConnectInfo *info, SRemoteSession *s);
    virtual ~CLobbyLan();
    void Stop();
    void Process(float dt);

    virtual void OnLogin(char code, int err, int c);                        // 1
    virtual void vf02() {}
    virtual void OnJoin(char code, int err, int c, int d, int e, int f);    // 3
    virtual void OnSession(char code, int err, int count, int id, char *name, int f, int g); // 4
    virtual void OnCreate(char code, int err, int c, int id);              // 5
    virtual void vf06(int a, int b, int c) {}
    virtual void OnLeave();                                                 // 7
    virtual void vf08(int a, int b, int c, int d, int e, int f, int g);    // out of line: LobbyLan.cpp
    virtual void vf09(int a, int b, int c) {}
    virtual void vf10(int a) {}
    virtual void vf11(int a, int b, int c) {}
    virtual void vf12(int a, int b);
    virtual void vf13(int a, int b);
    virtual void vf14(int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8,
                      int a9, int a10, int a11, int a12, int a13, int a14, int a15, int a16,
                      int a17, int a18, int a19, int a20) ;
    virtual void vf15(int a, int b, int c) {}
    virtual void vf16(int a, int b, int c) {}
    virtual void vf17(int a) {}
    virtual void vf18(int a, int b, int c, int d, int e);
};

// --- the game-service library's remote lobby: GameServiceSDK/GSLobbyRemote.h (our view; the
// functional build links the stub GameServiceSDK/GSLobbyStub.cpp, docs/dll-rebuild/P12.md) ---
#include "GameServiceSDK/GSLobbyRemote.h"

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
    std::string     m_URL; SH3_STL_PAD              // +0x3A4 the gsconnect URL with user and game filled in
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

#endif
