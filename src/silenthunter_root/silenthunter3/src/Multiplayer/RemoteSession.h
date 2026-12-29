// RemoteSession.h - a session of the ubi.com (remote) lobby (reconstruction; the original header is not
// attested; the names are ours).  LobbyRemote.cpp defines the ctor and keeps the list (Lobbies.h); the
// session page builds one to host a session (PageNetSession.cpp).  Shared with sh3.exe (IRemoteLobby.h:
// PageComLobby lists them, PageNetLogin joins one).
#ifndef MULTIPLAYER_REMOTESESSION_H
#define MULTIPLAYER_REMOTESESSION_H

// --- the game data of a session (16 bytes, sent as a blob) ---
// Carried as the session's opaque game data in the ubi.com lobby; the remote lobby clamps m_nRealism
// to 0..3 and m_nSessionType to 0..1 when it reads one.  sh3.exe's Ubi.com list shows them as the session
// type and the realism preset (the same fields as CPageRecord's +0x194 and +0x198).
struct SGameData
{
    int m_nSessionType;                 // +0x0 (sh3.exe: CNetSettings::m_sessionType)
    int m_nRealism;                     // +0x4 the realism preset (sh3.exe: CNetSettings::m_options[0])
    int m_bPassword;                    // +0x8 a password is set
    int m_nPort;                        // +0xC the host's game port (the ping socket is this - 3)

    SGameData() { m_nRealism = 3; m_nSessionType = 0; m_bPassword = 0; m_nPort = 0; }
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
    char  m_szVersion[0x21];            // +0x07C game version string ("SH3PC1.4"); 1.4b's sh3.exe shows the
                                        //        text from +0x081 (m_szVersion + 5) as the host's name
    char  m_szInfo[0x23];               // +0x09D info string (default "2.0")
    int   m_nC0;                        // +0x0C0 OnSession's argument after maxPlayers; 1.4b's sh3.exe shows it as
                                        //        the session's player count (m_nPlayers is not read there)
    int   m_unused_c4;                  // +0x0C4 OnSession's argument after players; never read
    char  m_unused_c8[0x64];            // +0x0C8 cleared by the constructor only
    int   m_unused_12c;                 // +0x12C set 1 by the constructor only
    char  m_szAddr[0x81];               // +0x130 host address (pinged)
    char  m_szAltAddr[0x83];            // +0x1B1 host's alternate address (pinged too)
    int   m_nPing;                      // +0x234 last round trip in ms, -1 = none yet
    float m_fPingTimer;                 // +0x238 seconds since the last ping (period 3 s)

    SRemoteSession(int port = 0);       // 0x10005bc0 (LobbyRemote.cpp)
};

#endif
