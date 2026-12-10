// Session.h - a session of the lobby list and the session the game-service lobby announces
// (reconstruction; the original header is not attested).  FITTED: the names.  CSession's members are
// defined in SessionInfo.cpp (the ctor / Set); its empty destructor is IcfFolds.cpp's (folded into
// 0x100085e0 by the original's link).  Lobby.cpp keeps the list (CLobby::m_Sessions).
#ifndef MULTIPLAYER_SESSION_H
#define MULTIPLAYER_SESSION_H

// A session as the game-service lobby announces it.
struct SSessionInfo
{
    int   m_nId;                // +0x00
    char  m_Name[0x21];         // +0x04
    char  m_Game[0x10];         // +0x25
    char  m_Version[0x11];      // +0x35
    unsigned short m_nPort;     // +0x46
    int   m_nPing;              // +0x48
    int   m_nMaxPlayers;        // +0x4C
    int   m_nPlayers;           // +0x50
    int   m_nFlags;             // +0x54
    int   m_nMode;              // +0x58
    unsigned char m_bLocked;    // +0x5C
    unsigned char m_bStarted;   // +0x5D
    char  _pad5E[0x0B];
    char  m_Info[0x21];         // +0x69
    char  m_Address[0x80];      // +0x8A
};

// A session of the lobby list (0x178 bytes).  The session page (PageNetSession.cpp) reads m_Version as the
// host address, m_Address as the description and m_Info as the version string: the host fills
// SServerInfo crosswise (ServerInfo.h).
class CSession
{
public:
    int  m_nId;                 // +0x00
    char m_Name[0x21];          // +0x04
    char m_Game[0x10];          // +0x25
    char m_Version[0x81];       // +0x35
    char m_Address[0x80];       // +0xB6
    char m_Info[0x22];          // +0x136
    int  m_nPort;               // +0x158
    int  m_nPing;               // +0x15C
    int  m_bStarted;            // +0x160
    int  m_bLocked;             // +0x164
    int  m_nFlags;              // +0x168
    int  m_nMaxPlayers;         // +0x16C
    int  m_nMode;               // +0x170
    int  m_nPlayers;            // +0x174

    CSession();                                             // 0x1000a880
    ~CSession();                                            // empty (0x100085e0)
    short Set(SSessionInfo *info);                          // 0x1000a8d0
};

#endif
