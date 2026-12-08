// test_stab_switch.cpp -- native tests of the category B switches of Stability/Stability.h (STAB_SWITCH,
// STAB_FIX, STAB_FIX_SEL, StabSwitchValue) on the DLL side: this test exe exports SH3_StabilityEnabled and
// SH3_StabilitySwitch as sh3.exe does, answering from a fixed table.  Built by run_tests.py with STAB_ENABLED;
// test_stab_switch_off.cpp builds the same checks with the master switch off (TEST_ENABLED_OFF).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../../silenthunter_root/silenthunter3/src/Stability/Stability.h"

static int g_checks = 0, g_failed = 0, g_reads = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_failed++; printf("FAILED line %d: %s\n", __LINE__, #c); } } while (0)

#ifdef TEST_ENABLED_OFF
static const int kEnabled = 0;
#else
static const int kEnabled = 1;
#endif

// the ini this test pretends to have: [Stability] SwOn=1, SwOff=0, SwOther=yes, SwEmpty= (SwMissing: absent)
static const char *IniValue(const char *name)
{
    static const char *const tab[][2] = {{"SwOn", "1"}, {"SwOff", "0"}, {"SwOther", "yes"}, {"SwEmpty", ""}};
    for (int i = 0; i < 4; i++)
        if (!strcmp(tab[i][0], name))
            return tab[i][1];
    return 0;
}

extern "C" __declspec(dllexport) int __cdecl SH3_StabilityEnabled(void)
{
    return kEnabled;
}

extern "C" __declspec(dllexport) int __cdecl SH3_StabilitySwitch(const char *name, int def)
{
    g_reads++;
    return StabSwitchValue(IniValue(name), def);
}

STAB_SWITCH(SwOn, 0)
STAB_SWITCH(SwOff, 1)
STAB_SWITCH(SwOther, 0)
STAB_SWITCH(SwEmpty, 1)
STAB_SWITCH(SwMissing, 1)
STAB_SWITCH(SwMissingOff, 0)

// The values are read before any static constructor (Stability.h: .CRT$XCL), so a constructor sees them (as sh3.exe's
// Sensors.cfg reader does before WinMain), also where cl inlines the constructor into this file's initializer.
struct EarlyReader {
    int on, fixOn, fixMissingOff;
    EarlyReader() : on(StabOn()), fixOn(STAB_FIX(SwOn)), fixMissingOff(STAB_FIX(SwMissingOff)) {}
};
static EarlyReader s_early;

int main()
{
    CHECK(s_early.on == kEnabled);
    CHECK(s_early.fixOn == (kEnabled ? 1 : 0));
    CHECK(s_early.fixMissingOff == 0);

    CHECK(StabSwitchValue(0, 1) == 1);
    CHECK(StabSwitchValue(0, 0) == 0);
    CHECK(StabSwitchValue("", 7) == 1);
    CHECK(StabSwitchValue("0", 1) == 0);
    CHECK(StabSwitchValue("1", 0) == 1);
    CHECK(StabSwitchValue("00", 0) == 1);       // only a lone "0" is off, as for [Stability] Enabled

    CHECK(StabOn() == kEnabled);
    CHECK(STAB_FIX(SwOn) == (kEnabled ? 1 : 0));
    CHECK(STAB_FIX(SwOff) == 0);
    CHECK(STAB_FIX(SwOther) == (kEnabled ? 1 : 0));
    CHECK(STAB_FIX(SwEmpty) == (kEnabled ? 1 : 0));
    CHECK(STAB_FIX(SwMissing) == (kEnabled ? 1 : 0));
    CHECK(STAB_FIX(SwMissingOff) == 0);
    CHECK(STAB_FIX_SEL(SwOn, 10, 20) == (kEnabled ? 10 : 20));
    CHECK(STAB_FIX_SEL(SwOff, 10, 20) == 20);

    // read once per switch, then cached; with the master switch off the exe is never asked
    int reads = g_reads;
    for (int i = 0; i < 3; i++)
        CHECK(STAB_FIX(SwOn) == (kEnabled ? 1 : 0));
    CHECK(g_reads == reads);
    CHECK(g_reads == (kEnabled ? 6 : 0));

    printf("test_stab_switch%s: %d checks, %d failed\n", kEnabled ? "" : " (Enabled=0)", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
