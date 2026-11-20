// Unit tests for Modernization/ModCalc.cpp (native resolution and UI scaling, docs/modernization/
// RESOLUTION_DESIGN.md), built with the original toolchain and MOD_ENABLED (run_tests.py).
//
//  * main.cfg [VIDEO] parsing, clamping, the keyword parsers;
//  * the first-run key writer (missing keys only, the rest of the file byte for byte, CRLF / LF);
//  * the UI transform, its inverse (the mouse), the Fit / Stretch rectangles and the camera fields
//    against the engine's own 2D formulas (Kernel OTLENG_dx.CPP DrawPrimitive / LineTo2D);
//  * reticle calibration: for an angle grid, the 3D projection the engine computes at the screen size
//    with the applied view (sCamera::SetParameters + ProjectToViewport, re-implemented here from
//    Kernel Object.cpp / OTLENG_dx.CPP) lands on the same screen point as the overlay: the projection at
//    the layout size (where the reticle artwork is calibrated, as in sh3.exe 1.4b) carried through the
//    UI transform.  Stock 1024 x 768 (periscope, UZO, binoculars) and GWX 1920 x 1080 (periscope, UZO,
//    binoculars, deck-gun sight) data, Stretch and Fit, screens 1920x1080, 2560x1440, 3840x2160,
//    1280x1024, 1024x768, 1600x1200, 2560x1080.  Also the marker path (Mod_ViewEnterLayout's view in
//    layout pixels), Hor+ only on full-screen views, and full-screen views keeping the screen in Fit.
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../../silenthunter_root/silenthunter3/src/Modernization/ModCalc.h"

using namespace mod;

static int g_failures, g_checks;
#define CHECK(c) do { g_checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_failures++; } } while (0)

static bool Near(float a, float b, float e) { return fabs(a - b) <= e; }

// ---------------------------------------------------------------- config
static void TestParse()
{
    VideoConfig c;
    ParseVideoConfig(c, 0, 0, 0, 0, 0, 0, 0, 0);
    CHECK(c.width == 1024 && c.height == 768 && c.windowMode == kWindowAuto && c.refreshRate == 0);
    CHECK(c.scaleMode == kScaleStretch && c.layoutW == 1024 && c.layoutH == 768 && c.fovMode == kFovVanilla);
    CHECK(c.antiAliasing == 0 && c.warnings == 0);
    // the first-run values parse to the same
    ParseVideoConfig(c, "1024", "768", "Auto", "0", "Stretch", "1024,768", "Vanilla", "0");
    CHECK(c.width == 1024 && c.height == 768 && c.windowMode == kWindowAuto && c.warnings == 0);
    ParseVideoConfig(c, "0", " 0 ", "borderless", "144", "FIT", "1920 x 1080", "HorPlus", "4");
    CHECK(c.width == 0 && c.height == 0 && c.windowMode == kWindowBorderless && c.refreshRate == 144);
    CHECK(c.scaleMode == kScaleFit && c.layoutW == 1920 && c.layoutH == 1080 && c.fovMode == kFovHorPlus);
    CHECK(c.antiAliasing == 4 && c.warnings == 0);
    ParseVideoConfig(c, "3840", "2160", "Fullscreen", "60", "Native", "1920x1080", "Hor+", "0");
    CHECK(c.width == 3840 && c.height == 2160 && c.windowMode == kWindowFullscreen && c.scaleMode == kScaleNative);
    CHECK(c.fovMode == kFovHorPlus && c.warnings == 0);
    ParseVideoConfig(c, "2560 ; a comment", "1440", "Windowed", 0, 0, 0, 0, 0);
    CHECK(c.width == 2560 && c.height == 1440 && c.windowMode == kWindowWindowed && c.warnings == 0);
    // clamps and invalid values
    ParseVideoConfig(c, "100", "99999", "Huge", "-5", "Zoom", "12,", "Wide", "x");
    CHECK(c.width == kMinWidth && c.height == kMaxHeight);
    CHECK(c.windowMode == kWindowAuto && c.refreshRate == 0 && c.scaleMode == kScaleStretch);
    CHECK(c.layoutW == 1024 && c.layoutH == 768 && c.fovMode == kFovVanilla && c.antiAliasing == 0);
    CHECK(c.warnings == (unsigned)(kWarnWidth | kWarnHeight | kWarnWindowMode | kWarnRefresh | kWarnScaleMode |
                                   kWarnLayout | kWarnFov | kWarnAntiAliasing));
    ParseVideoConfig(c, "abc", "", 0, 0, 0, "100,100", 0, 0);
    CHECK(c.width == 1024 && c.height == 768 && c.layoutW == kMinWidth && c.layoutH == kMinHeight);
    CHECK((c.warnings & (kWarnWidth | kWarnHeight | kWarnLayout)) == (unsigned)(kWarnWidth | kWarnHeight | kWarnLayout));
    int w, h;
    CHECK(ParseSize("1920,1080", w, h) && w == 1920 && h == 1080);
    CHECK(ParseSize(" 1024 x 768 ", w, h) && w == 1024 && h == 768);
    CHECK(!ParseSize("1920", w, h) && !ParseSize("0,10", w, h) && !ParseSize("a,b", w, h) && !ParseSize(0, w, h));
    // the size resolver: 0 = desktop, limits
    ResolveSize(0, 0, 2560, 1440, 0, 0, w, h);
    CHECK(w == 2560 && h == 1440);
    ResolveSize(3840, 2160, 1920, 1080, 1920, 1080, w, h);
    CHECK(w == 1920 && h == 1080);
    ResolveSize(1024, 768, 0, 0, 0, 0, w, h);
    CHECK(w == 1024 && h == 768);
    ResolveSize(9000, 100, 1920, 1080, 0, 0, w, h);
    CHECK(w == kMaxWidth && h == kMinHeight);
}

// ---------------------------------------------------------------- the first-run writer
static char g_out[8192];

static int Add(const char* in, int* added)
{
    return AddMissingVideoKeys(in, (int)strlen(in), g_out, sizeof(g_out) - 1, added);
}

static const char kStockCfg[] =
    "[SETTINGS]\r\n"
    "TextsLanguage=0\r\n"
    "VoicesLanguage=0\r\n"
    "\r\n"
    "[VIDEO]\r\n"
    "Resolution=1024 x 800\r\n"
    "DynamicShadows=Yes\r\n"
    "FullScreen=Yes ;a comment\r\n"
    "Synchronized=No\r\n"
    "ParticleDensity=100\r\n"
    "TextureResolutionHigh=Yes\r\n"
    "\r\n"
    "[AUDIO]\r\n"
    "MasterVolume=100\r\n";

static const char kAllKeys[] =
    "Width=1024\r\nHeight=768\r\nWindowMode=Auto\r\nRefreshRate=0\r\nUIScaleMode=Stretch\r\n"
    "UILayoutSize=1024,768\r\nFOVMode=Vanilla\r\nAntiAliasing=0\r\n";

static void TestDefaultKeys()
{
    CHECK(DefaultKeyCount() == 8);
    int added = -1;
    // the stock file: the keys behind TextureResolutionHigh, the blank line and [AUDIO] untouched
    int n = Add(kStockCfg, &added);
    CHECK(added == 8 && n > 0);
    g_out[n > 0 ? n : 0] = 0;
    const char* at = strstr(g_out, "TextureResolutionHigh=Yes\r\n");
    CHECK(at != 0);
    if (at) {
        const char* keys = at + strlen("TextureResolutionHigh=Yes\r\n");
        CHECK(strncmp(keys, kAllKeys, strlen(kAllKeys)) == 0);
        CHECK(strcmp(keys + strlen(kAllKeys), "\r\n[AUDIO]\r\nMasterVolume=100\r\n") == 0);
        CHECK(strncmp(g_out, kStockCfg, at - g_out) == 0);       // everything in front unchanged
    }
    CHECK(n == (int)(strlen(kStockCfg) + strlen(kAllKeys)));
    // idempotent: the second run adds nothing and copies the file
    char once[8192];
    strcpy(once, g_out);
    n = Add(once, &added);
    CHECK(added == 0 && n == (int)strlen(once) && memcmp(g_out, once, n) == 0);
    // existing keys keep their values (case-insensitive names), only the missing ones are added
    n = Add("[video]\nwidth = 1920\nHEIGHT=1080\nUIScaleMode=Fit\n[Other]\nWidth=5\n", &added);
    g_out[n > 0 ? n : 0] = 0;
    CHECK(added == 5);
    CHECK(strcmp(g_out, "[video]\nwidth = 1920\nHEIGHT=1080\nUIScaleMode=Fit\nWindowMode=Auto\nRefreshRate=0\n"
                        "UILayoutSize=1024,768\nFOVMode=Vanilla\nAntiAliasing=0\n[Other]\nWidth=5\n") == 0);
    // comment lines are not keys; [VIDEO] as the last section without a final line break
    n = Add("[A]\nx=1\n[ VIDEO ]\n;Width=0\nFullScreen=No", &added);
    g_out[n > 0 ? n : 0] = 0;
    CHECK(added == 8);
    CHECK(strncmp(g_out, "[A]\nx=1\n[ VIDEO ]\n;Width=0\nFullScreen=No\nWidth=1024\nHeight=768\n", 61) == 0);
    // no [VIDEO]: a new section at the end
    n = Add("[SETTINGS]\nA=1", &added);
    g_out[n > 0 ? n : 0] = 0;
    CHECK(added == 8 && strncmp(g_out, "[SETTINGS]\nA=1\n[VIDEO]\nWidth=1024\n", 33) == 0);
    n = Add("", &added);
    g_out[n > 0 ? n : 0] = 0;
    CHECK(added == 8 && strncmp(g_out, "[VIDEO]\nWidth=1024\n", 19) == 0);
    // an empty [VIDEO] section followed by another
    n = Add("[VIDEO]\r\n[X]\r\n", &added);
    g_out[n > 0 ? n : 0] = 0;
    CHECK(added == 8 && strncmp(g_out, "[VIDEO]\r\nWidth=1024\r\n", 21) == 0 && strstr(g_out, "AntiAliasing=0\r\n[X]\r\n"));
    // too small an output buffer
    char small[16];
    CHECK(AddMissingVideoKeys(kStockCfg, (int)strlen(kStockCfg), small, sizeof(small), &added) == -1 && added == 0);
    CHECK(AddMissingVideoKeys(0, 0, small, sizeof(small), &added) == -1);
    // every key the writer adds parses to the vanilla configuration
    VideoConfig c;
    ParseVideoConfig(c, "1024", "768", "Auto", "0", "Stretch", "1024,768", "Vanilla", "0");
    VideoConfig v;
    SetVanilla(v);
    CHECK(memcmp(&c, &v, sizeof(c)) == 0);
}

// ---------------------------------------------------------------- UI transform
static void TestTransform()
{
    UiTransform t;
    ComputeUiTransform(1024, 768, 1024, 768, kScaleStretch, t);
    CHECK(t.identity);
    ComputeUiTransform(1024, 768, 1024, 768, kScaleFit, t);
    CHECK(t.identity);
    ComputeUiTransform(1920, 1080, 1920, 1080, kScaleStretch, t);
    CHECK(t.identity);
    ComputeUiTransform(1024, 768, 2560, 1440, kScaleNative, t);
    CHECK(t.identity && t.lw == 2560 && t.lh == 1440);
    ComputeUiTransform(1024, 768, 1920, 1080, kScaleStretch, t);
    CHECK(!t.identity && t.tx == 1.875f && t.ty == 1.40625f && t.bx == 0 && t.by == 0);
    ComputeUiTransform(1024, 768, 1920, 1080, kScaleFit, t);
    CHECK(t.tx == 1.40625f && t.ty == 1.40625f && t.bx == 240.0f && t.by == 0);
    ComputeUiTransform(1024, 768, 1280, 1024, kScaleFit, t);       // letterbox
    CHECK(t.tx == 1.25f && t.bx == 0 && t.by == 32.0f);
    ComputeUiTransform(1920, 1080, 2560, 1440, kScaleFit, t);
    CHECK(t.tx == 4.0f / 3.0f && t.bx == 0 && t.by == 0);
    ComputeUiTransform(1920, 1080, 3840, 2160, kScaleStretch, t);
    CHECK(t.tx == 2.0f && t.ty == 2.0f);
    // the box corners and the inverse (the mouse)
    static const int screens[][2] = { {1920, 1080}, {2560, 1440}, {3840, 2160}, {1280, 1024}, {1600, 1200}, {2560, 1080} };
    static const int layouts[][2] = { {1024, 768}, {1920, 1080} };
    for (int m = 0; m < 2; m++)
        for (int li = 0; li < 2; li++)
            for (int si = 0; si < 6; si++) {
                ComputeUiTransform((float)layouts[li][0], (float)layouts[li][1], (float)screens[si][0],
                                   (float)screens[si][1], m ? kScaleFit : kScaleStretch, t);
                float xs, ys, xl, yl;
                LayoutToScreen(t, 0, 0, xs, ys);
                CHECK(xs == t.bx && ys == t.by);
                LayoutToScreen(t, t.lw, t.lh, xs, ys);
                if (m == 0)
                    CHECK(Near(xs, t.sw, 1e-3f) && Near(ys, t.sh, 1e-3f));
                else {
                    CHECK(xs <= t.sw + 1e-3f && ys <= t.sh + 1e-3f);
                    CHECK(Near(xs - t.bx, t.lw * t.tx, 1e-3f) && (Near(xs, t.sw - t.bx, 1.0f) || Near(ys, t.sh - t.by, 1.0f)));
                    CHECK(Near(t.tx, t.ty, 0));
                }
                for (int k = 0; k <= 16; k++) {
                    float x = t.lw * k / 16, y = t.lh * (16 - k) / 16;
                    LayoutToScreen(t, x, y, xs, ys);
                    ScreenToLayout(t, xs, ys, xl, yl);
                    CHECK(Near(xl, x, 1e-2f) && Near(yl, y, 1e-2f));
                    // the integer mouse path: a client pixel maps back within half a layout pixel
                    int px = RoundToInt(xs), py = RoundToInt(ys);
                    ScreenToLayout(t, (float)px, (float)py, xl, yl);
                    CHECK(Near(xl, x, 0.5f / t.tx + 1e-3f) && Near(yl, y, 0.5f / t.ty + 1e-3f));
                }
                // the camera fields: the engine's LineTo2D x and DrawPrimitive(screen) y formulas, with the
                // device projection _31 = _32 = 0, put a layout point where LayoutToScreen says
                float f100, f104, d8, dc;
                UiCameraFields(t, f100, f104, d8, dc);
                for (int k = 0; k <= 8; k++) {
                    float x = t.lw * k / 8, y = t.lh * k / 8;
                    float ndcx = ((x + x) * f100 - 1.0f) - d8;                  // LineTo2D
                    float tt = (y + 0.5f) * f104;
                    float ndcy = ((tt + tt - 1.0f) - dc);                       // DrawPrimitive(screen)
                    LayoutToScreen(t, x, y, xs, ys);
                    CHECK(Near((ndcx + 1.0f) * 0.5f * t.sw, xs, 1e-2f));
                    CHECK(Near((ndcy + 1.0f) * 0.5f * t.sh, ys + 0.5f * t.ty, 1e-2f));   // the engine's half pixel, scaled
                }
            }
    // the identity's fields are the engine's own (1 / size, no offset)
    ComputeUiTransform(1024, 768, 1024, 768, kScaleStretch, t);
    float f100, f104, d8, dc;
    UiCameraFields(t, f100, f104, d8, dc);
    CHECK(f100 == 1.0f / 1024 && f104 == 1.0f / 768 && d8 == 0 && dc == 0);
    CHECK(RoundToInt(2.5f) == 3 && RoundToInt(-2.5f) == -3 && RoundToInt(1.49f) == 1 && RoundToInt(-0.2f) == 0);
}

// ---------------------------------------------------------------- the engine's projection (reference)
// sCamera::SetParameters (Kernel Object.cpp 0x1000f7d0) and ProjectToViewport (OTLENG_dx.CPP 0x100142f0):
// viewport pixels from the fractions (FastFtoi rounds; `round` = false keeps them exact), the aspect term,
// then a direction (tan x, tan y, 1) to the screen point (viewport left / top added, y up).
struct EngCam { float vl, vt, vr, vb, invSx, invAsp; };

static float FastFtoiF(float f)
{
    return (float)(int)floor(f + 0.5f);
}

static void EngSetParameters(EngCam& c, const View& v, float w, float h, bool round)
{
    c.vl = v.l * w;
    c.vt = v.t * h;
    c.vr = w * v.r;
    c.vb = v.b * h;
    if (round) {
        c.vl = FastFtoiF(c.vl);
        c.vt = FastFtoiF(c.vt);
        c.vr = FastFtoiF(c.vr);
        c.vb = FastFtoiF(c.vb);
    }
    float asp = ((v.b - v.t) * h * v.sx) / ((v.r - v.l) * w * v.sy);
    c.invSx = 1.0f / v.sx;
    c.invAsp = 1.0f / asp;
}

static void EngProject(const EngCam& c, float tx, float ty, float& x, float& y)
{
    x = c.vl + (c.invSx * tx + 0.0f + 1.0f) * (c.vr - c.vl) * 0.5f;
    y = c.vt + (c.invAsp * ty + 0.0f + 1.0f) * (c.vb - c.vt) * 0.5f;
}

struct CamData { const char* name; float lw, lh; float hfov; float l, r, t, b; };
// from data/Library/Cameras.dat (CameraParams AngularAngle / Viewport Left, Right, Top, Bottom; the engine
// takes Bottom as `t` and Top as `b`: CCameraParams::ApplyViewport passes Left, Bottom, Right, Top)
static const CamData kViews[] = {
    { "stock periscope",       1024, 768, 57.265f, 0.0654297f, 0.641602f, 0.173177f, 0.941406f },
    { "stock UZO",             1024, 768, 57.265f, 0.0371094f, 0.720703f, 0.260417f, 0.833333f },
    { "stock binoculars",      1024, 768, 91.8f,   0.03125f,   0.96875f,  0.1875f,   0.95052f },
    { "stock museum",          1024, 768, 75.0f,   0.0117188f, 0.988281f, 0.390625f, 0.989583f },
    { "GWX periscope / UZO",   1920, 1080, 50.75f, 0.119792f,  0.569792f, 0.135185f, 0.935185f },
    { "GWX deck-gun sight",    1920, 1080, 95.0f,  0.119792f,  0.569792f, 0.135185f, 0.935185f },
};

static void TestCalibration()
{
    static const int screens[][2] = { {1920, 1080}, {2560, 1440}, {3840, 2160}, {1280, 1024}, {1024, 768},
                                      {1600, 1200}, {2560, 1080} };
    for (int vi = 0; vi < (int)(sizeof(kViews) / sizeof(kViews[0])); vi++) {
        const CamData& d = kViews[vi];
        View logical;
        logical.l = d.l;
        logical.r = d.r;
        logical.t = d.t;
        logical.b = d.b;
        logical.sx = (float)tan(0.017453292f * d.hfov * 0.5f);
        logical.sy = 1.0f;
        for (int zoom = 0; zoom < 3; zoom++) {
            View lv = logical;
            lv.sx = logical.sx / (zoom == 0 ? 1.0f : zoom == 1 ? 1.5f : 6.0f);   // Optical: FOV / zoom
            for (int si = 0; si < 7; si++)
                for (int m = 0; m < 2; m++)
                    for (int fov = 0; fov < 2; fov++) {
                        UiTransform t;
                        ComputeUiTransform(d.lw, d.lh, (float)screens[si][0], (float)screens[si][1],
                                           m ? kScaleFit : kScaleStretch, t);
                        View applied;
                        bool calibrated = ComputeView(t, fov ? kFovHorPlus : kFovVanilla, d.lw, d.lh, lv, applied);
                        CHECK(calibrated);
                        CHECK(applied.sx == lv.sx);                    // never Hor+ on a reticle view
                        EngCam ref, act, refR, actR;
                        EngSetParameters(ref, lv, d.lw, d.lh, false);   // the calibration (layout size)
                        EngSetParameters(act, applied, t.sw, t.sh, false);
                        EngSetParameters(refR, lv, d.lw, d.lh, true);
                        EngSetParameters(actR, applied, t.sw, t.sh, true);
                        // the marker path: the applied view expressed in layout pixels (Mod_ViewEnterLayout)
                        float rc[4];
                        LayoutViewportRect(t, applied, rc);
                        CHECK(Near(rc[0], lv.l * d.lw, 1e-2f) && Near(rc[2], lv.r * d.lw, 1e-2f));
                        CHECK(Near(rc[1], lv.t * d.lh, 1e-2f) && Near(rc[3], lv.b * d.lh, 1e-2f));
                        EngCam mk;
                        mk.vl = (float)RoundToInt(rc[0]);
                        mk.vt = (float)RoundToInt(rc[1]);
                        mk.vr = (float)RoundToInt(rc[2]);
                        mk.vb = (float)RoundToInt(rc[3]);
                        mk.invSx = 1.0f / applied.sx;
                        mk.invAsp = 1.0f / ViewAspect(applied, t.sw, t.sh);
                        float vh = lv.sx * (lv.b - lv.t) * d.lh / ((lv.r - lv.l) * d.lw);   // tan of half the vertical FOV
                        for (int i = -6; i <= 6; i++)
                            for (int j = -6; j <= 6; j++) {
                                float tx = lv.sx * i / 6.0f, ty = vh * j / 6.0f;
                                float xl, yl, xr, yr, xa, ya;
                                EngProject(ref, tx, ty, xl, yl);
                                LayoutToScreen(t, xl, yl, xr, yr);
                                EngProject(act, tx, ty, xa, ya);
                                CHECK(Near(xa, xr, 2e-2f) && Near(ya, yr, 2e-2f));      // exact (float)
                                // with the engine's integer viewports: within a pixel
                                EngProject(refR, tx, ty, xl, yl);
                                LayoutToScreen(t, xl, yl, xr, yr);
                                EngProject(actR, tx, ty, xa, ya);
                                CHECK(Near(xa, xr, 1.0f + t.tx * 0.5f) && Near(ya, yr, 1.0f + t.ty * 0.5f));
                                // the overlay code's own projection (layout pixels) on the screen
                                EngProject(mk, tx, ty, xl, yl);
                                LayoutToScreen(t, xl, yl, xr, yr);
                                CHECK(Near(xa, xr, 1.0f + t.tx) && Near(ya, yr, 1.0f + t.ty));
                            }
                        if (g_failures > 20)
                            return;
                    }
        }
    }
}

// a full-screen view: the whole screen in every mode; Hor+ keeps the layout's vertical FOV, and the marker
// path still matches the rendered projection
static void TestFullScreenViews()
{
    View v;
    v.l = 0;
    v.t = 0;
    v.r = 1;
    v.b = 1;
    v.sx = (float)tan(0.017453292f * 75.0f * 0.5f);
    v.sy = 1.0f;
    static const int screens[][2] = { {1920, 1080}, {2560, 1440}, {3840, 2160}, {1280, 1024}, {1024, 768} };
    for (int si = 0; si < 5; si++)
        for (int m = 0; m < 2; m++) {
            UiTransform t;
            ComputeUiTransform(1024, 768, (float)screens[si][0], (float)screens[si][1], m ? kScaleFit : kScaleStretch, t);
            View a;
            CHECK(!ComputeView(t, kFovVanilla, 1024, 768, v, a));
            CHECK(a.l == 0 && a.t == 0 && a.r == 1 && a.b == 1 && a.sx == v.sx && a.sy == v.sy);
            CHECK(!ComputeView(t, kFovHorPlus, 1024, 768, v, a));
            CHECK(a.l == 0 && a.r == 1 && a.sy == v.sy);
            // vertical FOV at the screen with Hor+ == vertical FOV at the layout size
            CHECK(Near(ViewAspect(a, t.sw, t.sh), ViewAspect(v, 1024, 768), 1e-4f));
            // the horizontal FOV widens on wide screens only
            CHECK((t.sw / t.sh > 4.0f / 3.0f + 1e-4f) == (a.sx > v.sx + 1e-6f));
            // the marker path on the full screen (Fit: the layout coordinates reach into the bars)
            float rc[4];
            LayoutViewportRect(t, a, rc);
            float xs, ys;
            LayoutToScreen(t, rc[0], rc[1], xs, ys);
            CHECK(Near(xs, 0, 1e-2f) && Near(ys, 0, 1e-2f));
            LayoutToScreen(t, rc[2], rc[3], xs, ys);
            CHECK(Near(xs, t.sw, 1e-2f) && Near(ys, t.sh, 1e-2f));
        }
    // identity: nothing changes
    UiTransform t;
    ComputeUiTransform(1024, 768, 1024, 768, kScaleStretch, t);
    View a;
    ComputeView(t, kFovHorPlus, 1024, 768, v, a);
    CHECK(a.sx == v.sx);
    View p = v;
    p.l = 0.1f;
    p.r = 0.6f;
    ComputeView(t, kFovVanilla, 1024, 768, p, a);
    CHECK(memcmp(&a, &p, sizeof(a)) == 0);
    // GWX's own setting (1920 x 1080 layout at 1920 x 1080): the data's view unchanged, as with the wrapper
    ComputeUiTransform(1920, 1080, 1920, 1080, kScaleFit, t);
    const CamData& g = kViews[4];
    p.l = g.l;
    p.r = g.r;
    p.t = g.t;
    p.b = g.b;
    p.sx = (float)tan(0.017453292f * g.hfov * 0.5f);
    ComputeView(t, kFovHorPlus, 1920, 1080, p, a);
    CHECK(memcmp(&a, &p, sizeof(a)) == 0);
}

int main()
{
    TestParse();
    TestDefaultKeys();
    TestTransform();
    TestCalibration();
    TestFullScreenViews();
    printf("%s (%d checks, %d failed)\n", g_failures ? "FAILED" : "OK", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
