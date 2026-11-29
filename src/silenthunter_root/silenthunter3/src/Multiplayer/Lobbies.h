// Lobbies.h - the ubi.com (remote) lobby and the LAN lobby of the multiplayer controllers
// (LobbyRemote.cpp, LobbyLan.cpp).  Reconstruction: the original header is not attested.  FITTED:
// the file name and every class, member and slot name; the views of the game-service library's
// classes (CGSConnectInfo, CGSLobbyRemote, CGSLobbyLan) give only what the controllers' code
// needs (sizes, the vptr layout, the members the controllers read and write).
#ifndef LOBBIES_H
#define LOBBIES_H

#include <vector>
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

#define LOBBY_OK            666         // the "no error" code of the lobbies
#define LOBBY_ERR_STATE     667

// --- the game-service library's connection settings (FITTED view; vftable 0x10050004, one pure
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

// --- the game data of a session (16 bytes, sent as a blob) ---
// Carried as the session's opaque game data in the ubi.com lobby; the remote lobby clamps m_nType
// to 0..3 and m_nMode to 0..1 when it reads one (their game meaning is not established here).
struct SGameData
{
    int m_nMode;                        // +0x0
    int m_nType;                        // +0x4
    int m_n8;                           // +0x8
    int m_nPort;                        // +0xC the host's game port (the ping socket is this - 3)

    SGameData() { m_nType = 3; m_nMode = 0; m_n8 = 0; m_nPort = 0; }
};

// --- a session of the remote lobby (0x23c bytes; ctor 0x10005bc0) ---
// One entry of the ubi.com session list (also the description of the session being hosted).
struct SRemoteSession
{
    char  m_szName[0x24];               // +0x000 session name
    int   m_nMaxPlayers;                // +0x024
    int   m_nPlayers;                   // +0x028
    char  m_szPassword[0x11];           // +0x02C join password (empty: none)
    char  _pad3D[3];
    SGameData m_Game;                   // +0x040
    char  m_szHost[0x24];               // +0x050 host player name
    int   m_nLobby;                     // +0x074 library lobby id the session lives in
    int   m_nId;                        // +0x078 library session id
    char  m_szVersion[0x21];            // +0x07C game version string ("SH3PC1.4")
    char  m_szInfo[0x23];               // +0x09D info string (default "2.0")
    int   m_nC0;                        // +0x0C0
    int   m_nC4;                        // +0x0C4
    char  m_szC8[0x64];                 // +0x0C8
    int   m_n12C;                       // +0x12C
    char  m_szAddr[0x81];               // +0x130 host address (pinged)
    char  m_szAltAddr[0x83];            // +0x1B1 host's alternate address (pinged too)
    int   m_nPing;                      // +0x234 last round trip in ms, -1 = none yet
    float m_fPingTimer;                 // +0x238 seconds since the last ping (period 3 s)

    SRemoteSession(int port = 0);
};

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

// --- the game-service library's LAN lobby (FITTED view: 0x168 bytes, one vptr; ctor 0x10031560,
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

#endif
