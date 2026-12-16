// test_fixa_cp_envsim.cpp -- round 2 slice fix_a, cp row hsie.weather_timer_random: CPEnvSim.cpp's
// CPEnvSim_WeatherTimer (SEnvMgr's master weather step, H.sie V16B1 cave 0x1002401d), the real TU included with
// CP_ENABLED.  A timer of exactly +0.0 (a new mission / a loaded save) starts at RandomRange(0, 0.95) * period
// (Random32: a scripted fake), then dt is added; past the period it wraps and reports a change.  -0.0 is not
// "exactly zero" (the bit test) and is advanced normally.
// LINK:
// INCLUDE: Sim MessageNet Utils
#define CP_ENABLED
#include "../../silenthunter_root/silenthunter3/src/EnvSim/CPEnvSim.cpp"
#include <stdio.h>
#include <stdlib.h>

static unsigned s_rnd = 0x80000000u;    // Random32's answer (RandomRange: the fraction s_rnd / 2^32 of the range)
static int s_calls;
static unsigned FxRandom32() { s_calls++; return s_rnd; }
static void *FxAlloc(unsigned n, const char *, int) { return calloc(1, n ? n : 1); }
static void FxFree(void *p) { free(p); }
extern "C" void *fx_EngAlloc = (void *)FxAlloc, *fx_EngFree = (void *)FxFree, *fx_Random32 = (void *)FxRandom32;
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_fx_EngAlloc")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_fx_EngFree")
#pragma comment(linker, "/alternatename:__imp_?Random32@@YAIXZ=_fx_Random32")

static int s_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

int main()
{
    static char buf[sizeof(SEnvMgr)];
    SEnvMgr *m = (SEnvMgr *)buf;
    // a fresh timer: random start 0.5 * 0.95 * 3600 = 1710, no change
    m->m_fWeatherTimer = 0.0f;
    CHECK(!CPEnvSim_WeatherTimer(m, 1.0f, 3600));
    CHECK(s_calls == 1 && m->m_fWeatherTimer == 1710.0f);
    // running: + dt
    CHECK(!CPEnvSim_WeatherTimer(m, 10.0f, 3600) && m->m_fWeatherTimer == 1720.0f && s_calls == 1);
    // past the period: wraps, a change
    m->m_fWeatherTimer = 3599.0f;
    CHECK(CPEnvSim_WeatherTimer(m, 3.0f, 3600) && m->m_fWeatherTimer == 2.0f);
    // exactly the period: not past it
    m->m_fWeatherTimer = 3590.0f;
    CHECK(!CPEnvSim_WeatherTimer(m, 10.0f, 3600) && m->m_fWeatherTimer == 3600.0f);
    // -0.0 is not the +0.0 bit pattern: advanced, no random start
    *(unsigned *)&m->m_fWeatherTimer = 0x80000000u;      // -0.0
    CHECK(!CPEnvSim_WeatherTimer(m, 5.0f, 3600) && m->m_fWeatherTimer == 5.0f && s_calls == 1);
    // the highest random start (0.95) never passes the period by itself
    s_rnd = 0xffffffffu;
    m->m_fWeatherTimer = 0.0f;
    CHECK(!CPEnvSim_WeatherTimer(m, 0.0f, 3600) && m->m_fWeatherTimer == 3420.0f);
    printf("test_fixa_cp_envsim: %d failure(s)\n", s_fail);
    return s_fail != 0;
}
