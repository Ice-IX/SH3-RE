// Timer.h -- high-resolution multi-channel stopwatch (QueryPerformanceCounter).
// Class name reconstructed.  The global instance g_Timer lives in Timer.cpp (sh3.exe).
// Channel use in sh3.exe: DoFrame measures the frame time on channel 0 (Update(0) stops
// everything, GetSeconds(0) is the frame's dt, then Reset + Update(1) restarts channel 0);
// CGame::Update adds mask bit 2 while the simulation runs and bit 4 while the menus render.
#pragma once

#include <windows.h>

class CTimer {
public:
    CTimer();
    void Reset();
    // Accumulates the time since the previous call into every channel whose bit is
    // set in the current mask, then makes `mask` the set of running channels.
    virtual void Update(unsigned mask);
    // Accumulated time of a channel, in seconds.
    virtual float GetSeconds(int channel);

    // (the vfptr is padded to 8 bytes because of the LARGE_INTEGER members)
    float m_frequency;          // +0x08  counts per second
    unsigned m_running;         // +0x0c  bit mask of running channels
    LARGE_INTEGER m_total[32];  // +0x10  accumulated counts per channel
    LARGE_INTEGER m_last;       // +0x110 counter at the previous Update
    float m_toSeconds;          // +0x118 1 / frequency
    float m_toSecondsHigh;      // +0x11c 2^32 / frequency
};

extern CTimer g_Timer;
