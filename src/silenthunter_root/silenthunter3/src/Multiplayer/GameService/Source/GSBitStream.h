// GSBitStream.h - the game-service library's message stream (GSBitStream.cpp, 0x100381d0-0x10038560).
// ours: the header and every name in it.
#ifndef GSBITSTREAM_H
#define GSBITSTREAM_H

// The library's byte-order and string helpers (FITTED declarations; the calls bind by address).
void GSPutShort(char *p, unsigned short v);                 // 0x10041800
void GSPutInt(char *p, unsigned int v);                     // 0x10041810
unsigned int GSGetInt(char *p);                             // 0x10041840
unsigned short GSGetShort(char *p);                         // 0x10041870
void GSCopyName(const char *src, char *dst, int size);      // 0x10041890
void GSCopyNameZ(char *dst, const char *src, int size);     // 0x100418b0

class CGSBitStream
{
public:
    char *m_pRead;              // +0x00
    char *m_pWrite;             // +0x04
    int   m_nSize;              // +0x08
    int   m_nPos;               // +0x0C

    CGSBitStream();
    ~CGSBitStream();
    // FITTED: the bounds test as an inline helper (each user then has one shared failure block, as in
    // the original; the test written in place gives two or puts the block last)
    bool CanRead(int n) { return m_pRead && m_nPos + n <= m_nSize; }
    bool CanWrite(int n) { return m_pWrite && m_nPos + n <= m_nSize; }
    char *GetBuffer() { return m_pRead ? m_pRead : m_pWrite; }
    int GetSize() { return m_nPos; }
    void Clear();
    void SetReadBuffer(char *buf, int size);
    void SetWriteBuffer(char *buf, int size);
    bool WriteString(char *s, int size);
    bool WriteBytes(void *p, int size);
    bool ReadString(char *s, int size);
    bool ReadBytes(void *p, int size);
    bool WriteBool(bool v);
    bool WriteByte(unsigned char v);
    bool WriteShort(unsigned short v);
    bool WriteInt(unsigned int v);
    bool ReadBool(bool *v);
    bool ReadByte(unsigned char *v);
    bool ReadShort(unsigned short *v);
    bool ReadInt(unsigned int *v);
    // FITTED: the controllers' (Client.cpp) read-or-write of an int, inlined at each call in the original
    bool SerializeInt(int *v)
    {
        if (m_pRead)
            return ReadInt((unsigned int *)v);
        return WriteInt(*v);
    }
};

#endif
