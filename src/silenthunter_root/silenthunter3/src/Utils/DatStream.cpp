// DatStream.cpp - IDatRead / IDatWrite: memory streams used to (de)serialise .dat data
// (Utils.dll 0x10001000-0x10001380).  Original file name unknown.
#include <string.h>
// The engine operator new/delete are defined after Flush: the original emits
// ??3@YAXPAX@Z (operator delete, 0x10001160) there, and it is the copy the linker keeps.
#define KERNEL_DEFER_OPERATORS
#include "../Kernel/Kernel.h"
#include "DatStream.h"

// Reader over a caller-owned buffer.  vtable 0x10009238: [0] Release [1] Read
// [2] ReadString [3] Skip.
class CDatRead : public IDatRead
{
public:
    char *m_pData;      // +0x04  buffer start
    char *m_pCur;       // +0x08  read position
    int   m_nSize;      // +0x0C  buffer size in bytes

    CDatRead(char *data, int size) { m_pData = data; m_pCur = data; m_nSize = size; }
    virtual void Release();
    virtual unsigned int Read(void *dst, unsigned int n);
    virtual unsigned int ReadString(char *dst, unsigned int max);
    virtual unsigned int Skip(unsigned int n);
};

// Writer into a growing heap buffer whose address/size are published through the
// caller's variables.  Reserve() leaves a hole that Flush() fills later.
// vtable 0x10009248: [0] Release [1] Write [2] Reserve [3] GetPos [4] Flush.
class CDatWrite : public IDatWrite
{
public:
    // A Reserve()d hole: `size` bytes at `pos`, copied from `src` at Flush time (so the
    // caller can write e.g. a header whose contents are known only at the end).
    struct Deferred { char *src; int size; int pos; };

    char    *m_pBuf;        // +0x04  EngAlloc'd buffer (starts at 0x40 bytes)
    int      m_nPos;        // +0x08  bytes written = write position
    int      m_nCap;        // +0x0C  buffer capacity
    char   **m_ppData;      // +0x10  caller's pointer, kept equal to m_pBuf
    int     *m_pSize;       // +0x14  caller's size, kept equal to m_nPos
    Deferred m_Deferred[32];   // +0x18  at most 32 holes (further Reserve calls are ignored)
    int      m_nDeferred;   // +0x198

    CDatWrite(char *&data, int &size);
    ~CDatWrite() { Flush(); }
    virtual void Release();
    virtual void Write(void *src, int n);
    virtual void Reserve(char *src, int n);
    virtual int GetPos() { return m_nPos; }
    virtual void Flush();
    void Grow(int n);
};

// Read/Skip: at most n bytes, clamped to the end of the buffer; return the count.
// FUNCTION: UTILS 0x10001000
unsigned int CDatRead::Read(void *dst, unsigned int n)
{
    unsigned int len = m_pCur + n > m_pData + m_nSize ? m_pData - m_pCur + m_nSize : n;
    memcpy(dst, m_pCur, len);
    m_pCur += len;
    return len;
}

// FUNCTION: UTILS 0x10001050
unsigned int CDatRead::Skip(unsigned int n)
{
    unsigned int len = m_pCur + n > m_pData + m_nSize ? m_pData - m_pCur + m_nSize : n;
    m_pCur += len;
    return len;
}

// Reads a 0-terminated string (the terminator is consumed and counted).  If `max`
// characters are exceeded the result is cut and terminated in place of the last one.
// FUNCTION: UTILS 0x10001090
unsigned int CDatRead::ReadString(char *dst, unsigned int max)
{
    unsigned int i = 0;
    do
    {
        if (m_pCur >= m_pData + m_nSize || !*m_pCur)
        {
            if (i > max || m_pCur == m_pData + m_nSize)
                break;
            if (*m_pCur)
                return i;
            dst[i] = 0;
            m_pCur++;
            return i + 1;
        }
        dst[i] = *m_pCur;
        m_pCur++;
        i++;
    } while (i <= max);
    dst[i - 1] = 0;
    return i;
}

// FUNCTION: UTILS 0x10001100
void CDatWrite::Flush()
{
    for (int i = 0; i < m_nDeferred; i++)
        memcpy(m_pBuf + m_Deferred[i].pos, m_Deferred[i].src, m_Deferred[i].size);
    m_nDeferred = 0;
}

#include "../Kernel/EngOperators.h"

// FUNCTION: UTILS 0x10001170
void CDatRead::Release()
{
    delete this;
}

// FUNCTION: UTILS 0x10001180
CDatWrite::CDatWrite(char *&data, int &size)
{
    m_ppData = &data;
    m_pSize = &size;
    m_nDeferred = 0;
    m_pBuf = (char *)EngAlloc(0x40, 0, 0);
    m_nPos = 0;
    m_nCap = 0x40;
    *m_ppData = m_pBuf;
    *m_pSize = m_nPos;
}

// Makes room for n more bytes: doubles the capacity (or needed + 0x40 if that is more).
// The buffer moves, so the caller's data pointer is updated.
// FUNCTION: UTILS 0x100011e0
void CDatWrite::Grow(int n)
{
    int cap = m_nCap * 2;
    int pos = m_nPos;
    int need = n + pos;
    if (need > m_nCap)
    {
        if (need >= cap)
            cap = need + 0x40;
        char *p = (char *)EngAlloc(cap, 0, 0);
        memcpy(p, m_pBuf, pos);
        EngFree(m_pBuf);
        m_pBuf = p;
        m_nCap = cap;
        *m_ppData = p;
    }
}

// FUNCTION: UTILS 0x10001260
void CDatWrite::Write(void *src, int n)
{
    Grow(n);
    memcpy(m_pBuf + m_nPos, src, n);
    m_nPos += n;
    *m_pSize = m_nPos;
}

// FUNCTION: UTILS 0x100012a0
void CDatWrite::Reserve(char *src, int n)
{
    if (m_nDeferred < 32)
    {
        m_Deferred[m_nDeferred].src = src;
        m_Deferred[m_nDeferred].size = n;
        m_Deferred[m_nDeferred].pos = m_nPos;
        m_nDeferred++;
        Grow(n);
        memset(m_pBuf + m_nPos, 0, n);
        m_nPos += n;
        *m_pSize = m_nPos;
    }
}

// FUNCTION: UTILS 0x10001320
IDatRead *IDatRead::NewDatStream(char *data, int size)
{
    return new CDatRead(data, size);
}

// FUNCTION: UTILS 0x10001350
IDatWrite *IDatWrite::NewDatStream(char *&data, int &size)
{
    return new CDatWrite(data, size);
}

// FUNCTION: UTILS 0x10001380
void CDatWrite::Release()
{
    delete this;
}

// FUNCTION: UTILS 0x10001160
// ??3@YAXPAX@Z (Kernel.h inline operator delete)
