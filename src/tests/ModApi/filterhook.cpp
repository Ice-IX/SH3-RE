// filterhook.cpp -- a stand-in for a game DLL with mod API hooks (MOD_API_STEP2_WORKPLAN.md WP1).
//
// run_tests.py builds it twice: with SH3MOD_DLL (filterhook.dll: the hooks find test_host.exe's export
// SH3Mod_GetHost, as the game's DLLs find sh3.exe's) and with neither define (filterhook_off.dll: the VC7.1 /
// stand-alone form, where every hook is the plain value).  test_host.cpp calls the exports below.
#include "ModFilterHooks.h"
#include <windows.h>        // after the hooks: the SDK's declarations must match ModFilterHooks.h's own

struct TestCtx {                            // a hook's context struct (each hook's own type in sh3mod.h)
    sh3u32 size;
    sh3i32 tag;
};

extern "C" __declspec(dllexport) int Hook_Filtering(int id)
{
    return SH3MOD_FILTERING(id) ? 1 : 0;
}

extern "C" __declspec(dllexport) float Hook_F32(int id, float v)
{
    if (SH3MOD_FILTERING(id)) {
        TestCtx ctx = { sizeof(ctx), 7 };
        v = SH3MOD_FILTER_F32(id, &ctx, v);
    }
    return v;
}

extern "C" __declspec(dllexport) double Hook_F64(int id, double v)
{
    if (SH3MOD_FILTERING(id)) {
        TestCtx ctx = { sizeof(ctx), 7 };
        v = SH3MOD_FILTER_F64(id, &ctx, v);
    }
    return v;
}

extern "C" __declspec(dllexport) int Hook_I32(int id, int v)
{
    if (SH3MOD_FILTERING(id))
        v = SH3MOD_FILTER_I32(id, 0, v);
    return v;
}

extern "C" __declspec(dllexport) void Hook_Value(int id, void *p, unsigned size)
{
    if (SH3MOD_FILTERING(id))
        SH3MOD_FILTER_VALUE(id, 0, p, size);
}

extern "C" __declspec(dllexport) int Hook_RaiseFrame()
{
    SH3EvFrame ev = { sizeof(SH3EvFrame), 0.016f, 1.0f, 0, 1 };
    int listening = SH3MOD_DLL_LISTENING(SH3EV_FRAME) ? 1 : 0;
    SH3MOD_DLL_RAISE(SH3EV_FRAME, &ev)
    return listening;
}

// step 3: an override role's hook (EnvSim's weather provider asks this way)
extern "C" __declspec(dllexport) int Hook_Owned(int role)
{
    return SH3MOD_OWNED(role) ? 1 : 0;
}

extern "C" __declspec(dllexport) int Hook_Override(int role, int call, const void *ctx, void *out)
{
    if (!SH3MOD_OWNED(role))
        return SH3MOD_DEFAULT;
    return SH3MOD_OVERRIDE(role, call, ctx, out);
}

// step 5A: a round's handle and its end, as SH3Sim's hooks ask (CSimAmmo's destructor tests ROUNDS_KNOWN first)
extern "C" __declspec(dllexport) sh3u32 Hook_Round(const void *ammo, int kind, sh3u32 owner)
{
    return SH3MOD_ROUND(ammo, kind, owner);
}

extern "C" __declspec(dllexport) void Hook_RoundGone(const void *ammo)
{
    if (SH3MOD_ROUNDS_KNOWN) {
        SH3MOD_ROUND_GONE(ammo);
    }
}

// step 5A: a scoped role's call through the DLL route
extern "C" __declspec(dllexport) int Hook_OverrideAt(int role, const SH3ModOverrideMatch *m)
{
    return SH3MOD_OWNED(role) ? SH3MOD_OVERRIDE_AT(role, m, 1, 0, 0) : SH3MOD_DEFAULT;
}

extern "C" __declspec(dllexport) void Hook_DeviceLost()
{
    SH3EvHeader ev = { sizeof(SH3EvHeader) };
    SH3MOD_DLL_RAISE(SH3EV_DEVICE_LOST, &ev)
}

extern "C" __declspec(dllexport) int Hook_RaiseEnvInit(int load)
{
    SH3EvEnvInit ev = { sizeof(SH3EvEnvInit), load, 19390903, 123005, -5.0, 50.5, { 2, 1, 3, 12.0f, 270.0f }, 1 };
    int listening = SH3MOD_DLL_LISTENING(SH3EV_ENV_INIT) ? 1 : 0;
    SH3MOD_DLL_RAISE(SH3EV_ENV_INIT, &ev)
    return listening;
}

// step 7: the AI unit hooks (SH3Sim's cmdr_AIShip asks this way): the unit's control flags, or -1 when no mod
// controls it; the throttle and the order's x through the pointers
extern "C" __declspec(dllexport) int Hook_UnitControl(sh3u32 unit, float *throttle, double *orderX)
{
    if (!SH3MOD_UNITS_CONTROLLED)
        return -1;
    SH3ModUnitControl c;
    if (SH3MOD_UNIT_CONTROL(unit, &c) != SH3MOD_OK)
        return -1;
    *throttle = c.throttle;
    *orderX = c.orderX;
    return (int)c.flags;
}

extern "C" __declspec(dllexport) void Hook_UnitDone(sh3u32 unit, sh3u32 what)
{
    if (SH3MOD_UNITS_CONTROLLED) {
        SH3MOD_UNIT_DONE(unit, what);
    }
}

extern "C" __declspec(dllexport) int Hook_RaiseShellImpact(sh3u32 owner, sh3u32 hit)
{
    SH3EvShellImpact ev = { sizeof(SH3EvShellImpact), hit ? SH3IK_HIT : SH3IK_WATER, SH3XK_SHELL, owner, hit, 0,
                            -599000.0, 6000250.0, hit ? 4.0f : 0.0f, hit ? 0.25f : -1.0f, hit ? 0.5f : -1.0f, 0.0f };
    int listening = SH3MOD_DLL_LISTENING(SH3EV_SHELL_IMPACT) ? 1 : 0;
    SH3MOD_DLL_RAISE(SH3EV_SHELL_IMPACT, &ev)
    return listening;
}
