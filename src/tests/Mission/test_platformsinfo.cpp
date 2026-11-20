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

static SPlatformData MakePlatform(char* cls)
{
    SPlatformData p;
    memset(&p, 0, sizeof(p));
    p.m_szClass = cls;
    p.m_szIcon = cls;
    return p;
}

int test_platformsinfo()
{
    SPlatformData a = MakePlatform("NKSub"), b = MakePlatform("KDDestroyer"), c = MakePlatform("Blohm");
    CPlatform* ships[1] = { (CPlatform*)&b };
    CPlatform* subs[1] = { (CPlatform*)&a };
    CPlatform* air[1] = { (CPlatform*)&c };
    SPlatformLists lists;
    memset(&lists, 0, sizeof(lists));
    lists.m_ppShips = ships; lists.m_nShips = 1;
    lists.m_ppSubs = subs; lists.m_nSubs = 1;
    lists.m_ppAircraft = air; lists.m_nAircraft = 1;

    int fails = 0;
    {
        CPlatformsInfo info(&lists);
        if (info.m_nInfo != 3) fails++;
        // order: ships, subs, aircraft, land
        if (info.m_ppInfo[0]->m_pPlatform != &b || info.m_ppInfo[1]->m_pPlatform != &a) fails++;
        if (!info.Find("Blohm") || info.Find("Blohm")->m_pPlatform != &c) fails++;
        if (info.Find("Nope") != 0) fails++;
        if (info.m_ppInfo[2]->m_pIcon != 0 || info.m_ppInfo[2]->m_pExtra != 0) fails++;   // no texture -> no icon
    }
    if (s_allocs != 4 || s_frees != 4) fails++;   // array + 3 infos
    return fails;
}
