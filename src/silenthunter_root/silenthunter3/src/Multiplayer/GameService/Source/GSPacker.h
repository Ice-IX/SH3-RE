// GSPacker.h - the game-service library's system message packer (GSPacker.cpp, 0x1003f0d0-0x10040490), shared
// with the client (GameClient.cpp).  FITTED: the header and every name in it.  The includer includes GameService.h,
// GSBitStream.h and GSMessage.h first.
#ifndef GSPACKER_H
#define GSPACKER_H

// A game result (FITTED view of the library's result object; the calls bind by address): four values and
// up to eight player entries.
struct SResultEntry
{
    char         m_Name[16];
    unsigned int m_n[4];
};
struct SGameResult
{
    unsigned int   m_n[4];          // +0x00
    unsigned short m_nCount;        // +0x10
    SResultEntry   m_Entries[8];    // +0x14
    void Clear();                                           // 0x10045450
    bool Add(SResultEntry *e);                              // 0x100454c0
    bool Get(unsigned short i, SResultEntry *e);            // 0x10045500
};

class CGSPacker
{
public:
    unsigned short m_nId;           // +0x004
    char           m_Buffer[0x100]; // +0x006
    char           m_Big[0x802];    // +0x106
    CGSBitStream   m_Stream;        // +0x908

    CGSPacker();
    virtual ~CGSPacker();
    bool PackUdpConnect(CStaticMessage *msg);
    bool UnpackDisconnectReason(CStaticMessage *msg, unsigned int *reason);
    bool UnpackText(CStaticMessage *msg, char *text);
    bool PackGameResult(CStaticMessage *msg, SGameResult *r);
    bool UnpackGameResult(CStaticMessage *msg, SGameResult *r);
    bool PackRegister(CStaticMessage *msg, char *p2, char *p3, bool p4, char *p5);
    bool UnpackRegister(CStaticMessage *msg, char *p2, char *p3, bool *p4, char *p5);
    bool PackRegister2(CStaticMessage *msg, unsigned short p2, char *p3, char *p4, unsigned int p5, unsigned int p6, bool p7, bool p8);
    bool UnpackRegister2(CStaticMessage *msg, unsigned short *p2, char *p3, char *p4, unsigned int *p5, unsigned int *p6, bool *p7, bool *p8);
    bool UnpackUdpConnect(CStaticMessage *msg);
    bool PackUdpAddress(CStaticMessage *msg, unsigned short p2, unsigned int p3, unsigned short p4, unsigned int p5, unsigned short p6);
    bool UnpackUdpAddress(CStaticMessage *msg, unsigned short *p2, unsigned int *p3, unsigned short *p4, unsigned int *p5, unsigned short *p6);
    bool PackUdpCheck(CStaticMessage *msg, unsigned short p2, unsigned int p3, bool p4);
    bool UnpackUdpCheck(CStaticMessage *msg, unsigned short *p2, unsigned int *p3, bool *p4);
    bool PackUdpReply(CStaticMessage *msg, unsigned short p2, unsigned int p3, bool p4);
    bool UnpackUdpReply(CStaticMessage *msg, unsigned short *p2, unsigned int *p3, bool *p4);
    bool PackNewPlayer(CStaticMessage *msg, unsigned short p2, char *p3, bool p4);
    bool UnpackNewPlayer(CStaticMessage *msg, unsigned short *p2, char *p3, bool *p4);
    bool PackNewMaster(CStaticMessage *msg, unsigned short p2);
    bool UnpackNewMaster(CStaticMessage *msg, unsigned short *p2);
    bool PackPlayerLeft(CStaticMessage *msg, unsigned short p2);
    bool UnpackPlayerLeft(CStaticMessage *msg, unsigned short *p2);
    bool PackDisconnect(CStaticMessage *msg, unsigned char p2);
    bool PackServerTime(CStaticMessage *msg, unsigned int p2, unsigned short p3);
    bool UnpackServerTime(CStaticMessage *msg, unsigned int *p2, unsigned short *p3);
    bool PackServerTime2(CStaticMessage *msg, unsigned int p2, unsigned int p3, unsigned short p4);
    bool UnpackServerTime2(CStaticMessage *msg, unsigned int *p2, unsigned int *p3, unsigned short *p4);
    bool PackPlayerData(CStaticMessage *msg, void *p2, void *p3);
    bool UnpackPlayerData(CStaticMessage *msg, void *p2, void *p3);
    bool UnpackPlayerData2(CStaticMessage *msg, unsigned short *p2, void *p3, void *p4);
    bool PackKick(CStaticMessage *msg, unsigned short p2);
    bool UnpackKick(CStaticMessage *msg, unsigned short *p2);
    bool PackSessionInfo(CStaticMessage *msg, unsigned short p2, unsigned int p3, char *p4);
    bool UnpackSessionInfo(CStaticMessage *msg, unsigned short *p2, unsigned int *p3, char *p4);
    bool PackLockSession(CStaticMessage *msg, bool p2);
    bool UnpackLockSession(CStaticMessage *msg, bool *p2);
    bool PackServerPing(CStaticMessage *msg, unsigned int p2, unsigned int p3);
    bool UnpackServerPing(CStaticMessage *msg, unsigned int *p2, unsigned int *p3);
    bool PackEnableMaster(CStaticMessage *msg, bool p2, bool p3, unsigned short p4);
    bool UnpackEnableMaster(CStaticMessage *msg, bool *p2, bool *p3, unsigned short *p4);
    bool PackStartGame(CStaticMessage *msg, bool p2);
    bool UnpackStartGame(CStaticMessage *msg, bool *p2);
    bool UnpackMsgCB(CStaticMessage *msg, bool *p2);
    bool PackMsgCC(CStaticMessage *msg, unsigned short p2, unsigned int p3, bool p4);
    bool UnpackMsgCC(CStaticMessage *msg, unsigned short *p2, unsigned int *p3, bool *p4);
};

#endif
