// Timer.cpp -- high-resolution multi-channel stopwatch (sh3.exe; see Timer.h for the channels).
// TU name reconstructed (no __FILE__ reference survives); see TU_MAP.md.
#include "Timer.h"

// Dynamic initializer of g_Timer (emitted by the compiler; placed with the other
// initializers at the end of .text).
// FUNCTION: SH3 0x0051a2a0
CTimer g_Timer;

// FUNCTION: SH3 0x004023e0
void CTimer::Reset()
{
    memset(m_total, 0, sizeof(m_total));
    m_running = 0;
}

// FUNCTION: SH3 0x00402400
void CTimer::Update(unsigned mask)
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    LARGE_INTEGER* total = m_total;
    while (m_running) {
        if (m_running & 1) {
            // 64-bit arithmetic spelled out on the two halves
            LONG high = now.HighPart - (now.LowPart < m_last.LowPart) - m_last.HighPart;
            DWORD low = now.LowPart - m_last.LowPart;
            total->LowPart += low;
            total->HighPart += (total->LowPart < low) + high;
        }
        m_running >>= 1;
        total++;
    }
    m_last = now;
    m_running = mask;
}

// FUNCTION: SH3 0x00402490
float CTimer::GetSeconds(int channel)
{
    return (float)m_total[channel].LowPart * m_toSeconds + (float)m_total[channel].HighPart * m_toSecondsHigh;
}

// FUNCTION: SH3 0x004024c0 (a named low part: the inlined Reset's `mov ecx, 0x40` after `fst [esi+8]`, permute.py)
CTimer::CTimer()
{
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    float low = (float)freq.LowPart;
    m_frequency = (float)freq.HighPart * 4294967296.0f + low;
    m_toSeconds = 1.0f / m_frequency;
    m_toSecondsHigh = m_toSeconds * 4294967296.0f;
    memset(m_total, 0, sizeof(m_total));
    m_running = 0;
}
