// Unit tests for SH3/Timer.cpp (CTimer), built with the original toolchain and linked
// against the reconstructed Timer.cpp itself.
#include <stdio.h>
#include "../../silenthunter_root/silenthunter3/src/SH3/Timer.h"

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_failures++; } } while (0)

static void TestCarryIntoHighPart()
{
    CTimer t;
    t.Reset();
    // channel 0 at 0xffffff00 counts; pretend the last update was 0x200 counts ago
    t.m_total[0].LowPart = 0xffffff00;
    t.m_total[0].HighPart = 0;
    t.m_running = 1;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    t.m_last.QuadPart = now.QuadPart - 0x200;
    t.Update(0);
    // at least 0x200 counts were added: the low half must have wrapped into the high half
    CHECK(t.m_total[0].HighPart == 1);
    CHECK(t.m_running == 0);
}

static void TestBorrowFromHighPart()
{
    CTimer t;
    t.Reset();
    t.m_running = 2;                    // only channel 1 runs
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    t.m_last.QuadPart = now.QuadPart - 0x100000000;   // 2^32 counts ago: low halves nearly equal
    t.Update(0);
    CHECK(t.m_total[0].QuadPart == 0);
    CHECK(t.m_total[1].QuadPart >= 0x100000000 && t.m_total[1].QuadPart < 0x100000000 + 0x10000000);
}

static void TestMeasuresSleep()
{
    CTimer t;
    t.Reset();
    t.Update(1);
    Sleep(50);
    t.Update(0);
    float s = t.GetSeconds(0);
    CHECK(s > 0.040f && s < 0.5f);
    CHECK(t.GetSeconds(1) == 0.0f);
    t.Reset();
    CHECK(t.GetSeconds(0) == 0.0f);
}

static void TestGetSecondsUsesBothHalves()
{
    CTimer t;
    t.Reset();
    t.m_total[3].LowPart = 0x80000000;      // must be treated as unsigned
    t.m_total[3].HighPart = 1;
    float expect = (float)(0x180000000LL) / t.m_frequency;
    float got = t.GetSeconds(3);
    CHECK(got > expect * 0.999f && got < expect * 1.001f);
}

int main()
{
    TestCarryIntoHighPart();
    TestBorrowFromHighPart();
    TestMeasuresSleep();
    TestGetSecondsUsesBothHalves();
    printf("%s (%d failures)\n", g_failures ? "FAILED" : "OK", g_failures);
    return g_failures != 0;
}
