// GSTimerBase.h - the game-service library's timer base CGSTimer (GSTimerBase.cpp, 0x10042240-0x10042310; vftable with
// Reset, Elapsed, Delta, Wait, WaitUntil, GetTime and the destructor).  FITTED: the header and every name in it.  Included by
// GSLobby.h, GSLink.h and GSRegistry.cpp (the guard is the one GSLobby.h and GSLink.h used for their copies).
#ifndef GSTIMERBASE_H
#define GSTIMERBASE_H

#ifndef GS_CLASS_CGSTIMER          // GSLobby.h, GSLink.h, GSRegistry.cpp
#define GS_CLASS_CGSTIMER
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
    int          m_n[2];
};
#endif

#endif
