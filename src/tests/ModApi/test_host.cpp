// test_host.cpp -- the ModApi host test program (run_tests.py builds it with the host's own sources and runs it on
// a prepared game folder).  argv[1] = the game folder.  Prints "FAIL ..." lines and returns non-zero on failure;
// run_tests.py then checks SH3Mods.log.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "ModHooks.h"     // (compiled with SH3MOD_ENABLED, as in the VS2022 sh3.exe)

static int s_evaluated = 0;
static int Touch(int v) { s_evaluated++; return v; }    // counts the evaluation of a hook macro's arguments

static int s_failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); s_failures++; } } while (0)

typedef int (SH3MOD_CALL *TestFn)(void);

static TestFn Find(const char *dll, const char *fn)
{
    HMODULE h = GetModuleHandleA(dll);
    return h ? (TestFn)GetProcAddress(h, fn) : 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: test_host <game folder>\n");
        return 2;
    }
    // No event has a handler before Startup: the hooks cost one compare.
    CHECK(sh3mod::g_eventHandlers[SH3EV_FRAME] == 0, "FRAME handlers before startup");

    // The event macros evaluate nothing while no mod listens.
    SH3MOD_EV_FRAME((float)Touch(1), 1.0f, false, true)
    SH3MOD_EV_SIM_STEP((float)Touch(1))
    SH3MOD_EV_LOGIC_STEP(91.0f, Touch(1), 0)
    SH3MOD_EV_RENDER(SH3RL_2D_HUD, Touch(1), 0)
    SH3MOD_EV_MISSION(SH3EV_MISSION_START, Touch(1), false)
    SH3MOD_EV_COMMAND(Touch(1), "x", 0, 0, 0)
    CHECK(s_evaluated == 0, "hook arguments evaluated %d times without a listener", s_evaluated);

    sh3mod::Startup(argv[1]);
    // good + zeta load; bad_api, fail_init, noinit, wrongarch, disabled do not; notmod.dll is never touched.
    CHECK(sh3mod::ModCount() == 2, "ModCount %d, expected 2", sh3mod::ModCount());
    CHECK(sh3mod::g_eventHandlers[SH3EV_FRAME] == 2, "FRAME handlers %d", sh3mod::g_eventHandlers[SH3EV_FRAME]);
    CHECK(sh3mod::CurrentModId() == 0, "a current mod outside callbacks");
    CHECK(GetModuleHandleA("notmod.dll") == 0, "notmod.dll was loaded");
    CHECK(GetModuleHandleA("bad_api.sh3mod.dll") == 0, "a refused mod stayed loaded");

    SH3EvFrame ev = { sizeof(SH3EvFrame), 0.016f, 1.0f, 0, 1 };
    sh3mod::Raise(SH3EV_FRAME, &ev);
    sh3mod::Raise(SH3EV_FRAME, &ev);
    TestFn frames = Find("good.sh3mod.dll", "Test_Frames");
    CHECK(frames && frames() == 2, "good saw %d frames", frames ? frames() : -1);

    // WP2: each event through its game-side macro, as the game raises it
    SH3MOD_EV_SIM_STEP(0.5f)
    SH3MOD_EV_LOGIC_STEP(91.0f, 19390903L, 1230L)
    SH3MOD_EV_RENDER(SH3RL_2D_HUD, 1920, 1080)
    SH3MOD_EV_RENDER(SH3RL_TOP, 1920, 1080)
    SH3MOD_EV_DEVICE_RESET()
    SH3MOD_EV_MISSION(SH3EV_MISSION_START, SH3GM_CAREER_SAVE, false)
    SH3MOD_EV_COMMAND(12, "Interior fore camera", 1, -2, 3)
    SH3MOD_EV_COMMAND(99, (const char *)0, 0, 0, 0)
    SH3MOD_EV_MISSION(SH3EV_MISSION_END, SH3GM_SINGLE_MISSION, true)
    SH3MOD_EV_FRAME((float)Touch(1), 1.0f, false, true)
    CHECK(s_evaluated == 1, "FRAME arguments evaluated %d times with listeners", s_evaluated);

    TestFn now = Find("good.sh3mod.dll", "Test_LogNow");
    CHECK(now && now() == SH3MOD_E_STATE, "API call outside a callback gave %d", now ? now() : 0);
    TestFn thread = Find("good.sh3mod.dll", "Test_LogFromThread");
    CHECK(thread && thread() == SH3MOD_E_THREAD, "API call from a thread gave %d", thread ? thread() : 0);

    sh3mod::Shutdown();
    CHECK(sh3mod::ModCount() == 0, "mods left after shutdown");
    CHECK(GetModuleHandleA("good.sh3mod.dll") == 0, "good.sh3mod.dll still loaded after shutdown");
    CHECK(sh3mod::g_eventHandlers[SH3EV_FRAME] == 0, "handlers left after shutdown");

    printf(s_failures ? "test_host: %d failure(s)\n" : "test_host: ok\n", s_failures);
    return s_failures ? 1 : 0;
}
