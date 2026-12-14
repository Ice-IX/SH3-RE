// Unit test for the reconstructed PlatformsInfo.cpp (CPlatformsInfo build/lookup/teardown).
// The engine imports it uses are satisfied by the fakes below (see run_tests.py:
// /ALTERNATENAME maps each __imp_ symbol to a pointer defined here).
#include "../../silenthunter_root/silenthunter3/src/Mission/PlatformsInfo.h"

extern "C" {
static int s_allocs, s_frees;
static void* FakeEngAlloc(unsigned int size, const char*, int) { s_allocs++; return calloc(1, size); }
static void FakeEngFree(void* p) { if (p) s_frees++; free(p); }
static sTexture* FakeLoadTga(char*, unsigned int, unsigned int, char*) { return 0; }   // no icons
void* fake_EngAlloc = (void*)FakeEngAlloc;
void* fake_EngFree = (void*)FakeEngFree;
void* fake_LoadTgaTexture = (void*)FakeLoadTga;
void* fake_unused = 0;
}

// SimData's CPlatform and CSimData, zero-filled (no constructor runs: only the fields CPlatformsInfo reads are set).
static CPlatform* MakePlatform(char* cls)
{
    CPlatform* p = (CPlatform*)calloc(1, sizeof(CPlatform));
    p->m_szClassName = cls;
    p->m_szFile = cls;
    return p;
}

int test_platformsinfo()
{
    CPlatform *a = MakePlatform("NKSub"), *b = MakePlatform("KDDestroyer"), *c = MakePlatform("Blohm");
    void* ships[1] = { b };
    void* subs[1] = { a };
    void* air[1] = { c };
    CSimData* lib = (CSimData*)calloc(1, sizeof(CSimData));
    lib->m_platforms.m_sea.m_data = ships; lib->m_platforms.m_sea.m_size = 1;
    lib->m_platforms.m_submarines.m_data = subs; lib->m_platforms.m_submarines.m_size = 1;
    lib->m_platforms.m_air.m_data = air; lib->m_platforms.m_air.m_size = 1;

    int fails = 0;
    {
        CPlatformsInfo info(lib);
        if (info.m_nInfo != 3) fails++;
        // order: ships, subs, aircraft, land
        if (info.m_ppInfo[0]->m_pPlatform != b || info.m_ppInfo[1]->m_pPlatform != a) fails++;
        if (!info.Find("Blohm") || info.Find("Blohm")->m_pPlatform != c) fails++;
        if (info.Find("Nope") != 0) fails++;
        if (info.m_ppInfo[2]->m_pIcon != 0 || info.m_ppInfo[2]->m_pExtra != 0) fails++;   // no texture -> no icon
    }
    if (s_allocs != 4 || s_frees != 4) fails++;   // array + 3 infos
    free(lib); free(a); free(b); free(c);
    return fails;
}
