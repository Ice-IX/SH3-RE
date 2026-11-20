// GameServer.h - views of the classes GameServer.cpp's server is made of (game-service library, Multiplayer.act).
// FITTED: the header, its name and every view in it (names and sizes are the defining objects'; every call binds
// by address).  Included by GameServer.cpp only.
#ifndef GAMESERVER_H
#define GAMESERVER_H

#include "GSTimerBase.h"

class CSimpleCrypt;

// The members' classes, defined in other objects (FITTED views with their own names and sizes; every call is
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
struct SResultEntry                 // GSResult.cpp (0x20 bytes)
{
    char         m_Name[16];
    unsigned int m_n[4];
};
struct SGameResult                  // GSResult.cpp (0x114 bytes)
{
    SGameResult();                                          // 0x10045590
    ~SGameResult();                                         // 0x100085e0 (ICF: an empty member)
    void Clear();                                           // 0x10045450
    void Copy(SGameResult *from);                           // 0x10045480
    bool Get(unsigned short i, SResultEntry *e);            // 0x10045500
    bool Equals(SGameResult *o);                            // 0x100455c0
    unsigned int   m_n[4];          // +0x00
    unsigned short m_nCount;        // +0x10
    SResultEntry   m_Entries[8];    // +0x14
};
class CGSHiResTimer : public CGSTimer   // GSTimer.cpp (0x38 bytes)
{
public:
    CGSHiResTimer();                                        // 0x100405a0
    virtual void Reset();
    virtual unsigned int Elapsed();
    virtual unsigned int Delta();
    virtual ~CGSHiResTimer();                               // 0x10040490
    char m_Data[0x24];
};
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
struct SGSMsgHeader                 // FITTED: the message's header and data as the handlers see them (+0x04)
{
    unsigned char  m_nDest;         // +0x00
    unsigned short m_nFrom;         // +0x02
    unsigned short m_nId;           // +0x04
    unsigned char  m_nType;         // +0x06
    bool           m_bReliable;     // +0x07
    int            m_nSize;         // +0x08
    char           m_Data[0x15f4];  // +0x0C
};
class CStaticMessage : public SGSMsgHeader  // GSMessage.cpp (0x1604 bytes; GSMessage.h's view is 0x100 bytes short)
{
public:
    CStaticMessage();                                       // 0x1003ed10
    virtual ~CStaticMessage();                              // 0x1003ebf0
    char *ToString();                                       // 0x1003f010
    int ReadMsg(char *buf, int size, bool raw, CSimpleCrypt *crypt);   // 0x1003ed50
    bool MakeMsg(unsigned short id, unsigned char type, unsigned char dest, unsigned short from, void *data,
                 int size, bool reliable);                  // 0x1003ec00
};
class CGSPacker                     // GSPacker.cpp (0x918 bytes)
{
public:
    CGSPacker();                                            // 0x1003f0d0
    virtual ~CGSPacker();                                   // 0x1003f100
    bool PackNewMaster(CStaticMessage *msg, unsigned short p2);     // 0x1003f780
    bool PackLockSession(CStaticMessage *msg, bool p2);     // 0x1003fde0
    bool PackEnableMaster(CStaticMessage *msg, bool p2, bool p3, unsigned short p4);    // 0x1003ffd0
    bool UnpackServerTime(CStaticMessage *msg, unsigned int *p2, unsigned short *p3);   // 0x1003fa00
    bool PackServerTime2(CStaticMessage *msg, unsigned int p2, unsigned int p3, unsigned short p4);   // 0x1003fa50
    bool UnpackPlayerData(CStaticMessage *msg, void *p2, void *p3);                     // 0x1003fb80
    bool PackKick(CStaticMessage *msg, unsigned short p2);                              // 0x1003fc40
    bool UnpackKick(CStaticMessage *msg, unsigned short *p2);                           // 0x1003fca0
    bool UnpackLockSession(CStaticMessage *msg, bool *p2);                              // 0x1003fe40
    bool PackServerPing(CStaticMessage *msg, unsigned int p2, unsigned int p3);         // 0x1003fe90
    bool UnpackServerPing(CStaticMessage *msg, unsigned int *p2, unsigned int *p3);     // 0x1003ff00
    bool UnpackStartGame(CStaticMessage *msg, bool *p2);                                // 0x10040100
    bool PackUdpConnect(CStaticMessage *msg);                                           // 0x1003f120
    bool UnpackUdpConnect(CStaticMessage *msg);                                         // 0x1003f3c0
    bool PackDisconnect(CStaticMessage *msg, unsigned char p2);                         // 0x1003f8e0
    bool PackSessionInfo(CStaticMessage *msg, unsigned short p2, unsigned int p3, char *p4);         // 0x1003fcf0
    bool UnpackSessionInfo(CStaticMessage *msg, unsigned short *p2, unsigned int *p3, char *p4);     // 0x1003fd70
    bool UnpackGameResult(CStaticMessage *msg, SGameResult *r);                         // 0x100402b0
    bool PackStartGame(CStaticMessage *msg, bool p2);                                   // 0x100400a0
    bool PackMsgCC(CStaticMessage *msg, unsigned short p2, unsigned int p3, bool p4);   // 0x100403c0
    bool UnpackRegister(CStaticMessage *msg, char *p2, char *p3, bool *p4, char *p5);   // 0x1003f210
    bool PackRegister2(CStaticMessage *msg, unsigned short p2, char *p3, char *p4, unsigned int p5,
                       unsigned int p6, bool p7, bool p8);  // 0x1003f280
    bool PackUdpAddress(CStaticMessage *msg, unsigned short p2, unsigned int p3, unsigned short p4,
                        unsigned int p5, unsigned short p6);                            // 0x1003f3f0
    bool UnpackUdpAddress(CStaticMessage *msg, unsigned short *p2, unsigned int *p3, unsigned short *p4,
                          unsigned int *p5, unsigned short *p6);                        // 0x1003f480
    bool PackNewPlayer(CStaticMessage *msg, unsigned short p2, char *p3, bool p4);      // 0x1003f6a0
    bool PackPlayerLeft(CStaticMessage *msg, unsigned short p2);                        // 0x1003f830
    bool UnpackMsgCC(CStaticMessage *msg, unsigned short *p2, unsigned int *p3, bool *p4);  // 0x10040430
    unsigned short m_nId;                                   // +0x04
    char m_Data[0x912];
};
class CGSSession                    // GSSession.cpp (0x254 bytes)
{
public:
    CGSSession();                                           // 0x100428c0
    virtual ~CGSSession();                                  // 0x10042330
    void Clear();                                           // 0x100427b0
    bool SetPlayerData(const char *name, void *data);       // 0x10042a40
    bool AddPlayer(const char *name, void *data, bool flag);    // 0x10042910
    bool RemovePlayer(const char *name);                    // 0x100429b0
    int  m_nId;                     // +0x04
    char m_Name[0x21];              // +0x08 (the session name)
    char m_Addr[0x10];              // +0x29 (the master's name)
    char m_Host[0x10];              // +0x39
    char m_Pad49;
    unsigned short m_nPort;         // +0x4A
    int  m_n4C;                     // +0x4C
    unsigned int m_nMaxPlayers;     // +0x50
    unsigned int m_nMaxSpectators;  // +0x54
    unsigned int m_nCountA;         // +0x58 (the player count)
    unsigned int m_nCountB;         // +0x5C (the spectator count)
    bool m_b60;                     // +0x60 (a password is set)
    bool m_b61;                     // +0x61 (locked)
    char m_Pad62[0xb];
    char m_Game[0x21];              // +0x6D (the game version)
    char m_Info[0x80];              // +0x8E (the session information text)
    char m_Pad10E[0x10a];
    long m_nStart;                  // +0x218
    long m_nEnd;                    // +0x21C
    int  m_n220;                    // +0x220
    char m_Key[0x11];               // +0x224 (the password)
    char m_Pad235[0x1f];
};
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

#endif
