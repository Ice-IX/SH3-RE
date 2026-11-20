// GSTimerBase.cpp - the game-service library's millisecond timer (Multiplayer.act, 0x10042240-0x1004232d,
// vftable 0x10054de4): GetTickCount based, with Wait/WaitUntil on Sleep, and the seconds clock GSTime.  The
// high-resolution timer of GSTimer.cpp derives from it.  0x10042250 and 0x100422c0 compile to a bare
// `jmp [__imp_GetTickCount]` / `jmp [__imp_Sleep]` (members, not import thunks).  The global timer 0x1006c048
// (XCU 16: $E 0x1004dd40, atexit 0x1004de90) calls the constructor and destructor out of line, so it is defined
// in another object.  No __FILE__: the file name and every name are FITTED.  No /GS (docs/multiplayer.md).
#include <windows.h>
#include "../../../Kernel/Kernel.h"

extern "C" __declspec(dllimport) long __cdecl time(long *t);

class CGSTimer
{
public:
    CGSTimer();
    virtual void Reset();
    virtual unsigned int Elapsed();
    virtual unsigned int Delta();
    virtual void Wait(unsigned int ms);
    virtual void WaitUntil(unsigned int t);
    virtual unsigned int GetTime();
    virtual ~CGSTimer();
    unsigned int m_nStart;      // +0x04
    unsigned int m_nLast;       // +0x08
    int          m_n[3];        // +0x0C
};

// FUNCTION: MULTIPLAYER 0x10042240
CGSTimer::~CGSTimer()
{
}

// FUNCTION: MULTIPLAYER 0x10042250
unsigned int CGSTimer::GetTime()
{
    return GetTickCount();
}

// FUNCTION: MULTIPLAYER 0x10042260
long GSTime()
{
    long t;
    time(&t);
    return t;
}

// FUNCTION: MULTIPLAYER 0x10042280
void CGSTimer::Reset()
{
    unsigned int t = GetTime();
    m_nStart = t;
    m_nLast = t;
}

// FUNCTION: MULTIPLAYER 0x10042290
unsigned int CGSTimer::Elapsed()
{
    return GetTime() - m_nStart;
}

// FUNCTION: MULTIPLAYER 0x100422a0
unsigned int CGSTimer::Delta()
{
    unsigned int t = GetTime();
    unsigned int d = t - m_nLast;
    m_nLast = t;
    return d;
}

// FUNCTION: MULTIPLAYER 0x100422c0
void CGSTimer::Wait(unsigned int ms)
{
    Sleep(ms);
}

// FUNCTION: MULTIPLAYER 0x100422d0
void CGSTimer::WaitUntil(unsigned int t)
{
    unsigned int now = Elapsed();
    if (t >= now)
        Wait(t - now);
}

// FUNCTION: MULTIPLAYER 0x100422f0
CGSTimer::CGSTimer()
{
    Reset();
}

// FUNCTION: MULTIPLAYER 0x10042310
// ??_GCGSTimer
