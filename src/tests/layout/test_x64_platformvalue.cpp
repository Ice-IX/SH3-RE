// test_x64_platformvalue.cpp -- TEST_PLAN.md T5: the second known x64 blocker (docs/cleanup/CLEANUP_WORKPLAN.md
// section 6 item 13): CMisUnitsConfig::GetPlayerPlatformValue (sh3.exe 0x4b8d60, Mission/MisUnitsConfig.cpp) returns
// the player platform's interior name, a char *, as an int, and game/scene.cpp:681 turns it back into a pointer
// (`char *cls = (char *)m_units->GetPlayerPlatformValue();`).  The real function is linked (layout/run_tests.py, the
// formats runner's stub linker); the SimData lookup is the test's stand-in.
//
// What must hold on any architecture: the value returned is the interior pointer itself (scene.cpp uses it as the
// interior's class name), 0 when there is no player unit or no platform.  x86: holds today.  x64 (stage 3c, not
// built here: sh3.exe's TUs do not compile for x64 yet): an int cannot carry a pointer above 4 GB, so the function
// must return char * (and scene.cpp lose its cast); the check `(char *)(intptr_t)v == interior` is the one that would
// fail.
#include <stdio.h>
#include <string.h>
#include "MisUnitsConfig.h"

CGameSim *g_pSim;                               // (defined by MisUnits.cpp in sh3.exe)

static char s_interior[] = "NSS_Uboat7b_interior";
static unsigned char s_platform[0x100];         // CPlatform: m_szInterior at +0x30
static unsigned char s_sim[0x800];              // CGameSim: m_simData at +0x7e8
static unsigned char s_simData[0x100];          // CSimData: m_platforms at +0x40
static unsigned char s_unit[0x100];
static void *s_found;
static void *s_lastUnit;
static int s_calls;

// CPlatformsLibrary::FindPlatform(CUnit *) (SimData.dll, linked statically by sh3.exe's build): __thiscall, as
// __fastcall with the edx slot; the runner binds the member's name to it (/ALTERNATENAME)
extern "C" void *__fastcall lay_FindPlatform(void *self, void *, void *unit)
{
    s_calls++;
    s_lastUnit = unit;
    if (self != s_simData + 0x40)
        printf("  FAIL FindPlatform on %p, not the sim data's platform library\n", self);
    return s_found;
}

static int g_fail;
#define CHECK(c) do { if (!(c)) { g_fail++; printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

int main()
{
    static unsigned char cfg[0x2000];                       // a CMisUnitsConfig's storage (m_pPlayerUnit at +0x88)
    CMisUnitsConfig *units = (CMisUnitsConfig *)cfg;
    g_pSim = (CGameSim *)s_sim;
    *(void **)(s_sim + 0x7e8) = s_simData;
    *(char **)(s_platform + 0x30) = s_interior;
    CHECK((void *)&units->m_pPlayerUnit == cfg + 0x88);

    // no player unit: 0, no lookup
    CHECK(units->GetPlayerPlatformValue() == 0 && s_calls == 0);
    // a player unit without a platform: 0
    units->m_pPlayerUnit = (CUnit *)s_unit;
    s_found = 0;
    CHECK(units->GetPlayerPlatformValue() == 0 && s_calls == 1 && s_lastUnit == s_unit);
    // the platform: its interior pointer, as scene.cpp:681 reads it back
    s_found = s_platform;
    int v = units->GetPlayerPlatformValue();
    char *cls = (char *)(intptr_t)v;
    CHECK(cls == s_interior);
    CHECK(cls && strcmp(cls, "NSS_Uboat7b_interior") == 0);
    // a platform without an interior: 0
    *(char **)(s_platform + 0x30) = 0;
    CHECK(units->GetPlayerPlatformValue() == 0);
    // what x64 needs (holds on x86 by definition; the x64 build is the one this documents)
    CHECK(sizeof(int) >= sizeof(char *));

    printf("test_x64_platformvalue (GetPlayerPlatformValue pointer as int, %s): %d check(s) failed\n",
           sizeof(void *) == 8 ? "x64" : "x86", g_fail);
    return g_fail ? 1 : 0;
}
