// Client.cpp - CClient, the game client of the multiplayer controllers ("Multiplayer.Client",
// Multiplayer.act 0x10001000-0x10002e20; no __FILE__ string: the file name is a reconstruction, the
// class name is attested by its Trace texts).  It wraps the game-service library's client
// (CreateGameClient, +0xC8), keeps the player list (8 SPlayerIds), the session description, three
// barriers and a queue of received user messages, and implements the library's callback interface.
// No /GS, no /EHsc: the EH frames in this range are the try/catch(...) blocks of the STL headers,
// which cl 13.10 compiles without /EHsc as well (docs/multiplayer.md, fourth pass).  The file transfer and
// the STL after 0x10002e20 are FileTransfer.cpp (fifth pass).
//
// Game view: this is the player's connection to a running multiplayer session.  The game reaches it
// through sRuntimeInstance::Message with an interface ID (players 0xAB0550BA, connection 0xAB0440BA,
// barriers 0xBAC27C49, messages 0x0E808149).  Slot 0 of m_Players is always the local player; the
// session host is the player with m_bMaster set.  Times are the library's session clock in
// milliseconds (GetTimeMs; GetTime returns seconds).
// User message types carried over the library's connection (OnReceive_UserMessage):
//   0x64  game data (queued for Receive/Peek; the MessageNet traffic goes this way through OnSend/OnData)
//   0x65  start of game (SStartInfo: start time = host clock + 5000 ms, a parameter, the player list)
//   0x66  barrier reached by the sender (payload: barrier id)
//   0x67  barrier released by the host (barrier id, release time = host clock + 1500 ms)
// Barriers are the synchronisation points of the session (3 of them): every player sends 0x66
// when it reaches one; when the host has heard it from all players it broadcasts 0x67, and each
// client keeps reporting the barrier as set until the release time has passed, so all machines
// continue at the same session time.
#include <map>
#include <string>
#include <vector>
#include <windows.h>                // CStabClientLock (HANDLE, WaitForSingleObject): also without STAB_ENABLED (R-09)
#define KERNEL_DEFER_OPERATORS      // operator new/delete after OnSend (below)
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "MultiplayerShared.h"
#include "MPStream.h"
#include "../Stability/Stability.h"
#define CLIENT_CLASSID      0xAB0330BA
#define CLIENT_MAX_PLAYERS  8
#define CLIENT_BARRIERS     3
#define MPERR_FAILED        (-1000)         // 0xfc18
#define MPERR_PARAM         (-1001)         // 0xfc17
#define MPERR_RANGE         (-1005)         // 0xfc13

// --- views of other TUs (FITTED: names) ---

// A player ID (0x20 bytes; the session-info TU, ctor 0x1000a790, Reset 0x1000a770; its destructor
// is empty and out of line, ICF-folded to 0x100085e0).
struct SPlayerId
{
    unsigned short m_nId;       // +0x00 the library's player id
    unsigned char m_nSlot;      // +0x02 index in the start-of-game player list (set by StartGame)
    char  m_Name[0x11];         // +0x03 player name
    int   m_nPing;              // +0x14 as reported by the library
    int   m_n18;                // +0x18
    int   m_bMaster;            // +0x1C this player hosts the session

    SPlayerId();
    ~SPlayerId();
    void Reset();
    void Serialize(CMPStream *s);                           // 0x1000a7b0
};

// The session description (0x1c0 bytes; the session-info TU).
class CSessionDesc
{
public:
    char m_Name[0x21];          // +0x00
    char m_Packed[0x80];        // +0x21
    char m_Data[0x1a8 - 0xa1];
    int  m_n1A8;                // +0x1A8
    int  m_n1AC;                // +0x1AC
    int  m_n1B0;                // +0x1B0
    int  m_n1B4;                // +0x1B4
    int  m_nState;              // +0x1B8
    int  m_n1BC;                // +0x1BC

    CSessionDesc();                                         // 0x1000abe0
    ~CSessionDesc();                                        // empty (0x100085e0)
    void Clear();                                           // 0x1000a9a0
    void Pack();                                            // 0x1000aa10
    void Unpack();                                          // 0x1000ab00
};

// The game-service library's client (FITTED: slot placeholders).
class IGSClient
{
public:
    virtual short Init();                                   // 0
    virtual short Uninit();                                 // 1
    virtual short Process();                                // 2
    virtual void vf03();
    virtual short Connect(int a, int b, int c, int d, bool lan, char *version);   // 4
    virtual short Disconnect();                             // 5
    virtual void vf06(); virtual void vf07(); virtual void vf08();
    virtual short SetCallback(void *callback);              // 9
    virtual short Send(unsigned char type, void *data, int size, int unreliable);   // 10
    virtual short SendTo(unsigned short to, unsigned char type, void *data, int size, int unreliable, int a);  // 11
    virtual short SendA(unsigned char type, void *data, int size, int unreliable, int a);  // 12
    virtual short SendB(unsigned char type, void *data, int size, int unreliable, int a);  // 13
    virtual short SendC(unsigned char type, void *data, int size, int unreliable, int a);  // 14
    virtual short SendD(unsigned char type, void *data, int size, int unreliable, int a);  // 15
    virtual short SendE(unsigned char type, void *data, int size, int unreliable, int a);  // 16
    virtual short Start();                                  // 17
    virtual short Close();                                  // 18
    virtual void vf19();
    virtual short GetTime(unsigned int *t);                 // 20
    virtual short SetStarted(int on);                       // 21
    virtual short SetSessionData(char *data);               // 22
    virtual short Kick(unsigned short id);                  // 23
    virtual void vf24(); virtual void vf25();
    virtual short Stop();                                   // 26
};

// The game-service library's bit stream (FITTED view; ctor 0x10038360, the destructor is an empty
// out-of-line function, ICF-folded to 0x100085e0).
class CGSBitStream
{
public:
    int   m_bRead;              // +0x00
    char *m_pBuffer;            // +0x04
    int   m_nMax;               // +0x08
    int   m_nSize;              // +0x0C

    CGSBitStream();
    ~CGSBitStream();
    void SetReadBuffer(char *buf, int size);                // 0x100381e0
    void SetWriteBuffer(char *buf, int size);               // 0x10038200
    bool ReadInt(unsigned int *v);                          // 0x10038510
    bool WriteInt(unsigned int v);                          // 0x10038420
    bool SerializeInt(int *v)
    {
        if (m_bRead)
            return ReadInt((unsigned int *)v);
        return WriteInt(*v);
    }
};

// The start-of-game message (FITTED: names): the start time, a parameter of StartGame and the
// player list.
struct SStartInfo
{
    unsigned int m_nTime;       // +0x00
    int   m_nParam;             // +0x04
    unsigned short m_nPlayers;  // +0x08
    SPlayerId m_Players[8];     // +0x0C
    SStartInfo() {}     // FITTED: an in-class constructor puts ??_H (0x10001000) first in the object
    void Serialize(CMPStream *s);                           // 0x10002350
};

short CreateGameClient(IGSClient **client);                 // 0x10037e90 (GameClient.cpp)
short ReleaseGameClient(IGSClient *client);                 // 0x100366d0

// --- the client ---

// A received user message (0x10 bytes), kept in a singly linked queue.
struct SClientMsg
{
    unsigned short m_nFrom;     // +0x00
    unsigned char m_nType;      // +0x02
    char  *m_pData;             // +0x04
    short  m_nSize;             // +0x08
    SClientMsg *m_pNext;        // +0x0C

    SClientMsg() { m_pData = 0; m_nSize = 0; m_nFrom = 0; m_nType = 0; m_pNext = 0; }
    ~SClientMsg();
};

// A barrier (0x2c bytes; see the file header).
struct SBarrier
{
    bool  m_bSet;               // +0x00 reached by this machine, waiting for the release
    bool  m_bTimed;             // +0x01 released, but held until m_nTime
    unsigned int m_nTime;       // +0x04 release time (session clock, ms)
    int   m_Sources[8];         // +0x08  players that set it
    int   m_nSources;           // +0x28

    SBarrier() { Clear(); }
    void Clear() { m_bSet = false; m_nSources = 0; m_bTimed = false; m_nTime = 0; }
};

// the interfaces (FITTED: names; the slot order is the vftables')
class IClientPlayers                                        // +0x18, ID 0xAB0550BA
{
public:
    virtual ~IClientPlayers() {}
    virtual int GetPlayerCount() = 0;                       // 1
    virtual int BeginPlayers(SPlayerId **first) = 0;        // 2
    virtual int NextPlayer(SPlayerId **p, int *it) = 0;     // 3
    virtual int EndPlayers(int it) = 0;                     // 4
    virtual SPlayerId *FindPlayer(int id) = 0;              // 5
    virtual SPlayerId *FindPlayerBySlot(short slot) = 0;    // 6
    virtual int GetMyId() = 0;                              // 7
    virtual int GetMySlot() = 0;                            // 8
    virtual int GetMasterId() = 0;                          // 9
    virtual int GetMasterSlot() = 0;                        // 10
    virtual int IsMaster() = 0;                             // 11
    virtual SPlayerId *GetMaster() = 0;                     // 12
    virtual SPlayerId *GetMe() = 0;                         // 13
    virtual CSessionDesc *GetSession() = 0;                 // 14
    virtual void UpdateSession() = 0;                       // 15
    virtual unsigned short GetIdBySlot(unsigned char slot) = 0;     // 16
    virtual unsigned char GetSlotById(unsigned short id) = 0;       // 17
    virtual bool Kick(int id) = 0;               // 18
    virtual bool KickSlot(unsigned char slot) = 0;          // 19
};

class IClientConnection                                     // +0x1C, ID 0xAB0440BA
{
public:
    virtual ~IClientConnection() {}
    virtual int Action(float dt) = 0;                       // 1
    virtual short Connect(int a, int b, int c, int d, int mode) = 0;    // 2
    virtual short Disconnect() = 0;                         // 3
    virtual int IsConnected() = 0;                          // 4
    virtual int IsJoined() = 0;                             // 5
    virtual void StartGame(int start, int param) = 0;       // 6
    virtual int IsChanged() = 0;                            // 7
    virtual void SetChanged(int changed) = 0;               // 8
    virtual void GetDisconnectReason(int *code, char *text) = 0;    // 9
    virtual unsigned int GetTimeMs() = 0;                   // 10
    virtual void *GetCallback() = 0;                        // 11
};

class IClientMessages                                       // +0x20, ID 0x0E808149
{
public:
    virtual ~IClientMessages() {}
    virtual int GetMessageCount() = 0;                      // 1 (0x10007910, ICF)
    virtual short SendMessage(unsigned char type, void *data, int size, unsigned short to, int flags) = 0;   // 2
    virtual short Receive(unsigned char *type, char **data, short *size, unsigned short *from, int flags) = 0;  // 3
    virtual short Send(void *data, int size, unsigned short to, int flags) = 0;    // 4
    virtual short Peek(char **data, short *size, unsigned short *from, int flags) = 0; // 5
};

// The game-service library's client callback (its vftable is the library's, 0x100518a8).
class IGSClientCallback                                     // +0x24
{
public:
    virtual float GetTime() = 0;                            // 0
    virtual int OnSend(void *data, int size, bool reliable, unsigned char to) = 0;  // 1
    virtual void OnData(char **data, int *size, unsigned char *slot) = 0;   // 2
};

class IClientEvents                                         // +0x28
{
public:
    virtual void OnConnect(unsigned short id, char *session, int c, int d, char *name, int a, unsigned char e) = 0; // 0
    virtual void OnReceive_NewPlayer(unsigned short id, char *name, int a) = 0;    // 1
    virtual void OnReceive_PlayerLeft(unsigned short id) = 0;               // 2
    virtual void OnReceive_NewMaster(unsigned short id) = 0;                // 3
    virtual void OnDisconnect() = 0;                        // 4
    virtual void OnReceive_UserMessage(unsigned short from, unsigned char type, void *data, short size) = 0;  // 5
    virtual void OnKicked(unsigned short id) = 0;           // 6
    virtual void OnReceive_SessionInfo(unsigned short ev, int a, char *data) = 0;   // 7
    virtual void vf08(int a) = 0;                           // 8 (empty: ret 4)
    virtual void SetReason(int reason) = 0;                 // 9
    virtual void vf10(int a, int b, int c) = 0;             // 10 (empty: ret 0xc)
    virtual void vf11(int a, int b, int c) = 0;             // 11 (empty: ret 0xc)
    virtual void vf12(int a) = 0;                           // 12 (empty: ret 4)
    virtual void OnReceive_PlayerPing(unsigned short id, int ping, int a) = 0;     // 13
    virtual void vf14() = 0;                                // 14 (empty: ret)
    virtual void OnStart() = 0;                             // 15
    virtual void vf16(int a) = 0;                           // 16 (empty: ret 4)
    virtual void vf17(int a, int b, int c) = 0;             // 17 (empty: ret 0xc)
};

class IClientBarriers                                       // +0x2C, ID 0xBAC27C49
{
public:
    virtual ~IClientBarriers() {}
    virtual short SetBarrier(int id) = 0;                   // 1
    virtual bool IsBarrierSet(int id) = 0;                  // 2
};

class CClient : public sRuntimeInstance, public IClientPlayers, public IClientConnection,
                public IClientMessages, public IGSClientCallback, public IClientEvents,
                public IClientBarriers
{
public:
    unsigned int m_nTime;       // +0x30 session clock (ms), refreshed every Action
    SClientMsg *m_pHead;        // +0x34 queue of received 0x64 messages
    SClientMsg *m_pTail;        // +0x38
    int         m_nMsgs;        // +0x3C
    char       *m_pBuffer;      // +0x40 the message handed to the library by OnData (freed on the next call)
    SBarrier    m_Barriers[CLIENT_BARRIERS];    // +0x44
    IGSClient  *m_pClient;      // +0xC8 the library client, 0 when disconnected
    SPlayerId   m_Players[CLIENT_MAX_PLAYERS];  // +0xCC [0] = this machine
    int         m_nPlayers;     // +0x1CC
    CSessionDesc m_Session;     // +0x1D0
    int         m_nStartParam;  // +0x390 the parameter of the last start-of-game message
    bool        m_bConnected;   // +0x394 (IsJoined reads this one ...
    bool        m_bJoined;      // +0x395  ... and IsConnected this one; the names are reconstructions)
    char        _pad396[2];
    int         m_bChanged;     // +0x398 "state changed" flag for the pages
    int         m_nReason;      // +0x39C disconnect reason (666 = none; see GetDisconnectReason)
    bool        m_bOwnMessenger;    // +0x3A0
    // stage 2 (MP-106): GetTickCount when this machine reached each barrier (0: not waiting)
    unsigned int m_nStabWaitStart[CLIENT_BARRIERS];

    CClient();
    virtual ~CClient();

    // sRuntimeInstance
    virtual unsigned int GetClassID() { return CLIENT_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == CLIENT_CLASSID || sVirtual::IsKindOf(classID); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();

    void Reset();
    int FindSlot(unsigned short slot);
    void AddMessage(unsigned short from, unsigned char type, void *data, short size);
    void OnStartGame(unsigned short from, unsigned char type, void *data, short size);
    void OnSetBarrier(unsigned short from, unsigned char type, void *data, short size);
    void OnDeleteBarrier(unsigned short from, unsigned char type, void *data, short size);
    void OnTimeout();
    bool StabBarrierExpired(int id);                        // MP-106 (stage 2)
    void StabBarrierDone(int id);
    int FindIndex(unsigned short id)
    {
        for (int i = 0; i < m_nPlayers; i++)
            if (m_Players[i].m_nId == id)
                return i;
        return -1;
    }

    // IClientPlayers
    virtual int GetPlayerCount();
    virtual int BeginPlayers(SPlayerId **first);
    virtual int NextPlayer(SPlayerId **p, int *it);
    virtual int EndPlayers(int it);
    virtual SPlayerId *FindPlayer(int id);
    virtual SPlayerId *FindPlayerBySlot(short slot);
    virtual int GetMyId();
    virtual int GetMySlot();
    virtual int GetMasterId();
    virtual int GetMasterSlot();
    virtual int IsMaster();
    virtual SPlayerId *GetMaster();
    virtual SPlayerId *GetMe();
    virtual CSessionDesc *GetSession();
    virtual void UpdateSession();
    virtual unsigned short GetIdBySlot(unsigned char slot);
    virtual unsigned char GetSlotById(unsigned short id);
    virtual bool Kick(int id);
    virtual bool KickSlot(unsigned char slot);

    // IClientConnection
    virtual int Action(float dt);
    virtual short Connect(int a, int b, int c, int d, int mode);
    virtual short Disconnect();
    virtual int IsConnected();
    virtual int IsJoined();
    virtual void StartGame(int start, int param);
    virtual int IsChanged();
    virtual void SetChanged(int changed);
    virtual void GetDisconnectReason(int *code, char *text);
    virtual unsigned int GetTimeMs();
    virtual void *GetCallback();

    // IClientMessages
    virtual int GetMessageCount() { return m_nMsgs; }      // FITTED name (0x10007910: ICF)
    virtual short SendMessage(unsigned char type, void *data, int size, unsigned short to, int flags);
    virtual short Receive(unsigned char *type, char **data, short *size, unsigned short *from, int flags);
    virtual short Send(void *data, int size, unsigned short to, int flags);
    virtual short Peek(char **data, short *size, unsigned short *from, int flags);

    // IGSClientCallback
    virtual float GetTime();
    virtual int OnSend(void *data, int size, bool reliable, unsigned char to);
    virtual void OnData(char **data, int *size, unsigned char *slot);

    // IClientEvents
    virtual void OnConnect(unsigned short id, char *session, int c, int d, char *name, int a, unsigned char e);
    virtual void OnReceive_NewPlayer(unsigned short id, char *name, int a);
    virtual void OnReceive_PlayerLeft(unsigned short id);
    virtual void OnReceive_NewMaster(unsigned short id);
    virtual void OnDisconnect();
    virtual void OnReceive_UserMessage(unsigned short from, unsigned char type, void *data, short size);
    virtual void OnKicked(unsigned short id);
    virtual void OnReceive_SessionInfo(unsigned short ev, int a, char *data);
    virtual void vf08(int a) {}                             // the empty callbacks (FITTED signatures:
    virtual void SetReason(int reason);
    virtual void vf10(int a, int b, int c) {}               // the argument bytes of the ICF survivors
    virtual void vf11(int a, int b, int c) {}               // 0x10025290 `ret 4`, 0x100092f0 `ret 0xc`,
    virtual void vf12(int a) {}                             // 0x100085e0 `ret`)
    virtual void OnReceive_PlayerPing(unsigned short id, int ping, int a);
    virtual void vf14() {}
    virtual void OnStart();
    virtual void vf16(int a) {}
    virtual void vf17(int a, int b, int c) {}

    // IClientBarriers
    virtual short SetBarrier(int id);
    virtual bool IsBarrierSet(int id);
};

class CClientClass : public CRuntimeProps
{
public:
    CClientClass() { ExportClass("Multiplayer.Client", "Multiplayer.Client", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return CLIENT_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == CLIENT_CLASSID || sAutoList::IsKindOf(classID); }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int);
};

CClientClass g_ClientClass;     // 0x10059210 (dynamic initializer 0x1004d780)

// --- stage 2 (windows.h comes with Stability.h) ---

// MP-107: during the MP load the master's worker thread runs Master::Action (library Process ->
// callbacks -> AddMessage, barrier sends) under the master's mutex, while the game thread may use
// the same client as MessageNet's transport (OnData / Receive / OnSend) without it.  The entry points
// that touch the message queue or the library take the mutex (Win32 mutexes are recursive for their
// owner, so the worker's own calls from inside Action pass).  No worker: no mutex, nothing changes.
class CStabClientLock
{
public:
    CStabClientLock() : m_h(0)
    {
        if (!StabOn())
            return;
        m_h = StabMasterMutex();
        if (m_h) {
            DWORD r = WaitForSingleObject((HANDLE)m_h, INFINITE);
            if (r != WAIT_OBJECT_0 && r != WAIT_ABANDONED)      // not owned (a closed handle): no lock
                m_h = 0;
        }
    }
    ~CStabClientLock() { if (m_h) ReleaseMutex((HANDLE)m_h); }
private:
    void *m_h;
};

// MP-106 / SH3B-42: how long a barrier may hold this machine before the client gives up the way a
// lost connection does (OnDisconnect: Action then disconnects, reason 5).  Barrier 0 is the start
// handshake (every machine sets it right after the 0x65 start message; seconds), barrier 1 the end of
// the load (the slowest machine's loading time).  Waits longer than STAB_BARRIER_LOG are logged.
#define STAB_BARRIER0_LIMIT     120000u
#define STAB_BARRIER_LIMIT      900000u
#define STAB_BARRIER_LOG        30000u

// The functions are defined in address order (twenty-first pass): the original emits every
// CClient member at its place in the file, so none of them is an in-class body but GetClassID,
// IsKindOf (vftable-only: after the constructor) and the ICF-folded empty callbacks.

// Interface query: the engine message with an interface ID returns that interface of the client.
// FUNCTION: MULTIPLAYER 0x10001030
int CClient::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case 0xAB0550BA:
        return (int)static_cast<IClientPlayers *>(this);
    case 0xAB0440BA:
        return (int)static_cast<IClientConnection *>(this);
    case 0xBAC27C49:
        return (int)static_cast<IClientBarriers *>(this);
    case 0x0E808149:
        return (int)static_cast<IClientMessages *>(this);
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10001080
sRuntimeClass *CClient::GetRuntimeClass()
{
    return &g_ClientClass;
}

// FUNCTION: MULTIPLAYER 0x10001090
int CClient::GetPlayerCount()
{
    return m_nPlayers;
}

// FUNCTION: MULTIPLAYER 0x100010a0
int CClient::NextPlayer(SPlayerId **p, int *it)
{
    if (*it >= 0 && *it < m_nPlayers) {
        *p = &m_Players[*it];
        (*it)++;
        return 1;
    }
    *p = 0;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100010e0
int CClient::GetMyId()
{
    return m_Players[0].m_nId;
}

// FUNCTION: MULTIPLAYER 0x100010f0
int CClient::GetMySlot()
{
    return m_Players[0].m_nSlot;
}

// FUNCTION: MULTIPLAYER 0x10001100
int CClient::GetMasterId()
{
    SPlayerId *m = GetMaster();
    if (!m)
        return -1;
    return m->m_nId;
}

// FUNCTION: MULTIPLAYER 0x10001120
int CClient::GetMasterSlot()
{
    SPlayerId *m = GetMaster();
    if (!m)
        return -1;
    return m->m_nSlot;
}

// FUNCTION: MULTIPLAYER 0x10001140
int CClient::IsMaster()
{
    return m_Players[0].m_bMaster;
}

// FUNCTION: MULTIPLAYER 0x10001150
SPlayerId *CClient::GetMaster()
{
    for (int i = 0; i < m_nPlayers; i++)
        if (m_Players[i].m_bMaster)
            return &m_Players[i];
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10001180
SPlayerId *CClient::GetMe()
{
    return &m_Players[0];
}

// FUNCTION: MULTIPLAYER 0x10001190
CSessionDesc *CClient::GetSession()
{
    return &m_Session;
}

// FUNCTION: MULTIPLAYER 0x100011a0
void CClient::UpdateSession()
{
    m_Session.Pack();
    m_pClient->SetSessionData(m_Session.m_Packed);
}

// FUNCTION: MULTIPLAYER 0x100011d0
unsigned short CClient::GetIdBySlot(unsigned char slot)
{
    for (int i = 0; i < m_nPlayers; i++)
        if (m_Players[i].m_nSlot == slot)
            return m_Players[i].m_nId;
    return 0xffff;
}

// FUNCTION: MULTIPLAYER 0x10001220
unsigned char CClient::GetSlotById(unsigned short id)
{
    for (int i = 0; i < m_nPlayers; i++)
        if (m_Players[i].m_nId == id)
            return m_Players[i].m_nSlot;
    return 0xff;
}

// FUNCTION: MULTIPLAYER 0x10001270
bool CClient::KickSlot(unsigned char slot)
{
    if (!IsMaster())
        return false;
    if (!m_bConnected)
        return false;
    return Kick(GetIdBySlot(slot));
}

// Sends a user message through the library.  flags: exactly one of 0x20 (reliable) and 0x40
// (unreliable); then the addressing, by the library client's slots (GameService/Source/GameClient.h):
// 1 the server, 2 the player `to`, 8 the ready players, 4 the waiting players, 4|0x10 the new
// players, 0x10 everyone, none of these the other players (SendA..SendE are view names).
// FUNCTION: MULTIPLAYER 0x100012b0
short CClient::SendMessage(unsigned char type, void *data, int size, unsigned short to, int flags)
{
    CStabClientLock lock;   // MP-107: the library send, from the game thread while the worker runs
    if (!m_pClient)
        return MPERR_FAILED;
    int reliable = (flags & 0x20) == 0x20;
    int unreliable = (flags & 0x40) == 0x40;
    if (!(reliable ^ unreliable)) {
        Trace("CClient: SendMessage(): Exit due to invalid parameters");
        return MPERR_PARAM;
    }
    int u = !reliable;
    if (flags & 1)
        return m_pClient->Send(type, data, size, u);
    if (flags & 2)
        return m_pClient->SendTo(to, type, data, size, u, 0);
    if (flags & 8)
        return m_pClient->SendE(type, data, size, u, 0);
    if (flags & 4) {
        if (flags & 0x10)
            return m_pClient->SendD(type, data, size, u, 0);
        return m_pClient->SendC(type, data, size, u, 0);
    }
    if (flags & 0x10)
        return m_pClient->SendB(type, data, size, u, 0);
    return m_pClient->SendA(type, data, size, u, 0);
}

// FUNCTION: MULTIPLAYER 0x100013b0
short CClient::Send(void *data, int size, unsigned short to, int flags)
{
    return SendMessage(0x64, data, size, to, flags);
}

// FUNCTION: MULTIPLAYER 0x100013d0
short CClient::Peek(char **data, short *size, unsigned short *from, int flags)
{
    unsigned char type = 0x64;
    return Receive(&type, data, size, from, flags & ~0x80);
}

// FUNCTION: MULTIPLAYER 0x10001400
float CClient::GetTime()
{
    return GetTimeMs() * 0.001f;
}

// FUNCTION: MULTIPLAYER 0x10001430
inline void *CClient::GetCallback()
{
    return static_cast<IGSClientCallback *>(this);
}

// The messenger's network hook: MessageNet hands its outgoing packets here (to = a player slot, 0xff
// = everyone) and they travel as 0x64 user messages; OnData gives it the next received one.
// FUNCTION: MULTIPLAYER 0x10001440
int CClient::OnSend(void *data, int size, bool reliable, unsigned char to)
{
    int flags = reliable ? 0x20 : 0x40;
    if (to == 0xff)
        return Send(data, size, 0, flags);
    return Send(data, size, GetIdBySlot(to), flags | 2);
}

// The engine's operator new/delete are defined here (KERNEL_DEFER_OPERATORS above): the original
// emits them after OnSend (0x100014b0 operator new and new[], ICF; 0x100014d0 operator delete).
// FITTED: the include point (a layout device; the original may have had them from another header).
#include "../Kernel/EngOperators.h"
// FUNCTION: MULTIPLAYER 0x100014b0
// operator new[] (??_U, EngOperators.h)
// FUNCTION: MULTIPLAYER 0x100014d0
// operator delete (EngOperators.h)

// FUNCTION: MULTIPLAYER 0x100014e0
int CClient::FindSlot(unsigned short slot)
{
    for (int i = 0; i < m_nPlayers; i++)
        if (m_Players[i].m_nSlot == slot)
            return i;
    return -1;
}

// FUNCTION: MULTIPLAYER 0x10001520
void CClient::Reset()
{
    Disconnect();
    m_nPlayers = 1;
    m_Players[0].Reset();
    m_Session.Clear();
    m_bConnected = false;
    m_bJoined = false;
    m_bChanged = 1;
    m_nReason = 666;
}

// FUNCTION: MULTIPLAYER 0x10001570
int CClient::IsConnected()
{
    return m_pClient && m_bJoined ? 1 : 0;
}

// FUNCTION: MULTIPLAYER 0x10001590
int CClient::IsJoined()
{
    return m_pClient && m_bConnected ? 1 : 0;
}

// FUNCTION: MULTIPLAYER 0x100015b0
int CClient::IsChanged()
{
    return m_bChanged;
}

// FUNCTION: MULTIPLAYER 0x100015c0
void CClient::SetChanged(int changed)
{
    m_bChanged = changed;
}

// Text and code of the reason the session was lost (the reason numbers come from the library via
// SetReason, 5 is also set by Action when the connection drops; 666 = no reason, returned as is,
// any other code is returned with bit 31 set).
// FUNCTION: MULTIPLAYER 0x100015d0
void CClient::GetDisconnectReason(int *code, char *text)
{
    if (text) {
        switch (m_nReason) {
        case 1:
            strcpy(text, "Unknown reason");
            break;
        case 2:
            strcpy(text, "Sesion locked");
            break;
        case 3:
            strcpy(text, "Not allowed");
            break;
        case 4:
            strcpy(text, "You were kicked");
            break;
        case 5:
            strcpy(text, "The server was closed");
            break;
        case 6:
            strcpy(text, "The maximum number of players was reached");
            break;
        case 7:
            strcpy(text, "Wrong password");
            break;
        case 8:
            strcpy(text, "Wrong game version");
            break;
        case 9:
            strcpy(text, "The game has ended");
            break;
        case 10:
            strcpy(text, "Invalid result");
            break;
        default:
            text[0] = 0;
            break;
        }
    }
    if (code) {
        if (m_nReason == 666)
            *code = m_nReason;
        else
            *code = m_nReason | 0x80000000;
    }
}

// FUNCTION: MULTIPLAYER 0x10001800
unsigned int CClient::GetTimeMs()
{
    return m_nTime;
}

// FUNCTION: MULTIPLAYER 0x10001810
void CClient::OnConnect(unsigned short id, char *session, int c, int d, char *name, int a, unsigned char e)
{
    m_Players[0].m_nId = id;
    STAB_SEL(StabCopy(m_Players[0].m_Name, name, sizeof m_Players[0].m_Name), strcpy(m_Players[0].m_Name, name));    // MP-117
    STAB_SEL(StabCopy(m_Session.m_Name, session, sizeof m_Session.m_Name), strcpy(m_Session.m_Name, session));    // MP-117
    m_Session.Unpack();
    m_Session.m_n1A8 = c;
    m_Session.m_n1AC = d;
    m_Session.m_n1B0 = e;
    m_bChanged = 1;
}

// FUNCTION: MULTIPLAYER 0x10001890
void CClient::OnReceive_NewPlayer(unsigned short id, char *name, int a)
{
    if (m_nPlayers >= CLIENT_MAX_PLAYERS) {
        Trace("CClient::OnReceive_NewPlayer(): too many players!");
        return;
    }
    m_Players[m_nPlayers].Reset();
    m_Players[m_nPlayers].m_nId = id;
    STAB_SEL(StabCopy(m_Players[m_nPlayers].m_Name, name, sizeof m_Players[m_nPlayers].m_Name), strcpy(m_Players[m_nPlayers].m_Name, name));    // MP-117
    m_Players[m_nPlayers].m_n18 = 0;
    m_nPlayers++;
    m_bChanged = 1;
}

// A player left: if it was the host, this client disconnects too (no host migration here); the
// player is removed from every barrier's source list and from the player array.
// FUNCTION: MULTIPLAYER 0x10001920
void CClient::OnReceive_PlayerLeft(unsigned short id)
{
    int i = FindIndex(id);
    if (i < 0) {
        Trace("CCLient::OnReceive_PlayerLeft(): Invalid player ID");
        return;
    }
    if (i == 0) {
        Trace("CClient::OnReceive_PlayerLeft(): It seems I left the game!");
        return;
    }
    if (m_Players[i].m_bMaster)
        { STAB_ORIG(Disconnect()) STAB_DO(m_bConnected = false) }   // MP-101: not from inside the library callback; Action disconnects after Process.  A3-SIDE-01: the reason is left alone, so Action sets 5 ("Server closed", string 3085) as 1.4b did after its Disconnect here
    for (int b = 0; b < CLIENT_BARRIERS; b++) {
        if (m_Barriers[b].m_bSet) {
            for (int k = 0; k < m_Barriers[b].m_nSources; k++) {
                if (m_Barriers[b].m_Sources[k] == m_Players[i].m_nId) {
                    m_Barriers[b].m_nSources--;
                    m_Barriers[b].m_Sources[k] = m_Barriers[b].m_Sources[m_Barriers[b].m_nSources];
                    break;
                }
            }
        }
    }
    for (int j = i + 1; j < m_nPlayers; j++)
        m_Players[j - 1] = m_Players[j];
    m_nPlayers--;
    m_bChanged = 1;
}

// FUNCTION: MULTIPLAYER 0x10001a70
void CClient::OnReceive_NewMaster(unsigned short id)
{
    for (int k = 0; k < m_nPlayers; k++)
        m_Players[k].m_bMaster = 0;
    int i = FindIndex(id);
    if (i < 0) {
        Trace("CCLient::OnReceive_NewMaster(): Invalid player ID");
        return;
    }
    m_Players[i].m_bMaster = 1;
    m_bChanged = 1;
}

// FUNCTION: MULTIPLAYER 0x10001b20
void CClient::OnDisconnect()
{
    m_bConnected = false;
    m_bChanged = 1;
}

// FUNCTION: MULTIPLAYER 0x10001b40
void CClient::OnKicked(unsigned short id)
{
    OnReceive_PlayerLeft(id);
    m_bChanged = 1;
}

// FUNCTION: MULTIPLAYER 0x10001b60
void CClient::OnReceive_SessionInfo(unsigned short event, int a, char *data)
{
    int ev = event;
    if (ev < 0 || ev > 2)
        Trace("CClient::OnReceive_SessionInfo(): Unknown nInfoEvent (%d)", ev);
    STAB_SEL(StabCopy(m_Session.m_Packed, data, sizeof m_Session.m_Packed), strcpy(m_Session.m_Packed, data));    // MP-117
    m_Session.Unpack();
    m_bChanged = 1;
}

// FUNCTION: MULTIPLAYER 0x10001bc0
void CClient::SetReason(int reason)
{
    m_nReason = reason;
}

// (as in the original: an unknown id is only traced, and the store then goes to index -1)
// FUNCTION: MULTIPLAYER 0x10001bd0
void CClient::OnReceive_PlayerPing(unsigned short id, int ping, int a)
{
    int i = FindIndex(id);
    if (i < 0)
        Trace("CClient::OnReceive_PlayerPing(): player not found.");
    STAB_RET(i < 0) m_Players[i].m_nPing = ping;    // MP-105
    m_bChanged = 1;
}

// FUNCTION: MULTIPLAYER 0x10001c40
void CClient::OnStart()
{
    m_Session.m_nState = 0;
}

// The interfaces' ??_G (0x10001c50 IClientBarriers, 0x10001c70 IClientPlayers, 0x10001c90
// IClientConnection, 0x10001cb0 IClientMessages) are byte-identical but for the vftable: not
// annotated (sh3match cannot tell them apart; they are spliced from the blob).

// FUNCTION: MULTIPLAYER 0x10001cd0
// CClientClass::GetClassID (ICF with CClient::GetClassID)

// FUNCTION: MULTIPLAYER 0x10001ce0
// CClientClass::IsKindOf

// 16-bit value in network (big-endian) byte order.
// FUNCTION: MULTIPLAYER 0x10001d10
bool CMPStream::SerializeShort(short *v)
{
    if (writing) {
        short x = *v;
        if (!Check(2))
            return false;
        unsigned char *p = buffer + pos;
        p[0] = ((unsigned char *)&x)[1];
        p[1] = ((unsigned char *)&x)[0];
        pos += 2;
        return true;
    }
    if (!Check(2))
        return false;
    short x = *(short *)(buffer + pos);
    ((unsigned char *)v)[1] = ((unsigned char *)&x)[0];
    ((unsigned char *)v)[0] = ((unsigned char *)&x)[1];
    pos += 2;
    return true;
}

// Player iteration: the iterator is a heap int (the next index, starting after slot 0, which is
// returned as `first`); EndPlayers frees it.
// FUNCTION: MULTIPLAYER 0x10001d90
int CClient::BeginPlayers(SPlayerId **first)
{
    int *it = new int;
    if (!it)
        return -1;
    *it = 1;
    *first = m_Players;
    return (int)it;
}

// FUNCTION: MULTIPLAYER 0x10001dd0
int CClient::EndPlayers(int it)
{
    if (it == -1)
        return 0;
    delete (int *)it;
    return 1;
}

// FUNCTION: MULTIPLAYER 0x10001df0
SPlayerId *CClient::FindPlayerBySlot(short slot)
{
    int i = FindSlot(slot);
    if (i < 0)
        return 0;
    return &m_Players[i];
}

// FUNCTION: MULTIPLAYER 0x10001e20
SPlayerId *CClient::FindPlayer(int id)
{
    int i = FindIndex(id);
    if (i < 0)
        return 0;
    return &m_Players[i];
}

// FUNCTION: MULTIPLAYER 0x10001e70
bool CClient::Kick(int id)
{
    if (!IsMaster())
        return false;
    if (!m_bConnected)
        return false;
    return m_pClient->Kick(id) >= 0;
}

// Flags: 0x80 any type, 0x200 return a copy (the message keeps its data), 0x100 leave the message
// queued (twenty-seventh pass, logic fix: the original tests `test ch, 2` / `test ch, 1`, i.e. 0x200 and
// 0x100; this file had 2 and 1).  FITTED: the search loop's `goto found` form and the `next` local.
// FUNCTION: MULTIPLAYER 0x10001eb0
short CClient::Receive(unsigned char *type, char **data, short *size, unsigned short *from, int flags)
{
    CStabClientLock lock;   // MP-107: the queue, from the game thread (MessageNet transport) while the worker runs
    SClientMsg *prev = 0;
    SClientMsg *m = m_pHead;
    while (m) {
        if ((flags & 0x80) == 0x80 || m->m_nType == *type)
            goto found;
        prev = m;
        m = m->m_pNext;
    }
    return MPERR_FAILED;
found:
    *type = m->m_nType;
    *size = m->m_nSize;
    *from = m->m_nFrom;
    if (m->m_nSize == 0)
        *data = 0;
    else if (flags & 0x200) {
        *data = new char[m->m_nSize];
        memcpy(*data, m->m_pData, m->m_nSize);
    } else
        *data = m->m_pData;
    if (!(flags & 0x100)) {
        if (m->m_pData && (flags & 0x200))
            delete m->m_pData;
        m->m_pData = 0;
        SClientMsg *next = m->m_pNext;
        if (!prev) {
            m_pHead = next;
            if (!next)
                m_pTail = 0;
        } else {
            prev->m_pNext = next;
            if (!next)
                m_pTail = prev;
        }
        m->m_pNext = 0;
        delete m;
        m_nMsgs--;
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10001fd0
void CClient::OnData(char **data, int *size, unsigned char *slot)
{
    CStabClientLock lock;   // MP-107 (the queue and the player list)
    if (m_pBuffer) {
        delete m_pBuffer;
        m_pBuffer = 0;
    }
    unsigned short from;
    short sz;
    Peek(&m_pBuffer, &sz, &from, 0);
    *size = sz;
    *data = m_pBuffer;
    *slot = GetSlotById(from);
}

// True while the barrier holds this machine: reached and not yet released, or released with a
// release time still in the future.
// FUNCTION: MULTIPLAYER 0x10002040
bool CClient::IsBarrierSet(int id)
{
    if (id < 0 || id >= CLIENT_BARRIERS || !m_bConnected)
        return false;
    SBarrier *b = &m_Barriers[id];
    STAB_RETV(StabBarrierExpired(id), false)    // MP-106 / SH3B-42: a wait past the limit ends as a lost connection
    if (b->m_bSet)
        return true;
    if (b->m_bTimed) {
        if (b->m_nTime > GetTimeMs())
            return true;
        b->Clear();
    }
    STAB_DO(StabBarrierDone(id))    // MP-106: log a long wait
    return false;
}

// MP-106 / SH3B-42: the barrier has held this machine longer than its limit (a peer that stays
// connected but never reaches it, a host that never hears its own 0x66, a session clock that never
// passes the release time): the client then behaves as when the library reports a lost connection
// (OnDisconnect), so the next Action disconnects with reason 5 and every wait loop ends, as in the
// original when the host drops during the load.  The peers lose this player the usual way.
bool CClient::StabBarrierExpired(int id)
{
    unsigned int start = m_nStabWaitStart[id];
    if (!start || (!m_Barriers[id].m_bSet && !m_Barriers[id].m_bTimed))
        return false;
    unsigned int waited = GetTickCount() - start;
    if (waited <= (id == 0 ? STAB_BARRIER0_LIMIT : STAB_BARRIER_LIMIT))
        return false;
    StabMpLog("MP-106: barrier %d still set after %u ms (set %d, held %d, sources %d of %d players, clock %u, release %u): leaving the session",
              id, waited, (int)m_Barriers[id].m_bSet, (int)m_Barriers[id].m_bTimed, m_Barriers[id].m_nSources, m_nPlayers,
              GetTimeMs(), m_Barriers[id].m_nTime);
    m_nStabWaitStart[id] = 0;
    m_bConnected = false;
    m_bChanged = 1;
    return true;
}

void CClient::StabBarrierDone(int id)
{
    unsigned int start = m_nStabWaitStart[id];
    if (!start)
        return;
    m_nStabWaitStart[id] = 0;
    unsigned int waited = GetTickCount() - start;
    if (waited > STAB_BARRIER_LOG)
        StabMpLog("MP-106: barrier %d released after %u ms", id, waited);
}

// Creates the library client and connects it to a game server, announcing the game version
// "SH3PC1.4": a = server address, b = port, c = player name, d = password/key (GameClient.h's
// Connect; the pages pass host, port, user, password).  Then the server clock sync is started
// (view slot "Start" = the library's StartTime).
// (mode 1 sets the library's flag argument; its meaning is not established.)
// FUNCTION: MULTIPLAYER 0x100020a0
short CClient::Connect(int a, int b, int c, int d, int mode)
{
    Reset();
    short r = CreateGameClient(&m_pClient);
    if (r < 0) {
        m_pClient = 0;
        goto fail;
    }
    r = m_pClient->SetCallback(static_cast<IClientEvents *>(this));
    if (r < 0)
        goto fail;
    r = m_pClient->Init();
    if (r < 0)
        goto fail;
    r = m_pClient->Connect(c, a, b, d, mode == 1, "SH3PC1.4");
    if (r < 0)
        goto fail;
    r = m_pClient->Start();
    if (r < 0)
        goto fail;
    m_bConnected = true;
    m_bJoined = true;
    m_bChanged = 1;
    if (!MsgNet::GetDefaultMessenger()) {
        Trace("CClient: Connect(): Error. Cannot get a pointer to the messenger.");
        r = MPERR_FAILED;
        goto fail;
    }
    return 0;
fail:
    Disconnect();
    m_bChanged = 1;
    return r;
}

// FUNCTION: MULTIPLAYER 0x10002190
short CClient::Disconnect()
{
    if (m_pClient) {
        m_pClient->Close();
        m_pClient->Disconnect();
        m_pClient->Uninit();
        ReleaseGameClient(m_pClient);
        m_pClient = 0;
    }
    if (m_pHead) {
        SClientMsg *m = m_pHead;
        while (m) {
            SClientMsg *cur = m;
            m = cur->m_pNext;
            cur->m_pNext = 0;
            delete cur;
        }
        m_pHead = 0;
    }
    m_nMsgs = 0;
    m_pTail = 0;
    m_bConnected = false;
    m_bJoined = false;
    m_nTime = 0;
    m_bChanged = 1;
    for (int i = 0; i < CLIENT_BARRIERS; i++)
        { m_Barriers[i].Clear(); m_nStabWaitStart[i] = 0; }    // (MP-106: no wait in progress)
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10002250
void CClient::AddMessage(unsigned short from, unsigned char type, void *data, short size)
{
    CStabClientLock lock;   // MP-107
    if (!m_pTail) {
        m_pHead = new SClientMsg;
        m_pTail = m_pHead;
    } else {
        m_pTail->m_pNext = new SClientMsg;
        m_pTail = m_pTail->m_pNext;
    }
    m_pTail->m_nType = type;
    m_pTail->m_nFrom = from;
    m_pTail->m_nSize = size;
    if (size) {
        m_pTail->m_pData = new char[size];
        memcpy(m_pTail->m_pData, data, size);
    }
    m_nMsgs++;
    // MP-118: nothing caps the queue (a cap would drop game messages that are consumed after the load);
    // log its growth at 4096, 8192, 16384, ... queued messages
    STAB_DO(if (m_nMsgs >= 4096 && (m_nMsgs & (m_nMsgs - 1)) == 0) StabMpLog("MP-118: %d received game messages queued (the messenger does not read the client)", m_nMsgs))
}

// FUNCTION: MULTIPLAYER 0x10002320
SClientMsg::~SClientMsg()
{
    if (m_pData)
        delete m_pData;
    if (m_pNext)
        delete m_pNext;
}

// FUNCTION: MULTIPLAYER 0x10002350
void SStartInfo::Serialize(CMPStream *s)
{
    s->SerializeInt((int *)&m_nTime);
    s->SerializeInt(&m_nParam);
    s->SerializeShort((short *)&m_nPlayers); STAB_DO(if (m_nPlayers > 8) { s->error = true; return; })    // MP-102
    for (int i = 0; i < m_nPlayers; i++)
        m_Players[i].Serialize(s);
}

// FUNCTION: MULTIPLAYER 0x100023d0
CClient::CClient() : sRuntimeInstance(0)
{
    m_pClient = 0;
    m_pHead = 0;
    m_pTail = 0;
    m_nMsgs = 0;
    m_pBuffer = 0;
    Reset();
    m_bOwnMessenger = true;
}

// FUNCTION: MULTIPLAYER 0x100024b0
// adjustor thunk of ??_GCClient (IClientPlayers)

// FUNCTION: MULTIPLAYER 0x100024c0
// adjustor thunk of ??_GCClient (IClientConnection)

// FUNCTION: MULTIPLAYER 0x100024d0
// adjustor thunk of ??_GCClient (IClientMessages)

// FUNCTION: MULTIPLAYER 0x100024e0
// adjustor thunk of ??_GCClient (IClientBarriers)

// FUNCTION: MULTIPLAYER 0x100024f0
// CClient::IsKindOf (in-class)

// FUNCTION: MULTIPLAYER 0x10002520
CClient::~CClient()
{
    Disconnect();
    if (m_pBuffer) {
        delete m_pBuffer;
        m_pBuffer = 0;
    }
    if (m_bOwnMessenger) {
        MsgNet::IMessenger *m = MsgNet::GetDefaultMessenger();
        if (m) {
            int cb = m->vf11();
            if (cb == (int)GetCallback())
                m->vf10(0);
        }
    }
}

// This machine reached barrier `id`: mark it and tell everyone (0x66, reliable).
// FUNCTION: MULTIPLAYER 0x10002600
short CClient::SetBarrier(int id)
{
    if (id < 0 || id >= CLIENT_BARRIERS)
        return MPERR_RANGE;
    CGSBitStream bs;
    char buf[0x400];
    bs.SetWriteBuffer(buf, sizeof(buf));
    int v = id;
    bs.SerializeInt(&v);
    m_Barriers[id].m_bSet = true;
    STAB_DO(m_nStabWaitStart[id] = GetTickCount() | 1)    // MP-106: the wait starts (0 = none)
    return SendMessage(0x66, buf, bs.m_nSize, 0, 0x30);
}

// Host side: start (or with start == 0 stop) the game.  Numbers the players' slots in list order,
// sends the start-of-game message 0x65 with a start time 5 s ahead, and locks the session against
// new players (view slot "SetStarted" = the library's LockSession).  Stop = the library's StopGame.
// FUNCTION: MULTIPLAYER 0x100026b0
void CClient::StartGame(int start, int param)
{
    if (!m_pClient)
        return;
    if (!start) {
        m_pClient->Stop();
        m_bChanged = 1;
        return;
    }
    char buf[0x400];
    CMPStream s(buf, sizeof(buf), true);
    SStartInfo info;
    info.m_nTime = GetTimeMs();
    if (info.m_nTime != (unsigned int)-1)
        info.m_nTime += 5000;
    info.m_nParam = param;
    info.m_nPlayers = (unsigned short)m_nPlayers;
    for (int i = 0; i < m_nPlayers; i++) {
        m_Players[i].m_nSlot = i;
        info.m_Players[i] = m_Players[i];
    }
    info.Serialize(&s);
    if (s.error) {
        Trace("CClient: StartGame: Error while serializing the data");
        return;
    }
    SendMessage(0x65, buf, s.pos, 0, 0x30);
    m_pClient->SetStarted(1);
    m_bChanged = 1;
}

// Every machine: takes the start time, the parameter and the host's player list (keeping the local
// player in slot 0) and sets the session state to 1 (starting).
// FUNCTION: MULTIPLAYER 0x10002840
void CClient::OnStartGame(unsigned short from, unsigned char type, void *data, short size)
{
    if (size > 0x400) {
        Trace("CClient: OR_StartGame: received buffer too big.");
        return;
    }
    CMPStream s(data, size, false);
    SStartInfo info;
    info.Serialize(&s);
    if (s.error) {
        Trace("CClient: OR_StartGame: Error while deserializing the incoming data.");
        return;
    }
    m_Session.m_n1BC = info.m_nTime;
    m_nStartParam = info.m_nParam;
    m_nPlayers = info.m_nPlayers;
    SPlayerId me = m_Players[0];
    int k = 1;
    for (int i = 0; i < m_nPlayers; i++) {
        if (me.m_nId == info.m_Players[i].m_nId)
            m_Players[0] = info.m_Players[i];
        else
            m_Players[STAB_SEL(StabClamp(k++, 0, CLIENT_MAX_PLAYERS - 1), k++)] = info.m_Players[i];    // MP-102: k stays inside m_Players
    }
    m_Session.m_nState = 1;
    m_bChanged = 1;
}

// Host only, every frame and on each 0x66: a barrier every player has reached is released (0x67)
// for 1.5 s from now.  (Nothing here stops a repeat while the host's own flag is still set; whether
// the host receives its own 0x67 is decided by the library.)
// FUNCTION: MULTIPLAYER 0x100029b0
void CClient::OnTimeout()
{
    if (!m_Players[0].m_bMaster)
        return;
    for (int i = 0; i < CLIENT_BARRIERS; i++) {
        if (m_Barriers[i].m_bSet && m_Barriers[i].m_nSources >= m_nPlayers) {
            unsigned int t = GetTimeMs() + 1500;
            CGSBitStream bs;
            char buf[0x400];
            bs.SetWriteBuffer(buf, sizeof(buf));
            bs.SerializeInt(&i);
            bs.SerializeInt((int *)&t);
            SendMessage(0x67, buf, bs.m_nSize, 0, 0x30);
        }
    }
}

// FUNCTION: MULTIPLAYER 0x10002ab0
void CClient::OnSetBarrier(unsigned short from, unsigned char type, void *data, short size)
{
    CGSBitStream bs;
    bs.SetReadBuffer((char *)data, size);
    unsigned int id;
    if (!bs.SerializeInt((int *)&id)) {
        Trace("CClient: _OR_SetBarrier: invalid message body.");
        return;
    }
    if (id >= CLIENT_BARRIERS) {
        Trace("CClient: __OR_SetBarrier: invalid barrier ID received (%d).", id);
        return;
    }
    m_Barriers[id].m_bSet = true;
    for (int k = 0; k < m_Barriers[id].m_nSources; k++) {
        if (m_Barriers[id].m_Sources[k] == from) {
            Trace("CClient: __OR_SetBarrier: source (%d) has already set this barrier (%u).", from, id);
            return;
        }
    }
    STAB_RET(m_Barriers[id].m_nSources >= 8) m_Barriers[id].m_Sources[m_Barriers[id].m_nSources] = from;    // MP-116
    m_Barriers[id].m_nSources++;
    OnTimeout();
}

// FUNCTION: MULTIPLAYER 0x10002bd0
void CClient::OnDeleteBarrier(unsigned short from, unsigned char type, void *data, short size)
{
    CGSBitStream bs;
    bs.SetReadBuffer((char *)data, size);
    unsigned int id;
    unsigned int t;
    bool idok = false, ok = (idok = bs.SerializeInt((int *)&id)) && bs.SerializeInt((int *)&t);    // (MP-104: idok)
    if (!ok) {
        Trace("CClient: _OR_DeleteBarrier: invalid message body.");
        if (STAB_SEL(idok && id < CLIENT_BARRIERS, true)) m_Barriers[id].Clear();    // MP-104: Clear only a read, in-range id (1.4b 0x10002c44 clears whatever id holds)
        return;
    }
    if (id >= CLIENT_BARRIERS) {
        Trace("CClient: __OR_DeleteBarrier: invalid barrier ID received (%u).", id);
        return;
    }
    m_Barriers[id].m_bSet = false;
    m_Barriers[id].m_nTime = t;
    m_Barriers[id].m_bTimed = true;
}

// FUNCTION: MULTIPLAYER 0x10002ce0
sRuntimeInstance *CClientClass::CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
{
    return new CClient;
}

// FUNCTION: MULTIPLAYER 0x10002d10
// ??_GCClient

// Per-frame update: process the library's traffic, detect a lost connection (reason 5, "The
// server was closed", unless one was given), refresh the session clock, release barriers.
// FUNCTION: MULTIPLAYER 0x10002d30
int CClient::Action(float dt)
{
    if (m_pClient) {
        m_pClient->Process();
        if (!m_bConnected) {
            if (m_nReason == 666)      // (A3-SIDE-01: MP-101's -666 parking is gone; it ended the session with 666 = no message box)
                m_nReason = 5;
            Disconnect();
            return 0;
        }
        unsigned int t;
        m_nTime = m_pClient->GetTime(&t) < 0 ? 0 : t;
        OnTimeout();
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10002db0
void CClient::OnReceive_UserMessage(unsigned short from, unsigned char type, void *data, short size)
{
    switch (type) {
    case 0x64:
        AddMessage(from, type, data, size);
        return;
    case 0x65:
        OnStartGame(from, type, data, size);
        return;
    case 0x66:
        OnSetBarrier(from, type, data, size);
        return;
    case 0x67:
        OnDeleteBarrier(from, type, data, size);
        return;
    }
    Trace("CClient::OnReceive_UserMessage: unknown event (%d)", type);
}

// FUNCTION: MULTIPLAYER 0x1004d780
// dynamic initializer of g_ClientClass

// FUNCTION: MULTIPLAYER 0x1004dd60
// atexit destructor thunk of g_ClientClass

// Compiler-generated helpers (bound by sh3match):
// FUNCTION: MULTIPLAYER 0x10001000
// `vector constructor iterator' (??_H)
