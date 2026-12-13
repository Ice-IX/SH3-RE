// GSMessage.h - the game-service library's static message (GSMessage.cpp, 0x1003ebf0-0x1003f0d0).
// ours: the header and every name in it except CStaticMessage, MakeMsg and ReadMsg.
#ifndef GSMESSAGE_H
#define GSMESSAGE_H

#define GS_MSG_HEADER   12
#define GS_MSG_DATA     0xff4

// The library's helpers (FITTED declarations; the calls bind by address).
void GSLog(const char *fmt, ...);                           // 0x10041430
void GSPutShort(char *p, unsigned short v);                 // 0x10041800
unsigned short GSGetShort(char *p);                         // 0x10041870
void GSStrCpy(char *dst, const char *src);                  // 0x10041bf0
void GSStrCat(char *dst, const char *src);                  // 0x10041d00
int GSSprintf(char *dst, const char *fmt, ...);             // 0x10041d40
unsigned short GSChecksum(char *p, int size);               // 0x10040ed0
unsigned short GSRandom();                                  // 0x10040eb0
const char *GSMessageName(unsigned char v);                 // 0x10045c40 (GSNames.cpp)
const char *GSDestinationName(unsigned char v);             // 0x10045dc0 (GSNames.cpp)

#include "SimpleCrypt.h"         // CSimpleCrypt (SimpleCrypt.cpp)

// The message's header and data as the handlers see them (the server's Accepts / Route / Filter take it: a base
// at +4 of the message).
struct SGSMsgHeader
{
    unsigned char  m_nDest;         // +0x00 (the message's +0x04)
    unsigned short m_nFrom;         // +0x02
    unsigned short m_nId;           // +0x04
    unsigned char  m_nType;         // +0x06
    bool           m_bReliable;     // +0x07
    int            m_nSize;         // +0x08
    char           m_Data[GS_MSG_DATA];     // +0x0C (the message's +0x10)
};

// 0x1604 bytes (the strides of the server's and the client's message members).
class CStaticMessage : public SGSMsgHeader
{
public:
    char           m_Text[0x400];   // +0x1004
    char           m_Hex[0x100];    // +0x1404
    char           m_Tail[0x100];   // +0x1504 (not touched by GSMessage.cpp)

    CStaticMessage();
    virtual ~CStaticMessage();
    void Clear()
    {
        m_nDest = 0;
        m_nFrom = 0;
        m_nId = 0;
        m_nType = 0;
        m_bReliable = false;
        m_nSize = 0;
    }
    bool Is(unsigned char type, int size, unsigned char dest)
    {
        return m_nType == type && m_nSize == size && m_nDest == dest;
    }
    bool MakeMsg(unsigned short id, unsigned char type, unsigned char dest, unsigned short from, void *data,
                 int size, bool reliable);
    char *HexDump(unsigned char *data, int size);
    int ReadMsg(char *buf, int size, bool raw, CSimpleCrypt *crypt);
    int WriteMsg(char *buf, int size, bool raw, CSimpleCrypt *crypt);
    char *ToString();
};

#endif
