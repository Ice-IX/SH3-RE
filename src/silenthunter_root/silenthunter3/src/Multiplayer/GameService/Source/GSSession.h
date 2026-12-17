// GSSession.h - the game-service library's session record and session list (GSSession.cpp, GSSessionList.cpp;
// Multiplayer.act 0x10042330-0x10042d57).  ours: the header and every name in it.  The list calls the
// record's constructor, destructor, Clear and Copy out of line, so the two classes are separate objects (the
// .\Source objects are /Ob2 compiles).
#ifndef GSSESSION_H
#define GSSESSION_H

#include <string.h>
#include "GSBitStream.h"

// The library's helpers (our views; the calls bind by address).
void GSClearString(char *s);                                // 0x10041be0
void CopyName(char *dst, const char *src, int size);        // 0x10041c10
int GSStrCmp(const char *a, const char *b);                 // 0x10041ca0
long GSTime();                                              // 0x10042260

#define GS_SESSION_PLAYERS  8
#define GS_SESSIONS         64

struct SGSSessionPlayer
{
    char m_Name[0x10];
    char m_Data[0x10];
    bool m_bFlag;
};

// The session data (a base at +4 of the record; the lobby passes it to its callback).
struct SGSSessionInfo
{
    int              m_nId;                 // +0x04
    char             m_Name[0x21];          // +0x08  the session name
    char             m_Addr[0x10];          // +0x29  the master's name
    char             m_Host[0x10];          // +0x39
    unsigned short   m_nPort;               // +0x4A
    int              m_nPing;               // +0x4C  the lobbies store the ping (GameLobbyLan, GameLobbyRemote), SessionInfo
                                            //        reads it as one; GSLobby passes it as OnSessionPlayers' count
    unsigned int     m_nMaxPlayers;         // +0x50
    unsigned int     m_nMaxSpectators;      // +0x54
    unsigned int     m_nCountA;             // +0x58  the player count
    unsigned int     m_nCountB;             // +0x5C  the spectator count
    bool             m_bPassword;           // +0x60
    bool             m_bLocked;             // +0x61
    int              m_nAge;                // +0x64
    int              m_nLeft;               // +0x68
    bool             m_bTimed;              // +0x6C
    char             m_Game[0x21];          // +0x6D  the game version
    char             m_Info[0x80];          // +0x8E  the session information text
    SGSSessionPlayer m_Players[GS_SESSION_PLAYERS];    // +0x10E
};

class CGSSession : public SGSSessionInfo
{
public:
    long          m_nStart;     // +0x218
    long          m_nEnd;       // +0x21C
    int           m_nDeadline;  // +0x220 the session deadline (ms; 0: none)
    char          m_Key[0x11];  // +0x224 the password
    int           m_nRevision;  // +0x238 bumped on every change
    int           m_nLastSeen;  // +0x23C when the LAN lobby last heard of it
    bool          m_bValid;     // +0x240
    CGSBitStream  m_Stream;     // +0x244

    CGSSession();
    virtual ~CGSSession();
    void Copy(CGSSession *from);
    int Pack(char *buf, int size, bool write);
    void Clear();
    int FindPlayer(const char *name);
    bool AddPlayer(const char *name, void *data, bool flag);
    bool RemovePlayer(const char *name);
    bool SetPlayerData(const char *name, void *data);
};

class CGSSessionList
{
public:
    int        m_nCount;                    // +0x04
    int        m_nNextId;                   // +0x08 1 by the constructor; the lobbies take a new session's id from it (++)
    CGSSession m_Sessions[GS_SESSIONS];     // +0x0C

    CGSSessionList();
    virtual ~CGSSessionList();
    void Reset();
    CGSSession *Find(const char *name, const char *host);
    CGSSession *Get(int i);
    bool Add(CGSSession *s);
    bool Remove(CGSSession *s);
    bool Purge();
};

#endif
