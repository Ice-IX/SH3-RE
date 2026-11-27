// GameClient.cpp - the game-service client (Multiplayer.act; the object starts at 0x10035660, its __FILE__ string is
// first referenced by the factory 0x10037e90).  Reconstruction: the file name, CGameClient and two member names are
// attested; the factory's new is on line 26 (at most 10 clients: 0x1005facc).  The class: GameClient.h.
#include "GameClient.h"
// (The comment lines below stand where the blank padding lines were: the factory's new must stay on line 26.)
// Transport: reliable messages travel over the TCP link to the server, unreliable ones over UDP, to the
// server or directly to a player once that player's UDP address is validated (ClientPlayer::m_nUdp:
// 1 its external, 2 its internal address).  Every packet is encrypted with one of the three ciphers.
// Session clock: every 3 s (while time is on and UDP works) the client sends SERVERTIME with a key and
// a sequence id; the reply carries the server's time, and half the round trip is added to it.  The
// last 16 samples are kept advanced to "now"; the clock is their lowest value plus the rounded mean
// excess over it (milliseconds).  GetServerTime returns that clock plus the local time elapsed since.
// UDP setup: UDPCONNECT is repeated every second until the server confirms; for direct play each
// player's addresses are probed with UDPCK, and the first answer decides which address is used.
// Times are in milliseconds (the high-resolution timer).
int CGameClient::s_nClients;    // 0x1005facc
#include "../../../Stability/Stability.h"
// FUNCTION: MULTIPLAYER 0x10037e90
short CreateGameClient(IGSClient **client)
{
    if (!client)
        return GSERR_NOARG;
    *client = 0;
    if (CGameClient::s_nClients > 10)
        return GSERR_TOOMANY;
    *client = new(__FILE__, __LINE__) CGameClient;
    if (!*client)
        return GSERR_NOMEM;
    CGameClient::s_nClients++;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10035660
CGameClient::~CGameClient()
{
}

// FUNCTION: MULTIPLAYER 0x10035700
short CGameClient::SetLocalAddress(const char *addr)
{
    m_nLocalIp = CGSAddress::ParseIp(addr);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10035720
short CGameClient::OpenSockets()
{
    if (!m_Tcp.Open(1, 0, 0)) {
        GSLog("Could not create TCP socket\n");
        return GSERR_OPEN;
    }
    if (!m_Udp.Open(2, 0, 0)) {
        GSLog("Could not create UDP socket\n");
        m_Tcp.Close();
        return GSERR_OPEN;
    }
    return 0;
}

// FUNC-EQ, P12 (99%: the original compares `cmp eax, edi` (the sent count first) in the sete/dec tail; `n != Send()` gives the tail with the operands swapped, `Send() != n` the sbb form).
// FUNCTION: MULTIPLAYER 0x10035780
short CGameClient::Send(CStaticMessage *msg)
{
    int n;
    CGSSocket *link;
    if (msg->m_bReliable) {
        n = msg->WriteMsg(m_Packet, sizeof(m_Packet), true, (CSimpleCrypt *)&m_CryptA);
        if (n <= 0)
            return GSERR_PACK;
        link = &m_Tcp;
    } else {
        n = msg->WriteMsg(m_Packet, sizeof(m_Packet), false, (CSimpleCrypt *)&m_CryptC);
        if (n <= 0)
            return GSERR_PACK;
        link = &m_Udp;
    }
    return n != link->Send(m_Packet, n) ? GSERR_SEND : 0;
}

// FUNCTION: MULTIPLAYER 0x10035800
short CGameClient::SendTo(CStaticMessage *msg, CGSAddress *to)
{
    if (msg->m_bReliable)
        return GSERR_PACK;
    int n = msg->WriteMsg(m_Packet, sizeof(m_Packet), false, (CSimpleCrypt *)&m_CryptC);
    if (n < 0)
        return GSERR_PACK;
    return m_Udp.SendTo(m_Packet, n, to) != n ? GSERR_SEND : 0;
}

// FUNCTION: MULTIPLAYER 0x10035870
short CGameClient::SendToPeer(CStaticMessage *msg, ClientPlayer *p)
{
    switch (p->m_nUdp) {
    case 1:
        return SendTo(msg, AddrA(p));
    case 2:
        return SendTo(msg, AddrB(p));
    }
    return GSERR_ADDRESS;
}

// FUNCTION: MULTIPLAYER 0x100358a0
short CGameClient::IsConnected()
{
    if (m_bConnected && m_bUdp)
        return 0;
    return GSERR_NOTREADY;
}

// FUNCTION: MULTIPLAYER 0x100358c0
short CGameClient::IsPlayerReady(unsigned short id)
{
    ClientPlayer *p = m_Players.Find(id);
    if (!p)
        return GSERR_RANGE;
    return p->m_nUdp != 0 ? 0 : GSERR_NOTREADY;
}

// FUNCTION: MULTIPLAYER 0x10035900
short CGameClient::SetTimeout(unsigned int ms)
{
    m_nTimeout = ms;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10035910
short CGameClient::SetCallback(IGSClientCallback *cb)
{
    m_pCallback = cb;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10035920
short CGameClient::LockSession(bool lock)
{
    m_Packer.PackLockSession(&m_Send, lock);
    return Send(&m_Send);
}

// FUNCTION: MULTIPLAYER 0x10035950
short CGameClient::SetSessionInfo(char *info)
{
    m_Packer.PackSessionInfo(&m_Send, 2, 0, info);
    return Send(&m_Send);
}

// FUNCTION: MULTIPLAYER 0x10035980
short CGameClient::Kick(unsigned short id)
{
    m_Packer.PackKick(&m_Send, id);
    return Send(&m_Send);
}

// FUNCTION: MULTIPLAYER 0x100359b0
short CGameClient::SetPlayerData(void *a, void *b)
{
    m_Packer.PackPlayerData(&m_Send, a, b);
    return Send(&m_Send);
}

// FUNCTION: MULTIPLAYER 0x100359e0
short CGameClient::StartGame()
{
    m_Packer.PackStartGame(&m_Send, true);
    return Send(&m_Send);
}

// FUNCTION: MULTIPLAYER 0x10035a10
short CGameClient::StopGame()
{
    m_Packer.PackStartGame(&m_Send, false);
    return Send(&m_Send);
}

// FUNCTION: MULTIPLAYER 0x10035a40
short CGameClient::SendGameResult(SGameResult *r)
{
    m_Packer.PackGameResult(&m_Send, r);
    return Send(&m_Send);
}

// FUNCTION: MULTIPLAYER 0x10035a70
short CGameClient::StartTime()
{
    ResetSync();
    m_bTime = true;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10035b00
short CGameClient::StopTime()
{
    ResetSync();
    m_bTime = false;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10035b90
short CGameClient::IsTimeValid()
{
    if (m_bConnected && m_bTime && m_bSynced)
        return 0;
    return GSERR_NOTREADY;
}

// FUNCTION: MULTIPLAYER 0x10035bc0
short CGameClient::GetServerTime(unsigned int *t)
{
    if (!t)
        return GSERR_NOARG;
    if (IsTimeValid()) {
        *t = 0;
        return GSERR_NOTREADY;
    }
    *t = m_Timer.Elapsed() + (m_nServerTime - m_nServerBase);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10035c20
short CGameClient::SendServerTime()
{
    if (m_bTime && m_bConnected && m_nId != 0) {
        unsigned int t = m_Timer.Elapsed();
        if ((m_nSyncTime == 0 || (int)(t - m_nSyncTime) > 3000) && m_bUdp) {
            m_nSyncId++;
            m_nSyncTime = t;
            m_Packer.PackServerTime(&m_Send, m_nSyncKey, m_nSyncId);
            Send(&m_Send);
        }
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10035cb0
short CGameClient::SendUdpConnect()
{
    if (!m_bUdp && m_bConnected && m_nId != 0) {
        if (m_nUdpConnectTime == 0 || (int)(m_nNow - m_nUdpConnectTime) >= 1000) {
            m_nUdpConnectTime = m_nNow;
            m_Packer.PackUdpConnect(&m_Send);
            Send(&m_Send);
        }
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10035d20
short CGameClient::Drop()
{
    Disconnect();
    if (m_pCallback)
        m_pCallback->OnDisconnected();
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10035d40
short CGameClient::OnUdpConnect(CStaticMessage *msg)
{
    if (!m_Packer.UnpackUdpConnect(msg))
        return GSERR_PACK;
    m_bUdp = true;
    return 0;
}

// The direct branch first (block order).
// FUNCTION: MULTIPLAYER 0x10035d70
short CGameClient::ProcessMessage_UDPAddress(CStaticMessage *msg)
{
    unsigned short id;
    unsigned int ipA;
    unsigned short portA;
    unsigned int ipB;
    unsigned short portB;
    char textA[16];
    char textB[16];
    if (!m_Packer.UnpackUdpAddress(msg, &id, &ipA, &portA, &ipB, &portB))
        return GSERR_PACK;
    CGSAddress::Format(ipA, textA);
    CGSAddress::Format(ipB, textB);
    GSLog(".player [%d] UDP address : E(%s:%d) I(%s:%d)\n", id, textA, portA, textB, portB);
    ClientPlayer *p = m_Players.Find(id);
    if (!p) {
        GSLog("CGameClient::ProcessMessage_UDPAddress ->Player not found [%d].\n", id);
        return GSERR_PACK;
    }
    p->m_bAddrA = false;
    p->m_bAddrB = false;
    if (m_bDirect) {
        AddrA(p)->Set(ipA, portA);
        AddrB(p)->Set(ipB, portB);
        if (ipA && portA)
            p->m_bAddrA = true;
        if (ipB && portB && (ipB != ipA || portA != portB))
            p->m_bAddrB = true;
        p->m_nUdp = 0;
        return 0;
    }
    p->m_nUdp = 1;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10035ec0
short CGameClient::OnUdpCheck(CStaticMessage *msg, CGSAddress *from)
{
    unsigned short id;
    unsigned int key;
    bool first;
    if (!m_Packer.UnpackUdpCheck(msg, &id, &key, &first))
        return GSERR_PACK;
    if (id != m_nId)
        return GSERR_PACK;
    GSLog(".UDPCK[first=%d](%s:%d)\n", first, from->GetString(), from->GetPort());
    m_Packer.PackUdpReply(&m_Send, id, key, first);
    SendTo(&m_Send, from);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10035f70
short CGameClient::OnUdpReply(CStaticMessage *msg)
{
    unsigned short id;
    unsigned int key;
    bool first;
    if (!m_Packer.UnpackUdpReply(msg, &id, &key, &first))
        return GSERR_PACK;
    if (id != msg->m_nId)
        return GSERR_PACK;
    if (key != 0)
        return GSERR_PACK;
    ClientPlayer *p = m_Players.Find(id);
    if (!p)
        return GSERR_PACK;
    GSLog(".UDPCKRPLY[%d][first=%d]\n", id, first);
    if (p->m_nUdp == 0) {
        p->m_nUdp = first ? 1 : 2;
        GSLog(".UDPCKRPLY VALIDATED\n");
    }
    return 0;
}

// The server packs (its time, the echoed key, the id): the server time is the second argument.  The nested ifs
// share the final `return 0` with the early exits (the original's tail).
// FUNCTION: MULTIPLAYER 0x10036020
short CGameClient::OnServerTime(CStaticMessage *msg)
{
    unsigned int server, key;
    unsigned short id;
    if (m_bTime) {
        if (!m_Packer.UnpackServerTime2(msg, &server, &key, &id))
            return GSERR_PACK;
        if (key == m_nSyncKey && id == m_nSyncId && m_nNow - m_nSyncTime < 2000 && m_nSyncTime != 0) {
            unsigned int now = m_Timer.Elapsed();
            unsigned int t = (now - m_nSyncTime) / 2 + server;
            if (!m_bSynced) {
                m_bSynced = true;
                for (int i = 0; i < GS_SYNC_SAMPLES; i++)
                    m_Samples[i] = t;
                m_nServerTime = t;
                m_nServerBase = now;
            } else {
                unsigned int d = now - m_nServerBase;
                unsigned int low = t;
                int i;
                for (i = 0; i < GS_SYNC_SAMPLES - 1; i++) {
                    m_Samples[i] = m_Samples[i + 1] + d;
                    if (m_Samples[i] < low)
                        low = m_Samples[i];
                }
                m_Samples[GS_SYNC_SAMPLES - 1] = t;
                unsigned int sum = 0;
                for (i = 0; i < GS_SYNC_SAMPLES; i++)
                    sum += m_Samples[i] - low;
                m_nServerBase = now;
                m_nServerTime = (sum + 8) / 16 + low;
            }
        }
    }
    return 0;
}



// FUNCTION: MULTIPLAYER 0x10036220
short CGameClient::OnPlayerData(CStaticMessage *msg)
{
    unsigned short id;
    char a[0x10];
    char b[0x40];
    if (!m_Packer.UnpackPlayerData2(msg, &id, a, b))
        return GSERR_PACK;
    if (m_pCallback)
        m_pCallback->OnPlayerData(id, a, b);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10036280
short CGameClient::OnPlayerLeft(CStaticMessage *msg)
{
    unsigned short id;
    if (!m_Packer.UnpackPlayerLeft(msg, &id))
        return GSERR_PACK;
    if (m_pCallback)
        m_pCallback->OnPlayerLeft(id);
    m_Players.RemoveById(id);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100362d0
short CGameClient::OnKick(CStaticMessage *msg)
{
    unsigned short id;
    if (!m_Packer.UnpackKick(msg, &id))
        return GSERR_PACK;
    if (m_pCallback)
        m_pCallback->OnKick(id);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10036310
short CGameClient::OnNewMaster(CStaticMessage *msg)
{
    unsigned short id;
    if (!m_Packer.UnpackNewMaster(msg, &id))
        return GSERR_PACK;
    if (m_pCallback)
        m_pCallback->OnNewMaster(id);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10036350
short CGameClient::OnEnableMaster(CStaticMessage *msg)
{
    bool a;
    bool b;
    unsigned short c;
    if (!m_Packer.UnpackEnableMaster(msg, &a, &b, &c))
        return GSERR_PACK;
    if (m_pCallback)
        m_pCallback->OnEnableMaster(a, b, c);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100363b0
short CGameClient::OnDisconnectReason(CStaticMessage *msg)
{
    unsigned int reason;
    if (!m_Packer.UnpackDisconnectReason(msg, &reason))
        return GSERR_PACK;
    if (m_pCallback)
        m_pCallback->OnDisconnectReason(reason);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100363f0
short CGameClient::OnSessionInfo(CStaticMessage *msg)
{
    unsigned short a;
    unsigned int b;
    char text[0x80];
    if (!m_Packer.UnpackSessionInfo(msg, &a, &b, text))
        return GSERR_PACK;
    if (m_pCallback)
        m_pCallback->OnSessionInfo(a, b, text);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10036460
short CGameClient::OnLockSession(CStaticMessage *msg)
{
    bool locked;
    if (!m_Packer.UnpackLockSession(msg, &locked))
        return GSERR_PACK;
    if (m_pCallback)
        m_pCallback->OnLockSession(locked);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100364a0
short CGameClient::OnText(CStaticMessage *msg)
{
    char text[0xfc];
    if (!m_Packer.UnpackText(msg, text))
        return GSERR_PACK;
    if (m_pCallback)
        m_pCallback->OnText(text);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10036500
short CGameClient::OnStartGame(CStaticMessage *msg)
{
    bool start;
    if (!m_Packer.UnpackStartGame(msg, &start))
        return GSERR_PACK;
    if (m_pCallback) {
        if (start)
            m_pCallback->OnGameStarted();
        else
            m_pCallback->OnGameStopped();
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10036550
short CGameClient::OnMsgCB(CStaticMessage *msg)
{
    bool b;
    if (!m_Packer.UnpackMsgCB(msg, &b))
        return GSERR_PACK;
    if (m_pCallback)
        m_pCallback->OnMsgCB(b);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10036590
short CGameClient::OnServerPing(CStaticMessage *msg)
{
    unsigned int id;
    unsigned int time;
    if (!m_Packer.UnpackServerPing(msg, &id, &time))
        return GSERR_PACK;
    if (id != m_nPingId || time != m_nPingTime)
        return 0;
    unsigned int ping = m_nNow - m_nPingTime;
    ClientPlayer *p = m_Players.Find(m_nId);
    if (!p)
        return GSERR_RANGE;
    p->m_nPings++;
    p->m_nPing = ping;
    unsigned int sent = m_nPingId ? m_nPingId : 1;
    unsigned int lost = m_nPingId - p->m_nPings;
    if (lost > sent)
        lost = sent;
    if (m_pCallback)
        m_pCallback->OnPing(m_nId, ping, lost * 100 / sent);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10036670
short CGameClient::OnTestResult(CStaticMessage *msg)
{
    unsigned short id;
    unsigned int rate;
    bool ok;
    if (!m_Packer.UnpackMsgCC(msg, &id, &rate, &ok))
        return GSERR_PACK;
    if (m_pCallback)
        m_pCallback->OnTestResult(id, rate, ok);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100366d0
short ReleaseGameClient(IGSClient *client)
{
    if (!client)
        return GSERR_NOARG;
    if (CGameClient::s_nClients <= 0)
        return GSERR_TOOMANY;
    client->SetCallback(0);
    operator delete(client);
    CGameClient::s_nClients--;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10036740
void CGameClient::Reset()
{
    m_bConnected = false;
    m_bUdp = false;
    m_nId = 0;
    m_Packer.m_nId = 0;
    m_nPingTime = 0;
    m_nLastRecv = 0;
    m_nPingId = 0;
    m_nUdpConnectTime = 0;
    m_nSyncKey = m_Timer.GetTime();
    m_nSyncId = 0;
    m_bTime = false;
    m_Timer.Reset();
    m_Fifo.Clear();
    m_CryptA.Reset();
    m_CryptB.Reset();
    m_ServerAddr.Reset();
    ResetSync();
    m_bInternal = false;
    m_bDirect = false;
    m_bUdpSent = false;
    m_nUdpCheckTime = 0;
    m_Players.Purge();
}

// FUNCTION: MULTIPLAYER 0x10036870
short CGameClient::Init()
{
    if (!m_Players.Init(8))
        return GSERR_NOMEM;
    m_nLocalIp = 0;
    Reset();
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100368b0
short CGameClient::Close()
{
    m_Tcp.Close();
    m_Udp.Close();
    m_nLocalIp = 0;
    Reset();
    m_Players.Shutdown();
    return 0;
}

// (was STUB at 57%: the address local's destructor calls and the shared failure tails; MATCH since)
// FUNCTION: MULTIPLAYER 0x100368f0
short CGameClient::Connect(char *name, const char *addr, unsigned short port, char *key, bool flag, char *game)
{
    Reset();
    short r = OpenSockets();
    if (r < 0)
        return r;
    CGSAddress a;
    if (!a.Lookup(addr, port))
        return GSERR_ADDRESS;
    if (!STAB_SEL(m_Tcp.ConnectTimed(&a, 12), m_Tcp.Connect(&a)))    // MP-206: the join waits at most 12 s for an unreachable host (21 s: the system timeout)
        return GSERR_CONNECT;
    if (!m_Tcp.SetOption(1, 0))
        return GSERR_SOCKET;
    m_Tcp.SetOption(2, 0);
    a.SetPort(port + 1);
    if (!m_Udp.Connect(&a))
        return GSERR_CONNECT;
    if (!m_Udp.SetOption(1, 0))
        return GSERR_SOCKET;
    m_ServerAddr.Copy(&a);
    m_bConnected = true;
    m_nLastRecv = m_Timer.Elapsed();
    m_Packer.PackRegister(&m_Send, name, key, flag, game);
    r = Send(&m_Send);
    if (r < 0)
        return r;
    m_bInternal = flag;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10036a60
short CGameClient::Disconnect()
{
    StopTime();
    m_Tcp.Close();
    m_Udp.Close();
    Reset();
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10036a90
short CGameClient::SendToServer(unsigned char type, char *data, short size, int mode)
{
    if (!m_Send.MakeMsg(m_nId, type, 4, 0, data, size, mode == 0))
        return GSERR_PACK;
    return Send(&m_Send);
}

// FUNCTION: MULTIPLAYER 0x10036af0
short CGameClient::SendToPlayer(unsigned short to, unsigned char type, char *data, short size, int mode, bool direct)
{
    if (!m_Send.MakeMsg(m_nId, type, 3, to, data, size, mode == 0))
        return GSERR_PACK;
    if (direct && m_bDirect && mode == 1) {
        ClientPlayer *p = m_Players.Find(to);
        if (!p)
            return GSERR_PACK;
        return SendToPeer(&m_Send, p);
    } else
        return Send(&m_Send);
}

// FUNCTION: MULTIPLAYER 0x10036b90
short CGameClient::SendToReady(unsigned char type, char *data, short size, int mode, bool direct)
{
    if (!m_Send.MakeMsg(m_nId, type, 7, 0, data, size, mode == 0))
        return GSERR_PACK;
    if (direct && m_bDirect && mode == 1) {
        int n = m_Players.m_n20;
        for (int i = 0; i < n; i++) {
            ClientPlayer *p = m_Players.GetChecked(i);
            if (p && p->m_bReady && p->m_nId != m_nId)
                SendToPeer(&m_Send, p);
        }
        return 0;
    }
    return Send(&m_Send);
}

// FUNCTION: MULTIPLAYER 0x10036c50
short CGameClient::SendToWaiting(unsigned char type, char *data, short size, int mode, bool direct)
{
    if (!m_Send.MakeMsg(m_nId, type, 8, 0, data, size, mode == 0))
        return GSERR_PACK;
    if (direct && m_bDirect && mode == 1) {
        int n = m_Players.m_n20;
        for (int i = 0; i < n; i++) {
            ClientPlayer *p = m_Players.GetChecked(i);
            if (p && !p->m_bReady && p->m_nId != m_nId)
                SendToPeer(&m_Send, p);
        }
        return 0;
    }
    return Send(&m_Send);
}

// FUNCTION: MULTIPLAYER 0x10036d10
short CGameClient::SendToNew(unsigned char type, char *data, short size, int mode, bool direct)
{
    if (!m_Send.MakeMsg(m_nId, type, 6, 0, data, size, mode == 0))
        return GSERR_PACK;
    if (direct && m_bDirect && mode == 1) {
        int n = m_Players.m_n20;
        for (int i = 0; i < n; i++) {
            ClientPlayer *p = m_Players.GetChecked(i);
            if (p && !p->m_bReady)
                SendToPeer(&m_Send, p);
        }
        return 0;
    }
    return Send(&m_Send);
}

// FUNCTION: MULTIPLAYER 0x10036dd0
short CGameClient::SendToOthers(unsigned char type, char *data, short size, int mode, bool direct)
{
    if (!m_Send.MakeMsg(m_nId, type, 1, 0, data, size, mode == 0))
        return GSERR_PACK;
    if (direct && m_bDirect && mode == 1) {
        int n = m_Players.m_n20;
        for (int i = 0; i < n; i++) {
            ClientPlayer *p = m_Players.GetChecked(i);
            if (p && p->m_nId != m_nId)
                SendToPeer(&m_Send, p);
        }
        return 0;
    }
    return Send(&m_Send);
}

// FUNCTION: MULTIPLAYER 0x10036e90
short CGameClient::SendToAll(unsigned char type, char *data, short size, int mode, bool direct)
{
    if (!m_Send.MakeMsg(m_nId, type, 5, 0, data, size, mode == 0))
        return GSERR_PACK;
    if (direct && m_bDirect && mode == 1) {
        int n = m_Players.m_n20;
        for (int i = 0; i < n; i++) {
            ClientPlayer *p = m_Players.GetChecked(i);
            if (p) {
                switch (p->m_nUdp) {
                case 1:
                    SendTo(&m_Send, AddrA(p));
                    break;
                case 2:
                    SendTo(&m_Send, AddrB(p));
                    break;
                }
            }
        }
        return 0;
    }
    return Send(&m_Send);
}

// FUNCTION: MULTIPLAYER 0x10036f50
short CGameClient::BeginTest(unsigned short id, int rate, int size, int time)
{
    if (IsConnected() < 0)
        return GSERR_STATE;
    int n = id;
    ClientPlayer *p = m_Players.Find(n);
    if (!p)
        return GSERR_RANGE;
    if (id != m_nId && p->m_nUdp == 0)
        return GSERR_NOTREADY;
    unsigned int now = m_Timer.Elapsed();
    if (!p->Begin(rate, size, time, now))
        return GSERR_STATE;
    GSLog("BEGINTEST (%d): bps %d, pktsize %d time %d (crt=%d)\n", n, rate * 8, size, time, now / 1000);
    return 0;
}

// Once UDP works: tell the server this client's local UDP address (direct play) or none; then, every
// second, probe the unvalidated players' external (first = true) and internal addresses with UDPCK.
// FUNCTION: MULTIPLAYER 0x10037020
short CGameClient::PollUdpAddress()
{
    if (m_bUdp && m_bConnected && m_nId != 0 && !m_bUdpSent) {
        unsigned int ip;
        unsigned short port;
        if (m_bDirect) {
            CGSAddress local;
            m_Udp.GetLocal(&local);
            unsigned int lip = local.GetIp();
            if (!lip)
                lip = CGSAddress::GetLocalIp();
            port = local.GetPort();
            ip = lip;
            if (m_nLocalIp)
                ip = m_nLocalIp;
            ClientPlayer *p = m_Players.Find(m_nId);
            if (p) {
                p->m_bAddrA = true;
                p->m_nUdp = 1;
                AddrA(p)->Set(lip, port);
            }
        } else {
            ip = 0;
            port = 0;
        }
        m_Packer.PackUdpAddress(&m_Send, m_nId, 0, 0, ip, port);
        Send(&m_Send);
        m_bUdpSent = true;
    }
    if (m_bDirect && m_bUdp && m_bConnected && m_nId != 0
        && (m_nUdpCheckTime == 0 || (int)(m_nNow - m_nUdpCheckTime) >= 1000)) {
        m_nUdpCheckTime = m_nNow;
        int n = m_Players.m_n20;
        for (int i = 0; i < n; i++) {
            ClientPlayer *p = m_Players.GetChecked(i);
            if (!p)
                continue;
            int id = p->m_nId;          // FITTED form: the id compared and sent once from a register
            if (id != m_nId && p->m_nUdp == 0) {
                if (p->m_bAddrA) {
                    m_Packer.PackUdpCheck(&m_Send, id, 0, true);
                    SendTo(&m_Send, AddrA(p));
                }
                if (p->m_bAddrB) {
                    m_Packer.PackUdpCheck(&m_Send, p->m_nId, 0, false);
                    SendTo(&m_Send, AddrB(p));
                }
            }
        }
    }
    return 0;
}

// Every 5 s: a ping to the server, and a peer ping (user type 0xD1: id + send time) to every other
// player whose UDP address is known; the answers give the per-player ping and loss (OnPing).
// FUNCTION: MULTIPLAYER 0x10037230
short CGameClient::PollPing()
{
    char data[8];
    if (m_bUdp && m_bConnected && m_nId != 0 && (m_nPingTime == 0 || (int)(m_nNow - m_nPingTime) >= 5000)) {
        m_nPingId++;
        m_nPingTime = m_nNow;
        m_Packer.PackServerPing(&m_Send, m_nPingId, m_nPingTime);
        Send(&m_Send);
        GSPutInt(data, m_nPingId);
        GSPutInt(data + 4, m_nPingTime);
        int n = m_Players.m_n20;
        for (int i = 0; i < n; i++) {
            ClientPlayer *p = m_Players.GetChecked(i);
            if (p && p->m_nId != m_nId && p->m_nUdp != 0)
                p->m_nPingsSent++;
        }
        SendToOthers(0xd1, data, 8, 1, true);
    }
    return 0;
}

// Bandwidth tests (BeginTest): during the test the client sends type-0xCE packets of the test
// size to the player at 75% of the requested rate (bytes per second); one second after the end the
// test passes if at least 80% arrived, and the result goes to the server and the callback.
// FUNCTION: MULTIPLAYER 0x10037340
short CGameClient::PollTests()
{
    int n = m_Players.m_n20;
    for (int i = 0; i < n; i++) {
        ClientPlayer *p = m_Players.GetChecked(i);
        unsigned int pct;               // FITTED: one variable for the percentage and the send quota (frame slots)
        if (!p)
            continue;
        if (p->m_bTest && m_nNow > p->m_nTestEnd + 1000) {
            p->m_bTest = false;
            unsigned int sent = p->m_nTestSent;
            pct = 0;
            unsigned int avg = 10000;
            if (sent > 0)
                pct = p->m_nTestRecv * 100 / sent;
            unsigned int recv = p->m_nTestRecv;
            if (recv > 0)
                avg = p->m_nTestDelay / recv;
            bool ok = pct >= 80;
            GSLog("ENDTEST (%d): sent %d, recv %d, avgd %d (pct=%d, crt=%d)\n", p->m_nId, sent, recv, avg, pct,
                  m_nNow / 1000);
            m_Packer.PackMsgCC(&m_Send, p->m_nId, p->m_nTestRate, ok);
            Send(&m_Send);
            if (m_pCallback)
                m_pCallback->OnTestResult(p->m_nId, p->m_nTestRate, ok);
        }
        if (p->m_bTest && m_nNow <= (unsigned int)p->m_nTestEnd) {
            if (p->m_nTestSize < 4)
                p->m_nTestSize = 4;
            unsigned int size = p->m_nTestSize + 50;
            if (size > 0x400)
                continue;
            unsigned int t = m_nNow - p->m_nTestStart;
            if (t > 60000)
                t = 0;
            pct = (unsigned int)p->m_nTestRate * 75 / 100 * t / 1000;     // the quota
        top:                            // FITTED form: item 6, the top-tested send loop
            while (p->m_nTestSent * size < pct) {
                p->m_nTestSent++;
                GSPutInt(m_Test, m_nNow);
                for (unsigned int k = 4; k < p->m_nTestSize; k++)
                    m_Test[k] = (char)rand();
                SendToPlayer(p->m_nId, 0xce, m_Test, p->m_nTestSize, 1, true);
                goto top;
            }
        }
    }
    return 0;
}

// Nothing received for m_nTimeout ms: disconnect with reason 12 (time-out).
// FUNCTION: MULTIPLAYER 0x10037580
short CGameClient::PollTimeout()
{
    if (m_bConnected && (int)(m_nNow - m_nLastRecv) >= (int)m_nTimeout) {
        if (m_pCallback)
            m_pCallback->OnDisconnectReason(12);
        Disconnect();
        if (m_pCallback)
            m_pCallback->OnDisconnected();
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100375d0
short CGameClient::OnRegister(CStaticMessage *msg)
{
    unsigned short id;
    char name[0x10];
    char key[0x24];
    unsigned int a;
    unsigned int b;
    bool c;
    bool direct;
    if (!m_Packer.UnpackRegister2(msg, &id, name, key, &a, &b, &c, &direct))
        return GSERR_PACK;
    m_nId = id;
    m_Packer.m_nId = id;
    m_bDirect = direct;
    ClientPlayer *p = m_Players.AddNext();
    if (p) {
        p->Reset();
        p->m_nId = m_nId;
        ((CGSItemBase *)p)->SetName(name);   // the item base's (ClientPlayer : CGSItemBase, GSItem.h)
        p->m_bReady = m_bInternal;
    }
    if (m_pCallback)
        m_pCallback->OnRegister(m_nId, key, a, b, name, c, direct);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100376b0
short CGameClient::OnNewPlayer(CStaticMessage *msg)
{
    unsigned short id;
    char name[0x10];
    bool flag;
    if (!m_Packer.UnpackNewPlayer(msg, &id, name, &flag))
        return GSERR_PACK;
    ClientPlayer *p = m_Players.AddNext();
    if (p) {
        p->Reset();
        p->m_nId = id;
        ((CGSItemBase *)p)->SetName(name);
        p->m_bReady = flag;
    }
    if (m_pCallback)
        m_pCallback->OnNewPlayer(id, name, flag);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10037740
short CGameClient::OnPeerPing(CStaticMessage *msg)
{
    if (msg->m_nSize == 8)
        SendToPlayer(msg->m_nId, 0xd0, msg->m_Data, 8, 1, true);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10037770
short CGameClient::OnPeerPingReply(CStaticMessage *msg)
{
    if (msg->m_nSize != 8)
        return 0;
    unsigned int id = GSGetInt(msg->m_Data);
    unsigned int time = GSGetInt(msg->m_Data + 4);
    if (id != m_nPingId)
        return 0;
    if (time != m_nPingTime)
        return 0;
    unsigned int ping = (m_nNow - m_nPingTime) / 2;
    ClientPlayer *p = m_Players.Find(msg->m_nId);
    if (!p)
        return GSERR_RANGE;
    p->m_nPings++;
    p->m_nPing = ping;
    unsigned int sent = p->m_nPingsSent ? p->m_nPingsSent : 1;
    unsigned int lost = p->m_nPingsSent - p->m_nPings;
    if (lost > sent)
        lost = sent;
    if (m_pCallback)
        m_pCallback->OnPing(msg->m_nId, ping, lost * 100 / sent);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10037830
short CGameClient::OnTestData(CStaticMessage *msg)
{
    int size = msg->m_nSize;
    if (size < 4 || (unsigned int)size > 0x400)
        return 0;
    memcpy(m_Test, msg->m_Data, size);
    for (int i = 4; i < size; i++)
        m_Test[i] ^= 0xaa;
    SendToPlayer(msg->m_nId, 0xcd, m_Test, size, 1, true);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100378a0
short CGameClient::OnTestEcho(CStaticMessage *msg)
{
    if (msg->m_nSize < 4)
        return 0;
    unsigned int t = GSGetInt(msg->m_Data);
    if (t > m_nNow)
        return 0;
    if (t + 1000 < m_nNow)
        return 0;
    unsigned int d = m_nNow - t;
    ClientPlayer *p = m_Players.Find(msg->m_nId);
    if (!p)
        return GSERR_RANGE;
    if (p->m_bTest && m_nNow <= (unsigned int)p->m_nTestEnd + 1000) {
        p->m_nTestRecv++;
        p->m_nTestDelay += d;
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10037940
short CGameClient::OnUserMessage(CStaticMessage *msg)
{
    if (m_pCallback)
        m_pCallback->OnMessage(msg->m_nId, msg->m_nType, msg->m_Data, (unsigned short)msg->m_nSize);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10037980
CGameClient::CGameClient()
{
    m_pCallback = 0;
    m_nTimeout = 30000;
    m_Fifo.Init(m_FifoBuf, sizeof(m_FifoBuf));
    m_nNow = 0;
    m_nLocalIp = 0;
    memset(m_Test, 0x47, sizeof(m_Test));
    Reset();
}

// Dispatch of a message from the server (names: GSNames.cpp): 0xFA REGISTER (our id), 0xED
// UDPCONNECT, 0xF0 SERVERTIME, 0xF3 NEWPLAYER, 0xD8 PLAYERDATA, 0xF2 PLAYERLEFT, 0xD9 KICK, 0xF1
// NEWMASTER, 0xD5 ENABLEMASTER, 0xDC DISCONNECT (reason), 0xDA SESSIONINFO, 0xDB LOCKSESSION, 0xD6
// text, 0xD7 STARTGAME, 0xDD SERVERPING, 0xD4 UDPADDRESS, 0xD1/0xD0 PLAYERPING/-REPLY, 0xCE..0xCC the
// bandwidth test, 0xCB a server notice (OnMsgCB); any other type is a game message for the callback.
// FUNCTION: MULTIPLAYER 0x10037a70
short CGameClient::ProcessMessage(CStaticMessage *msg)
{
    short r;
    switch (msg->m_nType) {
    case 0xfa:
        r = OnRegister(msg);
        break;
    case 0xed:
        r = OnUdpConnect(msg);
        break;
    case 0xf0:
        r = OnServerTime(msg);
        break;
    case 0xf3:
        r = OnNewPlayer(msg);
        break;
    case 0xd8:
        r = OnPlayerData(msg);
        break;
    case 0xf2:
        r = OnPlayerLeft(msg);
        break;
    case 0xd9:
        r = OnKick(msg);
        break;
    case 0xf1:
        r = OnNewMaster(msg);
        break;
    case 0xd5:
        r = OnEnableMaster(msg);
        break;
    case 0xdc:
        r = OnDisconnectReason(msg);
        break;
    case 0xda:
        r = OnSessionInfo(msg);
        break;
    case 0xdb:
        r = OnLockSession(msg);
        break;
    case 0xd6:
        r = OnText(msg);
        break;
    case 0xd7:
        r = OnStartGame(msg);
        break;
    case 0xdd:
        r = OnServerPing(msg);
        break;
    case 0xd4:
        r = ProcessMessage_UDPAddress(msg);
        break;
    case 0xd1:
        r = OnPeerPing(msg);
        break;
    case 0xd0:
        r = OnPeerPingReply(msg);
        break;
    case 0xce:
        r = OnTestData(msg);
        break;
    case 0xcd:
        r = OnTestEcho(msg);
        break;
    case 0xcc:
        r = OnTestResult(msg);
        break;
    case 0xcb:
        r = OnMsgCB(msg);
        break;
    default:
        r = OnUserMessage(msg);
        break;
    }
    m_nLastRecv = m_nNow;
    return r;
}

// A UDP packet from another player (direct play): accepted only from one of that player's known
// addresses; game messages only once the address is validated.
// FUNCTION: MULTIPLAYER 0x10037d70
short CGameClient::ProcessPeerMessage(CStaticMessage *msg, CGSAddress *from)
{
    ClientPlayer *p = m_Players.Find(msg->m_nId);
    if (!p)
        return GSERR_PACK;
    bool ok = p->m_bAddrA && AddrA(p)->Equals(from) || p->m_bAddrB && AddrB(p)->Equals(from);
    if (!ok)
        return GSERR_ADDRESS;
    short r;
    switch (msg->m_nType) {
    case 0xd3:
        r = OnUdpCheck(msg, from);
        break;
    case 0xd2:
        r = OnUdpReply(msg);
        break;
    case 0xd1:
        r = OnPeerPing(msg);
        break;
    case 0xd0:
        r = OnPeerPingReply(msg);
        break;
    case 0xce:
        r = OnTestData(msg);
        break;
    case 0xcd:
        r = OnTestEcho(msg);
        break;
    default:
        GSLog("(p2p)");
        if (p->m_nUdp == 0)
            r = GSERR_ADDRESS;
        else
            r = OnUserMessage(msg);
        break;
    }
    return r;
}

// FUNCTION: MULTIPLAYER 0x10037ef0
short CGameClient::Poll_ReadTCPMessages()
{
    int n = m_Tcp.Recv(m_Packet, sizeof(m_Packet));
    if (n < 0) {
        if (m_Tcp.IsPending())
            return 0;
        GSLog("CGameClient::Poll_ReadTCPMessages (): Error on recv (%d)\n", m_Tcp.GetError());
        Disconnect();
        if (m_pCallback)
            m_pCallback->OnDisconnected();
        return 0;
    }
    if (n == 0) {
        GSLog("CGameClient::Poll_ReadTCPMessages (): Connection closed by peer.\n", m_Tcp.GetError());
        Disconnect();
        if (m_pCallback)
            m_pCallback->OnDisconnected();
        return 0;
    }
    if (!m_Fifo.Write(m_Packet, n)) {
        GSLog("CGameClient::Poll_ReadTCPMessages (): Not enough memory.\n");
        STAB_DO(Disconnect(); if (m_pCallback) m_pCallback->OnDisconnected()) return GSERR_NOMEM;    // MP-203: the stream has lost bytes: drop the connection (Process returned here every frame, without timeout)
    }
top:                                // FITTED form: item 6, the top-tested loop
    for (;;) {
        n = m_Recv.ReadMsg(m_Fifo.GetBuffer(), m_Fifo.GetCount(), true, (CSimpleCrypt *)&m_CryptB);
        if (n < 0) {
            GSLog("CGameClient::Poll_ReadTCPMessages (): Error in ReadMsg (%d).\n", n);
            Drop();
            return 0;
        }
        if (n <= 0)
            break;
        ProcessMessage(&m_Recv);
        m_Fifo.Read(0, n);
        goto top;
    }
    return 0;
}

// The result local: the ignored types return 0 as `xor eax, eax` (a register assignment, not a short constant).
// FUNCTION: MULTIPLAYER 0x10038010
short CGameClient::ProcessUdpMessage(CStaticMessage *msg, CGSAddress *from)
{
    short r;
    switch (msg->m_nType) {
    case 0xcb:
    case 0xcc:
    case 0xd4:
    case 0xd5:
    case 0xd6:
    case 0xd7:
    case 0xd8:
    case 0xd9:
    case 0xda:
    case 0xdb:
    case 0xdc:
    case 0xdd:
    case 0xf0:
    case 0xf1:
    case 0xf2:
    case 0xf3:
        r = 0;
        break;
    default:
        r = ProcessPeerMessage(msg, from);
    }
    return r;
}

// FUNCTION: MULTIPLAYER 0x10038080
short CGameClient::Poll_ReadUDPMessages()
{
    for (int i = 0; i < 20; i++) {
        int n = m_Udp.RecvFrom(m_Packet, sizeof(m_Packet), &m_From);
        if (n <= 0)
            break;
        bool server = m_From.Equals(&m_ServerAddr);
        if (m_Recv.ReadMsg(m_Packet, n, false, (CSimpleCrypt *)&m_CryptC) > 0) {
            if (server)
                ProcessMessage(&m_Recv);
            else if (m_bDirect)
                ProcessUdpMessage(&m_Recv, &m_From);
        }
    }
    return 0;
}

// One network step (called every frame through the controller): read TCP and up to 20 UDP packets,
// then the periodic jobs (clock sync, UDP connect, address exchange, pings, tests, time-out).
// FUNCTION: MULTIPLAYER 0x10038140
short CGameClient::Process()
{
    m_nNow = m_Timer.Elapsed();
    short r = Poll_ReadTCPMessages();
    if (r < 0)
        return r;
    r = Poll_ReadUDPMessages();
    if (r < 0)
        return r;
    r = SendServerTime();
    if (r < 0)
        return r;
    r = SendUdpConnect();
    if (r < 0)
        return r;
    r = PollUdpAddress();
    if (r < 0)
        return r;
    r = PollPing();
    if (r < 0)
        return r;
    r = PollTests();
    if (r < 0)
        return r;
    r = PollTimeout();
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10036720
// ??_GCGameClient
