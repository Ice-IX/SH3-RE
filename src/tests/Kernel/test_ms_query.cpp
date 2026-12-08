// test_ms_query.cpp - where occlusion queries draw while multisampling is active (Kernel/MultiSample.cpp,
// MS_QueryBegin / MS_QueryResult), run by run_ms_tests.py.  The real MultiSample.cpp is compiled in, against a
// fake IDirect3DDevice9 that only has the methods the query hooks and the resolve use (any other one traps).
// No window, no Direct3D and no Kernel.dll.
//
// Usage: test_ms_query.exe    exit status = number of failed checks
#include "MultiSample.cpp"

IDirect3D9 *pD3D = 0;
IDirect3DDevice9 *pD3DDevice = 0;
D3DPRESENT_PARAMETERS PresentParams;
IDirect3DSurface9 *pRenderTargetSurface = 0;
void (__cdecl *WriteMessage)(char *) = 0;
D3DMULTISAMPLE_TYPE AntiAlias = D3DMULTISAMPLE_NONE;
extern "C" IDirect3D9 *WINAPI Direct3DCreate9(UINT) { return 0; }

static int checks, fails;
static void check(bool ok, const char *what)
{
    checks++;
    if (!ok) {
        fails++;
        printf("FAIL %s\n", what);
    }
}

// ---- the fake surfaces and device
struct Surf { void **vt; int refs; };
static ULONG __stdcall SurfAddRef(Surf *s) { return ++s->refs; }
static ULONG __stdcall SurfRelease(Surf *s) { return --s->refs; }
static void *surfVt[32];
static Surf backBuffer = { surfVt, 1 }, msTarget = { surfVt, 1 }, msDepth = { surfVt, 1 };

static void *rt, *ds, *resolved;
static D3DVIEWPORT9 view;
static bool failTarget, failBackBuffer;

static HRESULT __stdcall DevGetBackBuffer(void *, UINT, UINT, D3DBACKBUFFER_TYPE, Surf **out)
{
    if (failBackBuffer)
        return D3DERR_INVALIDCALL;
    backBuffer.refs++;
    *out = &backBuffer;
    return D3D_OK;
}
static HRESULT __stdcall DevStretchRect(void *, void *src, const RECT *, void *dst, const RECT *, D3DTEXTUREFILTERTYPE)
{
    resolved = dst == &backBuffer ? src : 0;
    return D3D_OK;
}
static HRESULT __stdcall DevSetRenderTarget(void *, DWORD, void *s)
{
    if (failTarget)
        return D3DERR_INVALIDCALL;
    rt = s;
    D3DVIEWPORT9 whole = { 0, 0, 1920, 1080, 0.0f, 1.0f };      // Direct3D resets the viewport
    view = whole;
    return D3D_OK;
}
static HRESULT __stdcall DevSetDepth(void *, void *s) { ds = s; return D3D_OK; }
static HRESULT __stdcall DevSetViewport(void *, const D3DVIEWPORT9 *v) { view = *v; return D3D_OK; }
static HRESULT __stdcall DevGetViewport(void *, D3DVIEWPORT9 *v) { *v = view; return D3D_OK; }
static void __stdcall Trap() { printf("FAIL unexpected device call\n"); ExitProcess(99); }

static void *devVt[119];
static void **device = devVt;

static const D3DVIEWPORT9 kScope = { 100, 50, 640, 480, 0.0f, 1.0f };   // a partial viewport (a periscope)
static bool ScopeView() { return memcmp(&view, &kScope, sizeof(view)) == 0; }

static void Reset()
{
    rt = &msTarget;
    ds = &msDepth;
    view = kScope;
    resolved = 0;
    failTarget = failBackBuffer = false;
    pRenderTargetSurface = 0;
}

int main()
{
    int i;
    for (i = 0; i < 32; i++)
        surfVt[i] = Trap;
    surfVt[1] = SurfAddRef;
    surfVt[2] = SurfRelease;
    for (i = 0; i < 119; i++)
        devVt[i] = Trap;
    devVt[18] = DevGetBackBuffer;
    devVt[34] = DevStretchRect;
    devVt[37] = DevSetRenderTarget;
    devVt[39] = DevSetDepth;
    devVt[47] = DevSetViewport;
    devVt[48] = DevGetViewport;
    pD3DDevice = (IDirect3DDevice9 *)&device;
    MsTarget = (IDirect3DSurface9 *)&msTarget;
    MsDepth = (IDirect3DSurface9 *)&msDepth;
    MsRequest = MsActive = 4;
    int q;

    Reset();
    MS_QueryBegin(&q);
    check(rt == &backBuffer && ds == 0, "the query draws into the back buffer, without the multisampled depth");
    check(ScopeView(), "the viewport is kept while counting");
    check(MS_MainTarget() == MsTarget, "screen copies still come from the multisampled target");
    msTarget.refs = 1;
    check(MS_QueryResult(&q, 3072) == 3072, "the count is returned as it is");
    check(rt == &msTarget && ds == &msDepth && ScopeView(), "target, depth and viewport are put back");
    check(MS_QueryResult(&q, 0xffffffffu) == 0xffffffffu && rt == &msTarget, "a later poll changes nothing");

    Reset();
    pRenderTargetSurface = (IDirect3DSurface9 *)&backBuffer;
    MS_QueryBegin(&q);
    check(rt == &msTarget && ds == &msDepth, "a texture target is left alone");

    Reset();
    failBackBuffer = true;
    MS_QueryBegin(&q);
    check(rt == &msTarget && ds == &msDepth, "no back buffer: nothing changes");

    Reset();
    failTarget = true;
    MS_QueryBegin(&q);
    check(rt == &msTarget && ds == &msDepth && ScopeView(), "the target cannot be set: the depth is put back");

    Reset();
    MS_QueryBegin(&q);
    MS_Frame();
    check(rt == &msTarget && ds == &msDepth && resolved == &msTarget, "an unpolled query is ended before the resolve");
    check(backBuffer.refs == 1, "every back-buffer reference is released");

    printf("test_ms_query: %d checks, %d failed\n", checks, fails);
    return fails;
}
