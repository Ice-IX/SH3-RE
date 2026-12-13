// GSRegistry.h - the game server's LAN session registry, its id map and its player table (GSRegistry.cpp,
// 0x10044b10-0x10045446).  ours: the header and every name in it.  The includer includes GSSocket.h (CGSSocket,
// CGSAddress) first.
#ifndef GSREGISTRY_H
#define GSREGISTRY_H

#include "GSSession.h"          // CGSSession
#include "GSTimerBase.h"        // CGSTimer

#define GS_REGISTRY_SESSIONS    64
#define GS_SEEK_PORT            0x496f

class ServerPlayer;

// The registry (vftable 0x10055094): answers the LAN lobbies' "[SES_SEEK]" packets with a "[SES_RPLY]" packet
// per registered session.
class CGSRegistry
{
public:
    int          m_nRefs;                           // +0x04
    bool         m_bOpen;                           // +0x08
    CGSAddress   m_Bind;                            // +0x0C
    CGSAddress   m_From;                            // +0x38
    CGSSocket    m_Socket;                          // +0x64
    int          m_nCount;                          // +0xA0
    CGSSession   m_Sessions[GS_REGISTRY_SESSIONS];  // +0xA4
    char         m_Buf[0x800];                      // +0x95A4
    CGSTimer     m_Timer;                           // +0x9DA4

    CGSRegistry();
    virtual ~CGSRegistry();
    bool Open();                                    // 0x10044b10
    bool Close();                                   // 0x10044bd0
    bool Add(CGSSession *s);                        // 0x10044c10
    bool Remove(CGSSession *s);                     // 0x10044ce0
    bool Update(CGSSession *s);                     // 0x10044d90
    int AddRef();                                   // 0x10044e20
    int Release();                                  // 0x10044e40
    bool Receive();
    bool Poll();                                    // 0x100450c0
};
extern CGSRegistry g_GSRegistry;                    // 0x1005fad0 (.CRT$XCU slot 15)

// The id map (vftable 0x100550ec, 0x104 bytes): 256 flags.
class CGSIdMap
{
public:
    bool m_bUsed[0x100];        // +0x04

    CGSIdMap();                                     // 0x10045110
    virtual ~CGSIdMap();                            // 0x100450e0
    bool IsUsed(unsigned short id);                 // 0x100450f0
};

// The player table (vftable 0x100550f0, 0x2c bytes): the server's players (at most 8) and their ids ("ID:%d").
class CGSPlayerTable
{
public:
    unsigned short m_nNextId;   // +0x04
    int            m_nCount;    // +0x08
    ServerPlayer  *m_Players[8];// +0x0C

    CGSPlayerTable();                               // 0x10045150
    virtual ~CGSPlayerTable();                      // 0x10045180
    void ResetIds();                                // 0x10045190
    int Add(ServerPlayer *p);                       // 0x100451a0
    ServerPlayer *Find(unsigned int id);            // 0x10045210
    ServerPlayer *Find(const char *name);           // 0x10045250
    void Clear();                                   // 0x100452a0
    void MakeName(const char *name, char *out);     // 0x100452d0
    void Purge();                                   // 0x100453f0
};

#endif
