// test_fixa_cp_wolfpack.cpp -- round 2 slice fix_a, KRN-60: CommunityPatches/CPWolfpack.cpp's PlaceOne (through
// PlacePack) moves a parked pack unit only while it is still in the mission's unit list (IsMissionUnit; the marker
// is a raw CUnit* kept from the scene's first unit pass).  CPWolfpack.cpp is included below (its helpers are in an
// unnamed namespace), built with CP_ENABLED and the stability fixes (s_stabEnabled: 0 = H.sie's path, 1 = ours);
// the game objects are plain zeroed memory with the members the code reads.  No 1.4b side: the code is GWX's
// H.sie V16B1 patch, re-implemented (no original binary exists for it).
// Built and run by run_fixa_native.py.
// LINK:
// INCLUDE: ../../lib/include MessageNet Menubase game Mission SH3 Utils Sim
#define CP_ENABLED
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPWolfpack.cpp"
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPWolfpackCalc.cpp"     // (PlaceOneOf, PackBearingsOf)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int s_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

// ---- the rest of the exe / CP core the file refers to (not reached by PlacePack, except g_pSim / g_cps)
static void *FxAlloc(unsigned n, const char *, int) { return calloc(1, n ? n : 1); }
static void FxFree(void *p) { free(p); }
static unsigned FxRandom32() { return 0; }
extern "C" void *fx_EngAlloc = (void *)FxAlloc, *fx_EngFree = (void *)FxFree, *fx_Random32 = (void *)FxRandom32;
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_fx_EngAlloc")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_fx_EngFree")
#pragma comment(linker, "/alternatename:__imp_?Random32@@YAIXZ=_fx_Random32")
CGameSim *g_pSim;
CGuiDials *g_pGuiDials;
CommunityPatchState g_cps;
CommunityPatchOptions g_cp;
CPLiveState g_cpLive;
int IsSunUp() { return 1; }
namespace cp {
namespace core {
unsigned Random(int) { return 0; }
static HsieSaved s_saved;
HsieSaved *Saved() { return &s_saved; }
int RoundNearestEven(double v) { return (int)v; }
int DayNumber() { return 0; }
}
namespace radio {
bool MenuStringExists(int) { return true; }
}
}

// Two parked pack units (markers 0 / 1, the last placed first); the mission's unit list holds the first `listed` of them.
static int Run(int on, int listed, double out[2][2])
{
    s_stabEnabled = on;
    static CUnit *u[2];
    for (int i = 0; i < 2; i++) {
        u[i] = (CUnit *)calloc(1, sizeof(CUnit));
        u[i]->m_dX = kParkX;
        u[i]->m_dZ = kParkZ;
    }
    CUnit *player = (CUnit *)calloc(1, sizeof(CUnit));
    CGameSim *sim = (CGameSim *)calloc(1, sizeof(CGameSim));
    sim->m_mission = (CMission *)calloc(1, sizeof(CMission));
    CUnit *list[2] = { u[0], u[1] };
    sim->m_mission->m_units.m_data = list;
    sim->m_mission->m_units.m_size = listed;
    g_pSim = sim;
    memset(&g_cps, 0, sizeof g_cps);
    g_cps.hsie.markerPhase = 2;
    g_cps.hsie.markerCount = 2;
    g_cps.hsie.markers[0] = u[0];
    g_cps.hsie.markers[1] = u[1];
    int n = PlacePack(player);
    for (int i = 0; i < 2; i++) {
        out[i][0] = u[i]->m_dX;
        out[i][1] = u[i]->m_dZ;
    }
    sim->m_mission->m_units.m_data = 0;
    g_pSim = 0;
    return n;
}

int main()
{
    double off[2][2], on[2][2];
    // both still in the mission: both placed, the same with the fix on and off (H.sie's design)
    int a = Run(0, 2, off), b = Run(1, 2, on);
    CHECK(a == 2 && b == 2);
    CHECK(!memcmp(off, on, sizeof off));
    CHECK(on[0][0] != kParkX && on[1][0] != kParkX);
    // marker 1 (placed first) was removed from the mission: with the fix nothing is moved (PlaceOne returns 0 for
    // the last marker, the count is kept); H.sie's path writes the removed unit and then places marker 0
    a = Run(0, 1, off), b = Run(1, 1, on);
    CHECK(b == 0);
    CHECK(on[0][0] == kParkX && on[0][1] == kParkZ && on[1][0] == kParkX && on[1][1] == kParkZ);
    CHECK(g_cps.hsie.markerCount == 2);
    CHECK(a == 2 && off[1][0] != kParkX);
    printf("test_fixa_cp_wolfpack: %d failure(s)\n", s_fail);
    return s_fail != 0;
}
