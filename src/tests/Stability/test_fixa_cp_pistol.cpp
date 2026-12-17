// test_fixa_cp_pistol.cpp -- round 2 slice fix_a, cp row hsie.pistol_switch_all_tubes: CPHsieSensors.cpp's
// PistolAllSelectedTubesOf(tdc, v) (H.sie's cave 0x633fcc), the real TU included with CP_ENABLED.  The live objects
// it walks (CTDC -> wpn_SubTorpedoSys -> STorpTube[] -> amun_Torpedo -> STorpSteer) are plain memory here at the
// offsets of the real types (TDC.h, SubTorpedoSys.h, Torpedo.h): every selected tube 0..5 gets m_bMagnetic = (v == 1);
// unselected tubes, tubes past m_nTubes or past 5, empty tubes and duds (no steer) are skipped; a NULL TDC or tube
// system does nothing.
// LINK:
// INCLUDE: ../../lib/include MessageNet Menubase game Mission SH3 Utils Sim
#define CP_ENABLED
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPHsieSensors.cpp"
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
// STUBS BEGIN (build/fixa/krn/gen_stubs.py: the symbols the included TU refers to outside what the test reaches, bound to a zero block, never called)
extern "C" char fx_stub_block[0x10000] = { 0 };
extern "C" void *fx_stub_imp = fx_stub_block;
#pragma comment(linker, "/alternatename:?BoatClass@core@cp@@YAHXZ=_fx_stub_block")
#pragma comment(linker, "/alternatename:?CapTelegraph@core@cp@@YAXM@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?CrashDiveEndOf@hsie@cp@@YA_NEE@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?DayNumber@core@cp@@YAHXZ=_fx_stub_block")
#pragma comment(linker, "/alternatename:?Depth@core@cp@@YAMXZ=_fx_stub_block")
#pragma comment(linker, "/alternatename:?DieselCountOf@hsie@cp@@YAXMMPAH0@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?DieselDamageOf@hsie@cp@@YAMMM@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?DieselEngineOf@hsie@cp@@YAHMMH_N@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?DieselPerRealSecondOf@hsie@cp@@YANNM@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?DieselProbabilityOf@hsie@cp@@YANMHABUDieselParams@12@@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?DieselTieOf@hsie@cp@@YA_NMMH@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?DiveLockoutOf@hsie@cp@@YA_NHHPAHPA_N@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?DiveWaitMinutesOf@hsie@cp@@YAMH@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?DudProbabilityOf@hsie@cp@@YAMMMHHPBM0@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?FogWarningOf@hsie@cp@@YAHHHMH@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?HydrophoneStepOf@hsie@cp@@YAXMH_NMPAH1@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?NightFactorOf@core@cp@@YAMMMMM@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?PeriscopesOf@hsie@cp@@YAXMHMMMPA_N0@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?PlayerSub@core@cp@@YAPAVunit_Submarine@@XZ=_fx_stub_block")
#pragma comment(linker, "/alternatename:?RadarClearMannedOf@hsie@cp@@YA_NMH@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?RandomChance@core@cp@@YA_NM@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?RandomFloat@core@cp@@YAMMM@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?RangeRoundOf@core@cp@@YANN@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?Report@core@cp@@YAXHHM@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?SnorkelCapOf@hsie@cp@@YAMMMM@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?SnorkelStepOf@hsie@cp@@YA_N_NMPAII@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?TCCapOf@hsie@cp@@YA_NMMPAM@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?TimeCompr@core@cp@@YAPAVCTimeComprManager@@XZ=_fx_stub_block")
#pragma comment(linker, "/alternatename:?WatchOfficerRangeOf@hsie@cp@@YAMM_N0@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?g_bDieselsInUse@@3_NA=_fx_stub_block")
#pragma comment(linker, "/alternatename:?g_cp@@3UCommunityPatchOptions@@A=_fx_stub_block")
#pragma comment(linker, "/alternatename:?g_cpLive@@3UCPLiveState@@A=_fx_stub_block")
#pragma comment(linker, "/alternatename:?g_cps@@3UCommunityPatchState@@A=_fx_stub_block")
#pragma comment(linker, "/alternatename:?g_pGuiDials@@3PAUCGuiDials@@A=_fx_stub_block")
#pragma comment(linker, "/alternatename:?g_pOwnContact@@3PAUsUnitContact@@A=_fx_stub_block")
#pragma comment(linker, "/alternatename:?g_pSubWeapon@@3PAUCSubTargeting@@A=_fx_stub_block")
#pragma comment(linker, "/alternatename:?g_sunDirection@@3PAMA=_fx_stub_block")
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_fx_stub_imp")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_fx_stub_imp")
// STUBS END

static int s_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

enum { kTubes = 8 };
static char s_tdc[sizeof(CTDC)], s_sys[sizeof(wpn_SubTorpedoSys)];
static STorpTube s_tube[kTubes];
static char s_torp[kTubes][sizeof(amun_Torpedo)];
static STorpSteer *s_steer[kTubes];
static char s_steerMem[kTubes][sizeof(STorpSteer)];
#define MAG(i) (*((unsigned char *)s_steer[i] + offsetof(STorpSteer, m_bMagnetic)))     // (raw: 2 marks untouched)

static CTDC *Setup(int nTubes, unsigned selected)
{
    memset(s_tdc, 0, sizeof s_tdc);
    memset(s_sys, 0, sizeof s_sys);
    memset(s_tube, 0, sizeof s_tube);
    CTDC *t = (CTDC *)s_tdc;
    wpn_SubTorpedoSys *ts = (wpn_SubTorpedoSys *)s_sys;
    t->m_pTubes = ts;
    t->m_nSelected = selected;
    ts->m_pTubes = s_tube;
    ts->m_nTubes = nTubes;
    for (int i = 0; i < kTubes; i++) {
        memset(s_torp[i], 0, sizeof s_torp[i]);
        memset(s_steerMem[i], 0, sizeof s_steerMem[i]);
        s_steer[i] = (STorpSteer *)s_steerMem[i];
        MAG(i) = 2;                 // (untouched marker)
        ((amun_Torpedo *)s_torp[i])->m_pSteer = s_steer[i];
        s_tube[i].m_pTorpedo = (CSimController *)s_torp[i];
    }
    return t;
}

int main()
{
    // tubes 0, 2, 3 selected of 6: magnetic
    CTDC *t = Setup(6, 0x0d);
    PistolAllSelectedTubesOf(t, 1);
    CHECK(MAG(0) == 1 && MAG(2) == 1 && MAG(3) == 1);
    CHECK(MAG(1) == 2 && MAG(4) == 2 && MAG(5) == 2);
    // impact (0), and any value but 1 means impact
    PistolAllSelectedTubesOf(t, 0);
    CHECK(MAG(0) == 0 && MAG(2) == 0 && MAG(3) == 0);
    PistolAllSelectedTubesOf(t, 1);
    PistolAllSelectedTubesOf(t, 7);
    CHECK(MAG(0) == 0);
    // every bit set: only tubes < m_nTubes and <= 5 (the patch assumes six)
    t = Setup(4, 0xff);
    PistolAllSelectedTubesOf(t, 1);
    CHECK(MAG(3) == 1 && MAG(4) == 2);
    t = Setup(8, 0xff);
    PistolAllSelectedTubesOf(t, 1);
    CHECK(MAG(5) == 1 && MAG(6) == 2 && MAG(7) == 2);
    // an empty tube and a dud are skipped
    t = Setup(6, 0x03);
    s_tube[0].m_pTorpedo = 0;
    ((amun_Torpedo *)s_torp[1])->m_pSteer = 0;
    PistolAllSelectedTubesOf(t, 1);
    CHECK(MAG(0) == 2 && MAG(1) == 2);
    // no tube array, no tube system, no TDC
    t = Setup(6, 0x3f);
    ((wpn_SubTorpedoSys *)s_sys)->m_pTubes = 0;
    PistolAllSelectedTubesOf(t, 1);
    t->m_pTubes = 0;
    PistolAllSelectedTubesOf(t, 1);
    PistolAllSelectedTubesOf(0, 1);
    CHECK(MAG(0) == 2);
    printf("test_fixa_cp_pistol: %d failure(s)\n", s_fail);
    return s_fail != 0;
}
