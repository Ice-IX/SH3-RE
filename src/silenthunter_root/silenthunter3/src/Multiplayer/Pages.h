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

// The page interface and the records it hands out (SPagePlayer, SPageEntry, CPageRecord, IPageCallback,
// IPage): IPage.h, shared with sh3.exe.
#include "IPage.h"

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

// --- the page base ---

class CPageBase : public IPage
{
public:
    int m_nVersion;             // +0x04 the change counter (GetVersion)
    int m_nError;               // +0x08 the last result code (GetError)
    int m_nState;               // +0x0C the state number (GetState)

    CPageBase();
    virtual ~CPageBase();                                   // 0x1000c170
    // out of line (the pages' destructors call them directly; ICF-folded with the game-service
    // library's getters 0x1003eb00, 0x1003e630)
    virtual int GetState();
    virtual int GetError() { return m_nError; }   // ICF: 0x1003e630
    virtual int GetVersion() { return m_nVersion; }
    virtual void SetListener(IPageCallback *cb) {}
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
    virtual SPageEntry *NewLogin() { return new SPageEntry; }
    virtual bool DeleteLogin(SPageEntry *e) { return CPageBase::DeleteRecord((CPageRecord *)e); }  // static: DeleteRecord's body (ICF, 0x1000c4f0)
    virtual SPageEntry *NewJoin() { return new SPageEntry; }
    virtual bool DeleteJoin(SPageEntry *e) { return CPageBase::DeleteRecord((CPageRecord *)e); }   // static: DeleteRecord's body (ICF, 0x1000c4f0)
    virtual IPage *GetPage() { return this; }
    virtual IReplayConverter *GetConverter() { return &g_ReplayConverter; }
    virtual void SetState(int c);                           // 24
    virtual void SetError(int b);                           // 25
    virtual void Reset();                                   // 26

    void NextVersion();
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
    virtual SPagePlayer *GetLocalPlayer() { return 0; }

class CPageModeA : public CPageBase
{
public:
    CPageModeA();
    virtual ~CPageModeA();
    virtual void Poll(int dt);      // out of line (PageModes.cpp): 1.4b's Master::Action calls the pages' Poll
    virtual bool Command(int msg, intptr_t arg);
    PAGE_LOCAL_SLOTS(0)
    bool Load(intptr_t arg);                                     // 0x1000ee60
    bool Abort()
    {
        switch (GetState()) {
        case 0:
            return true;
        case 1:
            SetState(0);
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
    virtual void Poll(int dt);      // PageModes.cpp
    virtual bool Command(int msg, intptr_t arg);
    PAGE_LOCAL_SLOTS(1)
    bool Cancel(intptr_t arg);                                   // 0x1000f200
    bool Sync(IMaster *m, CReplayReader *r);   // 0x1000f230 (PageModes.cpp)
    bool Start(intptr_t arg);                                    // 0x1000f320
    bool Seed(intptr_t arg);                                     // 0x1000f590
    bool Run(intptr_t arg);                                      // 0x1000f610
    bool Abort()
    {
        switch (GetState()) {
        case 0:
            return true;
        case 1:
            Reset();
            SetState(0);
            return true;
        case 2:
            Reset();
            SetState(0);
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
    virtual void Poll(int dt);      // PageModes.cpp
    virtual bool Command(int msg, intptr_t arg);
    PAGE_LOCAL_SLOTS(1)
    bool Cancel(intptr_t arg);                                   // 0x1000fa80
    bool Save(intptr_t arg);                                     // 0x1000fad0
    bool Load(intptr_t arg);                                     // 0x1000fc40
    bool Abort()
    {
        switch (GetState()) {
        case 0:
            return false;
        case 1:
            SetState(0);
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
    SPagePlayer  *m_pLocalPlayer;                   // +0x403C the local player's entry of m_PlayersA
    SPagePlayer  *m_PlayersB[PAGE_MAX_PLAYERS];     // +0x4040 roster frozen at the game start
    unsigned int  m_nPlayersB;                      // +0x4060
    IGSDownload      *m_pDownload;                          // +0x4064 file exchange while loading
    IPageCallback *m_pCallback;                     // +0x4068 told of every state change (SetState)

    CPageNetSession();
    virtual void SetListener(IPageCallback *cb);
    virtual unsigned int GetSessionCount();
    virtual CPageRecord *GetSession(int i);
    virtual CPageRecord *FindSession(int id);
    virtual CPageRecord *GetX();
    virtual unsigned int GetPlayerCount(bool b);
    virtual SPagePlayer *GetPlayer(int i, bool b);
    virtual SPagePlayer *FindPlayer(int id, bool b);
    virtual SPagePlayer *GetLocalPlayer();
    virtual void SetState(int c);

    virtual ~CPageNetSession();
    void ClearPlayersB();                                   // 0x1000c7a0
    void ClearSessions();                                   // 0x1000d540
    void ClearPlayers();                                    // 0x1000d5c0
    void CheckServer(int arg);                              // 0x1000cc20
    bool Connect(intptr_t arg);                                  // 0x1000cfb0
    bool Leave(intptr_t arg);                                    // 0x1000df40
    virtual bool Command(int msg, intptr_t arg);               // 4
    // the other requests of Command (not written; our names)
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
