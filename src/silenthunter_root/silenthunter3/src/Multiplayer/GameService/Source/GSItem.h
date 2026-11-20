// GSItem.h - the game-service library's item base and the client's player record, with the byte-order and
// string helpers (GSByteOrder.cpp, ClientPlayer.cpp, GSItem.cpp, GSString.cpp; Multiplayer.act
// 0x100417e0-0x10041d66).  FITTED: the header and every name in it except ClientPlayer.  The four objects call
// each other out of line (the .\Source objects are /Ob2 compiles, so a callee in the same object would be
// inlined).  GameService.h, GSTask.h and GameServer.cpp keep their own views of these classes.
#ifndef GSITEM_H
#define GSITEM_H

#include <stdarg.h>

// The server player's timer (GameServer.cpp, 0x1003e530-0x1003e7e0; FITTED view, the calls bind by address).
#include "GSSocket.h"           // CGSSocket, CGSAddress (GSSocket.cpp, GSAddress.cpp)








// GSByteOrder.cpp
unsigned short GSHtons(unsigned short v);                   // 0x100417e0
unsigned short GSNtohs(unsigned short v);                   // 0x100417f0
void GSPutShort(char *p, unsigned short v);                 // 0x10041800
void GSPutInt(char *p, unsigned int v);                     // 0x10041810
unsigned int GSGetInt(char *p);                             // 0x10041840
unsigned short GSGetShort(char *p);                         // 0x10041870
void GSCopyName(const char *src, char *dst, int size);      // 0x10041890
void GSCopyNameZ(char *dst, const char *src, int size);     // 0x100418b0

// GSString.cpp
void GSClearString(char *s);                                // 0x10041be0
void GSStrCpy(char *dst, const char *src);                  // 0x10041bf0
void CopyName(char *dst, const char *src, int size);        // 0x10041c10
void GSStrNCopyZ(char *dst, const char *src, int size);     // 0x10041c40
int GSStrLen(const char *s);                                // 0x10041c80
int GSStrCmp(const char *a, const char *b);                 // 0x10041ca0
int GSStrNCmp(const char *a, const char *b, int n);         // 0x10041cf0
void GSStrCat(char *dst, const char *src);                  // 0x10041d00
int GSSprintf(char *dst, const char *fmt, ...);             // 0x10041d40
int GSVsprintf(char *dst, const char *fmt, va_list args);   // 0x10041d60

// GSItem.cpp (vftable 0x10054d88)
class CGSItemBase
{
public:
    int  m_n4;                  // +0x04: the id
    int  m_n8;                  // +0x08: the key
    char m_Name[0x10];          // +0x0C

    CGSItemBase();
    virtual ~CGSItemBase();
    virtual void Release() {}   // 0x100085e0 (ICF: an empty member)
    void Copy(CGSItemBase *from);
    void SetName(const char *name);
    bool Match(const char *name);
    void Clear();
};

// ClientPlayer.cpp (vftable 0x10054d80, 0xb0 bytes)
class ClientPlayer : public CGSItemBase
{
public:
    bool          m_b1C;        // +0x1C
    CGSAddress  m_TimerA;     // +0x20
    CGSAddress  m_TimerB;     // +0x4C
    bool          m_b78;        // +0x78
    bool          m_b79;        // +0x79
    int           m_n7C;        // +0x7C
    int           m_n80;        // +0x80
    int           m_n84;        // +0x84
    int           m_n88;        // +0x88
    int           m_n8C;        // +0x8C
    bool          m_b90;        // +0x90: a transfer is running
    int           m_n94;        // +0x94
    int           m_n98;        // +0x98
    int           m_n9C;        // +0x9C
    int           m_nA0;        // +0xA0
    int           m_nA4;        // +0xA4
    int           m_nA8;        // +0xA8
    int           m_nAC;        // +0xAC

    ClientPlayer();
    virtual ~ClientPlayer();
    void Copy(ClientPlayer *from);
    bool Begin(int a, int b, int start, int size);
    void Reset();
};

#endif
