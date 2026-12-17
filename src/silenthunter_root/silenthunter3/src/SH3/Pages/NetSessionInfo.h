// NetSessionInfo.h -- a session record of the LAN / Ubi.com lobby list (INetState::GetSession; the lobby page
// PageNetLobby.cpp lists them, PageNetLogin.cpp reads the one it logs in to).  Part of sh3.exe.
#ifndef SH3_PAGES_NETSESSIONINFO_H
#define SH3_PAGES_NETSESSIONINFO_H

// A session of the LAN/Ubi.com lobby list (INetState::GetSession).
struct CNetSessionInfo {
    char m_name[0x122];         // +0x000  session name
    char m_password[0x61];      // +0x122
    bool m_infoError;           // +0x183  the session's description could not be read
    int m_players;              // +0x184
    int m_maxPlayers;           // +0x188
    int m_seed;                 // +0x18c  (Multiplayer's CPageRecord +0x18c, CNetSessionDesc::m_seed: the session's random seed); not read in sh3.exe
    bool m_inProgress;          // +0x190  the game has started: cannot be joined (error 5009)
    bool m_locked;              // +0x191  needs a password
    int m_gameType;             // +0x194  session type (CNetSettings::m_sessionType)
    int m_realism;              // +0x198  realism preset (CNetSettings::m_options[0])
    int m_port;                 // +0x19c  (CPageRecord::m_nPort, the game port); not read in sh3.exe
    unsigned int m_ping;        // +0x1a0
    int m_id;                   // +0x1a4  key of the list model
};

#endif
