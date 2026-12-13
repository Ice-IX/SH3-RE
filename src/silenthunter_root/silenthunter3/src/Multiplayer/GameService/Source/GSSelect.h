// GSSelect.h - the game-service library's select() set (GSSelect.cpp, 0x10045aa0-0x10045c40; vftable 0x10055140,
// 0xc08 bytes): three socket sets (read, write, error) of 255 entries each and the highest descriptor.  ours: the
// header and every name in it.  The includer includes winsock2.h and GSSocket.h (CGSSocket) first.
#ifndef GSSELECT_H
#define GSSELECT_H

// A socket set of 255 entries (FITTED: the winsock macros take it as an fd_set).
struct SGSFdSet
{
    u_int  fd_count;
    SOCKET fd_array[255];
};

class CGSSelect
{
public:
    SGSFdSet m_Read;            // +0x004
    SGSFdSet m_Write;           // +0x404
    SGSFdSet m_Error;           // +0x804
    SOCKET   m_nMax;            // +0xC04

    CGSSelect();                                            // 0x10045aa0
    virtual ~CGSSelect();                                   // 0x10045ac0
    void Clear();                                           // 0x10045ad0
    void Add(CGSSocket *s, unsigned char sets);             // 0x10045af0
    bool Select();                                          // 0x10045bd0
    bool IsReadable(CGSSocket *s);                          // 0x10045c00
};

#endif
