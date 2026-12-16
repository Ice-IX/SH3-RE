// test_fixa_wolfpack.cpp -- hsie.wolfpack_sensor (status/cp.tsv; [HSie] WolfpackMod): SH3Sim.act's CPSimWolfpack
// (SH3Sim/CPSim.cpp, GWX cave 0x1004d15a, cmdr_AIFight::Detect+0x2d2), the rule of the WP_Visual sensor
// (AI_Sensors_WP.dat, maximum range 29999 m) as the cave's comment in CPSim.cpp gives it:
//   option off, or a sensor of another range: the sensor's own probability pr;
//   beyond 6000 m, or mission fog 3: 0; closer than 1000 m: 10000 (always seen);
//   the first two targets are remembered and give 0 (also on later calls); a third target gives 0 when its
//   address has bit 8 clear, else 10000 in game minutes whose low nibble is 2, 4 or 8, otherwise 0.
// Built and run by run_fixa_native.py (CPSim.cpp linked; this exe has no CP export, so g_cpSim is set here).
// LINK: SH3Sim/CPSim.cpp
// INCLUDE: Utils Sim MessageNet
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPInterface.h"
#include "../../silenthunter_root/silenthunter3/src/SH3Sim/CPSim.h"
#include "../../silenthunter_root/silenthunter3/src/Sim/SimScene.h"
#include "../../silenthunter_root/silenthunter3/src/Sim/Sim.h"

extern const CPInterface *g_cpSim;
class amun_Torpedo;
amun_Torpedo *g_apSimTorpedoes[1];
#include <stdlib.h>
// Kernel's allocator imports (the engine's operator new of the Sim headers): plain malloc / free
static void *EngAllocImpl(unsigned n, const char *, int) { return malloc(n); }
static void EngFreeImpl(void *p) { free(p); }
extern "C" void *g_pEngAlloc = (void *)EngAllocImpl, *g_pEngFree = (void *)EngFreeImpl;
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_g_pEngAlloc")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_g_pEngFree")

static int s_failed, s_run;
static void Check(bool ok, const char *what)
{
    s_run++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static CPPluginOptions s_opt;
static CPLiveState s_live;
static CPInterface s_cp;
static CGameSim *s_game;
static char s_fight[0x1000];        // a CSimController stand-in: only m_pGame is read

static float Wp(float pr, float maxRange, const void *target, float dist)
{
    return CPSimWolfpack(pr, &maxRange, target, dist, s_fight);
}

int main()
{
    s_cp.options = &s_opt;
    s_cp.live = &s_live;
    g_cpSim = &s_cp;
    static char gameMem[sizeof(CGameSim) + 16];
    s_game = (CGameSim *)gameMem;
    *(CGameSim **)(s_fight + offsetof(CSimController, m_pGame)) = s_game;
    // pointers with bit 8 set / clear (never dereferenced)
    const void *a = (const void *)0x10000100, *b = (const void *)0x10000300, *c = (const void *)0x10000500;
    const void *d = (const void *)0x10000600;   // bit 8 clear

    s_opt.wolfpackSensor = 0;
    Check(Wp(0.25f, 29999.0f, a, 3000.0f) == 0.25f, "off: the sensor's own probability");
    s_opt.wolfpackSensor = 1;
    Check(Wp(0.25f, 20000.0f, a, 3000.0f) == 0.25f, "on, another sensor (20000 m): its own probability");
    Check(Wp(0.25f, 29999.0f, a, 6001.0f) == 0.0f, "on, beyond 6000 m: 0");
    s_live.missionFog = 3;
    Check(Wp(0.25f, 29999.0f, a, 3000.0f) == 0.0f, "on, mission fog 3: 0");
    s_live.missionFog = 2;
    Check(Wp(0.25f, 29999.0f, a, 999.0f) == 10000.0f, "on, closer than 1000 m: 10000");
    Check(!s_live.wolfpackTargets[0], "a close contact is not remembered");
    Check(Wp(0.25f, 29999.0f, a, 3000.0f) == 0.0f && s_live.wolfpackTargets[0] == a, "first target remembered, 0");
    Check(Wp(0.25f, 29999.0f, b, 3000.0f) == 0.0f && s_live.wolfpackTargets[1] == b, "second target remembered, 0");
    Check(Wp(0.25f, 29999.0f, a, 3000.0f) == 0.0f, "a remembered target: 0");
    Check(Wp(0.25f, 29999.0f, d, 3000.0f) == 0.0f, "third target, bit 8 clear: 0");
    for (int m = 0; m < 32; m++) {
        s_game->m_time.wMinute = (unsigned short)m;
        int lo = m & 15;
        float want = lo == 2 || lo == 4 || lo == 8 ? 10000.0f : 0.0f;
        char what[80];
        sprintf(what, "third target, bit 8 set, minute %d", m);
        Check(Wp(0.25f, 29999.0f, c, 3000.0f) == want, what);
    }
    Check(s_live.wolfpackTargets[0] == a && s_live.wolfpackTargets[1] == b, "the remembered targets stay");
    *(CGameSim **)(s_fight + offsetof(CSimController, m_pGame)) = 0;
    Check(Wp(0.25f, 29999.0f, c, 3000.0f) == 0.0f, "no game: minute 0, 0");
    printf("test_fixa_wolfpack: %d checks, %d failed\n", s_run, s_failed);
    return s_failed ? 1 : 0;
}
