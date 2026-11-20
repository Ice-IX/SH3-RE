// GameLobbyLan.h - the game-service LAN lobby (GameLobbyLan.cpp; Multiplayer.act 0x10038660-0x10038ef7).
// FITTED: the header and every name in it except GameLobbyLan.  A CGSLobby (GSLobby.h; vftable 0x10051618, IGSLobby
// vftable 0x100515.., vbtable 0x100517a4, the virtual base at +0xa534) that finds the LAN sessions: a UDP socket
// broadcasts "[SES_SEEK]" packets (ports 0x496f and 0x496e) once a second, the "[SES_RPLY]" answers carry a
// packed session (GSSession.cpp), and sessions not heard of for 3 s are removed.
#ifndef GAMELOBBYLAN_H
#define GAMELOBBYLAN_H

#include "../../../Kernel/Kernel.h"
#include "GSLobby.h"

#define GSERR_TOOMANY   (-1002)
#define GSERR_NOMEM     (-1004)
#define GSERR_SETTINGS  (-1010)
#define GSERR_SOCKET    (-1100)
#define GSERR_SEND      (-1103)
#define GSERR_RECV      (-1104)
#define GSERR_LISTEN    (-1106)

// The library's helpers and data of other objects (FITTED views; the calls bind by address).
void GSLog(const char *fmt, ...);                           // 0x10041430
void GSStrCpy(char *dst, const char *src);                  // 0x10041bf0
void GSPutInt(char *p, unsigned int v);                     // 0x10041810
unsigned int GSGetInt(char *p);                             // 0x10041840
extern const int g_nGSSessionHead;                          // 0x10054e00 (0xe1)
extern const int g_nGSSessionPlayers;                       // 0x10054e08 (0x108)
extern const unsigned int g_nGSSessionTimeout;              // 0x10054e0c (3000 ms)

#include "GSSocket.h"           // CGSSocket, CGSAddress (GSSocket.cpp, GSAddress.cpp)























class GameLobbyLan : public CGSLobby
{
public:
    CGSSocket      m_Socket;            // +0x95F8
    CGSAddress        m_SeekA;             // +0x9634
    CGSAddress        m_SeekB;             // +0x9660
    CGSAddress        m_From;              // +0x968C
    bool           m_bRefresh;          // +0x96B8
    bool           m_bJoined;           // +0x96B9
    unsigned int   m_nSeekTime;         // +0x96BC
    unsigned int   m_nSeekId;           // +0x96C0
    char           m_Seek[0x400];       // +0x96C4
    char           m_Recv[0x800];       // +0x9AC4
    CGSTimer       m_SeekTimer;         // +0xA2C4
    CGSSession     m_Session;           // +0xA2D8

    GameLobbyLan();
    virtual ~GameLobbyLan();
    virtual short DoConfigure(CGSLobbySettings *settings);
    virtual short DoOpen();
    virtual short DoShutdown();
    virtual short SetName(char *name, void *unused);
    virtual short Refresh(bool notify);
    short Seek();
    short Receive();
    short OnSession(char *buf, int size, unsigned int time);
    short Expire();
    virtual short DoProcess();
};

#endif
