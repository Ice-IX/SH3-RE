// test_fixa_mod_views.cpp -- round 2 slice fix_a, KRN-65 and KRN-66: Modernization.cpp's per-camera view state
// (the real TU and ModCalc.cpp included, MOD_ENABLED), with a scaled UI (layout 1024 x 768 on 1920 x 1080, Stretch).
//  * KRN-65 Mod_SceneSetParameters: each camera remembers the view it applied (16 entries, the least recently used
//    one reused), so a camera's read-back values (the applied view handed in again) map back to its logical view
//    even after other cameras were set in between; the 17th camera takes the least recently used entry, not a
//    recently used one.  sCamera::SetParameters (Kernel) is a recording fake.
//  * KRN-66 Mod_ViewEnterLayout / LeaveLayout: a saved state per camera: two cameras entered, then left, each gets
//    its own fields back; a nested Enter keeps the first saved view.
// LINK:
// INCLUDE: Modernization SH3 Menubase MessageNet ../../lib/include
#define MOD_ENABLED
#pragma comment(lib, "user32.lib")
#include "../../silenthunter_root/silenthunter3/src/Modernization/ModCalc.cpp"
#include "../../silenthunter_root/silenthunter3/src/Modernization/Modernization.cpp"
#include <stdio.h>

static float s_p[10];
static void *s_cam;
static int s_calls;
extern "C" void __fastcall FxSetParameters(void *cam, void *, float l, float t, float r, float b, float zf, float zn,
                                           float sx, float sy, float ox, float oy)
{
    float v[10] = { l, t, r, b, zf, zn, sx, sy, ox, oy };
    memcpy(s_p, v, sizeof v);
    s_cam = cam;
    s_calls++;
}
extern "C" void *fx_SetParameters = (void *)FxSetParameters;
#pragma comment(linker, "/alternatename:__imp_?SetParameters@sCamera@@QAEXMMMMMMMMMM@Z=_fx_SetParameters")

// STUBS BEGIN (build/fixa/krn/gen_stubs.py: the symbols the included TU refers to outside what the test reaches, bound to a zero block, never called)
extern "C" char fx_stub_block[0x10000] = { 0 };
extern "C" void *fx_stub_imp = fx_stub_block;
#pragma comment(linker, "/alternatename:?Create@CWindow@@QAEXIII_N@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?SetCursorClientPos@CGameInput@@QAEXHH@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_fx_stub_imp")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_fx_stub_imp")
#pragma comment(linker, "/alternatename:__imp_?GetViewport@@YAXAAH0@Z=_fx_stub_imp")
#pragma comment(linker, "/alternatename:__imp_?Input@sInput@@2PAU1@A=_fx_stub_imp")
#pragma comment(linker, "/alternatename:__imp_?Pick@sCamera@@QAEPAUsObject@@HHPAHPAY02M1P6A_NPAU2@@Z@Z=_fx_stub_imp")
// STUBS END

static int s_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

struct Applied { float l, t, r, b, sx; };
static Applied Set(sCamera *c, float l, float t, float r, float b, float sx)
{
    Mod_SceneSetParameters(c, l, t, r, b, 100.0f, 0.1f, sx, 1.0f, 0, 0);
    Applied a = { s_p[0], s_p[1], s_p[2], s_p[3], s_p[6] };
    return a;
}
static bool Same(const Applied &a, const Applied &b)
{
    return a.l == b.l && a.t == b.t && a.r == b.r && a.b == b.b && a.sx == b.sx;
}

static char s_mem[17][sizeof(sCamera)];
static sCamera *C(int i) { return (sCamera *)s_mem[i]; }

static void Setup()
{
    memset(&g, 0, sizeof g);
    g.vlast = -1;
    g.configured = true;
    g.started = true;
    g.cfg.layoutW = 1024;
    g.cfg.layoutH = 768;
    g.cfg.scaleMode = kScaleFit;
    g.sw = 1920;
    g.sh = 1080;
    ComputeUiTransform(1024.0f, 768.0f, 1920.0f, 1080.0f, kScaleFit, g.menu.t);
    g.menu.active = true;
    g.viewActive = true;
}

int main()
{
    // ---- KRN-65
    Setup();
    Applied a = Set(C(0), 0.1f, 0.1f, 0.9f, 0.9f, 1.0f);
    CHECK(s_cam == C(0) && !(a.l == 0.1f && a.t == 0.1f && a.r == 0.9f && a.b == 0.9f));   // remapped
    Applied b = Set(C(1), 0.1f, 0.1f, 0.9f, 0.9f, 1.0f);
    CHECK(Same(a, b));
    // the read-back values of each camera, after the other one was set: the same applied view (not remapped twice)
    CHECK(Same(Set(C(0), a.l, a.t, a.r, a.b, a.sx), a));
    CHECK(Same(Set(C(1), b.l, b.t, b.r, b.b, b.sx), b));
    // a new logical view on camera 0 is applied as such
    Applied a2 = Set(C(0), 0.25f, 0.1f, 0.75f, 0.9f, 1.0f);
    CHECK(!Same(a2, a));
    // 16 entries: cameras 0..15 set (0 and 1 above), camera 0 used again, camera 16 takes camera 1's entry (the
    // least recently used), so camera 0 still maps back
    for (int i = 2; i < 16; i++)
        Set(C(i), 0.1f, 0.1f, 0.9f, 0.9f, 1.0f);
    CHECK(Same(Set(C(0), a2.l, a2.t, a2.r, a2.b, a2.sx), a2));
    Set(C(16), 0.1f, 0.1f, 0.9f, 0.9f, 1.0f);
    CHECK(FindView(C(1)) == 0 && FindView(C(0)) != 0 && FindView(C(16)) != 0);
    CHECK(Same(Set(C(0), a2.l, a2.t, a2.r, a2.b, a2.sx), a2));
    // no UI transform (viewActive off): passed through unchanged
    g.viewActive = false;
    Applied p = Set(C(2), 0.1f, 0.2f, 0.3f, 0.4f, 1.5f);
    CHECK(p.l == 0.1f && p.t == 0.2f && p.r == 0.3f && p.b == 0.4f && p.sx == 1.5f);

    // ---- KRN-66
    Setup();
    sCamera *x = C(0), *y = C(1);
    memset(s_mem, 0, sizeof s_mem);
    for (int k = 0; k < 2; k++) {
        sCamera *c = k ? y : x;
        c->viewLeft = 0.0f; c->viewTop = 0.0f; c->viewRight = 1.0f; c->viewBottom = 1.0f;
        c->scaleX = 1.0f + k; c->scaleY = 1.0f;
        for (int i = 0; i < kEnterFields; i++)
            MODCAMI(c, kEnterOff[i]) = 1000 * (k + 1) + i;      // the fields the bracket saves (raw words)
    }
    Mod_ViewEnterLayout(x);
    int xv = MODCAMI(x, kCamVpR);
    CHECK(xv != 1000 + 2);                                  // entered: the layout-pixel viewport
    Mod_ViewEnterLayout(y);
    Mod_ViewEnterLayout(x);                                 // nested: the saved view kept
    LeaveLayout(x);
    LeaveLayout(y);
    bool okx = true, oky = true;
    for (int i = 0; i < kEnterFields; i++) {
        okx = okx && MODCAMI(x, kEnterOff[i]) == 1000 + i;
        oky = oky && MODCAMI(y, kEnterOff[i]) == 2000 + i;
    }
    CHECK(okx && oky);
    // a camera the plugin restored itself (its fields changed after Enter): left as the plugin set it
    Mod_ViewEnterLayout(x);
    MODCAMI(x, kCamVpL) = 77;
    LeaveLayout(x);
    CHECK(MODCAMI(x, kCamVpL) == 77);
    printf("test_fixa_mod_views: %d failure(s)\n", s_fail);
    return s_fail != 0;
}
