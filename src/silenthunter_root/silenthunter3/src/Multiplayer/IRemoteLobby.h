// IRemoteLobby.h - the ubi.com lobby as the game sees it: the interface of LobbyRemote.cpp's controller
// (IMaster::GetRemoteLobby), its account and connection records.  Shared by Multiplayer.act (Lobbies.h:
// CLobbyRemote implements it) and sh3.exe (the Ubi.com pages: PageComMain, PageComLobby, GroupComStatus,
// PageNetMain, NetSettings).  Reconstruction: the original header is not attested; the names are ours, the
// slots' from what LobbyRemote.cpp does and what sh3.exe's pages call them for.
#ifndef MULTIPLAYER_IREMOTELOBBY_H
#define MULTIPLAYER_IREMOTELOBBY_H

#include "RemoteSession.h"      // SGameData, SRemoteSession

// One ubi.com router as listed in GSDownload.ini (three are kept).
struct SRouter
{
    char           addr[0x82];          // +0x00 host name or dotted address
    unsigned short port;                // +0x82 router port (written by GSConfigGetRouter)
    unsigned short launcherPort;        // +0x84 [Servers] RouterLauncherPort<n>
};

// --- the game-service library's connection settings (our view; vftable 0x10050004, one pure
// slot; 0x25c bytes; the remote lobby's base at +4) ---
// The account and server settings shared by the lobbies: routers, the ubi.com game name, the
// local game port, user name, password and CD key.  sh3.exe reads the user name (the local player's
// name in the Ubi.com pages) and the URL ("Cannot connect to %s!", menu text 3258).
class CGSConnectInfo
{
public:
    CGSConnectInfo() { m_szUser[0] = 0; m_szPassword[0] = 0; m_szCDKey[0] = 0; }
    virtual const char *GetURL() = 0;   // the gsconnect URL with user and game filled in

    SRouter        m_Routers[3];        // +0x004
    char           m_szGameName[0x21];  // +0x196
    char           _pad1B7;
    unsigned short m_nGamePort;         // +0x1B8
    char           m_szUser[0x10];      // +0x1BA
    char           m_szPassword[0x11];  // +0x1CA
    char           m_szCDKey[0x81];     // +0x1DB
};

// An account as the account form of sh3.exe's PageComMain fills it in (CreateAccount, UpdateAccount).
struct SUbiAccount
{
    SUbiAccount()
    {
        m_szName[0] = 0;
        m_szPassword[0] = 0;
        m_szEmail[0] = 0;
    }
    char m_szName[0x10];                // +0x00 account name, up to 15 characters
    char m_szPassword[0x11];            // +0x10 up to 16 characters
    char m_szEmail[0x81];               // +0x21 (account form only)
};

// --- the controller's interface (vftable 0x1004ed00: destructor + 18 pure slots) ---
// What the session pages use to drive the ubi.com lobby: log in, create or update the account, list and ping
// the sessions, join one (Join) or host one through a CLobbyLan (StartLan), and read back state/error.
class IRemoteLobby
{
public:
    virtual ~IRemoteLobby() {}
    virtual void Login(char *user, char *password) = 0;                     // 1
    virtual void CreateAccount(SUbiAccount *acc) = 0;                       // 2  (routers loaded, not logged in)
    virtual void UpdateAccount(SUbiAccount *acc) = 0;                       // 3  (logged in)
    virtual void Logout(bool quit) = 0;                                     // 4  (sh3.exe: 1 from the cancel button)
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
    virtual int GetRefreshCount() = 0;                                      // 15 bumped per refresh and per session received
    virtual int GetState() = 0;                                             // 16 CLobbyRemote::m_nState (sh3.exe: 0 idle, > 2 busy, >= 6 logged in)
    virtual int GetError() = 0;                                             // 17
    virtual void ClearError() = 0;                                          // 18
};

#endif
