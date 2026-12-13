// GameServer.h - views of the classes GameServer.cpp's server is made of (game-service library, Multiplayer.act).
// FITTED: the header, its name and every view in it (names and sizes are the defining objects'; every call binds
// by address).  The server class itself (CGameServer, its list template and items) follows them.  Included by
// GameServer.cpp and by Master.cpp, which creates the server.
#ifndef GAMESERVER_H
#define GAMESERVER_H

#include "GSTimerBase.h"

class CSimpleCrypt;

// The members' classes, defined in other objects (our views with their own names and sizes; every call is
// out of line).  CGSSocket/CGSAddress come with GameService.h (GSSocket.h).
class CGSItemBase                   // GSItem.cpp (GSItem.h; 0x1c bytes, vftable 0x10054d88)
{
public:
    int  m_n4;
    int  m_n8;
    char m_Name[0x10];
    CGSItemBase();                                          // 0x10041af0
    virtual ~CGSItemBase();                                 // 0x10041b20
    virtual void Release() {}                               // 0x100085e0 (ICF: an empty member)
    void SetName(const char *name);                         // 0x10041b60
    bool Match(const char *name);                           // 0x10041b80
    void Clear();                                           // 0x10041bc0
};
#include "GSResult.h"                          // SResultEntry, SGameResult (GSResult.cpp, 0x114 bytes)
class CGSSelect                     // GSSelect.cpp (0xc08 bytes)
{
public:
    CGSSelect();                                            // 0x10045aa0
    virtual ~CGSSelect();                                   // 0x10045ac0
    void Clear();                                           // 0x10045ad0
    void Add(CGSSocket *s, unsigned char sets);             // 0x10045af0
    bool Select();                                          // 0x10045bd0
    bool IsReadable(CGSSocket *s);                          // 0x10045c00
    char m_Data[0xc04];
};
class CGSPlayerTable                // GSRegistry.cpp (0x2c bytes)
{
public:
    CGSPlayerTable();                                       // 0x10045150
    virtual ~CGSPlayerTable();                              // 0x10045180
    int Add(ServerPlayer *p);                               // 0x100451a0
    ServerPlayer *Find(unsigned int id);                    // 0x10045210
    ServerPlayer *Find(const char *name);                   // 0x10045250
    void Clear();                                           // 0x100452a0
    void ResetIds();                                        // 0x10045190
    void MakeName(const char *name, char *out);             // 0x100452d0
    void Purge();                                           // 0x100453f0
    unsigned short m_nNextId;       // +0x04
    int            m_nCount;        // +0x08
    ServerPlayer  *m_Players[8];    // +0x0C
};
#include "GSMessage.h"                         // SGSMsgHeader, CStaticMessage (GSMessage.cpp, 0x1604 bytes)
#include "GSBitStream.h"
#include "GSPacker.h"                          // CGSPacker (GSPacker.cpp, 0x918 bytes)
#include "GSSession.h"                         // CGSSession (GSSession.cpp, 0x254 bytes)
class CGSIdMap                      // GSRegistry.cpp (0x104 bytes)
{
public:
    CGSIdMap();                                             // 0x10045110
    virtual ~CGSIdMap();                                    // 0x100450e0
    bool IsUsed(unsigned short id);                         // 0x100450f0
    char m_Data[0x100];
};
class STraceLog                     // GSTrace.cpp (0x41c bytes)
{
public:
    STraceLog();                                            // 0x100413f0
    virtual ~STraceLog();                                   // 0x10041420
    bool Print(const char *fmt, ...);                       // 0x10041490
    bool Error(const char *fmt, ...);                       // 0x10041510
    char m_Data[0x418];
};
#include "SimpleCrypt.h"            // CSimpleCrypt (SimpleCrypt.cpp, 0x24c bytes)
class CGSRegistry                   // GSRegistry.cpp
{
public:
    bool Open();                                            // 0x10044b10
    bool Close();                                           // 0x10044bd0
    bool Add(CGSSession *s);                                // 0x10044c10
    bool Remove(CGSSession *s);                             // 0x10044ce0
    bool Update(CGSSession *s);                             // 0x10044d90
    int AddRef();                                           // 0x10044e20
    int Release();                                          // 0x10044e40
    bool Poll();                                            // 0x100450c0
};
extern CGSRegistry g_GSRegistry;                            // 0x1005fad0 (.CRT$XCU slot 15)
class IGSHandler
{
public:
    virtual int Handle(char *name, bool spectator);         // 0: the name check
    virtual void OnNewPlayer(unsigned short id, char *name, bool spectator);   // 1
    virtual void OnMaster(unsigned short id); virtual void OnUdpReady(unsigned short id);
    virtual void OnPlayerData(unsigned short id, void *stats, void *data);     // 4
    virtual void OnPlayerLeft(unsigned short id);           // 5
    virtual void OnLock(bool lock);                         // 6
    virtual void OnSessionInfo(char *info);                 // 7
    virtual void OnGameStart(bool start);                   // 8
    virtual void hv9();
    virtual void OnResult(int start, int end, char *name, char *info, SGameResult *r);  // 10
    virtual bool Filter(SGSMsgHeader *msg);                 // 11
};


// --- the server (moved from GameServer.cpp so that Master.cpp, which creates it, sees the class) ---
#include "../../../Stability/Stability.h"   // STAB_SEL (TGSList::Get)

// The library's list template (FITTED): an item base header, eight items and a count (vftables 0x100521f4 and
// 0x100521fc: the deleting destructor and Release, which clears the list).
typedef CGSItemBase CGSItem;          // the plain item (the list stores the base class itself)
class CGSItemBig : public CGSItemBase   // vftable 0x100519e8
{
public:
    SGameResult m_Result;           // +0x1C
    bool        m_b130;             // +0x130
    bool        m_b131;             // +0x131
    CGSItemBig() { m_b130 = false; m_b131 = false; }
    ~CGSItemBig() {}
    void Clear() { CGSItemBase::Clear(); m_b130 = false; m_b131 = false; m_Result.Clear(); }
};
template <class T> class TGSList : public CGSItemBase
{
public:
    T    m_Items[8];
    int  m_nCount;
    __forceinline TGSList() { m_nCount = 0; }
    // FUNCTION: MULTIPLAYER 0x1003c8e0
    // FUNCTION: MULTIPLAYER 0x1003c930
    __declspec(noinline) virtual ~TGSList() { Clear(); }
    // FUNCTION: MULTIPLAYER 0x1003b810
    // FUNCTION: MULTIPLAYER 0x1003b820
    virtual void Release() { Clear(); }
    int Find(const char *name);
    void Clear();
    T *Add();
    T *Get(int i) { return i >= 0 && STAB_SEL(i < m_nCount, i <= m_nCount) ? &m_Items[i] : 0; }    // MP-202
};
// FITTED: the members the server's objects call out of line are explicit specializations (compiled where they
// are defined, unlike template instances, which go to the end of the object).
template <> __declspec(noinline) TGSList<CGSItemBig>::TGSList();
template <> int TGSList<CGSItemBig>::Find(const char *name);
template <> int TGSList<CGSItem>::Find(const char *name);
template <> void TGSList<CGSItemBig>::Clear();
template <> void TGSList<CGSItem>::Clear();
template <> CGSItemBig *TGSList<CGSItemBig>::Add();
template <class T> T *TGSList<T>::Add()
{
    if (m_nCount >= 8)
        return 0;
    m_Items[m_nCount].Clear();
    return &m_Items[m_nCount++];
}

// The game server (0x5c70 bytes, vftable 0x10052b58; Master.cpp creates it).
class CGameServer
{
public:
    CGameServer();
    virtual ~CGameServer();
    virtual bool Init(bool retry, bool registered);         // 1: 0x1003c2e0
    virtual bool Stop();                                    // 2: 0x1003d1b0
    virtual bool Poll();                                    // 3: the per-frame poll (registry, Process)
    virtual int Dispatch(char *name, bool spectator);       // 4: the name check (0 accept, 2 delay)
    virtual void vf05(unsigned short id, char *name, bool spectator) {}     // 5..14: empty (ICF)
    virtual void vf06(unsigned short a) {}
    virtual void vf07(unsigned short a) {}
    virtual void vf08(unsigned short a, void *b, void *c) {}
    virtual void vf09(unsigned short id) {}
    virtual void vf10(bool a) {}
    virtual void vf11(char *info) {}
    virtual void vf12(bool a) {}
    virtual void vf13(int a) {}
    virtual void vf14(int start, int end, char *name, char *info, SGameResult *r) {}
    virtual bool Accepts(SGSMsgHeader *msg);                // 15
    virtual bool Process();                                 // 16: 0x1003ddb0
    virtual void SetInfo(const char *info);                 // 17: 0x1003c3b0
    bool Disconnect(ServerPlayer *p, int reason);           // 0x1003aff0
    void DisconnectAll(int reason);                         // 0x1003b9f0
    bool DestroySession();                                  // 0x1003c490
    bool SendToAll(CStaticMessage *msg);                    // 0x1003a3e0
    bool LockSession(bool lock);                            // 0x1003a6b0
    bool SendToPlayer(unsigned int id, CStaticMessage *msg);    // 0x1003a280
    bool SendToOthers(unsigned int id, CStaticMessage *msg);    // 0x1003a320
    void SetMaster(const char *name, unsigned short id);    // 0x1003ad10
    bool ChooseMaster();                                    // 0x1003ae70
    bool Open(bool retry);                                  // 0x1003a0e0
    bool CloseSockets();                                    // 0x1003a240
    bool DropPlayer(ServerPlayer *p);                       // 0x1003af90
    bool CheckTimeout();                                    // 0x1003b830
    bool SelectSockets();                                   // 0x1003a630
    bool ReadPlayers();                                     // 0x1003ba80
    bool SendLockState();                                   // 0x1003bb30
    bool CheckResults();                                    // 0x1003bbb0
    bool CheckPlayers();                                    // 0x1003cb10
    bool ReadUdpMessages();                                 // 0x1003db20
    bool ReadTcpMessages();                                 // 0x1003dca0
    bool AcceptPeer();
    bool SendServerTime(unsigned short id, unsigned int t, unsigned short v);   // 0x1003ab80
    bool RequestLock(short id, bool lock);                  // 0x1003abf0
    bool Kick(short id, unsigned short kick);               // 0x1003b260
    bool SendServerPing(unsigned short id, unsigned int a, unsigned int b);     // 0x1003b2f0
    bool OnUdpAddress(CStaticMessage *msg, ServerPlayer *p);                    // 0x1003b410
    bool SetPlayerData(unsigned short id, void *stats, void *data);               // 0x1003b600
    bool OnUdpConnect(CStaticMessage *msg, ServerPlayer *p, CGSAddress *from);  // 0x1003bf90
    bool OnServerTime(CStaticMessage *msg, ServerPlayer *p);                    // 0x1003c0a0
    bool OnLockSession(CStaticMessage *msg, ServerPlayer *p);                   // 0x1003c130
    bool OnForward(CStaticMessage *msg, ServerPlayer *p);                       // 0x1003c1e0
    bool UdpReady(unsigned short id, bool first);           // 0x1003aac0
    bool SetGameResult(char *name, SGameResult *r);         // 0x1003d4c0
    bool SetSessionInfo(unsigned short event, char *info);  // 0x1003b350
    bool Route(SGSMsgHeader *msg);                          // 0x1003ac30
    bool SendToOtherPlayers(unsigned int id, CStaticMessage *msg);  // 0x1003a460
    bool SendToPlayers(CStaticMessage *msg);                // 0x1003a530
    bool SendToSpectators(CStaticMessage *msg);             // 0x1003a5b0
    bool OnKick(CStaticMessage *msg, ServerPlayer *p);                          // 0x1003c4e0
    bool OnServerPing(CStaticMessage *msg, ServerPlayer *p);                    // 0x1003c5b0
    bool StartGame(bool start);                             // 0x1003c640
    bool OnConnectionInfo(CStaticMessage *msg, ServerPlayer *p);                // 0x1003c810
    bool SetConnectionInfo(unsigned short from, unsigned short id, unsigned int bps, bool sup);    // 0x1003b6c0
    bool OnRegister(CStaticMessage *msg, ServerPlayer *p);                      // 0x1003ceb0
    bool OnSessionInfo(CStaticMessage *msg, ServerPlayer *p);                   // 0x1003d250
    bool OnPlayerData(CStaticMessage *msg, ServerPlayer *p);                    // 0x1003d380
    bool OnStartGame(CStaticMessage *msg, ServerPlayer *p);                     // 0x1003d420
    bool OnGameResult(CStaticMessage *msg, ServerPlayer *p);                    // 0x1003d820
    bool HandleMessage(CStaticMessage *msg, ServerPlayer *p);                   // 0x1003d950
    bool RegisterPlayer(unsigned short id);                 // 0x1003a730
    bool Create(char *name, int unused, char *master, bool options, int maxPlayers, int maxSpectators,
                char *password, char *version, char *info, bool p2p, unsigned short bandwidth);   // 0x1003b060
    bool SetPort(unsigned short port);
    void Reset();
    static void Log(CGameServer *s, bool error, const char *fmt, ...);
    __forceinline void ReportResult(SGameResult *r)         // FITTED (inlined in CheckResults)
    {
        char *info = m_Queue.m_Info, *name = m_Queue.m_Name;
        int end = m_n2C, start = m_n28;
        vf14(start, end, name, info, r);
        if (m_pHandlerA)
            m_pHandlerA->OnResult(start, end, name, info, r);
        if (m_pHandlerB)
            m_pHandlerB->OnResult(start, end, name, info, r);
    }

    // (+0x04: the padding after the vptr: the class is 8-aligned by m_Timer's __int64s)
    short          m_n8;            // +0x08
    char           m_szA[0x10];     // +0x0A
    bool           m_b1A;           // +0x1A
    int            m_n1C;           // +0x1C
    int            m_n20, m_n24, m_n28, m_n2C;      // +0x20
    TGSList<CGSItemBig> m_List;     // +0x30
    TGSList<CGSItem> m_Items;       // +0x9F0
    bool           m_bOpen;         // +0xAF0
    bool           m_bRegistered;   // +0xAF1
    bool           m_bAF2;          // +0xAF2
    unsigned short m_nAF4;          // +0xAF4
    CGSHiResTimer  m_Timer;         // +0xAF8
    char           m_szAddr[0x10];  // +0xB30
    unsigned short m_nPort;         // +0xB40
    CGSAddress     m_SockA;         // +0xB44
    CGSAddress     m_SockB;         // +0xB70
    CGSAddress     m_AddrC;         // +0xB9C
    CGSSocket      m_Accepted;      // +0xBC8
    CGSSocket      m_Udp;           // +0xC04
    CGSSelect      m_Listener;      // +0xC40
    int            m_nConnections;  // +0x1848
    int            m_nMaxConnections;               // +0x184C
    CGSPlayerTable m_Players;       // +0x1850
    bool           m_b187C, m_b187D, m_b187E;       // +0x187C
    CStaticMessage m_MsgA;          // +0x1880
    CStaticMessage m_MsgB;          // +0x2E84
    CGSPacker      m_Packer;        // +0x4488
    CGSSession     m_Queue;         // +0x4DA0
    bool           m_b4FF4;         // +0x4FF4
    CGSIdMap       m_Ids;           // +0x4FF8
    STraceLog      m_Trace;         // +0x50FC
    CSimpleCrypt   m_Crypt;         // +0x5518
    IGSHandler    *m_pHandlerA;     // +0x5764
    IGSHandler    *m_pHandlerB;     // +0x5768
    unsigned int   m_n576C;         // +0x576C (the timer's last reading)
    char           _pad5770[0x100]; char m_UdpBuf[0x400];   // +0x5870: the UDP receive buffer
};

#endif
