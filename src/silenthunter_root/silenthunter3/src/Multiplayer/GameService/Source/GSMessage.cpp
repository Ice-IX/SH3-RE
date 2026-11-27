// GSMessage.cpp - the game-service library's byte fifo and static message (Multiplayer.act,
// 0x1003eab0-0x1003f0d0, after GameServer.cpp).  No __FILE__: the file name and every name except
// CStaticMessage, MakeMsg and ReadMsg (attested by its log strings) are FITTED.  A message has a 12-byte
// header on the wire: the length, a checksum (xor 0x7ed5), a random word, the ID, the type, the target
// (low nibble) with the reliability flag (0x30 = unreliable), the sender; the header and the data are
// encrypted by CSimpleCrypt from the checksum on.  No /GS (docs/multiplayer.md).
#include <string.h>
#include "GameService.h"
#include "../../../Stability/Stability.h"
#include "GSMessage.h"

// FUNCTION: MULTIPLAYER 0x1003eab0
SByteFifo::SByteFifo()
{
    m_nSize = 0;
    m_nCount = 0;
    m_pBuf = 0;
}

// FUNCTION: MULTIPLAYER 0x1003ead0
SByteFifo::~SByteFifo()
{
}

// FUNCTION: MULTIPLAYER 0x1003ebd0
// ??_GSByteFifo (the deleting destructor; vftable 0x1005353c)

// FUNCTION: MULTIPLAYER 0x1003eae0
void SByteFifo::Init(char *buf, int size)
{
    m_nSize = size;
    m_nCount = 0;
    m_pBuf = buf;
}

// FUNCTION: MULTIPLAYER 0x1003eb00
int SByteFifo::GetCount()
{
    return m_nCount;
}

// FUNCTION: MULTIPLAYER 0x1003eb10
bool SByteFifo::Write(char *data, int size)
{
    int room = m_nSize - m_nCount;
    bool ok = false;
    if (room >= size)
        ok = true;
    else
        size = room;
    if (size > 0) {
        memcpy(m_pBuf + m_nCount, data, size);
        m_nCount += size;
    }
    return ok;
}

// FUNCTION: MULTIPLAYER 0x1003eb60
bool SByteFifo::Read(char *data, int size)
{
    bool ok = false;
    if (m_nCount >= size)
        ok = true;
    else
        size = m_nCount;
    if (data)
        memcpy(data, m_pBuf, size);
    m_nCount -= size;
    if (m_nCount > 0)
        memmove(m_pBuf, m_pBuf + size, m_nCount);
    return ok;
}

// FUNCTION: MULTIPLAYER 0x1003ebc0
void SByteFifo::Clear()
{
    m_nCount = 0;
}

// FUNCTION: MULTIPLAYER 0x1003ebf0
CStaticMessage::~CStaticMessage()
{
}

// FUNCTION: MULTIPLAYER 0x1003ed30
// ??_GCStaticMessage (the deleting destructor; vftable 0x10053540)

// FUNCTION: MULTIPLAYER 0x1003ec00
bool CStaticMessage::MakeMsg(unsigned short id, unsigned char type, unsigned char dest, unsigned short from,
                             void *data, int size, bool reliable)
{
    Clear();
    if (size > GS_MSG_DATA) {
        GSLog("CStaticMessage::MakeMsg() > Size too large.\n");
        return false;
    }
    m_nType = type;
    m_nId = id;
    m_nDest = dest;
    m_nFrom = from;
    m_bReliable = reliable;
    m_nSize = size;
    if (size > 0)
        memcpy(m_Data, data, size);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003ec90
char *CStaticMessage::HexDump(unsigned char *data, int size)
{
    char tmp[32];
    if (size > 0x40)
        size = 0x40;
    char *s = m_Hex;
    GSStrCpy(s, "");
    for (int i = 0; i < size; i++) {
        GSSprintf(tmp, "%3X", data[i]);
        if (tmp[1] == ' ')
            tmp[1] = '0';
        GSStrCat(s, tmp);
    }
    return s;
}

// FUNCTION: MULTIPLAYER 0x1003ed10
CStaticMessage::CStaticMessage()
{
    Clear();
}

// FUNCTION: MULTIPLAYER 0x1003ed50
int CStaticMessage::ReadMsg(char *buf, int size, bool raw, CSimpleCrypt *crypt)
{
    Clear();
    if (!buf) {
        GSLog("CStaticMessage::ReadMsg() > NULL buffer.\n");
        return -1;
    }
    if (size < GS_MSG_HEADER)
        return 0;
    unsigned short len = GSGetShort(buf);
    STAB_RETV(len > 0x1000, (GSLog("CStaticMessage::ReadMsg() > Size too large.\n"), -3)) STAB_RETV(len < GS_MSG_HEADER, (GSLog("CStaticMessage::ReadMsg() > Size too small.\n"), -6)) if (len > size)    // MP-203: a bad length is an error, not "wait for more"
        return 0;
    if (len > 0x1000) {
        GSLog("CStaticMessage::ReadMsg() > Size too large.\n");
        return -3;
    }
    if (len < GS_MSG_HEADER) {
        GSLog("CStaticMessage::ReadMsg() > Size too small.\n");
        return -6;
    }
    if (raw)
        crypt->Decrypt(buf + 2, len - 2, 0);
    else
        crypt->Decrypt(buf + 2, len - 2, 1);
    unsigned short sum = GSGetShort(buf + 2) ^ 0x7ed5;
    GSPutShort(buf + 2, 0);
    if (sum != GSChecksum(buf, len)) {
        GSLog("CStaticMessage::ReadMsg() > Checksum failed.\n");
        return -5;
    }
    unsigned char flags = buf[9];
    unsigned char dest = flags & 0xf;
    if (dest > 9) {
        GSLog("CStaticMessage::ReadMsg() > unknown target.\n");
        return -4;
    }
    switch (flags & 0x30) {
    case 0:
        m_bReliable = true;
        break;
    case 0x30:
        m_bReliable = false;
        break;
    default:
        GSLog("CStaticMessage::ReadMsg() > unknown flag.\n");
        return -5;
    }
    m_nId = GSGetShort(buf + 6);
    m_nType = buf[8];
    m_nFrom = GSGetShort(buf + 10);
    m_nDest = dest;
    m_nSize = len - GS_MSG_HEADER;
    if (m_nSize > 0)
        memcpy(m_Data, buf + GS_MSG_HEADER, m_nSize);
    return len;
}

// FUNCTION: MULTIPLAYER 0x1003ef00
int CStaticMessage::WriteMsg(char *buf, int size, bool raw, CSimpleCrypt *crypt)
{
    if (!buf)
        return -1;
    int len = m_nSize + GS_MSG_HEADER;
    if (size < len)
        return -2;
    unsigned char flags = m_nDest & 0xf;
    if (!m_bReliable)
        flags |= 0x30;
    GSPutShort(buf, len);
    GSPutShort(buf + 2, 0);
    GSPutShort(buf + 4, GSRandom());
    GSPutShort(buf + 6, m_nId);
    buf[8] = m_nType;
    buf[9] = flags;
    GSPutShort(buf + 10, m_nFrom);
    if (m_nSize > 0)
        memcpy(buf + GS_MSG_HEADER, m_Data, m_nSize);
    GSPutShort(buf + 2, GSChecksum(buf, len) ^ 0x7ed5);
    if (raw)
        crypt->Encrypt(buf + 2, len - 2, 0);
    else
        crypt->Encrypt(buf + 2, len - 2, 1);
    return len;
}

// FUNCTION: MULTIPLAYER 0x1003f010
char *CStaticMessage::ToString()
{
    char *s = m_Text;
    if (m_bReliable)
        GSSprintf(s, "TCP(%2d+%2d) S:%2d T:%6s R:%2d E:%12s(%d) [%s]", GS_MSG_HEADER, m_nSize, m_nId,
                  GSDestinationName(m_nDest), m_nFrom, GSMessageName(m_nType), m_nType, HexDump((unsigned char *)m_Data, m_nSize));
    else
        GSSprintf(s, "UDP(%2d+%2d) S:%2d T:%6s R:%2d E:%12s(%d) [%s]", GS_MSG_HEADER, m_nSize, m_nId,
                  GSDestinationName(m_nDest), m_nFrom, GSMessageName(m_nType), m_nType, HexDump((unsigned char *)m_Data, m_nSize));
    return s;
}