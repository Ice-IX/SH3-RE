// GameClient.h - the game-service client (GameClient.cpp; Multiplayer.act 0x10035660-0x100381c3, the first .\Source
// object after the MessageNet thunks).  FITTED: the header and every name in it except CGameClient,
// ProcessMessage_UDPAddress and Poll_ReadTCPMessages (attested by its log texts).  CGameClient (0x78e8 bytes,
// vftable 0x100512e8, 30 slots) keeps a TCP link and a UDP socket to the game server: it registers, receives the
// system messages (GSPacker.cpp; types 0xcb..0xfa) and the game's own messages, synchronises a server clock from 16
// samples, pings the server and the other players, finds the players' UDP addresses (external and internal, checked
// with UDPCK messages) for direct peer-to-peer sending and runs bandwidth tests.  The callback (+0x04) is the
// controller's client (Client.cpp).
#ifndef GAMECLIENT_H
#define GAMECLIENT_H

#include <winsock2.h>          // CGSAddress::SetPort is windows.h's SetPortA, as in GSAddress.cpp (nineteenth pass)
#include <stdlib.h>
#include "../../../Kernel/Kernel.h"
#include "ClientPlayerList.h"
#include "GSBitStream.h"
#include "GSMessage.h"
#include "GSPacker.h"

#define GSERR_RANGE     (-1005)
#define GSERR_STATE     (-1006)
#define GSERR_PACK      (-1010)
#define GSERR_SOCKET    (-1100)
#define GSERR_CONNECT   (-1101)
#define GSERR_NOTREADY  (-1102)
#define GSERR_SEND      (-1103)
#define GSERR_ADDRESS   (-1105)
#define GSERR_OPEN      (-1106)

// The library's helpers (FITTED views; the calls bind by address).
void GSLog(const char *fmt, ...);                           // 0x10041430
void GSPutInt(char *p, unsigned int v);                     // 0x10041810
unsigned int GSGetInt(char *p);                             // 0x10041840

#ifndef GS_CLASS_CGSTIMER
#define GS_CLASS_CGSTIMER
class CGSTimer                                  // GSTimerBase.cpp (0x14 bytes)
{
public:
    CGSTimer();                                 // 0x100422f0
    virtual void Reset();
    virtual unsigned int Elapsed();
    virtual unsigned int Delta();
    virtual void Wait(unsigned int ms);
    virtual void WaitUntil(unsigned int t);
    virtual unsigned int GetTime();
    virtual ~CGSTimer();                        // 0x10042240
    unsigned int m_nStart;
    unsigned int m_nLast;
    int          m_n[2];
};
#endif

class CGSHiResTimer : public CGSTimer           // GSTimer.cpp (0x38 bytes)
{
public:
    CGSHiResTimer();                            // 0x100405a0
    virtual void Reset();
    virtual unsigned int Elapsed();
    virtual unsigned int Delta();
    virtual ~CGSHiResTimer();                   // 0x10040490
    __int64 m_nFreq;
    __int64 m_nStart64;
    __int64 m_nLast64;
    bool    m_bHiRes;
};

// The client's callback (the controller's CClient, Client.cpp).
class IGSClientCallback
{
public:
    virtual void OnRegister(unsigned short id, char *key, unsigned int a, unsigned int b, char *name, bool c,
                            bool direct) = 0;
    virtual void OnNewPlayer(unsigned short id, char *name, bool flag) = 0;
    virtual void OnPlayerLeft(unsigned short id) = 0;
    virtual void OnNewMaster(unsigned short id) = 0;
    virtual void OnDisconnected() = 0;
    virtual void OnMessage(unsigned short from, unsigned char type, char *data, unsigned short size) = 0;
    virtual void OnKick(unsigned short id) = 0;
    virtual void OnSessionInfo(unsigned short a, unsigned int b, char *text) = 0;
    virtual void OnLockSession(bool locked) = 0;
    virtual void OnDisconnectReason(unsigned int reason) = 0;
    virtual void OnPlayerData(unsigned short id, char *a, char *b) = 0;
    virtual void OnEnableMaster(bool a, bool b, unsigned short c) = 0;
    virtual void OnText(char *text) = 0;
    virtual void OnPing(unsigned short id, unsigned int ping, unsigned int loss) = 0;
    virtual void OnGameStarted() = 0;
    virtual void OnGameStopped() = 0;
    virtual void OnMsgCB(bool b) = 0;
    virtual void OnTestResult(unsigned short id, unsigned int rate, bool ok) = 0;
};

#define GS_SYNC_SAMPLES 16

class IGSClient                 // the client interface the controller uses (Client.cpp's IGSClient view)
{
public:
    virtual short Init() = 0;
    virtual short Close() = 0;
    virtual short Process() = 0;
    virtual short SetLocalAddress(const char *addr) = 0;
    virtual short Connect(char *name, const char *addr, unsigned short port, char *key, bool flag, char *game) = 0;
    virtual short Disconnect() = 0;
    virtual short IsConnected() = 0;
    virtual short IsPlayerReady(unsigned short id) = 0;
    virtual short SetTimeout(unsigned int ms) = 0;
    virtual short SetCallback(IGSClientCallback *cb) = 0;
    virtual short SendToServer(unsigned char type, char *data, short size, int mode) = 0;
    virtual short SendToPlayer(unsigned short to, unsigned char type, char *data, short size, int mode, bool direct) = 0;
    virtual short SendToOthers(unsigned char type, char *data, short size, int mode, bool direct) = 0;
    virtual short SendToAll(unsigned char type, char *data, short size, int mode, bool direct) = 0;
    virtual short SendToWaiting(unsigned char type, char *data, short size, int mode, bool direct) = 0;
    virtual short SendToNew(unsigned char type, char *data, short size, int mode, bool direct) = 0;
    virtual short SendToReady(unsigned char type, char *data, short size, int mode, bool direct) = 0;
    virtual short StartTime() = 0;
    virtual short StopTime() = 0;
    virtual short IsTimeValid() = 0;
    virtual short GetServerTime(unsigned int *t) = 0;
    virtual short LockSession(bool lock) = 0;
    virtual short SetSessionInfo(char *info) = 0;
    virtual short Kick(unsigned short id) = 0;
    virtual short SetPlayerData(void *a, void *b) = 0;
    virtual short StartGame() = 0;
    virtual short StopGame() = 0;
    virtual short SendGameResult(SGameResult *r) = 0;
    virtual short BeginTest(unsigned short id, int rate, int size, int time) = 0;
};

class CGameClient : public IGSClient
{
public:
    IGSClientCallback *m_pCallback;     // +0x0004
    bool           m_bConnected;        // +0x0008
    char           m_Pad9[3];
    CGSSocket    m_Tcp;               // +0x000C
    CGSSocket    m_Udp;               // +0x0048
    unsigned int   m_nLocalIp;          // +0x0084
    CGSAddress   m_ServerAddr;        // +0x0088
    CGSAddress   m_From;              // +0x00B4
    SByteFifo      m_Fifo;              // +0x00E0
    char           m_FifoBuf[10000];    // +0x00F0
    unsigned short m_nId;               // +0x2800
    CStaticMessage m_Send;              // +0x2804
    char           m_SendPad[0x100];
    CStaticMessage m_Recv;              // +0x3E08
    char           m_RecvPad[0x100];
    CGSPacker      m_Packer;            // +0x540C
    unsigned int   m_nPingTime;         // +0x5D24
    unsigned int   m_nLastRecv;         // +0x5D28
    unsigned int   m_nPingId;           // +0x5D2C
    unsigned int   m_nUdpConnectTime;   // +0x5D30
    unsigned int   m_nSyncTime;         // +0x5D34
    unsigned int   m_nTimeout;          // +0x5D38
    unsigned int   m_nSyncKey;          // +0x5D3C
    unsigned short m_nSyncId;           // +0x5D40
    bool           m_bSynced;           // +0x5D42
    unsigned int   m_nServerTime;       // +0x5D44
    unsigned int   m_nServerBase;       // +0x5D48
    unsigned int   m_Samples[GS_SYNC_SAMPLES];  // +0x5D4C
    bool           m_bUdp;              // +0x5D8C
    bool           m_bTime;             // +0x5D8D
    CGSHiResTimer  m_Timer;             // +0x5D90
    unsigned int   m_nNow;              // +0x5DC8
    bool           m_bInternal;         // +0x5DCC
    bool           m_bDirect;           // +0x5DCD
    bool           m_bUdpSent;          // +0x5DCE
    unsigned int   m_nUdpCheckTime;     // +0x5DD0
    ClientPlayerList m_Players;         // +0x5DD4
    CSimpleCrypt   m_CryptA;            // +0x5E00
    CSimpleCrypt   m_CryptB;            // +0x604C
    CSimpleCrypt   m_CryptC;            // +0x6298
    char           m_Packet[0x1000];    // +0x64E4
    char           m_Test[0x400];       // +0x74E4

    static int s_nClients;              // live clients (at most 10)

    CGameClient();
    virtual short Init();
    virtual short Close();
    virtual short Process();
    virtual short SetLocalAddress(const char *addr);
    virtual short Connect(char *name, const char *addr, unsigned short port, char *key, bool flag, char *game);
    virtual short Disconnect();
    virtual short IsConnected();
    virtual short IsPlayerReady(unsigned short id);
    virtual short SetTimeout(unsigned int ms);
    virtual short SetCallback(IGSClientCallback *cb);
    virtual short SendToServer(unsigned char type, char *data, short size, int mode);
    virtual short SendToPlayer(unsigned short to, unsigned char type, char *data, short size, int mode, bool direct);
    virtual short SendToOthers(unsigned char type, char *data, short size, int mode, bool direct);
    virtual short SendToAll(unsigned char type, char *data, short size, int mode, bool direct);
    virtual short SendToWaiting(unsigned char type, char *data, short size, int mode, bool direct);
    virtual short SendToNew(unsigned char type, char *data, short size, int mode, bool direct);
    virtual short SendToReady(unsigned char type, char *data, short size, int mode, bool direct);
    virtual short StartTime();
    virtual short StopTime();
    virtual short IsTimeValid();
    virtual short GetServerTime(unsigned int *t);
    virtual short LockSession(bool lock);
    virtual short SetSessionInfo(char *info);
    virtual short Kick(unsigned short id);
    virtual short SetPlayerData(void *a, void *b);
    virtual short StartGame();
    virtual short StopGame();
    virtual short SendGameResult(SGameResult *r);
    virtual short BeginTest(unsigned short id, int rate, int size, int time);
    virtual ~CGameClient();

    void ResetSync()
    {
        m_bSynced = false;
        m_nSyncTime = 0;
        m_nServerTime = 0;
        m_nServerBase = 0;
        for (int i = 0; i < GS_SYNC_SAMPLES; i++)
            m_Samples[i] = 0;
    }
    short OpenSockets();
    short Send(CStaticMessage *msg);
    short SendTo(CStaticMessage *msg, CGSAddress *to);
    short SendToPeer(CStaticMessage *msg, ClientPlayer *p);
    short SendServerTime();
    short SendUdpConnect();
    short Drop();
    short OnUdpConnect(CStaticMessage *msg);
    short ProcessMessage_UDPAddress(CStaticMessage *msg);
    short OnUdpCheck(CStaticMessage *msg, CGSAddress *from);
    short OnUdpReply(CStaticMessage *msg);
    short OnServerTime(CStaticMessage *msg);
    short OnPlayerData(CStaticMessage *msg);
    short OnPlayerLeft(CStaticMessage *msg);
    short OnKick(CStaticMessage *msg);
    short OnNewMaster(CStaticMessage *msg);
    short OnEnableMaster(CStaticMessage *msg);
    short OnDisconnectReason(CStaticMessage *msg);
    short OnSessionInfo(CStaticMessage *msg);
    short OnLockSession(CStaticMessage *msg);
    short OnText(CStaticMessage *msg);
    short OnStartGame(CStaticMessage *msg);
    short OnMsgCB(CStaticMessage *msg);
    short OnServerPing(CStaticMessage *msg);
    short OnTestResult(CStaticMessage *msg);
    void Reset();
    short PollUdpAddress();
    short PollPing();
    short PollTests();
    short PollTimeout();
    short OnRegister(CStaticMessage *msg);
    short OnNewPlayer(CStaticMessage *msg);
    short OnPeerPing(CStaticMessage *msg);
    short OnPeerPingReply(CStaticMessage *msg);
    short OnTestData(CStaticMessage *msg);
    short OnTestEcho(CStaticMessage *msg);
    short OnUserMessage(CStaticMessage *msg);
    short ProcessMessage(CStaticMessage *msg);
    short ProcessPeerMessage(CStaticMessage *msg, CGSAddress *from);
    short Poll_ReadTCPMessages();
    short ProcessUdpMessage(CStaticMessage *msg, CGSAddress *from);
    short Poll_ReadUDPMessages();
};

// A player's two UDP addresses (ClientPlayer's +0x20/+0x4c, GameServer.cpp's address objects).
inline CGSAddress *AddrA(ClientPlayer *p) { return (CGSAddress *)p->m_AddrA; }
inline CGSAddress *AddrB(ClientPlayer *p) { return (CGSAddress *)p->m_AddrB; }

#endif
