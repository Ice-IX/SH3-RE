// IPage.h - the page interface of the multiplayer plug-in and the records it hands out.  Shared by
// Multiplayer.act (Pages.h: CPageBase and the four page classes implement it) and sh3.exe (the net pages,
// NetSettings, PageGame, PageReplay, PageSaveInGame...: IMaster::GetCurrentPage).  Reconstruction: the
// original header is not attested; the names are ours, the slots' from what Multiplayer's pages do and what
// sh3.exe's pages call them for.
//
// A "page" is not a menu screen: it is the state machine behind one way of running a game through the
// plug-in (the network session, and the three local modes of PageModes.cpp; Pages.cpp explains it).
#ifndef MULTIPLAYER_IPAGE_H
#define MULTIPLAYER_IPAGE_H

#include <stddef.h>             // intptr_t

class IReplayConverter;         // IReplayConverter.h

// A player of the session (the network page's two lists; 0x34 bytes, ctor 0x1000be90 in Replay.cpp).  The
// boat, side and ready flags are sh3.exe's: its session page writes them and sends them to the other players
// (PageNetSession.cpp's player message); Multiplayer only sets their defaults and copies them (CopyPlayers).
struct SPagePlayer
{
    char m_szName[0x10];        // +0x00
    char m_szBoat[0x10];        // +0x10 the boat type ("VIIC (1941)": sh3.exe's boat list entry)
    signed char m_nSide;        // +0x20 the player's side (0-2; 1 by default)
    signed char m_nSortKey;     // +0x21 sh3.exe's player list sorts its column 3 by it; nothing else reads it
    bool m_bReady;              // +0x22 the player is ready to start
    bool m_bLeft;               // +0x23 left the started game (the roster of the started game, GetPlayer(i, true))
    bool m_bLeftAnnounced;      // +0x24 sh3.exe's sync page has shown "%s has left the game" (menu text 3020)
    char _pad25[3];
    unsigned int m_nPing;       // +0x28
    union {
        int m_nId;              // +0x2C
        int m_nUnit;            // +0x2C sh3.exe's sync page: the player's index in the mission's unit table
    };
    int  m_nOwner;              // +0x30

    SPagePlayer();              // 0x1000be90 (Replay.cpp)
    ~SPagePlayer();             // empty, out of line (ICF 0x100085e0)
};

// A request's parameters (0x204 bytes, ctor 0x1000c520): IPage::NewLogin / NewJoin hand one out, sh3.exe fills
// it and passes it with Command 2 (log in) or 3 (join).
struct SPageEntry
{
    char m_Name[0x100];         // +0x000 the player's name
    char m_Text[0x100];         // +0x100 the password
    intptr_t m_nValue;          // +0x200 the session: its id (LAN) or an SRemoteSession * (the ubi.com lobby)

    SPageEntry();
};

// A network session as the network page lists or hosts it (0x1a8 bytes, ctor 0x1000bec0; its destructor is
// empty, out of line, ICF-folded to 0x100085e0): name, host address, password, player limit, game port.
// Format/Parse convert the extra fields to and from the lobby's description string m_szDesc.  sh3.exe gets
// one from GetSession (the LAN lobby list) or NewRecord (CNetSettings::FillSession, to host a game).
class CPageRecord
{
public:
    CPageRecord();                                          // 0x1000bec0 (Replay.cpp)
    ~CPageRecord();
    bool Format();                                          // 0x1000bf30
    bool Parse();                                           // 0x1000bf70
    int GetPort() { return m_nPort ? m_nPort : 0x4970; }      // 0x4970: the default game port

    char m_szName[0x21];        // +0x000 the session name
    char m_szDesc[0x80];        // +0x021 ("%u %d %d $%s$%s$")
    char m_szAddress[0x81];     // +0x0A1 the host address (CSession::m_Version, Connect's address)
    char m_szPassword[0x11];    // +0x122
    char m_szMission[0x40];     // +0x133 the description's last field ("..$host$text$", Format / Parse):
                                //        sh3.exe's last mission played (g_LastMission)
    char m_szHostName[0x10];    // +0x173 the host player's name (Connect's player name, SRemoteSession::m_szHost)
    bool m_bBadDesc;            // +0x183 the description did not parse
    int  m_nPlayers;            // +0x184 the players in the session, as sh3.exe's LAN list shows it (Multiplayer
                                //        copies the LAN session's CSession::m_nFlags; FillSession sets 0)
    int  m_nMaxPlayers;         // +0x188
    unsigned int m_nSeed;       // +0x18C the description's first number (%u; Format / Parse): the random
                                //        seed the session shares (sh3.exe's FillSession: Random32)
    bool m_bStarted;            // +0x190 the game has started: cannot be joined (sh3.exe: error 5009)
    bool m_bLocked;             // +0x191 needs a password
    int  m_nSessionType;        // +0x194 SGameData::m_nSessionType (sh3.exe's CNetSettings::m_sessionType)
    int  m_nRealism;            // +0x198 SGameData::m_nRealism (the realism preset, CNetSettings::m_options[0])
    int  m_nPort;               // +0x19C the game port (0: GetPort's default)
    unsigned int m_nPing;       // +0x1A0
    int  m_nId;                 // +0x1A4 the session's id (sh3.exe's list key)
};

// Told of every state change of the network page (SetListener; sh3.exe's CNetListener passes it on to the
// net pages of the menu).
class IPageCallback
{
public:
    virtual void OnEvent(int event, int state, int error) = 0;
};

// What the game sees of a page (vftable 0x1004f928: destructor + 23 pure): Poll every frame, Command for the
// requests, GetState / GetError / GetVersion, and the session and player lists of the network page (the local
// pages return empty lists).
class IPage
{
public:
    virtual ~IPage() {}                                     // 0
    virtual void Poll(int dt) = 0;                          // 1
    virtual int GetState() = 0;                             // 2  0 idle, else busy (the network page: 5 in game, 9 joining)
    virtual int GetError() = 0;                             // 3  the last result code (sh3.exe: GetNetErrorText)
    virtual bool Command(int cmd, intptr_t arg) = 0;        // 4  0 cancel, 1 connect, 2 login, 3 join, 4/5 create (a
                                                            //    CPageRecord), 6 mission, 0x12f save, 0x130 replay;
                                                            //    arg is often a pointer
    virtual int GetVersion() = 0;                           // 5  a change counter (never 0)
    virtual void SetListener(IPageCallback *cb) = 0;        // 6
    virtual unsigned int GetSessionCount() = 0;             // 7
    virtual CPageRecord *GetSession(int i) = 0;             // 8
    virtual CPageRecord *FindSession(int id) = 0;           // 9
    virtual CPageRecord *GetX() = 0;                        // 10
    virtual unsigned int GetPlayerCount(bool started) = 0;  // 11 started: the roster of the started game
    virtual SPagePlayer *GetPlayer(int i, bool started) = 0;    // 12
    virtual SPagePlayer *FindPlayer(int id, bool started) = 0;  // 13
    virtual SPagePlayer *GetLocalPlayer() = 0;              // 14
    virtual int GetMaster(bool slot) = 0;                   // 15 the master's slot or id (IClientPlayers)
    virtual CPageRecord *NewRecord() = 0;                   // 16
    virtual bool DeleteRecord(CPageRecord *r) = 0;          // 17
    virtual SPageEntry *NewLogin() = 0;                     // 18
    virtual bool DeleteLogin(SPageEntry *e) = 0;            // 19
    virtual SPageEntry *NewJoin() = 0;                      // 20
    virtual bool DeleteJoin(SPageEntry *e) = 0;             // 21
    virtual IPage *GetPage() = 0;                           // 22
    virtual IReplayConverter *GetConverter() = 0;           // 23
};

#endif
