// GSTrace.cpp - the game-service library's trace log (Multiplayer.act, 0x100413f0-0x10041590, after the
// CSimpleCrypt object).  No __FILE__: the file name and every name are FITTED.  GSLog prints to the console
// (_cprintf when the console flag 0x1006c045 is set, else printf); a trace object echoes its messages
// through GSLog and/or writes them to its file.  vsprintf is called through its import thunk (0x10041d60,
// a plain declaration as in GameServer.cpp), the other CRT functions through their import slots.  No /GS
// (docs/multiplayer.md).
#include <stdarg.h>
#include "GameService.h"
#include "../../../Stability/Stability.h"
#if _MSC_VER >= 1900    // UCRT: vsprintf / printf / fprintf / _cprintf are inlines of the headers, not CRT exports
#include <stdio.h>      // (FILE is struct _iobuf there too)
#include <conio.h>
#else
struct _iobuf;
extern "C" int __cdecl vsprintf(char *buf, const char *fmt, va_list args);
extern "C" __declspec(dllimport) int __cdecl printf(const char *fmt, ...);
extern "C" __declspec(dllimport) int __cdecl _cprintf(const char *fmt, ...);
extern "C" __declspec(dllimport) int __cdecl fprintf(_iobuf *f, const char *fmt, ...);
extern "C" __declspec(dllimport) int __cdecl fflush(_iobuf *f);
#endif

bool g_bGSConsole = 0;         // 0x1006c045 (.bss after SimpleCrypt.cpp's; FITTED: defined here)

class STraceLog
{
public:
    bool    m_bEcho;            // +0x04
    bool    m_bFile;            // +0x05
    bool    m_b6;               // +0x06
    _iobuf *m_pFile;            // +0x08
    int     m_n[4];             // +0x0C
    char    m_Buf[0x400];       // +0x1C

    STraceLog();
    virtual ~STraceLog();
    bool Print(const char *fmt, ...);
    bool Error(const char *fmt, ...);
};

// FUNCTION: MULTIPLAYER 0x100413f0
STraceLog::STraceLog()
{
    m_bEcho = false;
    m_b6 = false;
    m_bFile = false;
    m_pFile = 0;
    m_n[0] = 0;
    m_n[1] = 0;
    m_n[2] = 0;
    m_n[3] = 0;
}

// FUNCTION: MULTIPLAYER 0x10041420
STraceLog::~STraceLog()
{
}

// FUNCTION: MULTIPLAYER 0x10041430
void GSLog(const char *fmt, ...)
{
    char buf[512];
    va_list args;
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    if (g_bGSConsole)
        _cprintf("%s", buf);
    else
        printf("%s", buf);
}

// FUNCTION: MULTIPLAYER 0x10041490
bool STraceLog::Print(const char *fmt, ...)
{
    if (!m_bFile && !m_bEcho)
        return true;
    va_list args;
    va_start(args, fmt);
    if (vsprintf(m_Buf, fmt, args) < 0)
        return false;
    if (m_bEcho)
        GSLog("%s", m_Buf);
    if (m_bFile && m_pFile) {
        fprintf(m_pFile, "%s", m_Buf);
        fflush(m_pFile);
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x10041510
bool STraceLog::Error(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    if (vsprintf(m_Buf, fmt, args) < 0)
        return false;
    STAB_ORIG(GSLog(m_Buf)) STAB_DO(GSLog("%s", m_Buf))    // MP-201: as Print does
    if (m_bFile && m_pFile) {
        fprintf(m_pFile, "%s", m_Buf);
        fflush(m_pFile);
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x10041570
// ??_GSTraceLog (the deleting destructor; vftable 0x10054d4c)
