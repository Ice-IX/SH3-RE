// GSLinkMsg.h - the game-service library's lobby message and its handler (GSLinkMsg.cpp + GSLinkPack.cpp, 0x100430a0-0x10043bbf;
// GSLobbyMsgs.cpp, 0x10043bc0-0x10044297).  FITTED: the header and every name in it.  The handler's object calls
// the message's small members out of line, so the two are separate objects (the .\Source objects are /Ob2
// compiles).
#ifndef GSLINKMSG_H
#define GSLINKMSG_H

#define GSERR_NOARG     (-1001)
#define GSERR_FULL      (-1004)
#define GSERR_RANGE     (-1005)
#define GSERR_TYPE      (-1010)

#define GS_PARAMS       0x100
#define GS_PARAM_DATA   0x800

#define GS_PARAM_BOOL   1
#define GS_PARAM_SHORT  2
#define GS_PARAM_INT    3
#define GS_PARAM_TEXT   4
#define GS_PARAM_STRING 0x81

class CSimpleCrypt;             // SimpleCrypt.cpp's cipher (GSLink.h)
class CGSLobbyInfo;             // GSLobbyInfo.h

// The library's helpers (FITTED views; the calls bind by address).
void CopyName(char *dst, const char *src, int size);        // 0x10041c10
int GSStrLen(const char *s);                                // 0x10041c80

struct SGSParam
{
    unsigned int   m_nType;
    unsigned short m_nOffset;
    unsigned short m_nSize;
};

class CGSLinkMsg
{
public:
    unsigned short m_nId;                   // +0x04
    unsigned short m_nType;                 // +0x06
    unsigned short m_nCount;                // +0x08
    unsigned short m_nValue;                // +0x0A
    SGSParam       m_Params[GS_PARAMS];     // +0x0C
    char           m_Data[GS_PARAM_DATA];   // +0x80C
    unsigned short m_nUsed;                 // +0x100C
    char           m_Tmp[0x200];            // +0x100E: ReadMsg's unpacked parameter

    CGSLinkMsg();
    virtual ~CGSLinkMsg();
    void Clear();
    short Make(unsigned short id, unsigned short type, unsigned short value);
    short AddParam(int type, void *data, unsigned int size);
    short GetParam(unsigned short i, int type, void *out, unsigned short size);
    short AddBool(bool v);
    short GetShort(unsigned short i, short *out);
    short AddInt(int v);
    short GetInt(unsigned short i, int *out);
    short AddString(const char *s, int size);
    static bool IsString(unsigned int type);
    short GetBool(unsigned short i, bool *out);
    short GetText(unsigned short i, char *out, int size);
    int WriteMsg(char *buf, int size, CSimpleCrypt *crypt);     // GSLinkPack.cpp
    int ReadMsg(char *buf, int size, CSimpleCrypt *crypt);      // GSLinkPack.cpp
};

class CGSLinkHandler
{
public:
    CGSLinkHandler();
    virtual ~CGSLinkHandler();                  // ??_G 0x10043c90 (the only slot of vftable 0x10054e68)
    const char *GetName(unsigned short type);
    short GetSessionNew(CGSLinkMsg *msg, CGSLobbyInfo *info);
    short GetSessionRemoved(CGSLinkMsg *msg, char *name);
    short GetPlayerNew(CGSLinkMsg *msg, char *player, char *session, bool *flag);
    short GetPlayerRemoved(CGSLinkMsg *msg, char *player, char *session);
    short GetMasterChanged(CGSLinkMsg *msg, char *player, char *session);
    short MakeActivate(CGSLinkMsg *msg, unsigned short id, bool on);
    short GetSessionInfo(CGSLinkMsg *msg, char *session, char *info);
    short GetSessionLocked(CGSLinkMsg *msg, char *session, bool *locked);
    short MakePing(CGSLinkMsg *msg, unsigned short id, int a, int b);
    short GetPingReply(CGSLinkMsg *msg, int *a, int *b);
    short MakeAuthRequest(CGSLinkMsg *msg, unsigned short id, const char *user, const char *key);
    short GetAuthReply(CGSLinkMsg *msg, bool *ok, char *text, short *value);
    void Dump(CGSLinkMsg *msg);
};

#endif
