// GSTimerBase.h - the game-service library's timer base CGSTimer (GSTimerBase.cpp, 0x10042240-0x10042310; vftable with
// Reset, Elapsed, Delta, Wait, WaitUntil, GetTime and the destructor) and the high-resolution timer CGSHiResTimer
// derived from it (GSTimer.cpp).  ours: the header and every name in it.
#ifndef GSTIMERBASE_H
#define GSTIMERBASE_H

class CGSTimer                                  // GSTimerBase.cpp (0x14 bytes)
{
public:
    CGSTimer();                                 // 0x100422f0
    virtual void Reset();
    virtual unsigned int Elapsed();
    virtual unsigned int Delta();
    virtual void Wait(unsigned int ms);
    virtual void WaitUntil(unsigned int t);
    virtual unsigned int GetTime();
    virtual ~CGSTimer();                        // 0x10042240
    unsigned int m_nStart;
    unsigned int m_nLast;
    int          m_n[2];                        // (not read)
};

class CGSHiResTimer : public CGSTimer           // GSTimer.cpp (0x38 bytes, vftable 0x100536f4)
{
public:
    CGSHiResTimer();                            // 0x100405a0
    virtual void Reset();
    virtual unsigned int Elapsed();
    virtual unsigned int Delta();
    virtual ~CGSHiResTimer();                   // 0x10040490
    __int64 m_nFreq;                            // +0x18
    __int64 m_nStart64;                         // +0x20
    __int64 m_nLast64;                          // +0x28
    bool    m_bHiRes;                           // +0x30
};

#endif
