// GSByteOrder.cpp - the game-service library's byte-order helpers (Multiplayer.act, 0x100417e0-0x100418b5, the
// object after GSPlayerList.cpp): the winsock htons/ntohs wrappers, big-endian field stores and loads and two
// name-copy forwarders.  No __FILE__: the file name and every name are ours (GSItem.h).  No /GS
// (docs/multiplayer.md).
#include <winsock2.h>
#include "GSItem.h"

// FUNCTION: MULTIPLAYER 0x100417e0
unsigned short GSHtons(unsigned short v)
{
    return htons(v);
}

// FUNCTION: MULTIPLAYER 0x100417f0
unsigned short GSNtohs(unsigned short v)
{
    return ntohs(v);
}

// FUNCTION: MULTIPLAYER 0x10041800
void GSPutShort(char *p, unsigned short v)
{
    p[1] = (char)v;
    p[0] = (char)(v >> 8);
}

// FUNCTION: MULTIPLAYER 0x10041810
void GSPutInt(char *p, unsigned int v)
{
    p[3] = (char)v;
    p[2] = (char)(v >> 8);
    p[1] = (char)(v >> 16);
    p[0] = (char)(v >> 24);
}

// FUNCTION: MULTIPLAYER 0x10041840
unsigned int GSGetInt(char *p)
{
    return ((((((unsigned char)p[0] << 8) + (unsigned char)p[1]) << 8) + (unsigned char)p[2]) << 8) + (unsigned char)p[3];
}

// FUNCTION: MULTIPLAYER 0x10041870
unsigned short GSGetShort(char *p)
{
    return (unsigned short)(((unsigned char)p[0] << 8) + (unsigned char)p[1]);
}

// FUNCTION: MULTIPLAYER 0x10041890
void GSCopyName(const char *src, char *dst, int size)
{
    CopyName(dst, src, size);
}

// FUNCTION: MULTIPLAYER 0x100418b0
void GSCopyNameZ(char *dst, const char *src, int size)
{
    GSStrNCopyZ(dst, src, size);
}
