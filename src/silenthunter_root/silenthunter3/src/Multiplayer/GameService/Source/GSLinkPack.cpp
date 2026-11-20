// GSLinkPack.cpp - the lobby message's wire format (Multiplayer.act, 0x10043460-0x10043bbf, between
// GSLinkMsg.cpp and GSLobbyMsgs.cpp).  No __FILE__: the file name and every name are FITTED.  A separate object:
// ReadMsg calls the message's Clear, AddParam and IsString out of line (GSLinkMsg.cpp's object would inline them
// under /Ob2) and tests IsString's bool (`test al, al`; IsString's `return a && b;` compiles to `mov eax, 1` /
// `xor eax, eax`); WriteMsg tests the string range inline.  No /GS (docs/multiplayer.md).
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

// FUNCTION: MULTIPLAYER 0x10043460
int GSPackParam(unsigned int type, void *src, int srcSize, char *dst, int dstSize)
{
    if (!dst)
        return -1;
    if (!src)
        return -2;
    switch (type) {
    case 0:
        return 0;
    case GS_PARAM_BOOL:
        if (dstSize < 1 || srcSize < 1)
            return -3;
        *dst = *(char *)src;
        return 1;
    case GS_PARAM_SHORT:
        if (dstSize < 2 || srcSize < 2)
            return -3;
        GSPutShort(dst, *(unsigned short *)src);
        return 2;
    case GS_PARAM_INT:
        if (dstSize < 4 || srcSize < 4)
            return -3;
        GSPutInt(dst, *(unsigned int *)src);
        return 4;
    case GS_PARAM_TEXT: {
        if (dstSize < 1)
            return -3;
        int n = GSStrLen((char *)src) + 1;
        if (n > 0x100)
            return -3;
        if (dstSize < n)
            return -3;
        if (srcSize < n)
            return -3;
        *dst = (char)(n - 1);
        memcpy(dst + 1, src, n);
        return n;
    }
    case GS_PARAM_STRING:
        if (dstSize < srcSize + 2)
            return -3;
        if (srcSize > 0xff)
            return -3;
        GSPutShort(dst, srcSize);
        memcpy(dst + 2, src, srcSize);
        return srcSize;
    }
    return -4;
}

// FUNCTION: MULTIPLAYER 0x10043640
int GSUnpackParam(unsigned int type, void *dst, int dstSize, char *src, int srcSize)
{
    if (!src)
        return -1;
    if (!dst)
        return -2;
    switch (type) {
    case 0:
        return 0;
    case GS_PARAM_BOOL:
        if (srcSize < 1 || dstSize < 1)
            return -3;
        *(char *)dst = *src;
        return 1;
    case GS_PARAM_SHORT:
        if (srcSize < 2 || dstSize < 2)
            return -3;
        *(unsigned short *)dst = GSGetShort(src);
        return 2;
    case GS_PARAM_INT:
        if (srcSize < 4 || dstSize < 4)
            return -3;
        *(unsigned int *)dst = GSGetInt(src);
        return 4;
    case GS_PARAM_TEXT: {
        if (srcSize < 1)
            return -3;
        int n = (unsigned char)*src + 1;
        if (srcSize < n)
            return -3;
        if (dstSize < n)
            return -3;
        memcpy(dst, src + 1, n - 1);
        ((char *)dst)[n - 1] = 0;
        return n;
    }
    case GS_PARAM_STRING: {
        if (srcSize < 2)
            return -3;
        int n = GSGetShort(src);
        if (srcSize < n + 2)
            return -3;
        if (dstSize < n)
            return -3;
        memcpy(dst, src + 2, n);
        return n;
    }
    }
    return -4;
}

// The second loop's field locals in the order size, offset, type (FITTED: gives the pointer edx as the original).
// FUNCTION: MULTIPLAYER 0x10043820
int CGSLinkMsg::WriteMsg(char *buf, int size, CSimpleCrypt *crypt)
{
    if (!buf)
        return -2;
    if (m_nCount > GS_PARAMS)
        return -3;
    int len = 0xe;
    int i;
    for (i = 0; i < m_nCount; i++) {
        len += m_Params[i].m_nSize + 1;
        if (m_Params[i].m_nType > 0x80 && m_Params[i].m_nType < 0x100)
            len += 2;
        if (len > size)
            return -4;
    }
    unsigned short rnd = GSRandom();
    GSPutShort(buf, len);
    GSPutShort(buf + 2, 0);
    GSPutShort(buf + 4, rnd);
    GSPutShort(buf + 6, m_nId);
    GSPutShort(buf + 8, m_nType);
    GSPutShort(buf + 10, m_nValue);
    GSPutShort(buf + 12, m_nCount);
    int pos = 0xe;
    for (i = 0; i < m_nCount; i++) {
        SGSParam *p = &m_Params[i];
        int sz = p->m_nSize;
        int off = p->m_nOffset;
        unsigned int type = p->m_nType;
        if (type > 0xff)
            return -11;
        buf[pos++] = (char)type;
        int n = GSPackParam(type, m_Data + off, sz, buf + pos, size - pos);
        if (n < 0)
            return -10;
        pos += n;
        if (type > 0x80 && type < 0x100)
            pos += 2;
    }
    GSPutShort(buf + 2, GSChecksum(buf, pos) ^ 0x7ed5);
    crypt->Encrypt(buf + 2, pos - 2, 0);
    return pos;
}

// STUB (55%: the original keeps buf in ebp, len in ebx and `this` on the stack, the index and the count in stack
// slots; ours buf ebx, len edi, `this` ebp: item 20, not calibrated).
// STUB: MULTIPLAYER 0x10043a00
int CGSLinkMsg::ReadMsg(char *buf, int size, CSimpleCrypt *crypt)
{
    if (!buf)
        return -2;
    if (size < 0xe)
        return 0;
    int len = GSGetShort(buf);
    if (len > size)
        return 0;
    if (len < 0xe)
        return -10;
    crypt->Decrypt(buf + 2, len - 2, 0);
    unsigned short sum = GSGetShort(buf + 2) ^ 0x7ed5;
    GSPutShort(buf + 2, 0);
    if (sum != GSChecksum(buf, len))
        return -4;
    Clear();
    m_nId = GSGetShort(buf + 6);
    m_nType = GSGetShort(buf + 8);
    m_nValue = GSGetShort(buf + 10);
    unsigned short count = GSGetShort(buf + 12);
    if (count > GS_PARAMS)
        return -5;
    int pos = 0xe;
    for (int i = 0; i < count; i++) {
        if (len - pos < 1)
            return -6;
        unsigned int type = (unsigned char)buf[pos];
        pos++;
        int n = GSUnpackParam(type, m_Tmp, sizeof(m_Tmp), buf + pos, len - pos);
        if (n < 0)
            return -7;
        pos += n;
        if (IsString(type))
            pos += 2;
        if (pos > len)
            return -8;
        AddParam(type, m_Tmp, n);
    }
    if (pos != len)
        return -9;
    return len;
}
