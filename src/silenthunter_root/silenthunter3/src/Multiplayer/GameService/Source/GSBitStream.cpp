// GSBitStream.cpp - the game-service library's message stream (Multiplayer.act, 0x100381d0-0x10038560,
// between GameClient.cpp and the lobby settings).  No __FILE__: the file name and every name are FITTED.
// A read buffer, a write buffer, the size and the position; the multi-byte values are stored big-endian
// by the library's helpers (0x10041800..0x10041870).  The destructor is an empty out-of-line function,
// ICF-folded to 0x100085e0.  No /GS (docs/multiplayer.md).
#include <string.h>
#include "GameService.h"
#include "GSBitStream.h"

// FUNCTION: MULTIPLAYER 0x100381d0
void CGSBitStream::Clear()
{
    m_pRead = 0;
    m_pWrite = 0;
    m_nSize = 0;
    m_nPos = 0;
}

// FUNCTION: MULTIPLAYER 0x100381e0
void CGSBitStream::SetReadBuffer(char *buf, int size)
{
    m_pWrite = 0;
    m_nPos = 0;
    m_pRead = buf;
    m_nSize = size;
}

// FUNCTION: MULTIPLAYER 0x10038200
void CGSBitStream::SetWriteBuffer(char *buf, int size)
{
    m_pRead = 0;
    m_nPos = 0;
    m_pWrite = buf;
    m_nSize = size;
}

// FUNCTION: MULTIPLAYER 0x10038220
bool CGSBitStream::WriteString(char *s, int size)
{
    if (!CanWrite(size))
        return false;
    GSCopyNameZ(m_pWrite + m_nPos, s, size);
    m_nPos += size;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10038270
bool CGSBitStream::WriteBytes(void *p, int size)
{
    if (!CanWrite(size))
        return false;
    memcpy(m_pWrite + m_nPos, p, size);
    m_nPos += size;
    return true;
}

// FUNCTION: MULTIPLAYER 0x100382c0
bool CGSBitStream::ReadString(char *s, int size)
{
    if (!CanRead(size))
        return false;
    GSCopyName(m_pRead + m_nPos, s, size);
    m_nPos += size;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10038310
bool CGSBitStream::ReadBytes(void *p, int size)
{
    if (!CanRead(size))
        return false;
    memcpy(p, m_pRead + m_nPos, size);
    m_nPos += size;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10038360
CGSBitStream::CGSBitStream()
{
    m_pRead = 0;
    m_pWrite = 0;
    m_nSize = 0;
    m_nPos = 0;
}

// FUNCTION: MULTIPLAYER 0x10038370
bool CGSBitStream::WriteBool(bool v)
{
    if (!CanWrite(1))
        return false;
    m_pWrite[m_nPos] = v ? 1 : 0;
    m_nPos++;
    return true;
}

// FUNCTION: MULTIPLAYER 0x100383b0
bool CGSBitStream::WriteByte(unsigned char v)
{
    if (!CanWrite(1))
        return false;
    m_pWrite[m_nPos] = v;
    m_nPos++;
    return true;
}

// FUNCTION: MULTIPLAYER 0x100383e0
bool CGSBitStream::WriteShort(unsigned short v)
{
    if (!CanWrite(2))
        return false;
    GSPutShort(m_pWrite + m_nPos, v);
    m_nPos += 2;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10038420
bool CGSBitStream::WriteInt(unsigned int v)
{
    if (!CanWrite(4))
        return false;
    GSPutInt(m_pWrite + m_nPos, v);
    m_nPos += 4;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10038460
bool CGSBitStream::ReadBool(bool *v)
{
    if (!CanRead(1))
        return false;
    *v = m_pRead[m_nPos] ? true : false;
    m_nPos++;
    return true;
}

// FUNCTION: MULTIPLAYER 0x100384a0
bool CGSBitStream::ReadByte(unsigned char *v)
{
    if (!CanRead(1))
        return false;
    *v = m_pRead[m_nPos];
    m_nPos++;
    return true;
}

// FUNCTION: MULTIPLAYER 0x100384d0
bool CGSBitStream::ReadShort(unsigned short *v)
{
    if (!CanRead(2))
        return false;
    *v = GSGetShort(m_pRead + m_nPos);
    m_nPos += 2;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10038510
bool CGSBitStream::ReadInt(unsigned int *v)
{
    if (!CanRead(4))
        return false;
    *v = GSGetInt(m_pRead + m_nPos);
    m_nPos += 4;
    return true;
}

CGSBitStream::~CGSBitStream()
{
}
