// Client.h - the game client of the multiplayer controllers, CClient, and its interfaces (reconstruction;
// the original header is not attested).  FITTED: the names.  Client.cpp defines the members (its file header
// describes the client); the master creates it (Master.cpp), the pages and the file transfer use it
// through its interfaces (sRuntimeInstance::Message with the IDs below).
#ifndef MULTIPLAYER_CLIENT_H
#define MULTIPLAYER_CLIENT_H

#include <stddef.h>             // offsetof (CClient::FromSession)
#include "../Kernel/Kernel.h"
#include "PlayerId.h"          // SPlayerId
#include "SessionDesc.h"       // CSessionDesc

#define CLIENT_CLASSID      0xAB0330BA
#define CLIENT_MAX_PLAYERS  8
#define CLIENT_BARRIERS     3

class IGSClient;                // the game-service library's client (Client.cpp's view)
struct SClientMsg;              // a received user message (Client.cpp)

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

// the interfaces (our names; the slot order is the vftables')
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
    virtual bool IsConnected() = 0;                         // 4 (bool: the pages test al)
    virtual bool IsJoined() = 0;                            // 5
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
    // The client a GetSession() result belongs to (it is &m_Session): the pages read m_nStartParam,
    // the game's random seed, through it (the original reads the session pointer + 0x1C0).
    static CClient *FromSession(CSessionDesc *sd) { return (CClient *)((char *)sd - offsetof(CClient, m_Session)); }
    virtual void UpdateSession();
    virtual unsigned short GetIdBySlot(unsigned char slot);
    virtual unsigned char GetSlotById(unsigned short id);
    virtual bool Kick(int id);
    virtual bool KickSlot(unsigned char slot);

    // IClientConnection
    virtual int Action(float dt);
    virtual short Connect(int a, int b, int c, int d, int mode);
    virtual short Disconnect();
    virtual bool IsConnected();
    virtual bool IsJoined();
    virtual void StartGame(int start, int param);
    virtual int IsChanged();
    virtual void SetChanged(int changed);
    virtual void GetDisconnectReason(int *code, char *text);
    virtual unsigned int GetTimeMs();
    virtual void *GetCallback();

    // IClientMessages
    virtual int GetMessageCount() { return m_nMsgs; }      // our name (0x10007910: ICF)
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

#endif
