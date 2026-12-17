// GSTrace.h - the game-service library's trace log (GSTrace.cpp, 0x100413f0-0x10041590; 0x41c bytes): echoes its
// messages through GSLog and/or writes them to its file.  ours: the header and every name in it.
#ifndef GSTRACE_H
#define GSTRACE_H

struct _iobuf;                  // FILE (struct _iobuf in the UCRT too)

class STraceLog
{
public:
    bool    m_bEcho;            // +0x04
    bool    m_bFile;            // +0x05
    bool    m_unused_6;               // +0x06
    _iobuf *m_pFile;            // +0x08
    int     m_n[4];             // +0x0C
    char    m_Buf[0x400];       // +0x1C

    STraceLog();                                    // 0x100413f0
    virtual ~STraceLog();                           // 0x10041420
    bool Print(const char *fmt, ...);               // 0x10041490
    bool Error(const char *fmt, ...);               // 0x10041510
};

#endif
