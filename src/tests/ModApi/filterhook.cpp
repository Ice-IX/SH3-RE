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
