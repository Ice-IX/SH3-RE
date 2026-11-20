// GSLink.h - the game-service library's client link service (GSLink.cpp, 0x100443a0-0x10044b05) and the views
// it uses, shared with the connecting service derived from it (GSConnect.cpp, 0x10042d60-0x10043097).  FITTED:
// the header and every name in it.
#ifndef GSLINK_H
#define GSLINK_H

#include "GSService.h"
#include "GSLinkMsg.h"

#define GSERR_NOARG     (-1001)
#define GSERR_PACK      (-1010)
#define GSERR_CONNECT   (-1100)
#define GSERR_LINK      (-1101)

#define GS_SETTINGS_LINK    0xc3b6

// The library's helpers and members of other objects (FITTED views; the calls bind by address).
void GSClearString(char *s);                                // 0x10041be0
void CopyName(char *dst, const char *src, int size);        // 0x10041c10

#ifndef GS_CLASS_CGSSETTINGS       // also in GSLobby.h
#define GS_CLASS_CGSSETTINGS
class CGSSettings
{
public:
    CGSSettings() {}           // FITTED: in-class (an implicit one has no IL position and defers the derived constructors)
    virtual int GetType();
    virtual ~CGSSettings() {}
};
#endif

struct SByteFifo                // GSMessage.cpp
{
    char *m_pBuf;
    int   m_nSize;
    int   m_nCount;
    SByteFifo();                                // 0x1003eab0
    virtual ~SByteFifo();                       // 0x1003ead0
    void Init(char *buf, int size);             // 0x1003eae0
    int GetCount();                             // 0x1003eb00
    bool Write(char *data, int size);           // 0x1003eb10
    bool Read(char *data, int size);            // 0x1003eb60
    void Clear();                               // 0x1003ebc0
    char *GetBuffer();                          // 0x1000c090 (ICF)
};

#include "GSSocket.h"           // CGSSocket, CGSAddress (GSSocket.cpp, GSAddress.cpp)























#include "SimpleCrypt.h"         // CSimpleCrypt: SimpleCrypt.cpp's cipher (0x24c bytes)

#include "GSTimerBase.h"                       // CGSTimer

class CGSLinkService;

class IGSLinkCallback
{
public:
    virtual void OnMessage(CGSLinkService *svc, CGSLinkMsg *msg) = 0;
    virtual void OnConnected(CGSLinkService *svc) = 0;
    virtual void OnDisconnect(CGSLinkService *svc) = 0;
};

// The settings (vftable 0x10054f70).
class CGSLinkSettings : public CGSSettings
{
public:
    char           m_Addr[0x81];    // +0x04
    unsigned short m_nPort;         // +0x86

    CGSLinkSettings();
    virtual int GetType();
    virtual ~CGSLinkSettings();                 // 0x10038650 (ICF)
    void Copy(CGSLinkSettings *from);
};

class CGSLinkService : public CGSService
{
public:
    bool             m_bConnected;      // +0x24
    bool             m_b25;             // +0x25
    bool             m_b26;             // +0x26
    char             m_RecvBuf[0x1000]; // +0x27
    SByteFifo        m_Fifo;            // +0x1028
    CGSSocket      m_Link;            // +0x1038
    CGSLinkMsg       m_Msg;             // +0x1074
    IGSLinkCallback *m_pCallback;       // +0x2284
    CGSTimer         m_Timer;           // +0x2288
    unsigned int     m_nLastRecv;       // +0x229C
    unsigned int     m_nLastSend;       // +0x22A0
    char             m_Peer[0x10];      // +0x22A4
    CSimpleCrypt     m_SendCrypt;       // +0x22B4
    CSimpleCrypt     m_RecvCrypt;       // +0x2500
    char             m_Packet[0x820];   // +0x274C

    CGSLinkService();
    virtual ~CGSLinkService();
    void ResetState();
    virtual short DoConfigure(void *settings);
    virtual short DoStart();
    short SetCallback(IGSLinkCallback *cb);
    char *GetPeer();
    virtual short DoProcess();
    short Connect(CGSSocket *link);
    bool IsConnected();
    bool IsReady();
    short Disconnect();
    CGSAddress *GetAddress();
    virtual short DoStop();
    virtual short KeepAlive();
    virtual short Receive();
    virtual short Dispatch();
    short Send(CGSLinkMsg *msg);
};

// The address resolver (GameServer.cpp's player timer object; FITTED view, the calls bind by address).








// The connecting link service (GSConnect.cpp; vftable 0x10054e28, IGSService vftable 0x10054e18, vbtable
// 0x10054e4c, the virtual base at +0x3028).
class CGSConnectService : public CGSLinkService
{
public:
    CGSLinkSettings m_Settings;     // +0x2F6C
    CGSAddress     m_Resolver;     // +0x2FF4
    bool            m_bPending;     // +0x3020

    CGSConnectService();
    virtual ~CGSConnectService();
    virtual short DoStop();
    virtual short DoConfigure(void *settings);
    virtual short DoStart();
    short Poll();
    virtual short DoProcess();
};

#endif
