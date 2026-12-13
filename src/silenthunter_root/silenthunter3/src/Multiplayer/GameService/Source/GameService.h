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

#include "GSItem.h"             // CGSItemBase, ClientPlayer (GSItem.cpp, ClientPlayer.cpp)

// Members of the server's player (our views).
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
