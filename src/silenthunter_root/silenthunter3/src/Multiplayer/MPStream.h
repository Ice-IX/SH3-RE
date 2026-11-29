// MPStream.h - the message byte stream as the Multiplayer.act controllers use it (reconstruction;
// the original header is not attested).  FITTED: the class name and the helper names; the layout
// is IMessageNet.h's CMsgStream.  The helpers are defined in the client TU (0x10001d10), FileTransfer.cpp
// (0x10003870, 0x100036c0, 0x10003960), LobbyRemote.cpp (ReadInt 0x10005a40) and NetworkTester
// (0x1000a3f0); only their declarations are needed by the other TUs (their calls bind by address).
#ifndef MPSTREAM_H
#define MPSTREAM_H

#include "../MessageNet/IMessageNet.h"

// LobbyRemote.cpp's and LobbyLan.cpp's inline ReadInt: VC7.1 keeps an out-of-line COMDAT copy, which the other TUs'
// calls bind to; VS2022 inlines every call in those two TUs and emits none (LNK2019), so it is noinline there.
#if _MSC_VER >= 1900
#define MP_READINT_INLINE inline __declspec(noinline)
#else
#define MP_READINT_INLINE inline
#endif

class CMPStream : public MsgNet::CMsgStream
{
public:
    // a stream over a caller's buffer (FITTED: the stores of the client's StartGame/OnStartGame;
    // the dword at +0x14 lies in CMsgStream's padding)
    CMPStream(void *buf, unsigned int n, bool w)
    {
        _vtbl_or_unk = 0;
        buffer = (unsigned char *)buf;
        size = n;
        writing = w;
        pos = 0;
        *(int *)(_pad_0x11 + 3) = 0;
        error = false;
    }
    // a stream without a buffer (in the error state until it is set up), and the empty destructor.
    // Attested by the two static ping streams (LobbyRemote.cpp, LobbyLan.cpp): cl folds this inline
    // constructor into their .data (zeros, error = 1: 0x100580dc, 0x10058100) and registers the
    // destructor with atexit (.CRT$XCU slots 3/4, `$E` 0x1004d7e0/0x1004d7f0, `ret` thunks 0x1004dda0/
    // 0x1004ddb0).  FITTED: the form of the stores (any constant stores give the same data).
    CMPStream()
    {
        _vtbl_or_unk = 0;
        buffer = 0;
        size = 0;
        pos = 0;
        writing = false;
        *(int *)(_pad_0x11 + 3) = 0;
        error = true;
    }
    ~CMPStream() {}
    int m_n1C, m_n20;           // FITTED: the 8 bytes the original's stream locals take after +0x1C
    bool SerializeShort(short *v);                  // 0x10001d10
    bool SerializeByte(unsigned char *v);           // 0x10003870
    bool WriteInt(unsigned int v);                  // 0x1000a3f0
    bool ReadInt(void *v);                          // 0x10005a40
    bool WriteString(char *s);                      // 0x100036c0
    bool ReadString(char *s);                       // 0x10003960
    bool WriteBytes(char *data, unsigned int n);    // 0x10003210 (FITTED name)
    bool ReadBytes(char *data, unsigned int n);     // 0x10003260 (FITTED name)
    // room for n more bytes (sets the error flag otherwise)
    bool Check(unsigned int n)
    {
        if (error)
            return false;
        if (pos + n > size) {
            error = true;
            return false;
        }
        return true;
    }
    void SerializeInt(int *v)
    {
        if (writing)
            WriteInt(*v);
        else
            ReadInt(v);
    }
    void SerializeString(char *s)
    {
        if (writing)
            WriteString(s);
        else
            ReadString(s);
    }
};

#endif
