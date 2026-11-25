// GameService.h - declarations shared by the reconstructed game-service library sources
// (Multiplayer.act, the ubi.com client/server code; reconstruction: the library's own headers and
// most names are not attested, only the six .\Source\*.cpp file names).  FITTED: every name here.
#ifndef GAMESERVICE_H
#define GAMESERVICE_H

#include <string.h>
#include "../../../Kernel/Kernel.h"

// Result codes (short).
#define GSERR_FAILED    (-1000)
#define GSERR_NOARG     (-1001)
#define GSERR_TOOMANY   (-1002)
#define GSERR_NOMEM     (-1004)

class CGSLobbySettings;
class ILobbyCallback;

// The lobby's common part (a virtual base: the lobbies reach it through their vbptr at +4).
class IGSLobbyCore
{
public:
    virtual short Configure(CGSLobbySettings *settings);
    virtual short Open();
    virtual short Process();
    virtual short Shutdown();
};

class IGSLobby : public virtual IGSLobbyCore
{
public:
    virtual short SetCallback(ILobbyCallback *cb);
    virtual short Start();
    virtual short Stop();
    virtual short Join(void *session, void *password);
    virtual short Refresh(bool all);
};

// The LAN lobby (0xa538 bytes, ctor 0x100388b0).
class GameLobbyLan : public IGSLobby
{
public:
    GameLobbyLan();
    char m_Data[0xa538 - 8 - 4];
};

// The ubi.com lobby (0xe880 bytes, ctor 0x10039160).
class GameLobbyRemote : public IGSLobby
{
public:
    GameLobbyRemote();
    char m_Data[0xe880 - 8 - 4];
};

// The game client (0x78e8 bytes, ctor 0x10037980).
class GameClient
{
public:
    GameClient();
    char m_Data[0x78e8];
    static int s_nClients;      // live clients (at most 10)
};

// A player of the client's list (0xb0 bytes, ctor 0x10041ac0, vftable 0x10054d80).
class ClientPlayer
{
public:
    ClientPlayer();
    virtual ~ClientPlayer();                                    // 0x100418c0
    virtual void OnRemove();                                    // 0x100085e0 (empty)
    void Copy(ClientPlayer *from);                              // 0x100418f0
    void Reset();                                               // 0x10041a30
    bool Begin(int a, int b, int start, int size);              // 0x100419d0
    // SetName: CGSItemBase's (0x10041b60; GameClient.cpp calls it through GSTask.h's CGSItemBase view)
    int  m_nId;                 // +0x04
    int  m_n8;                  // +0x08
    char m_Name[0x10];          // +0x0C
    bool m_bReady;              // +0x1C
    int  m_AddrA[11];           // +0x20: the external UDP address (CGSAddress, GameServer.cpp's address object)
    int  m_AddrB[11];           // +0x4C: the internal one
    bool m_bAddrA;              // +0x78
    bool m_bAddrB;              // +0x79
    int  m_nUdp;                // +0x7C: 0 checking, 1 external, 2 internal
    int  m_n80;                 // +0x80
    int  m_nPing;               // +0x84
    int  m_nPings;              // +0x88
    int  m_nPingsSent;          // +0x8C
    bool m_bTest;               // +0x90: a bandwidth test is running
    int  m_nTestStart;          // +0x94
    int  m_nTestEnd;            // +0x98
    int  m_nTestRate;           // +0x9C
    unsigned int m_nTestSize;   // +0xA0
    unsigned int m_nTestRecv;   // +0xA4
    unsigned int m_nTestSent;   // +0xA8
    unsigned int m_nTestDelay;  // +0xAC
};

// Members of the server's player (FITTED views).
#include "GSSocket.h"           // CGSSocket, CGSAddress (GSSocket.cpp, GSAddress.cpp)





































#include "SimpleCrypt.h"         // CSimpleCrypt (0x24c bytes): 0x10041100, 0x10040960, 0x10040970
struct SByteFifo        // GSMessage.cpp (0x1003eab0-0x1003ebe0)
{
    char *m_pBuf;               // +0x04
    int   m_nSize;              // +0x08
    int   m_nCount;             // +0x0C
    SByteFifo();
    virtual ~SByteFifo();
    void Init(char *buf, int size);
    int GetCount();
    bool Write(char *data, int size);
    bool Read(char *data, int size);
    void Clear();
    char *GetBuffer();                          // 0x1000c090 (ICF)
};
struct SPlayerStats
{
    int m_n[4];
    void Clear() { m_n[0] = 0; m_n[1] = 0; m_n[2] = 0; m_n[3] = 0; }
};
void CopyName(char *dst, const char *src, int size);                            // 0x10041c10

// A player as the game server keeps it (ServerPlayer.cpp; vftable 0x10055128).
class ServerPlayer
{
public:
    CGSSocket   m_Link;           // +0x04
    CGSSocket  *m_pLink;          // +0x40
    void         *m_pServer;        // +0x44
    CGSAddress  m_TimerA;         // +0x48
    CGSAddress  m_TimerB;         // +0x74
    bool          m_bA0;            // +0xA0
    char         *m_pSendBuf;       // +0xA4
    SByteFifo    *m_pSendFifo;      // +0xA8
    char         *m_pRecvBuf;       // +0xAC
    SByteFifo    *m_pRecvFifo;      // +0xB0
    int           m_nB4;            // +0xB4
    int           m_nB8;            // +0xB8
    short         m_nId;            // +0xBC
    char          m_Name[0x12];     // +0xBE
    int           m_nD0;            // +0xD0
    int           m_nD4;            // +0xD4
    int           m_D8[16];         // +0xD8
    SPlayerStats  m_Stats;          // +0x118
    CSimpleCrypt  m_QueueA;         // +0x128
    CSimpleCrypt  m_QueueB;         // +0x374
    CSimpleCrypt  m_QueueC;         // +0x5C0
    bool          m_b80C;           // +0x80C
    char          _pad80D[3];

    ServerPlayer(short id, int unused, void *server, int param);
    virtual ~ServerPlayer();
    bool Send(char *data, int size, bool reliable);             // 0x10045830
    bool Post(class CStaticMessage *msg);                        // 0x10045890
    void SetName(char *name);                                   // 0x10045900
    void SetFlag(bool flag);                                    // 0x10045920
    void SetState(int state);                                   // 0x10045930
    int Poll();                                                 // 0x10045950
    void SetInfo(void *info);                                   // 0x100459b0
    void SetStats(SPlayerStats *stats);                         // 0x100459d0
};

#endif
