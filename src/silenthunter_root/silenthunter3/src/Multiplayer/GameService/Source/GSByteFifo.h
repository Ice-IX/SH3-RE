// GSByteFifo.h - the game-service library's byte FIFO (GSMessage.cpp, 0x1003eab0-0x1003ebe0; vftable 0x1005353c):
// a caller-supplied buffer, its size and the bytes queued.  ours: the header and every name in it.  GetBuffer is
// IcfFolds.cpp's (folded with CPageBase::GetId 0x1000c090).
#ifndef GSBYTEFIFO_H
#define GSBYTEFIFO_H

struct SByteFifo
{
    char *m_pBuf;               // +0x04
    int   m_nSize;              // +0x08
    int   m_nCount;             // +0x0C

    SByteFifo();                                // 0x1003eab0
    virtual ~SByteFifo();                       // 0x1003ead0
    void Init(char *buf, int size);             // 0x1003eae0
    int GetCount();                             // 0x1003eb00
    bool Write(char *data, int size);           // 0x1003eb10
    bool Read(char *data, int size);            // 0x1003eb60
    void Clear();                               // 0x1003ebc0
    char *GetBuffer();                          // 0x1000c090 (ICF)
};

#endif
