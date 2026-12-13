// GSTimer.cpp - the game-service library's high-resolution timer (Multiplayer.act, 0x10040490-0x10040650,
// between GSPacker.cpp and ClientPlayerList.cpp; vftable 0x100536f4).  No __FILE__: the file name and
// every name are ours.  It derives from the library's millisecond timer (GetTickCount; ctor 0x100422f0,
// destructor 0x10042240, vftable 0x10054de4) and falls back to it when the performance counter is not
// available.  No /GS (docs/multiplayer.md).
#include <windows.h>
#include "GameService.h"

#include "GSTimerBase.h"   // CGSTimer (GSTimerBase.cpp), CGSHiResTimer

// FUNCTION: MULTIPLAYER 0x10040490
CGSHiResTimer::~CGSHiResTimer()
{
}

// FUNCTION: MULTIPLAYER 0x100404a0
void CGSHiResTimer::Reset()
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    m_nStart64 = t.QuadPart;
    m_nLast64 = t.QuadPart;
}

// FUNCTION: MULTIPLAYER 0x100404d0
unsigned int CGSHiResTimer::Elapsed()
{
    if (m_bHiRes) {
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        return (unsigned int)((t.QuadPart - m_nStart64) * 1000 / m_nFreq);
    }
    return CGSTimer::Elapsed();
}

// FUNCTION: MULTIPLAYER 0x10040530
unsigned int CGSHiResTimer::Delta()
{
    if (m_bHiRes) {
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        __int64 d = t.QuadPart - m_nLast64;
        m_nLast64 = t.QuadPart;
        return (unsigned int)(d * 1000 / m_nFreq);
    }
    return CGSTimer::Delta();
}

// FUNCTION: MULTIPLAYER 0x100405a0
CGSHiResTimer::CGSHiResTimer()
{
    m_nFreq = 0;
    m_nStart64 = 0;
    m_nLast64 = 0;
    LARGE_INTEGER f;
    m_bHiRes = QueryPerformanceFrequency(&f) != 0;
    m_nFreq = f.QuadPart;
    if (m_nFreq == 0)
        m_nFreq = 1;
    Reset();
}

// FUNCTION: MULTIPLAYER 0x10040620
// ??_GCGSHiResTimer
