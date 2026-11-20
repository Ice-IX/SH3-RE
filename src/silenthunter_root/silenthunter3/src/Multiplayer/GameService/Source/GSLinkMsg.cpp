// GSLinkMsg.cpp - the game-service library's lobby message (Multiplayer.act, 0x100430a0-0x1004345f, after
// GSConnect.cpp).  No __FILE__: the file name and every name are FITTED.  CGSLinkMsg (vftable 0x10054e64): a
// header (four shorts: an id, the message type 0x65..0x70 = LOBBYSESSIONNEW..LOBBYAUTHREPLY, the parameter count,
// a value), up to 256 typed parameters (type, offset, size) and their 2 KB data block; the link services
// (GSLink.cpp) send and receive it.  Declarations: GSLinkMsg.h (the handler is GSLobbyMsgs.cpp).
// The wire format (WriteMsg/ReadMsg, GSLinkPack.cpp): a 14-byte header (the length, a checksum xor 0x7ed5, a random word, the
// four shorts) and per parameter its type byte and the packed value (GSPackParam/GSUnpackParam: a byte, a
// big-endian short or int, a text with a length byte, a string with a length short), encrypted from the checksum
// on by the link's cipher (SimpleCrypt.cpp).  No /GS (docs/multiplayer.md).
#include <string.h>
#include "../../../Kernel/Kernel.h"

#include "GSLink.h"

// The library's helpers (FITTED views; the calls bind by address).
void GSPutShort(char *p, unsigned short v);                 // 0x10041800
void GSPutInt(char *p, unsigned int v);                     // 0x10041810
unsigned int GSGetInt(char *p);                             // 0x10041840
unsigned short GSGetShort(char *p);                         // 0x10041870
unsigned short GSChecksum(char *p, int size);               // 0x10040ed0
unsigned short GSRandom();                                  // 0x10040eb0

// The padding written behind a string parameter (.rdata 0x10054e54).
static const unsigned char s_StringPad[16] = {
    0xd5, 0x0e, 0x48, 0xde, 0x7c, 0xee, 0x68, 0x7f, 0xdc, 0x4c, 0x11, 0x73, 0x6c, 0x94, 0x92, 0x20
};

// FUNCTION: MULTIPLAYER 0x100430a0
CGSLinkMsg::~CGSLinkMsg()
{
}

// The data block cleared by a byte loop (FITTED: cl turns it into the rep stosd; memset kept `this` in edx).
// FUNCTION: MULTIPLAYER 0x100430b0
void CGSLinkMsg::Clear()
{
    m_nId = 0;
    m_nType = 0;
    m_nValue = 0;
    m_nCount = 0;
    m_nUsed = 0;
    int i;
    for (i = 0; i < GS_PARAMS; i++) {
        m_Params[i].m_nType = 0;
        m_Params[i].m_nOffset = 0;
        m_Params[i].m_nSize = 0;
    }
    for (i = 0; i < GS_PARAM_DATA; i++)
        m_Data[i] = 0;
}

// FUNCTION: MULTIPLAYER 0x10043100
short CGSLinkMsg::Make(unsigned short id, unsigned short type, unsigned short value)
{
    Clear();
    m_nId = id;
    m_nType = type;
    m_nValue = value;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10043130
short CGSLinkMsg::AddParam(int type, void *data, unsigned int size)
{
    if (size > GS_PARAM_DATA)
        return GSERR_FULL;
    if (m_nUsed + size > GS_PARAM_DATA)
        return GSERR_FULL;
    if (m_nCount >= GS_PARAMS)
        return GSERR_RANGE;
    m_Params[m_nCount].m_nType = type;
    m_Params[m_nCount].m_nOffset = m_nUsed;
    m_Params[m_nCount].m_nSize = (unsigned short)size;
    m_nCount++;
    if (data)
        memcpy(m_Data + m_nUsed, data, size);
    m_nUsed += (unsigned short)size;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100431d0
short CGSLinkMsg::GetParam(unsigned short i, int type, void *out, unsigned short size)
{
    if (i >= m_nCount)
        return GSERR_RANGE;
    if (!out)
        return GSERR_NOARG;
    if (type != m_Params[i].m_nType)
        return GSERR_TYPE;
    if (size < m_Params[i].m_nSize)
        return GSERR_FULL;
    memcpy(out, m_Data + m_Params[i].m_nOffset, m_Params[i].m_nSize);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10043250
short CGSLinkMsg::AddBool(bool v)
{
    char b = v ? 1 : 0;
    return AddParam(GS_PARAM_BOOL, &b, 1);
}

// FUNCTION: MULTIPLAYER 0x10043270
short CGSLinkMsg::GetShort(unsigned short i, short *out)
{
    return GetParam(i, GS_PARAM_SHORT, out, 2);
}

// FUNCTION: MULTIPLAYER 0x10043290
short CGSLinkMsg::AddInt(int v)
{
    return AddParam(GS_PARAM_INT, &v, 4);
}

// FUNCTION: MULTIPLAYER 0x100432b0
short CGSLinkMsg::GetInt(unsigned short i, int *out)
{
    return GetParam(i, GS_PARAM_INT, out, 4);
}

// The zero fill and the pad copy as byte loops (FITTED: cl makes them rep stos/movs with the original's separate
// buf + n addresses and the kept second length test; memset/memcpy share the address and drop the test).
// FUNCTION: MULTIPLAYER 0x100432d0
short CGSLinkMsg::AddString(const char *s, int size)
{
    char buf[0x100];
    int n = GSStrLen(s) + 1;
    if (n > size)
        n = size;
    CopyName(buf, s, n);
    int pad = size - n;
    if (pad > 0) {
        int i;
        for (i = 0; i < pad; i++)
            buf[n + i] = 0;
        if (pad > 16)
            pad = 16;
        for (i = 0; i < pad; i++)
            buf[n + i] = s_StringPad[i];
    }
    return AddParam(GS_PARAM_STRING, buf, size);
}

// FUNCTION: MULTIPLAYER 0x10043380
bool CGSLinkMsg::IsString(unsigned int type)
{
    return type > 0x80 && type < 0x100;
}

// FUNCTION: MULTIPLAYER 0x100433a0
CGSLinkMsg::CGSLinkMsg()
{
    Clear();
}

// FUNCTION: MULTIPLAYER 0x100433e0
short CGSLinkMsg::GetBool(unsigned short i, bool *out)
{
    char b;
    short r = GetParam(i, GS_PARAM_BOOL, &b, 1);
    if (r < 0)
        return r;
    *out = b != 0;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10043410
short CGSLinkMsg::GetText(unsigned short i, char *out, int size)
{
    char buf[0x100];
    short r = GetParam(i, GS_PARAM_TEXT, buf, sizeof(buf));
    if (r < 0)
        return r;
    CopyName(out, buf, size);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100433c0
// ??_GCGSLinkMsg
