// Pages.h - declarations shared by the multiplayer page TUs (Pages.cpp, PageNetSession.cpp;
// reconstruction: the header and all names are ours).  Image: Multiplayer.act.  Most of it is
// views (partial class declarations with placeholder slots s00..) of objects defined in other TUs
// of the plug-in, typed the way the page code calls them.
#ifndef MP_PAGES_H
#define MP_PAGES_H

#include "../Kernel/Kernel.h"
#include "MultiplayerShared.h"

// --- views of other TUs (our names) ---

#include "Replay.h"            // CReplayMux, CReplayReader, CReplayWriter, CReplayConverter (g_ReplayConverter)

// A player record kept by the session page (the client TU's view: id at +0x2c).
struct SPagePlayer
{
    char m_szName[0x10];        // +0x00
    char m_unused_10[0x10];     // +0x10 these and +0x24: set by the constructor and copied by CopyPlayers;
    bool m_unused_20;           // +0x20 nothing in Multiplayer or sh3.exe's source reads them
    bool m_unused_21;           // +0x21
    bool m_unused_22;           // +0x22
    bool m_bLeft;               // +0x23
    bool m_unused_24;                 // +0x24
    char _pad25[3];
    int  m_nPing;               // +0x28
    int  m_nId;                 // +0x2C
    int  m_nOwner;              // +0x30

    SPagePlayer();              // 0x1000be90 (Replay.cpp)
    ~SPagePlayer();             // empty, out of line (ICF 0x100085e0)
};

// A small record of the pages (0x204 bytes, ctor 0x1000c520).
struct SPageEntry
{
    char m_Name[0x100];         // +0x000
    char m_Text[0x100];         // +0x100
    intptr_t m_nValue;          // +0x200 (request 3: an SRemoteSession *; sh3.exe's CNetRequest::m_session)

    SPageEntry();
};

// A record of the replay TU (0x1a8 bytes, ctor 0x1000bec0); its destructor is empty, out of
// line, ICF-folded to 0x100085e0.  It describes one network session as the session page lists
// or hosts it (name, host address, password, player limit, game port); Format/Parse convert the
// extra fields to and from the lobby's description string m_szDesc.
class CPageRecord
{
public:
    CPageRecord();                                          // 0x1000bec0 (Replay.cpp)
    ~CPageRecord();
    bool Format();                                          // 0x1000bf30
    bool Parse();                                           // 0x1000bf70
    int GetPort() { return m_nPort ? m_nPort : 0x4970; }      // 0x4970: the default game port

    char m_szName[0x21];        // +0x000
    char m_szDesc[0x80];        // +0x021 ("%u %d %d $%s$%s$")
    char m_szAddress[0x81];     // +0x0A1 the host address (CSession::m_Version, Connect's address)
    char m_szPassword[0x11];    // +0x122
    char m_szDescText[0x40];    // +0x133 the description's last field ("..$host$text$", Format / Parse)
    char m_szHostName[0x10];    // +0x173 the host player's name (Connect's player name, SRemoteSession::m_szHost)
    bool m_bBadDesc;            // +0x183 the description did not parse
    int  m_nFlags;              // +0x184
    int  m_nMaxPlayers;         // +0x188
    unsigned int m_nDescNumber; // +0x18C the description's first number (%u; Format / Parse)
    bool m_bStarted;            // +0x190 the lobby session's m_bStarted (PollConnecting)
    bool m_bLocked;             // +0x191 the lobby session's m_bLocked (PollConnecting)
    int  m_nGameMode;           // +0x194 SGameData::m_nMode
    int  m_nGameType;           // +0x198 SGameData::m_nType
    int  m_nPort;               // +0x19C the game port (0: GetPort's default)
    int  m_nPing;               // +0x1A0
    int  m_nId;                 // +0x1A4
};

// The master's LAN lobby (Lobby.cpp's ILobby) and ubi.com lobby (LobbyRemote.cpp's IRemoteLobby).
// A session of the lobby's list: Lobby.cpp's CSession (ILobby::GetSession).
#include "Session.h"           // CSession

#include "Lobby.h"             // ILobby, CLobby


#include "Lobbies.h"           // IRemoteLobby, CLobbyRemote (LobbyRemote.cpp)

// The client's interfaces: players (ID 0xAB0550BA), connection (0xAB0440BA), barriers (0xBAC27C49).
#include "Client.h"            // IClientPlayers, IClientConnection, IClientBarriers, CClient

#include "ServerInfo.h"    // SServerInfo (the server description of IMaster::CreateServer)

// Master.cpp's out-of-line master queries.
class CClient;
sRuntimeInstance *GetMasterInstance();                      // 0x10007ea0
void *GetClientInterface(CClient *client);                  // 0x100084e0

// The master's interface (ID 0xAB0220BA).
#include "Master.h"             // IMaster


// The download manager the session page creates through the master (+0x4064; IMaster::CreateDownload).
#include "FileTransfer.h"      // IGSDownload
// The master, through its runtime class (as Master.cpp's MasterInstance).
inline IMaster *QueryMaster()
{
    sRuntimeClass *rc = sRuntimeClass::GetRuntimeClass("Multiplayer.Master");
    sRuntimeInstance *inst = rc ? rc->CreateInstance(0, 0, 0) : 0;
    if (!inst)
        return 0;
    return (IMaster *)inst->Message(0xAB0220BA, 0, 0);
}

inline IClientPlayers *QueryPlayers()
{
    IMaster *m = QueryMaster();
    sRuntimeInstance *c = m ? m->GetClient() : 0;
    if (!c)
        return 0;
    return (IClientPlayers *)c->Message(0xAB0550BA, 0, 0);
}

// StartGame's argument: the save directory and file name (our view).
#include "SavePaths.h"

inline IClientBarriers *QueryBarriers()
{
    IMaster *m = QueryMaster();
    sRuntimeInstance *c = m ? m->GetClient() : 0;
    if (!c)
        return 0;
    return (IClientBarriers *)c->Message(0xBAC27C49, 0, 0);
}

inline IClientConnection *QueryConnection()
{
    IMaster *m = QueryMaster();
    sRuntimeInstance *c = m ? m->GetClient() : 0;
    if (!c)
        return 0;
    return (IClientConnection *)c->Message(0xAB0440BA, 0, 0);
}

class IPageCallback
{
public:
    virtual void OnChanged(int a, int b, int c) = 0;
};

// --- the page interface and base ---

// What the game sees of a page (Pages.cpp explains the idea): Poll every frame, OnMessage for the
// requests, GetC = state, GetB = last result code, GetId = change counter, and the session and
// player lists of the network page (the local pages return empty lists).
class IPage
{
public:
    virtual ~IPage() {}                                     // 0
    virtual void Poll(int dt) = 0;                          // 1
    virtual int GetC() = 0;                                 // 2
    virtual int GetB() = 0;                                 // 3
    virtual bool OnMessage(int msg, intptr_t arg) = 0;      // 4  (X3: arg is often a pointer; sh3.exe's INetState::Command)
    virtual int GetId() = 0;                                // 5
    virtual void SetCallback(IPageCallback *cb) = 0;        // 6
    virtual unsigned int GetSessionCount() = 0;             // 7
    virtual CPageRecord *GetSession(int i) = 0;            // 8
    virtual CPageRecord *FindSession(int id) = 0;          // 9
    virtual CPageRecord *GetX() = 0;                                 // 10
    virtual unsigned int GetPlayerCount(bool b) = 0;        // 11
    virtual SPagePlayer *GetPlayer(int i, bool b) = 0;      // 12
    virtual SPagePlayer *FindPlayer(int id, bool b) = 0;    // 13
    virtual intptr_t GetY() = 0;                            // 14  (X3: the local player's SPagePlayer *)
    virtual int GetMaster(bool slot) = 0;                   // 15
    virtual CPageRecord *NewRecord() = 0;                   // 16
    virtual bool DeleteRecord(CPageRecord *r) = 0;          // 17
    virtual SPageEntry *NewEntryA() = 0;                    // 18
    virtual bool DeleteEntryA(CPageRecord *r) = 0;          // 19
    virtual SPageEntry *NewEntryB() = 0;                    // 20
    virtual bool DeleteEntryB(CPageRecord *r) = 0;          // 21
    virtual IPage *GetPage() = 0;                           // 22
    virtual CReplayConverter *GetConverter() = 0;           // 23
};

class CPageBase : public IPage
{
public:
    int m_nId;                  // +0x04
    int m_nB;                   // +0x08
    int m_nC;                   // +0x0C

    CPageBase();
    virtual ~CPageBase();                                   // 0x1000c170
    // out of line (the pages' destructors call them directly; ICF-folded with the game-service
    // library's getters 0x1003eb00, 0x1003e630)
    virtual int GetC();
    virtual int GetB() { return m_nB; }   // ICF: 0x1003e630
    virtual int GetId() { return m_nId; }
    virtual void SetCallback(IPageCallback *cb) {}
    virtual int GetMaster(bool slot)
    {
        IClientPlayers *p = QueryPlayers();
        if (slot)
            return p->GetMasterSlot();
        return p->GetMasterId();
    }
    virtual CPageRecord *NewRecord() { return new CPageRecord; }
    virtual bool DeleteRecord(CPageRecord *r)
    {
        if (!r)
            return false;
        delete r;
        return true;
    }
    virtual SPageEntry *NewEntryA() { return new SPageEntry; }
    virtual bool DeleteEntryA(CPageRecord *r) { return CPageBase::DeleteRecord(r); }  // static: ICF with DeleteRecord (0x1000c4f0)
    virtual SPageEntry *NewEntryB() { return new SPageEntry; }
    virtual bool DeleteEntryB(CPageRecord *r) { return CPageBase::DeleteRecord(r); }  // static: ICF with DeleteRecord (0x1000c4f0)
    virtual IPage *GetPage() { return this; }
    virtual CReplayConverter *GetConverter() { return &g_ReplayConverter; }
    virtual void SetC(int c);                               // 24
    virtual void SetB(int b);                               // 25
    virtual void Reset();                                   // 26

    void NextId();
    bool InitNet(unsigned char world, unsigned char machine, bool server);
    bool StartGame(intptr_t arg);                                // 0x1000c2a0
};

// --- the three local pages (vftables 0x1004fb68, 0x1004fbd8, 0x1004fc78; PageModes.cpp).  The class
// names are ours; the empty session/player slots are the same in-class bodies in each ---
#define PAGE_LOCAL_SLOTS(PLAYERS) \
    virtual unsigned int GetSessionCount() { return 0; } \
    virtual CPageRecord *GetSession(int i) { return 0; } \
    virtual CPageRecord *FindSession(int id) { return 0; } \
    virtual CPageRecord *GetX() { return 0; } \
    virtual unsigned int GetPlayerCount(bool b) { return PLAYERS; } \
    virtual SPagePlayer *GetPlayer(int i, bool b) { return 0; } \
    virtual SPagePlayer *FindPlayer(int id, bool b) { return 0; } \
    virtual intptr_t GetY() { return 0; }

class CPageModeA : public CPageBase
{
public:
    CPageModeA();
    virtual ~CPageModeA();
    virtual void Poll(int dt) {}
    virtual bool OnMessage(int msg, intptr_t arg);
    PAGE_LOCAL_SLOTS(0)
    bool Load(intptr_t arg);                                     // 0x1000ee60
    bool Abort()
    {
        switch (GetC()) {
        case 0:
            return true;
        case 1:
            SetC(0);
            return true;
        }
        return false;
    }
};

class CPageModeB : public CPageBase
{
public:
    CPageModeB();
    virtual ~CPageModeB();
    virtual void Poll(int dt) { GetC(); }
    virtual bool OnMessage(int msg, intptr_t arg);
    PAGE_LOCAL_SLOTS(1)
    bool Cancel(intptr_t arg);                                   // 0x1000f200
    bool Sync(IMaster *m, CReplayReader *r);   // 0x1000f230 (PageModes.cpp)
    bool Start(intptr_t arg);                                    // 0x1000f320
    bool Seed(intptr_t arg);                                     // 0x1000f590
    bool Run(intptr_t arg);                                      // 0x1000f610
    bool Abort()
    {
        switch (GetC()) {
        case 0:
            return true;
        case 1:
            Reset();
            SetC(0);
            return true;
        case 2:
            Reset();
            SetC(0);
            return true;
        }
        return false;
    }
};

class CPageModeC : public CPageBase
{
public:
    CPageModeC();
    virtual ~CPageModeC();
    virtual void Poll(int dt) { GetC(); }
    virtual bool OnMessage(int msg, intptr_t arg);
    PAGE_LOCAL_SLOTS(1)
    bool Cancel(intptr_t arg);                                   // 0x1000fa80
    bool Save(intptr_t arg);                                     // 0x1000fad0
    bool Load(intptr_t arg);                                     // 0x1000fc40
    bool Abort()
    {
        switch (GetC()) {
        case 0:
            return false;
        case 1:
            SetC(0);
            Reset();
            return true;
        }
        return false;
    }
};

// --- the network-session page (vftable 0x1004fa60) ---

#define PAGE_MAX_SESSIONS 0x1000
#define PAGE_MAX_PLAYERS  8

// The network game page (PageNetSession.cpp has the state machine).
class CPageNetSession : public CPageBase
{
public:
    CPageRecord  *m_Sessions[PAGE_MAX_SESSIONS];    // +0x0010 LAN session list (CPageRecords)
    unsigned int  m_nSessions;                      // +0x4010
    SPagePlayer  *m_PlayersA[PAGE_MAX_PLAYERS];     // +0x4014 players of the current session
    unsigned int  m_nPlayersA;                      // +0x4034
    CPageRecord  *m_pX;                             // +0x4038
    intptr_t      m_nY;                             // +0x403C the local player's entry of m_PlayersA
    SPagePlayer  *m_PlayersB[PAGE_MAX_PLAYERS];     // +0x4040 roster frozen at the game start
    unsigned int  m_nPlayersB;                      // +0x4060
    IGSDownload      *m_pDownload;                          // +0x4064 file exchange while loading
    IPageCallback *m_pCallback;                     // +0x4068 told of every state change (SetC)

    CPageNetSession();
    virtual void SetCallback(IPageCallback *cb);
    virtual unsigned int GetSessionCount();
    virtual CPageRecord *GetSession(int i);
    virtual CPageRecord *FindSession(int id);
    virtual CPageRecord *GetX();
    virtual unsigned int GetPlayerCount(bool b);
    virtual SPagePlayer *GetPlayer(int i, bool b);
    virtual SPagePlayer *FindPlayer(int id, bool b);
    virtual intptr_t GetY();
    virtual void SetC(int c);

    virtual ~CPageNetSession();
    void ClearPlayersB();                                   // 0x1000c7a0
    void ClearSessions();                                   // 0x1000d540
    void ClearPlayers();                                    // 0x1000d5c0
    void CheckServer(int arg);                              // 0x1000cc20
    bool Connect(intptr_t arg);                                  // 0x1000cfb0
    bool Leave(intptr_t arg);                                    // 0x1000df40
    virtual bool OnMessage(int msg, intptr_t arg);               // 4
    // the other requests of OnMessage (not written; our names)
    bool Request2(SPageEntry *e);                                 // 0x1000d050
    bool Request3(SPageEntry *e);                                 // 0x1000d1e0
    bool Request4(SPageEntry *e);                                 // 0x1000d2e0
    bool Request5(SPageEntry *e);                                 // 0x1000e4b0
    bool Request6(SPageEntry *e);                                 // 0x1000e860
    void PollGame(int dt);                                  // 0x1000db50
    void CopyPlayers();                                     // 0x1000d6c0
    void StartRecording(int arg);                           // 0x1000d810
    virtual void Poll(int dt);                              // 1
    // the states' handlers (not written)
    void PollConnecting(int dt);                            // 0x1000d8f0
    void PollLobby(int dt);                                 // 0x1000cad0
    void PollJoining(int dt);                               // 0x1000c900
    void PollJoined(int dt);                                // 0x1000ec20
    void PollHosting(int dt);                               // 0x1000dda0
    void PollStarting(int dt);                              // 0x1000cca0
    void PollLoading(int dt);                               // 0x1000ce50
    void PollRunning(int dt);                               // 0x1000deb0
};

#endif
