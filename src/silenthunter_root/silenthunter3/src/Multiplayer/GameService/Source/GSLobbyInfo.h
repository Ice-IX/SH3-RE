// GSLobbyInfo.h - the 0x1d8-byte record of the game-service library (GSLobbyInfo.cpp, 0x100442a0-0x10044398;
// vftable 0x10054f68), shared with the lobby message handler (GSLobbyMsgs.cpp) and the ubi.com lobby
// (GameLobbyRemote.cpp).  ours: the header and every name in it.  The includer declares CGSItemBase first
// (GSItem.h, or GSTask.h's view of the same class).
#ifndef GSLOBBYINFO_H
#define GSLOBBYINFO_H

struct SGSLobbyEntry
{
    short m_nId;                // +0x00
    bool  m_bFlag;              // +0x02
    char  m_Name[0x11];         // +0x03
};

class CGSLobbyInfo : public CGSItemBase
{
public:
    int            m_unused_1c;     // +0x1C the m_unused_ fields of this class: only cleared by the constructor
    char           m_Host[0x10];    // +0x20
    bool           m_unused_30;           // +0x30
    char           m_Addr[0x11];    // +0x31
    short          m_nPort;         // +0x42
    int            m_unused_44;           // +0x44
    bool           m_unused_48;           // +0x48
    bool           m_unused_49;           // +0x49
    short          m_unused_4a;           // +0x4A
    int            m_nMaxPlayers;   // +0x4C
    int            m_nMaxSpectators; // +0x50
    int            m_nSessionNewArg3; // +0x54 field 3 of the SessionNew message (GetSessionNew); nothing reads it
    int            m_nSessionNewArg4; // +0x58 field 4 of it; nothing reads it
    char           m_Key[0x11];     // +0x5C
    bool           m_bLocked;       // +0x6D
    bool           m_bPassword;     // +0x6E
    int            m_nStart;        // +0x70 GSTime of the session's start
    int            m_nEnd;          // +0x74 of its end (0: not timed)
    char           m_Game[0x21];    // +0x78
    char           m_Info[0x80];    // +0x99
    char           m_Pass[0x11];    // +0x119
    int            m_unused_12c;          // +0x12C
    int            m_unused_130;          // +0x130
    SGSLobbyEntry  m_Entries[8];    // +0x134
    short          m_unused_1d4;          // +0x1D4

    CGSLobbyInfo();
    virtual ~CGSLobbyInfo();
    void Clear();
};

#endif
