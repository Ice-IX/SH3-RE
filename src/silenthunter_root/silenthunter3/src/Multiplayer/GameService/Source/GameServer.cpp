// GameServer.cpp - the game-service server (Multiplayer.act).  The first reference to its __FILE__ string is in 0x1003b8b0 (a new of a ServerPlayer on line 363, after "[--gsrv] Peer connection pending ...").  Reconstruction: only the file name is attested; the class view and every name are FITTED.
#include <stdarg.h>
#include <winsock2.h>          // CGSAddress::SetPort is windows.h's SetPortA, as in GSAddress.cpp and Master.cpp
#include "GameService.h"
#if _MSC_VER >= 1900    // UCRT: vsprintf is an inline of <stdio.h>, not a CRT export (lines packed: line 10 stays line 10)
#include <stdio.h>
#else                   // The CRT's vsprintf, called through its import thunk (0x10041d60): a plain declaration (FITTED).
extern "C" int __cdecl vsprintf(char *buf, const char *fmt, va_list args);
#endif
void CopyName(char *dst, const char *src, int size);       // 0x10041c10 (GSItem.h)
void GSLog(const char *fmt, ...);                           // 0x10041430 (GSTrace.cpp)
long GSTime();                                              // 0x10042260 (GSTimerBase.cpp)
int GSStrCmp(const char *a, const char *b);                 // 0x10041ca0 (GSString.cpp)
int GSStrLen(const char *s);                                // 0x10041c80 (GSString.cpp)
const char *GSBandwidthName(unsigned short v);              // 0x10045ec0 (GSNames.cpp)
const char *GSDisconnectReason(int v);                      // 0x10045e40 (GSNames.cpp)
void GSClearString(char *s);                                // 0x10041be0 (GSItem.h)

#include "GameServer.h"           // the members' classes (FITTED views)
#include "../../../Stability/Stability.h"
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
    virtual bool Close();                                   // 3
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

    char           _pad4[4];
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

// FUNCTION: MULTIPLAYER 0x10039df0
int CGameServer::Dispatch(char *name, bool spectator)
{
    if (m_pHandlerA)
        return m_pHandlerA->Handle(name, spectator);
    if (m_pHandlerB)
        return m_pHandlerB->Handle(name, spectator);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10039e20
bool CGameServer::Close()
{
    if (!m_bOpen)
        return false;
    if (m_bRegistered)
        g_GSRegistry.Poll();
    return Process();
}

// FUNCTION: MULTIPLAYER 0x10039e50
bool CGameServer::SetPort(unsigned short port)
{
    if (m_bOpen)
        return false;
    m_nPort = port;
    m_SockA.Set(0, port);
    m_SockB.Set(0, m_nPort + 1);
    return true;
}

// FUNCTION: MULTIPLAYER 0x10039ea0
void CGameServer::Log(CGameServer *s, bool error, const char *fmt, ...)
{
    char buf[512];
    va_list args;
    va_start(args, fmt);
    if (vsprintf(buf, fmt, args) < 0)
        return;
    if (error)
        { STAB_ORIG(s->m_Trace.Error(buf)) STAB_DO(s->m_Trace.Error("%s", buf)) }    // MP-201: buf is formatted text, not a format
    else
        { STAB_ORIG(s->m_Trace.Print(buf)) STAB_DO(s->m_Trace.Print("%s", buf)) }    // MP-201
}




































































































// How the server works (these comment lines replace blank padding: line 363 must not move).
// The host runs it next to its own client.  TCP: a listening socket accepts the players (at most 8
// connections = players + spectators); each ServerPlayer has a byte fifo of what arrived and three
// ciphers.  UDP: one socket for the unreliable traffic; a UDP packet is only accepted from the
// address the player registered with UDPCONNECT.  The two server addresses use the game port and
// the game port + 1 (SetPort).  Process, every frame: time-out check, select(), accept, read the
// players, check their states, handle the TCP messages, choose the master, read UDP, announce the
// lock state, check the game results.  HandleMessage: REGISTER (name, password, version checks),
// SERVERTIME (answered with the server clock), LOCKSESSION, SESSIONINFO, KICK, SERVERPING,
// PLAYERDATA, UDPADDRESS, STARTGAME, GAMERESULT, connection info (0xCC); anything else is a game
// message routed by its destination (Route: 5 all, 1 others, 3 one player, 6 all players, 8 other
// players, 7 spectators).  The master owns the session: fixed by name or chosen automatically (the
// first fully registered player); kicks, locks and the start are master requests.  Disconnect
// reasons are GSNames.cpp's (2 locked .. 10 invalid result).  On the LAN the session is announced
// by the registry (GSRegistry.cpp).  The SH3 controllers create a client-server session (no peer
// to peer) without a bandwidth limit (Master.cpp CreateServer).


// A pending peer connection: accept it and create its ServerPlayer (FITTED name).
// FUNCTION: MULTIPLAYER 0x1003b8b0
bool CGameServer::AcceptPeer()
{
    if (m_Listener.IsReadable(&m_Accepted)) {
        Log(this, 1, "[--gsrv] Peer connection pending ...");
        ServerPlayer *p = new(__FILE__, __LINE__) ServerPlayer(1, 0, &m_Udp, m_n576C);
        if (!p) {
            Log(this, 1, "\n[--gsrv] Not enough memory for player object ...\n");
            return false;
        }
        m_Accepted.Accept(p->m_pLink);
        if (m_nConnections >= m_nMaxConnections) {
            Log(this, 1, " rejected (max connections)\n");
            Disconnect(p, 6);
            delete p;
            return true;
        }
        int id = m_Players.Add(p);
        if (!id) {
            Log(this, 1, " rejected (max players in list)\n");
            Disconnect(p, 6);
            delete p;
            return true;
        }
        m_nConnections++;
        p->SetState(1);
        p->m_pLink->SetOption(2, 0);
        p->m_pLink->SetOption(1, 0);
        Log(this, 1, " accepted (ID:%d)\n", id);
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003b9f0
void CGameServer::DisconnectAll(int reason)
{
    for (int i = 0; i < m_Players.m_nCount; i++) {
        ServerPlayer *p = m_Players.m_Players[i];
        if (p) {
            Log(this, 1, "[--gsrv] Deleting %s\n", p->m_Name);
            if (p->m_nB4)
                Disconnect(p, reason);
            delete p;
        }
    }
    m_Players.Clear();
    SetInfo("");
    m_nConnections = 0;
}

// FUNCTION: MULTIPLAYER 0x1003ba80
bool CGameServer::ReadPlayers()
{
    for (int i = 0; i < m_Players.m_nCount; i++) {
        ServerPlayer *p = m_Players.m_Players[i];
        if (p && p->m_nB4 && m_Listener.IsReadable(p->m_pLink)) {
            int r = p->Poll();
            if (r) {
                switch (r) {
                case 1:
                    Log(this, 1, "[--gsrv] Error reading from (%s)\n", p->m_Name);
                    break;
                case 2:
                    Log(this, 1, "[--gsrv] Connection closed from (%s)\n", p->m_Name);
                    break;
                case 3:
                    Log(this, 1, "[--gsrv] BUFFER OVERFLOW on (%s)\n", p->m_Name);
                    break;
                }
                DropPlayer(p);
            }
        }
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003bb30
bool CGameServer::SendLockState()
{
    if (m_b187D) {
        m_Packer.PackLockSession(&m_MsgA, true);
        SendToAll(&m_MsgA);
        LockSession(true);
        m_b187D = false;
    }
    if (m_b187E) {
        m_Packer.PackLockSession(&m_MsgA, false);
        SendToAll(&m_MsgA);
        LockSession(false);
        m_b187E = false;
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003bbb0
bool CGameServer::CheckResults()
{
    if (m_n20 != 2)
        return true;
    bool all = true;
    int n = m_List.m_nCount;
    for (int i = 0; i < n; i++) {
        CGSItemBig *it = m_List.Get(i);
        if (it && it->m_b130) {
            all = false;
            break;
        }
    }
    if (m_n576C - m_n24 > 30000)
        Log(this, 1, "[--gsrv] Timeout waiting for results.\n");
    else if (!all)
        return true;
    m_n20 = 0;
    if ((unsigned short)m_n8 > 0) {
        Log(this, 1, "[--gsrv] Announce new master about game available (i:%d, g:%d, b:%s)\n", m_b1A, 1,
            GSBandwidthName(m_nAF4));
        m_Packer.PackEnableMaster(&m_MsgA, m_b1A, true, m_nAF4);
        SendToPlayer((unsigned short)m_n8, &m_MsgA);
    }
    Log(this, 1, "[--gsrv] All results received. Proceeding with validation.\n");
    SGameResult *res = 0;
    for (int i = 0; i < n; i++) {
        CGSItemBig *it = m_List.Get(i);
        if (it && it->m_b131) {
            if (!res)
                res = &it->m_Result;
            else if (!res->Equals(&it->m_Result)) {
                Log(this, 1, "\n[--gsrv] CHEAT ???. Results do not match\n\n");
                ReportResult(0);
                return true;
            }
        }
    }
    if (!res) {
        Log(this, 1, "[--gsrv] No results received. Will not save anything\n");
        ReportResult(0);
        return true;
    }
    Log(this, 1, "\n[--gsrv] Official result for session [%s] players [%d]\n", m_Queue.m_Name, n);
    Log(this, 1, "[--gsrv]      Info [%s]\n", m_Queue.m_Info);
    Log(this, 1, "[--gsrv]      Global values (%u %u %u %u)\n", res->m_n[0], res->m_n[1], res->m_n[2], res->m_n[3]);
    unsigned short count = res->m_nCount;
    for (unsigned short k = 0; k < count; k++) {
        SResultEntry e;
        if (!res->Get(k, &e)) {
            Log(this, 1, "[--gsrv]      Invalid result at index %d\n", k);
            ReportResult(0);
            return false;
        }
        Log(this, 1, "[--gsrv]      Player [%s] values(%u %u %u %u)\n", e.m_Name, e.m_n[0], e.m_n[1], e.m_n[2],
            e.m_n[3]);
    }
    Log(this, 1, "\n");
    ReportResult(res);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003bf90
bool CGameServer::OnUdpConnect(CStaticMessage *msg, ServerPlayer *p, CGSAddress *from)
{
    if (m_Ids.IsUsed(msg->m_nType))
        Log(this, 0, "[---msg] ->(%s)->%s\n", p->m_Name, msg->ToString());
    if (!m_Packer.UnpackUdpConnect(msg)) {
        Log(this, 1, "[--gsrv] Incorrect udpconnect message\n");
        return false;
    }
    if (p->m_nB4 < 3) {
        Log(this, 1, "[--gsrv] BOO: Player(%s:%d) is not registered. Udpconnect is nonsense.\n", p->m_Name,
            (unsigned short)p->m_nId);
        return false;
    }
    bool first = false;
    if (p->m_nB4 < 4) {
        Log(this, 1, "[--gsrv] Storing UDP address for player %s (%s:%d)\n", p->m_Name, from->GetString(),
            from->GetPort());
        p->m_TimerA.Copy(from);
        first = true;
    }
    p->m_nD0 = m_n576C;
    return UdpReady(p->m_nId, first);
}

// FUNCTION: MULTIPLAYER 0x1003c0a0
bool CGameServer::OnServerTime(CStaticMessage *msg, ServerPlayer *p)
{
    unsigned int t;
    unsigned short v;
    if (!m_Packer.UnpackServerTime(msg, &t, &v)) {
        Log(this, 1, "[--gsrv] Incorrect servertime message\n");
        return false;
    }
    if (p->m_nB4 < 3) {
        Log(this, 1, "[--gsrv] BOO: Player(%s:%d) is not registered. Servertime is nonsense.\n", p->m_Name,
            (unsigned short)p->m_nId);
        return false;
    }
    return SendServerTime(p->m_nId, t, v);
}

// FUNCTION: MULTIPLAYER 0x1003c130
bool CGameServer::OnLockSession(CStaticMessage *msg, ServerPlayer *p)
{
    bool lock;
    if (!m_Packer.UnpackLockSession(msg, &lock)) {
        Log(this, 1, "[--gsrv] Incorrect locksession message\n");
        return false;
    }
    if (p->m_nB4 < 3) {
        Log(this, 1, "[--gsrv] BOO: Player(%s:%d) is not registered. Session lock is nonsense.\n", p->m_Name,
            (unsigned short)p->m_nId);
        return false;
    }
    if (p->m_nId != m_n8) {
        Log(this, 1, "[--gsrv] Player %s cannot lock/unlock session. Master is %s\n", p->m_Name, m_szA);
        return false;
    }
    return RequestLock(p->m_nId, lock);
}

// FUNCTION: MULTIPLAYER 0x1003c1e0
bool CGameServer::OnForward(CStaticMessage *msg, ServerPlayer *p)
{
    if (p->m_nB4 < 3) {
        Log(this, 1, "[--gsrv] BOO: Player(%s:%d) is not registered. User message is nonsense.\n", p->m_Name,
            (unsigned short)p->m_nId);
        return false;
    }
    if (p->m_nB4 < 4 && !msg->m_bReliable) {
        Log(this, 1, "[--gsrv] BOO: Player(%s:%d) does not have an UDP channel. User UDP message is nonsense.\n",
            p->m_Name, (unsigned short)p->m_nId);
        return false;
    }
    bool ok = Accepts(msg);
    if (m_pHandlerA && ok)
        ok = m_pHandlerA->Filter(msg);
    if (m_pHandlerB && ok)
        ok = m_pHandlerB->Filter(msg);
    if (ok)
        return Route(msg);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003c2e0
bool CGameServer::Init(bool retry, bool registered)
{
    if (m_bOpen)
        return false;
    m_bRegistered = registered;
    Reset();
    m_Timer.Reset();
    DisconnectAll(5);
    CGSAddress::GetLocalIpString(m_szAddr);
    CopyName(m_Queue.m_Host, m_szAddr, 0x10);
    m_Queue.m_nPort = m_SockA.GetPort();
    if (!Open(retry))
        return false;
    if (m_bRegistered && g_GSRegistry.AddRef() == 1 && !g_GSRegistry.Open()) {
        g_GSRegistry.Release();
        CloseSockets();
        return false;
    }
    m_bOpen = true;
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003c3b0
void CGameServer::SetInfo(const char *info)
{
    if (m_bOpen) {
        Log(this, 1, "[--gsrv] Request new master ('%s')\n", info);
        m_n1C = *info == 0;
        SetMaster(info, 0);
    }
}

// FUNCTION: MULTIPLAYER 0x1003c490
bool CGameServer::DestroySession()
{
    if (m_bRegistered)
        g_GSRegistry.Remove(&m_Queue);
    DisconnectAll(5);
    Reset();
    Log(this, 1, "[--gsrv] >> Session destroyed.\n");
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003c4e0
bool CGameServer::OnKick(CStaticMessage *msg, ServerPlayer *p)
{
    unsigned short kick;
    if (!m_Packer.UnpackKick(msg, &kick)) {
        Log(this, 1, "[--gsrv] Incorrect kick message\n");
        return false;
    }
    if (p->m_nB4 < 3) {
        Log(this, 1, "[--gsrv] BOO: Player(%s:%d) is not registered. Kick is nonsense.\n", p->m_Name,
            (unsigned short)p->m_nId);
        return false;
    }
    if (p->m_nId != m_n8) {
        Log(this, 1, "[--gsrv] Player %s cannot kick players. Master is %s\n", p->m_Name, m_szA);
        return false;
    }
    if (!m_b1A) {
        Log(this, 1, "[--gsrv] Player %s cannot kick players. Master options are limited\n", p->m_Name);
        return false;
    }
    return Kick(p->m_nId, kick);
}

// FUNCTION: MULTIPLAYER 0x1003c5b0
bool CGameServer::OnServerPing(CStaticMessage *msg, ServerPlayer *p)
{
    unsigned int a, b;
    if (!m_Packer.UnpackServerPing(msg, &a, &b)) {
        Log(this, 1, "[--gsrv] Incorrect ping message\n");
        return false;
    }
    if (p->m_nB4 < 3) {
        Log(this, 1, "[--gsrv] BOO: Player(%s:%d) is not registered. Ping is nonsense.\n", p->m_Name,
            (unsigned short)p->m_nId);
        return false;
    }
    return SendServerPing(p->m_nId, a, b);
}

inline const char *GameStateName(int s)      // FITTED name (inlined in StartGame)
{
    switch (s) {
    case 0:
        return "GAMESTATE_AVAILABLE";
    case 1:
        return "GAMESTATE_STARTED";
    case 2:
        return "GAMESTATE_ENDED";
    }
    return "INCORRECT";
}
// FUNCTION: MULTIPLAYER 0x1003c640
bool CGameServer::StartGame(bool start)
{
    if (start) {
        if (m_n20 != 0) {
            Log(this, 1, "[--gsrv] Received game start but gamestate(%s) is not GAMESTATE_AVAILABLE\n",
                GameStateName(m_n20));
            return false;
        }
        Log(this, 1, "[--gsrv] GAME STARTED.\n");
        m_List.Clear();
        int n = m_Players.m_nCount;
        for (int i = 0; i < n; i++) {
            ServerPlayer *p = m_Players.m_Players[i];
            if (p && p->m_nB4 >= 3 && !p->m_b80C) {
                CGSItemBig *it = m_List.Add();
                if (it) {
                    it->m_n4 = (unsigned short)p->m_nId;
                    it->SetName(p->m_Name);
                    it->m_b130 = true;
                    it->m_b131 = false;
                    it->m_Result.Clear();
                }
            }
        }
        m_n20 = 1;
        m_n28 = GSTime();
    } else {
        if (m_n20 != 1) {
            Log(this, 1, "[--gsrv] Received game end but gamestate(%d) is not GAMESTATE_STARTED\n",
                GameStateName(m_n20));
            return false;
        }
        Log(this, 1, "[--gsrv] GAME ENDED.\n");
        m_n20 = 2;
        m_n24 = m_n576C;
        m_n2C = GSTime();
    }
    vf12(start);
    if (m_pHandlerA)
        m_pHandlerA->OnGameStart(start);
    if (m_pHandlerB)
        m_pHandlerB->OnGameStart(start);
    Log(this, 1, "[--gsrv] Sending gamestart(%d) to all players\n", start);
    m_Packer.PackStartGame(&m_MsgA, start);
    SendToAll(&m_MsgA);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003c810
bool CGameServer::OnConnectionInfo(CStaticMessage *msg, ServerPlayer *p)
{
    unsigned short id;
    unsigned int bps;
    bool sup;
    if (!m_Packer.UnpackMsgCC(msg, &id, &bps, &sup)) {
        Log(this, 1, "[--gsrv] Incorrect playerconnectioninfo message\n");
        return false;
    }
    if (p->m_nB4 < 3) {
        Log(this, 1, "[--gsrv] BOO: Player(%s:%d) is not registered. Player connection info is nonsense.\n",
            p->m_Name, (unsigned short)p->m_nId);
        return false;
    }
    if (p->m_nId != m_n8) {
        Log(this, 1, "[--gsrv] Player %s cannot send playerconnectioninfo. Master is %s\n", p->m_Name, m_szA);
        return false;
    }
    return SetConnectionInfo(p->m_nId, id, bps, sup);
}

// FUNCTION: MULTIPLAYER 0x1003c970
// ??_G of TGSList<CGSItemBig>

// FUNCTION: MULTIPLAYER 0x1003c990
// ??_G of TGSList<CGSItem>

// FUNCTION: MULTIPLAYER 0x1003c9b0
CGameServer::CGameServer()
{
    m_nPort = 0x4970;
    m_SockA.Set(0, 0x4970);
    m_SockB.Set(0, m_nPort + 1);
    CopyName(m_szAddr, "0.0.0.0", 0x10);
    m_bOpen = false;
    m_bRegistered = false;
    m_pHandlerA = 0;
    m_pHandlerB = 0;
    m_Packer.m_nId = 0;
    Reset();
}

// FUNCTION: MULTIPLAYER 0x1003cb10
bool CGameServer::CheckPlayers()
{
    unsigned int now = m_n576C;
    ServerPlayer *dead[8];
    int n = 0;
    for (int i = 0; i < m_Players.m_nCount; i++) {
        ServerPlayer *p = m_Players.m_Players[i];
        if (p) {
            if (p->m_nB4 && now - p->m_nD0 > 30000)
                DropPlayer(p);
            if (!p->m_nB4) {
                dead[n++] = p;
                if (n >= 8)
                    break;
            }
        }
    }
    bool ended = false;
    if (n > 0) {
        for (int k = 0; k < n; k++) {
            ServerPlayer *p = dead[k];
            Log(this, 1, "[--gsrv] (%s) is DEAD\n", p->m_Name);
            if (p->m_nB8 >= 3) {
                if (!p->m_b80C) {
                    if (m_n20 == 1 || m_n20 == 2) {
                        CGSItemBig *it = m_List.Get(m_List.Find(p->m_Name));
                        if (it)
                            it->m_b130 = false;
                    }
                    ended = true;
                }
                vf09(p->m_nId);
                if (m_pHandlerA)
                    m_pHandlerA->OnPlayerLeft(p->m_nId);
                if (m_pHandlerB)
                    m_pHandlerB->OnPlayerLeft(p->m_nId);
                m_Packer.PackPlayerLeft(&m_MsgA, p->m_nId);
                SendToAll(&m_MsgA);
                m_Queue.RemovePlayer(p->m_Name);
            }
        }
        m_nConnections -= n;
        m_Players.Purge();
        for (int j = 0; j < n; j++)
            delete dead[j];
        if (m_nConnections < 0) {
            Log(this, 1, "[--gsrv] ASSERTION FAILED: m_nConnection < 0\n");
            m_nConnections = 0;
        }
        if (m_bRegistered)
            g_GSRegistry.Update(&m_Queue);
        if (m_b187C) {
            if (m_Queue.m_nCountA)
                return true;
            if (ended) {
                m_Packer.PackLockSession(&m_MsgA, false);
                SendToAll(&m_MsgA);
                LockSession(false);
            }
        }
        if (m_Queue.m_nCountA)
            return true;
        bool counting = false;   // FITTED: the original materialises m_n220 != 0 (setne cl / test cl, cl)
        if (m_bOpen && m_b4FF4)
            counting = m_Queue.m_n220 != 0;
        if (counting && (unsigned int)m_Queue.m_n220 < m_n576C + 30000) {
            Log(this, 1, "[--gsrv] TIME -30: LAST PLAYER LEFT. SHUTDOWN.\n");
            return false;
        }
        if (m_Queue.m_nCountB)
            return true;
        Log(this, 1, "[--gsrv] Last player/spectator left\n");
        Log(this, 1, "[--gsrv] Checking game results data\n");
        CheckResults();
        Log(this, 1, "[--gsrv] Auto reset game result data\n");
        m_List.Clear();
        m_n20 = 0;
        Log(this, 1, "[--gsrv] Auto reset player index and timers\n");
        unsigned int t = m_Timer.Elapsed();
        m_Timer.Reset();
        m_Players.ResetIds();
        counting = false;
        if (m_bOpen && m_b4FF4)
            counting = m_Queue.m_n220 != 0;
        if (counting)
            m_Queue.m_n220 += m_Timer.Elapsed() - t;
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003ceb0
bool CGameServer::OnRegister(CStaticMessage *msg, ServerPlayer *p)
{
    char name[0x10];
    char tmp[0x10];
    char pw[0x14];
    char game[0x24];
    bool spectator;
    if (!m_Packer.UnpackRegister(msg, name, pw, &spectator, game)) {
        Log(this, 1, "[--gsrv] Incorrect registration message\n");
        return false;
    }
    if (GSStrCmp(game, m_Queue.m_Game)) {
        p->SetName(name);
        Disconnect(p, 8);
        return true;
    }
    if (p->m_nB4 >= 2) {
        Log(this, 1, "[--gsrv] BOO: Player(%s:%d) is already registered. Register is nonsense.\n", p->m_Name,
            (unsigned short)p->m_nId);
        return false;
    }
    if (!spectator) {
        if (m_b187C) {
            Log(this, 1, "[--gsrv] No more players allowed. Session is locked.\n");
            p->SetName(name);
            Disconnect(p, 2);
            return true;
        }
        if (m_Queue.m_nCountA >= m_Queue.m_nMaxPlayers) {
            Log(this, 1, "[--gsrv] No more players allowed (%d/%d)\n", m_Queue.m_nCountA, m_Queue.m_nMaxPlayers);
            p->SetName(name);
            Disconnect(p, 6);
            return true;
        }
    } else if (m_Queue.m_nCountB >= m_Queue.m_nMaxSpectators) {
        Log(this, 1, "[--gsrv] No more spectators allowed (%d/%d)\n", m_Queue.m_nCountB, m_Queue.m_nMaxSpectators);
        p->SetName(name);
        Disconnect(p, 6);
        return true;
    }
    if (GSStrLen(name) < 3) {
        Log(this, 1, "[--gsrv] Name too short (%s:%d)\n", name, (unsigned short)p->m_nId);
        Disconnect(p, 11);
        return true;
    }
    if (GSStrCmp(pw, m_Queue.m_Key)) {
        p->SetName(name);
        Disconnect(p, 7);
        return true;
    }
    if (m_Players.Find(name)) {
        Log(this, 1, "[--gsrv] Name conflict (%s:%d)\n", name, (unsigned short)p->m_nId);
        m_Players.MakeName(name, tmp);
        CopyName(name, tmp, 0x10);
    }
    p->SetName(name);
    p->SetFlag(spectator);
    switch (Dispatch(name, spectator)) {
    case 0:
        Log(this, 1, "[--gsrv] Player name accepted (%s:%d)\n", name, (unsigned short)p->m_nId);
        {
            unsigned short id = p->m_nId;
            return RegisterPlayer(id);
        }
    case 2:
        Log(this, 1, "[--gsrv] Delaying registration for player (%s:%d)\n", name, (unsigned short)p->m_nId);
        p->SetState(2);
        return true;
    }
    Log(this, 1, "[--gsrv] Player name rejected (%s:%d)\n", name, (unsigned short)p->m_nId);
    Disconnect(p, 3);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003d1b0
bool CGameServer::Stop()
{
    if (!m_bOpen)
        return false;
    if (m_b4FF4)
        DestroySession();
    if (m_bRegistered) {
        if (!g_GSRegistry.Release())
            g_GSRegistry.Close();
    }
    DisconnectAll(5);
    m_Accepted.Close();
    Log(this, 1, "[--gsrv] TCP socket closed\n");
    m_Udp.Close();
    Log(this, 1, "[--gsrv] UDP socket closed\n");
    Reset();
    m_bOpen = false;
    m_bRegistered = false;
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003d250
bool CGameServer::OnSessionInfo(CStaticMessage *msg, ServerPlayer *p)
{
    unsigned short event;
    unsigned int flags;
    char info[0x80];
    if (!m_Packer.UnpackSessionInfo(msg, &event, &flags, info)) {
        Log(this, 1, "[--gsrv] Incorrect sessioninfo message\n");
        return false;
    }
    if (p->m_nB4 < 3)
        Log(this, 1, "[--gsrv] BOO: Player(%s:%d) is not registered. Session info is nonsense.\n", p->m_Name,
            (unsigned short)p->m_nId);
    else {
        if (p->m_nId != m_n8) {
            Log(this, 1, "[--gsrv] Player %s cannot change session information. Master is %s\n", p->m_Name, m_szA);
            return false;
        }
        if (!m_b1A) {
            Log(this, 1, "[--gsrv] Player %s cannot change session information. Master options are limited\n",
                p->m_Name);
            return false;
        }
        Log(this, 1, "[--gsrv] Change session information request (master).\n");
        if (p->m_nId != m_n8)     // FITTED: negated re-test (keeps the not-master tail out of the BOO tail)
            return false;
        return SetSessionInfo(2, info);
    }
    return false;
}

// FUNCTION: MULTIPLAYER 0x1003d380
bool CGameServer::OnPlayerData(CStaticMessage *msg, ServerPlayer *p)
{
    SPlayerStats stats;
    int data[16];
    if (!m_Packer.UnpackPlayerData(msg, &stats, data)) {
        Log(this, 1, "[--gsrv] Incorrect playerdata message\n");
        return false;
    }
    if (p->m_nB4 < 3) {
        Log(this, 1, "[--gsrv] BOO: Player(%s:%d) is not registered. Player data is nonsense.\n", p->m_Name,
            (unsigned short)p->m_nId);
        return false;
    }
    unsigned short id = p->m_nId;
    return SetPlayerData(id, &stats, data);
}

// FUNCTION: MULTIPLAYER 0x1003d420
bool CGameServer::OnStartGame(CStaticMessage *msg, ServerPlayer *p)
{
    bool start;
    if (!m_Packer.UnpackStartGame(msg, &start)) {
        Log(this, 1, "[--gsrv] Incorrect gamestart/end message\n");
        return false;
    }
    if (p->m_nB4 < 3) {
        Log(this, 1, "[--gsrv] BOO: Player(%s:%d) is not registered. Game start/end is nonsense.\n", p->m_Name,
            (unsigned short)p->m_nId);
        return false;
    }
    if (p->m_nId != m_n8) {
        Log(this, 1, "[--gsrv] Player %s cannot send game start/end. Master is %s\n", p->m_Name, m_szA);
        return false;
    }
    return StartGame(start);
}

// FUNCTION: MULTIPLAYER 0x1003d4c0
bool CGameServer::SetGameResult(char *name, SGameResult *r)
{
    CGSItemBig *it = m_List.Get(m_List.Find(name));
    if (!it) {
        Log(this, 1, "[--gsrv] Player %s sent game result but is not allowed to send results.\n", name);
        return false;
    }
    it->m_b130 = false;
    int n = r->m_nCount;
    if (n > 8)
        return false;
    if (n != m_List.m_nCount) {
        Log(this, 1, "[--gsrv] Players number do not match results number.\n");
        return false;
    }
    m_Items.Clear();
    for (int i = 0; i < m_List.m_nCount; i++) {
        CGSItemBig *b = m_List.Get(i);
        if (b) {
            CGSItem *c = m_Items.Add();
            if (c) {
                c->SetName(b->m_Name);
                c->m_n8 = 0;
            }
        }
    }
    Log(this, 1, "[--gsrv] Game result (%s) for session [%s] players [%d]\n", name, m_Queue.m_Name, m_Queue.m_nCountA);
    Log(this, 1, "[--gsrv]      Info [%s]\n", m_Queue.m_Info);
    Log(this, 1, "[--gsrv]      Global values (%u %u %u %u)\n", r->m_n[0], r->m_n[1], r->m_n[2], r->m_n[3]);
    for (unsigned short k = 0; k < n; k++) {
        SResultEntry e;
        if (!r->Get(k, &e)) {
            Log(this, 1, "[--gsrv]      Invalid result at index %d\n", k);
            return false;
        }
        Log(this, 1, "[--gsrv]      Player [%s] values(%u %u %u %u)\n", e.m_Name, e.m_n[0], e.m_n[1], e.m_n[2],
            e.m_n[3]);
        CGSItem *c = m_Items.Get(m_Items.Find(e.m_Name));
        if (!c) {
            Log(this, 1, "[--gsrv]      Invalid name at index %d\n", k);
            return false;
        }
        if (c->m_n8) {
            Log(this, 1, "[--gsrv]      Duplicate name at index %d\n", k);
            return false;
        }
        c->m_n8 = 1;
    }
    it->m_Result.Copy(r);
    it->m_b131 = true;
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003d750
CGameServer::~CGameServer()
{
    Stop();
}

// FUNCTION: MULTIPLAYER 0x1003d820
bool CGameServer::OnGameResult(CStaticMessage *msg, ServerPlayer *p)
{
    SGameResult r;
    if (!m_Packer.UnpackGameResult(msg, &r)) {
        Log(this, 1, "[--gsrv] Incorrect gameresult message\n");
        return false;
    }
    if (p->m_nB4 < 3) {
        Log(this, 1, "[--gsrv] BOO: Player(%s:%d) is not registered. Game result is nonsense.\n", p->m_Name,
            (unsigned short)p->m_nId);
        return false;
    }
    if (p->m_b80C) {
        Log(this, 1, "[--gsrv] BOO: Player(%s:%d) is a spectator. Game result is nonsense.\n", p->m_Name,
            (unsigned short)p->m_nId);
        return false;
    }
    if (m_n20 != 2) {
        Log(this, 1, "[--gsrv] Player %s sent game result but game is not ended.\n", p->m_Name);
        return false;
    }
    return SetGameResult(p->m_Name, &r);
}

// FUNCTION: MULTIPLAYER 0x1003d930
// ??_GCGameServer

// FUNCTION: MULTIPLAYER 0x1003d950
bool CGameServer::HandleMessage(CStaticMessage *msg, ServerPlayer *p)
{
    if (msg->m_nType == 0xfa)
        msg->m_nId = p->m_nId;
    if (msg->m_nId != (unsigned short)p->m_nId) {
        Log(this, 1, "[--gsrv] Incorrect sender.\n");
        return false;
    }
    if (m_Ids.IsUsed(msg->m_nType))
        Log(this, 0, "[---msg] ->(%s)->%s\n", p->m_Name, msg->ToString());
    p->m_nD0 = m_n576C;
    switch (msg->m_nType) {
    case 0xfa:
        OnRegister(msg, p);
        return true;
    case 0xf0:
        OnServerTime(msg, p);
        return true;
    case 0xdb:
        OnLockSession(msg, p);
        return true;
    case 0xda:
        OnSessionInfo(msg, p);
        return true;
    case 0xd9:
        OnKick(msg, p);
        return true;
    case 0xdd:
        OnServerPing(msg, p);
        return true;
    case 0xd8:
        OnPlayerData(msg, p);
        return true;
    case 0xd4:
        OnUdpAddress(msg, p);
        return true;
    case 0xd7:
        OnStartGame(msg, p);
        return true;
    case 0xcf:
        OnGameResult(msg, p);
        return true;
    case 0xcc:
        OnConnectionInfo(msg, p);
        return true;
    }
    OnForward(msg, p);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003db20
bool CGameServer::ReadUdpMessages()
{
    bool ok = true;
    volatile bool more = true;   // FITTED: the original keeps the flag in its stack slot and re-tests it (no jump threading)
    int count = 0;
    if (m_Listener.IsReadable(&m_Udp)) {   // FITTED: the not-readable exit returns ok from the shared 1 (mov al, bl) at the end
        do {
            count++;
            int n = m_Udp.RecvFrom(m_UdpBuf, 0x400, &m_AddrC);
            if (n < 0) {
                if (!m_Udp.IsPending()) {
                    Log(this, 1, "[--gsrv] UDP Socket error: %d\n", m_Udp.GetError());
                    ok = false;
                    break;
                }
                more = false;
            } else if (m_MsgB.ReadMsg(m_UdpBuf, n, false, &m_Crypt) <= 0)
                Log(this, 1, "[--gsrv] Error in UDP message. Ignoring\n");
            else {
                ServerPlayer *p = m_Players.Find(m_MsgB.m_nId);
                if (!p)
                    Log(this, 1, "[--gsrv] Incorrect sender in UDP message. Ignoring\n");
                else if (m_MsgB.m_nType == 0xed)
                    OnUdpConnect(&m_MsgB, p, &m_AddrC);
                else if (m_AddrC.Equals(&p->m_TimerA))
                    HandleMessage(&m_MsgB, p);
                else
                    Log(this, 1, "[--gsrv] The sender(%d) in UDP message does not have the IP address %s:%d. Ignoring\n",
                        (unsigned short)p->m_nId, m_AddrC.GetString(), m_AddrC.GetPort());
            }
        } while (more && count <= 20);
    }
    return ok;
}

// FUNCTION: MULTIPLAYER 0x1003dca0
bool CGameServer::ReadTcpMessages()
{
    for (int i = 0; i < m_Players.m_nCount; i++) {
        ServerPlayer *p = m_Players.m_Players[i];
        if (p) {
            SByteFifo *f = p->m_pSendFifo;
            if (f->GetCount() > 0) {
                int n;
                while ((n = m_MsgB.ReadMsg(f->GetBuffer(), f->GetCount(), true, (CSimpleCrypt *)&p->m_QueueB)) > 0) {
                    HandleMessage(&m_MsgB, p);
                    f->Read(0, n);
                }
                if (n < 0) {
                    Log(this, 1, "[--gsrv] Error in message format. Disconnecting Player.\n");
                    DropPlayer(p);
                }
            }
        }
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003ddb0
bool CGameServer::Process()
{
    m_n576C = m_Timer.Elapsed();
    if (!CheckTimeout())
        return false;
    SelectSockets();
    AcceptPeer();
    ReadPlayers();
    if (!CheckPlayers())
        return false;
    ReadTcpMessages();
    ChooseMaster();
    ReadUdpMessages();
    SendLockState();
    CheckResults();
    return true;
}

// FUNCTION: MULTIPLAYER 0x10039f10
bool CGameServer::Accepts(SGSMsgHeader *msg)
{
    return true;
}

// FUNCTION: MULTIPLAYER 0x10039f20
template <> int TGSList<CGSItemBig>::Find(const char *name)
{
    for (int i = 0; i < m_nCount; i++)
        if (m_Items[i].Match(name))
            return i;
    return -1;
}

// FUNCTION: MULTIPLAYER 0x10039f70
template <> int TGSList<CGSItem>::Find(const char *name)
{
    for (int i = 0; i < m_nCount; i++)
        if (m_Items[i].Match(name))
            return i;
    return -1;
}

// FUNCTION: MULTIPLAYER 0x10039fc0
// ??_G of CGSItemBig

// FUNCTION: MULTIPLAYER 0x10039ff0
template <> void TGSList<CGSItemBig>::Clear()
{
    for (int i = 0; i < m_nCount; i++)
        m_Items[i].Release();
    m_nCount = 0;
}

// FUNCTION: MULTIPLAYER 0x1003a030
template <> void TGSList<CGSItem>::Clear()
{
    for (int i = 0; i < m_nCount; i++)
        m_Items[i].Release();
    m_nCount = 0;
}

// FUNCTION: MULTIPLAYER 0x1003a070
void CGameServer::Reset()
{
    m_Queue.Clear();
    m_b4FF4 = false;
    m_nConnections = 0;
    m_nMaxConnections = 0;
    m_bAF2 = false;
    m_nAF4 = 0;
    m_b187C = false;
    m_b187D = false;
    m_b187E = false;
    m_n1C = 0;
    m_n8 = 0;
    GSClearString(m_szA);
    m_b1A = false;
    m_n20 = 0;
    m_n24 = 0;
    m_n28 = 0;
    m_n2C = 0;
    m_List.Clear();
}

// FUNCTION: MULTIPLAYER 0x1003a0e0
bool CGameServer::Open(bool retry)
{
    if (!m_Accepted.Open(GSSOCK_TCP, &m_SockA, retry)) {
        Log(this, 1, "[--gsrv] Cannot create TCP socket\n");
        return false;
    }
    Log(this, 1, "[--gsrv] TCP socket OK. Bound to %s:%d\n", m_SockA.GetString(), m_SockA.GetPort());
    if (!m_Accepted.Listen(5)) {
        Log(this, 1, "[--gsrv] Cannot set TCP socket in listening mode\n");
        m_Accepted.Close();
        return false;
    }
    Log(this, 1, "[--gsrv] TCP socket set in listening mode\n");
    m_SockB.SetPort(m_SockA.GetPort() + 1);
    if (!m_Udp.Open(GSSOCK_UDP, &m_SockB, false)) {
        Log(this, 1, "[--gsrv] Cannot create UDP socket\n");
        m_Accepted.Close();
        return false;
    }
    Log(this, 1, "[--gsrv] UDP socket OK. Bound to %s:%d\n", m_SockB.GetString(), m_SockB.GetPort());
    if (!m_Udp.SetOption(1, false)) {
        Log(this, 1, "[--gsrv] Cannot set UDP socket in nonblocking mode\n");
        m_Accepted.Close();
        m_Udp.Close();
        return false;
    }
    Log(this, 1, "[--gsrv] UDP socket set in nonblocking mode\n");
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003a240
bool CGameServer::CloseSockets()
{
    m_Accepted.Close();
    Log(this, 1, "[--gsrv] TCP socket closed\n");
    m_Udp.Close();
    Log(this, 1, "[--gsrv] UDP socket closed\n");
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003a280
bool CGameServer::SendToPlayer(unsigned int id, CStaticMessage *msg)
{
    ServerPlayer *p = m_Players.Find(id);
    if (p) {
        if (m_Ids.IsUsed(msg->m_nType))
            Log(this, 0, "[---msg] <-(%s)<-%s\n", p->m_Name, msg->ToString());
        return p->Post((CStaticMessage *)msg);
    }
    if (m_Ids.IsUsed(msg->m_nType))
        Log(this, 0, "[---msg] <- <not_sent> (ID:%d)<-%s\n", id, msg->ToString());
    return false;
}

// FUNCTION: MULTIPLAYER 0x1003a320
bool CGameServer::SendToOthers(unsigned int id, CStaticMessage *msg)
{
    ServerPlayer *p = m_Players.Find(id);
    if (p) {
        if (m_Ids.IsUsed(msg->m_nType))
            Log(this, 0, "[---msg] <-(#%s)<-%s\n", p->m_Name, msg->ToString());
    } else if (m_Ids.IsUsed(msg->m_nType))
        Log(this, 0, "[---msg] <-(#ID:%d)<-%s\n", id, msg->ToString());
    for (int i = 0; i < m_Players.m_nCount; i++) {
        ServerPlayer *q = m_Players.m_Players[i];
        if (q && (unsigned short)q->m_nId != id)
            q->Post((CStaticMessage *)msg);
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003a3e0
bool CGameServer::SendToAll(CStaticMessage *msg)
{
    if (m_Ids.IsUsed(msg->m_nType))
        Log(this, 0, "[---msg] <-(ALL)<-%s\n", msg->ToString());
    for (int i = 0; i < m_Players.m_nCount; i++)
        if (m_Players.m_Players[i])
            m_Players.m_Players[i]->Post((CStaticMessage *)msg);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003a460
bool CGameServer::SendToOtherPlayers(unsigned int id, CStaticMessage *msg)
{
    ServerPlayer *p = m_Players.Find(id);
    if (p) {
        if (m_Ids.IsUsed(msg->m_nType))
            Log(this, 0, "[---msg] <-(p#%s)<-%s\n", p->m_Name, msg->ToString());
    } else if (m_Ids.IsUsed(msg->m_nType))
        Log(this, 0, "[---msg] <-(p#ID:%d)<-%s\n", id, msg->ToString());
    for (int i = 0; i < m_Players.m_nCount; i++) {
        ServerPlayer *q = m_Players.m_Players[i];
        if (q && (unsigned short)q->m_nId != id && !q->m_b80C)
            q->Post((CStaticMessage *)msg);
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003a530
bool CGameServer::SendToPlayers(CStaticMessage *msg)
{
    if (m_Ids.IsUsed(msg->m_nType))
        Log(this, 0, "[---msg] <-(pALL)<-%s\n", msg->ToString());
    for (int i = 0; i < m_Players.m_nCount; i++) {
        ServerPlayer *q = m_Players.m_Players[i];
        if (q && !q->m_b80C)
            q->Post((CStaticMessage *)msg);
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003a5b0
bool CGameServer::SendToSpectators(CStaticMessage *msg)
{
    if (m_Ids.IsUsed(msg->m_nType))
        Log(this, 0, "[---msg] <-(sALL)<-%s\n", msg->ToString());
    for (int i = 0; i < m_Players.m_nCount; i++) {
        ServerPlayer *q = m_Players.m_Players[i];
        if (q && q->m_b80C)
            q->Post((CStaticMessage *)msg);
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003a630
bool CGameServer::SelectSockets()
{
    m_Listener.Clear();
    m_Listener.Add(&m_Accepted, 1);
    m_Listener.Add(&m_Udp, 1);
    for (int i = 0; i < m_Players.m_nCount; i++) {
        ServerPlayer *p = m_Players.m_Players[i];
        if (p && p->m_nB4)
            m_Listener.Add(p->m_pLink, 1);
    }
    m_Listener.Select();
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003a6b0
bool CGameServer::LockSession(bool lock)
{
    Log(this, 1, "[--gsrv] Session locked (%d)\n", lock);
    m_b187C = lock;
    if (m_bRegistered) {
        m_Queue.m_b61 = lock;
        m_Queue.m_nStart = GSTime();
        g_GSRegistry.Update(&m_Queue);
    }
    vf10(lock);
    if (m_pHandlerA)
        m_pHandlerA->OnLock(lock);
    if (m_pHandlerB)
        m_pHandlerB->OnLock(lock);
    return true;
}

// The registration's second half: tell the player, the others and the lobby (FITTED name).
// FUNCTION: MULTIPLAYER 0x1003a730
bool CGameServer::RegisterPlayer(unsigned short id)
{
    ServerPlayer *p = m_Players.Find(id);
    if (!p)
        return false;
    p->SetState(3);
    Log(this, 1, "[--gsrv] Registering player (%s:%d %d)\n", p->m_Name, (unsigned short)p->m_nId, p->m_b80C);
    m_Packer.PackRegister2(&m_MsgA, p->m_nId, p->m_Name, m_Queue.m_Name, m_Queue.m_nMaxPlayers,
                           m_Queue.m_nMaxSpectators, (unsigned short)m_n8 > 0, m_bAF2);
    SendToPlayer((unsigned short)p->m_nId, &m_MsgA);
    m_Packer.PackNewPlayer(&m_MsgA, p->m_nId, p->m_Name, p->m_b80C);
    SendToOthers((unsigned short)p->m_nId, &m_MsgA);
    for (int i = 0; i < m_Players.m_nCount; i++) {
        ServerPlayer *q = m_Players.m_Players[i];
        if (q && q->m_nB4 >= 3 && (unsigned short)q->m_nId != (unsigned short)p->m_nId) {
            m_Packer.PackNewPlayer(&m_MsgA, q->m_nId, q->m_Name, q->m_b80C);
            SendToPlayer((unsigned short)p->m_nId, &m_MsgA);
            if (q->m_bA0) {
                unsigned int ipE = m_bAF2 ? q->m_TimerA.GetIp() : 0;
                unsigned short portE = m_bAF2 ? q->m_TimerA.GetPort() : 0;
                unsigned int ipI = m_bAF2 ? q->m_TimerB.GetIp() : 0;
                unsigned short portI = m_bAF2 ? q->m_TimerB.GetPort() : 0;
                m_Packer.PackUdpAddress(&m_MsgA, q->m_nId, ipE, portE, ipI, portI);
                SendToPlayer((unsigned short)p->m_nId, &m_MsgA);
            }
        }
    }
    if ((unsigned short)m_n8 > 0) {
        ServerPlayer *m = m_Players.Find((unsigned short)m_n8);
        if (m && m->m_nB4 >= 3) {
            m_Packer.PackNewMaster(&m_MsgA, m_n8);
            SendToPlayer((unsigned short)p->m_nId, &m_MsgA);
        }
    }
    m_Queue.AddPlayer(p->m_Name, &p->m_Stats, p->m_b80C);
    if (m_bRegistered)
        g_GSRegistry.Update(&m_Queue);
    m_Packer.PackSessionInfo(&m_MsgA, 0, m_Queue.m_n220, m_Queue.m_Info);
    SendToPlayer((unsigned short)p->m_nId, &m_MsgA);
    if (m_n20 == 1) {
        m_Packer.PackStartGame(&m_MsgA, true);
        SendToPlayer((unsigned short)p->m_nId, &m_MsgA);
    }
    vf05(p->m_nId, p->m_Name, p->m_b80C);
    if (m_pHandlerA)
        m_pHandlerA->OnNewPlayer(p->m_nId, p->m_Name, p->m_b80C);
    if (m_pHandlerB)
        m_pHandlerB->OnNewPlayer(p->m_nId, p->m_Name, p->m_b80C);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003aac0
bool CGameServer::UdpReady(unsigned short id, bool first)
{
    ServerPlayer *p = m_Players.Find(id);
    if (!p)
        return false;
    p->SetState(4);
    Log(this, 0, "[--gsrv] Player %s has the UDP channel ready\n", p->m_Name);
    m_Packer.PackUdpConnect(&m_MsgA);
    SendToPlayer(id, &m_MsgA);
    vf07(p->m_nId);
    if (first) {
        if (m_pHandlerA)
            m_pHandlerA->OnUdpReady(p->m_nId);
        if (m_pHandlerB)
            m_pHandlerB->OnUdpReady(p->m_nId);
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003ab80
bool CGameServer::SendServerTime(unsigned short id, unsigned int t, unsigned short v)
{
    ServerPlayer *p = m_Players.Find(id);
    if (!p)
        return false;
    unsigned int now = m_Timer.Elapsed();
    m_Packer.PackServerTime2(&m_MsgA, now, t, v);
    SendToPlayer((unsigned short)p->m_nId, &m_MsgA);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003abf0
bool CGameServer::RequestLock(short id, bool lock)
{
    if (id != m_n8)
        return false;
    if (lock) {
        m_b187D = true;
        m_b187E = false;
    } else {
        m_b187E = true;
        m_b187D = false;
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003ac30
bool CGameServer::Route(SGSMsgHeader *msg)
{
    if (!m_MsgA.MakeMsg(msg->m_nId, msg->m_nType, 3, 0, msg->m_Data, msg->m_nSize, msg->m_bReliable))
        return false;
    switch (msg->m_nDest) {
    case 5:
        SendToAll(&m_MsgA);
        return true;
    case 1:
        SendToOthers(msg->m_nId, &m_MsgA);
        return true;
    case 3:
        SendToPlayer(msg->m_nFrom, &m_MsgA);
        return true;
    case 6:
        SendToPlayers(&m_MsgA);
        return true;
    case 8:
        SendToOtherPlayers(msg->m_nId, &m_MsgA);
        return true;
    case 7:
        SendToSpectators(&m_MsgA);
        return true;
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003ad10
void CGameServer::SetMaster(const char *name, unsigned short id)
{
    Log(this, 1, "[--gsrv] SetMaster ('%s', %d)\n", name, id);
    m_n8 = id;
    CopyName(m_szA, name, 0x10);
    bool changed = false;
    if (GSStrCmp(name, m_Queue.m_Addr))
        changed = true;
    CopyName(m_Queue.m_Addr, name, 0x10);
    if (changed || id) {
        Log(this, 1, "[--gsrv] Announce new master to lobby and listeners ('%s')\n", name);
        if (m_bRegistered)
            g_GSRegistry.Update(&m_Queue);
        if (m_pHandlerA)
            m_pHandlerA->OnMaster(id);
        if (m_pHandlerB)
            m_pHandlerB->OnMaster(id);
        vf06(id);
        if (id) {
            Log(this, 1, "[--gsrv] Announce new master to players (%s)\n", name);
            m_Packer.PackNewMaster(&m_MsgA, id);
            SendToAll(&m_MsgA);
            bool g = m_n20 == 0;
            Log(this, 1, "[--gsrv] Announce new master about his options (i:%d, g:%d, b:%s)\n", m_b1A, g,
                GSBandwidthName(m_nAF4));
            m_Packer.PackEnableMaster(&m_MsgA, m_b1A, g, m_nAF4);
            SendToPlayer((unsigned short)m_n8, &m_MsgA);
        }
    }
}

// m_n1C 1 (no master name set, SetInfo("")): the first registered player that is not a spectator
// (m_b80C) becomes master; m_n1C 0: only the player with the master name given to Create.
// FUNCTION: MULTIPLAYER 0x1003ae70
bool CGameServer::ChooseMaster()
{
    if (m_n8)
        return true;
    if (m_n1C == 1) {
        for (int i = 0; i < m_Players.m_nCount; i++) {
            ServerPlayer *p = m_Players.m_Players[i];
            if (p && p->m_nB4 >= 3 && !p->m_b80C) {
                Log(this, 1, "[--gsrv] New master (%s -AUTO-)\n", p->m_Name);
                SetMaster(p->m_Name, p->m_nId);
                break;
            }
        }
        return true;
    }
    if (m_n1C == 0) {           // FITTED: positive test, the error return after the block (recipes item 37)
        for (int i = 0; i < m_Players.m_nCount; i++) {
            ServerPlayer *p = m_Players.m_Players[i];
            if (p && p->m_nB4 >= 3 && !p->m_b80C && !GSStrCmp(m_szA, p->m_Name)) {
                Log(this, 1, "[--gsrv] New master (%s -FIXED-)\n", p->m_Name);
                SetMaster(p->m_Name, p->m_nId);
                break;
            }
        }
        return true;
    }
    return false;
}

// FUNCTION: MULTIPLAYER 0x1003af90
bool CGameServer::DropPlayer(ServerPlayer *p)
{
    if (p) {
        p->m_pLink->Shutdown();
        p->m_pLink->Close();
        p->SetState(0);
        if (p->m_nId == m_n8) {
            Log(this, 1, "[--gsrv] Master left (%s)\n", p->m_Name);
            SetInfo("");
        }
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003aff0
bool CGameServer::Disconnect(ServerPlayer *p, int reason)
{
    if (p) {
        Log(this, 1, "[--gsrv] Player %s disconnected by the server (%s)\n", p->m_Name, GSDisconnectReason(reason));
        p->m_nB4 = 3;
        m_Packer.PackDisconnect(&m_MsgA, reason);
        p->Post((CStaticMessage *)&m_MsgA);
        DropPlayer(p);
        return true;
    }
    return false;
}

// Describes the session (name, master name, player and spectator limits (at most 8 together),
// password, version, info text, peer-to-peer flag, bandwidth class) and registers it on the LAN.
// FUNCTION: MULTIPLAYER 0x1003b060
bool CGameServer::Create(char *name, int unused, char *master, bool options, int maxPlayers, int maxSpectators,
                         char *password, char *version, char *info, bool p2p, unsigned short bandwidth)
{
    m_Queue.Clear();
    m_Queue.m_nStart = GSTime();
    m_Queue.m_n220 = 0;
    m_Queue.m_nEnd = 0;
    CopyName(m_Queue.m_Name, name, 0x21);
    CopyName(m_Queue.m_Addr, master, 0x10);
    SetInfo(master);
    m_b1A = options;
    CopyName(m_Queue.m_Host, m_szAddr, 0x10);
    m_Queue.m_nPort = m_SockA.GetPort();
    m_Queue.m_nMaxPlayers = maxPlayers;
    m_Queue.m_nMaxSpectators = maxSpectators;
    m_nMaxConnections = maxPlayers + maxSpectators;
    if (m_nMaxConnections > 8)
        return false;
    if (*password == 0) {
        m_Queue.m_b60 = false;
        GSClearString(m_Queue.m_Key);
    } else {
        m_Queue.m_b60 = true;
        CopyName(m_Queue.m_Key, password, 0x11);
    }
    CopyName(m_Queue.m_Info, info, 0x80);
    CopyName(m_Queue.m_Game, version, 0x21);
    if (m_bRegistered)
        g_GSRegistry.Add(&m_Queue);
    m_bAF2 = p2p;
    m_nAF4 = bandwidth;
    m_b4FF4 = true;
    m_n20 = 0;
    m_n24 = 0;
    m_n28 = 0;
    m_n2C = 0;
    m_List.Clear();
    if (p2p)
        Log(this, 1, "[--gsrv] >> SESSION CREATED (PEER TO PEER): [%s] - MAXP/MAXS %d/%d BW %s\n", name, maxPlayers,
            maxSpectators, GSBandwidthName(bandwidth));
    else
        Log(this, 1, "[--gsrv] >> SESSION CREATED (CLIENT SERVER): [%s] - MAXP/MAXS %d/%d BW %s\n", name, maxPlayers,
            maxSpectators, GSBandwidthName(bandwidth));
    Log(this, 1, "[--gsrv]    Master [%s] PwdSet %d Version [%s]\n", master, m_Queue.m_b60, version);
    Log(this, 1, "[--gsrv]    Will not start automatically\n");
    Log(this, 1, "[--gsrv]    Info: %s\n", info);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003b260
bool CGameServer::Kick(short id, unsigned short kick)
{
    if (id != m_n8)
        return false;
    ServerPlayer *p = m_Players.Find(kick);
    if (p) {
        Log(this, 1, "[--gsrv] Player %s(%d) was kicked by master.\n", p->m_Name, (unsigned short)p->m_nId);
        m_Packer.PackKick(&m_MsgA, kick);
        SendToOthers((unsigned short)p->m_nId, &m_MsgA);
        Disconnect(p, 4);
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003b2f0
bool CGameServer::SendServerPing(unsigned short id, unsigned int a, unsigned int b)
{
    ServerPlayer *p = m_Players.Find(id);
    if (!p)
        return false;
    m_Packer.PackServerPing(&m_MsgA, a, b);
    SendToPlayer((unsigned short)p->m_nId, &m_MsgA);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003b350
bool CGameServer::SetSessionInfo(unsigned short event, char *info)
{
    Log(this, 1, "[--gsrv] New session information set. Event: %d\n", event);
    Log(this, 1, "[--gsrv]    Info: %s\n", info);
    CopyName(m_Queue.m_Info, info, 0x80);
    if (m_bRegistered)
        g_GSRegistry.Update(&m_Queue);
    m_Packer.PackSessionInfo(&m_MsgA, event, m_Queue.m_n220, info);
    SendToAll(&m_MsgA);
    vf11(info);
    if (m_pHandlerA)
        m_pHandlerA->OnSessionInfo(info);
    if (m_pHandlerB)
        m_pHandlerB->OnSessionInfo(info);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003b410
bool CGameServer::OnUdpAddress(CStaticMessage *msg, ServerPlayer *p)
{
    unsigned short id;
    unsigned int ipE, ipI;
    unsigned short portE, portI;
    if (!m_Packer.UnpackUdpAddress(msg, &id, &ipE, &portE, &ipI, &portI)) {
        Log(this, 1, "[--gsrv] Incorrect udpaddress message\n");
        return false;
    }
    if (id != (unsigned short)p->m_nId) {
        Log(this, 1, "[--gsrv] Incorrect sender in udpaddress message\n");
        return false;
    }
    if (p->m_nB4 < 3) {
        Log(this, 1, "[--gsrv] BOO: Player(%s:%d) is not registered. UDP address is nonsense.\n", p->m_Name,
            (unsigned short)p->m_nId);
        return false;
    }
    if (ipE || portE) {
        Log(this, 1, "[--gsrv] Incorrect address in udpaddress message\n");
        return false;
    }
    if (!m_bAF2 && (ipI || portI)) {
        Log(this, 1, "[--gsrv] Received valid udpaddress but mode not P2P\n");
        return false;
    }
    if (p->m_bA0) {
        Log(this, 1, "[--gsrv] Received udpaddress message but address already set\n");
        return false;
    }
    CGSAddress *in = &p->m_TimerB;
    CGSAddress *ex = &p->m_TimerA;
    in->Set(ipI, portI);
    p->m_bA0 = true;
    ipE = m_bAF2 ? ex->GetIp() : 0;
    portE = m_bAF2 ? ex->GetPort() : 0;
    unsigned short pid = p->m_nId;
    Log(this, 1, "[--gsrv] UDP address: P(%s:%d) E(%s:%d) I(%s:%d)\n", p->m_Name, pid,
        p->m_TimerA.GetString(), portE, in->GetString(), portI);
    m_Packer.PackUdpAddress(&m_MsgA, p->m_nId, ipE, portE, ipI, portI);
    SendToOthers((unsigned short)p->m_nId, &m_MsgA);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003b600
bool CGameServer::SetPlayerData(unsigned short id, void *stats, void *data)
{
    ServerPlayer *p = m_Players.Find(id);
    if (!p)
        return false;
    p->SetStats((SPlayerStats *)stats);
    p->SetInfo(data);
    m_Queue.SetPlayerData(p->m_Name, &p->m_Stats);
    if (m_bRegistered)
        g_GSRegistry.Update(&m_Queue);
    vf08(id, stats, data);
    if (m_pHandlerA)
        m_pHandlerA->OnPlayerData(id, stats, data);
    if (m_pHandlerB)
        m_pHandlerB->OnPlayerData(id, stats, data);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003b6c0
bool CGameServer::SetConnectionInfo(unsigned short from, unsigned short id, unsigned int bps, bool sup)
{
    ServerPlayer *p = m_Players.Find(id);
    if (!p) {
        Log(this, 1, "[--gsrv] Player not found (player connection info): %d.\n", id);
        return false;
    }
    Log(this, 1, "[--gsrv] Player connection info: %s:%d bps=%d sup=%d.\n", p->m_Name, id, bps * 8, sup);
    m_Packer.PackMsgCC(&m_MsgA, id, bps, sup);
    SendToOthers(from, &m_MsgA);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003b750
template <> TGSList<CGSItemBig>::TGSList()
{
    m_nCount = 0;
}

// FUNCTION: MULTIPLAYER 0x1003b7b0
template <> CGSItemBig *TGSList<CGSItemBig>::Add()
{
    if (m_nCount >= 8)
        return 0;
    m_Items[m_nCount].Clear();
    return &m_Items[m_nCount++];
}

// FUNCTION: MULTIPLAYER 0x1003b830
// With a session deadline set (m_Queue.m_n220, ms): 30 s before it the session is locked, or the
// server shuts down when nobody is connected.  The controllers never set a deadline (Create clears it).
bool CGameServer::CheckTimeout()
{
    bool counting = false;   // FITTED: the original materialises m_n220 != 0 (setne cl / test cl, cl)
    if (m_bOpen && m_b4FF4)
        counting = m_Queue.m_n220 != 0;
    if (counting && (unsigned int)m_Queue.m_n220 < m_n576C + 30000) {
        if (m_Queue.m_nCountA <= 0) {
            GSLog("[--gsrv] TIME -30: NO PLAYERS. SHUTDOWN.\n");
            return false;
        }
        if (!m_b187C) {
            GSLog("[--gsrv] TIME -30: LOCK SESSION.\n");
            LockSession(true);
        }
    }
    return true;
}
