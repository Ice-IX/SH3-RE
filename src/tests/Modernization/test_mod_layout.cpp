// test_mod_layout.cpp -- layout invariants of the modernization's UI scaling on the menu data the game ships
// (TEST_PLAN.md T7, the modernization; built and fed by run_layout.py).
//
// Input files (one per install, written by run_layout.py from the install's data\Menu\menu_1024_768.ini and media.cfg
// files, read only):
//   L <Lw> <Lh> <uiLayoutH for the route> <name>      the layout size the file is made for (UILayoutSize)
//   E <x> <y> <w> <h> <section>                       an element's absolute rectangle (top-left, y up; the sum of
//                                                      the parents' Pos, as MenuItem::GetAbsPos adds them)
//   P <x> <y> <source>                                a loading-route point (media.cfg [Loading] Path, y from the top)
// The elements that lie inside the layout in the reference (the layout drawn 1:1, as sh3.exe 1.4b draws its
// menu file at its size) must, at every supported screen size and scale mode, after mod::ComputeUiTransform /
// LayoutToScreen:
//   1. lie on the screen (each corner within [0, S]);
//   2. keep their aspect: Fit and Native always; Stretch where the screen has the layout's aspect (elsewhere
//      Stretch widens / heightens by design, RESOLUTION.md: "a 4:3 interface on a 16:9 screen gets wider"; the
//      factor is the same for every element and is checked to be ty / tx);
//   3. map back (the mouse: ScreenToLayout) to the layout point within 1e-3 layout pixels.
// Native is only for a screen of exactly the layout's size (RESOLUTION.md: "the interface must be made for exactly
// this screen size"); it is checked there and where the screen is larger.
// Off = 1.4b: the vanilla configuration (no communitypatches.ini: SetVanilla, ResolveSize) and a screen equal to the
// layout give the identity: every coordinate unchanged bit for bit, the camera fields the engine's own (1/w, 1/h,
// offsets 0).
// The loading route (LoadingPathToScreen with the loading layout 1024 x 768 and the UI layout height) lies on the
// screen at every size, and in the reference (1.4b: flipped with the real screen height, the menu file's height
// under GWX's wrapper) as well.
// Teeth: the same checks with broken transforms (Fit scaled with max instead of min, Stretch with one scale for
// both axes, Fit without the aspect, an identity that is off by 1e-3, a mouse inverse with the wrong axis, and for a
// layout with routes below 768 the route flipped with the loading height) must fail.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <vector>
#include <string>
#include "../../silenthunter_root/silenthunter3/src/Modernization/ModCalc.h"

using namespace mod;

struct Elem { float x, y, w, h; std::string sec; };
struct Pt { float x, y; std::string src; };
struct Layout {
    float lw, lh, routeH;
    std::string name;
    std::vector<Elem> elems;
    std::vector<Pt> route;
};

typedef void (*TransformFn)(float lw, float lh, float sw, float sh, int mode, UiTransform& t);
typedef void (*InverseFn)(const UiTransform& t, float xs, float ys, float& xl, float& yl);

static const int kSizes[][2] = {
    { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1152, 864 }, { 1280, 720 }, { 1280, 800 }, { 1280, 1024 },
    { 1360, 768 }, { 1366, 768 }, { 1440, 900 }, { 1600, 900 }, { 1600, 1200 }, { 1680, 1050 }, { 1920, 1080 },
    { 1920, 1200 }, { 2560, 1080 }, { 2560, 1440 }, { 2560, 1600 }, { 3440, 1440 }, { 3840, 1600 }, { 3840, 2160 },
    { 5120, 1440 }, { 5120, 2160 }, { 7680, 4320 }, { 640, 4320 }, { 7680, 480 },
};
static const int kNumSizes = sizeof(kSizes) / sizeof(kSizes[0]);
static const char* const kModes[] = { "Stretch", "Fit", "Native" };

static bool Inside(const Elem& e, float w, float h)
{
    return e.x >= 0 && e.x + e.w <= w && e.y - e.h >= 0 && e.y <= h && e.w >= 0 && e.h >= 0;
}

struct Result { long checks, offScreen, aspect, mouse, route; char first[400]; };

static void Fail(Result& r, long& counter, const char* fmt, const char* a, int sw, int sh, const char* mode, double v)
{
    counter++;
    if (!r.first[0])
        sprintf(r.first, fmt, a, sw, sh, mode, v);
}

// the checks 1-3 and the route over every size and mode
static Result CheckLayout(const Layout& L, TransformFn tf, InverseFn inv)
{
    Result r;
    memset(&r, 0, sizeof(r));
    const float eps = 1e-3f;
    UiTransform load;
    for (int s = 0; s < kNumSizes; s++) {
        float sw = (float)kSizes[s][0], sh = (float)kSizes[s][1];
        for (int mode = 0; mode < 3; mode++) {
            if (mode == kScaleNative && (sw < L.lw || sh < L.lh))
                continue;       // Native: the menu file must be made for the screen size
            UiTransform t;
            tf(L.lw, L.lh, sw, sh, mode, t);
            // Native lays the layout out 1:1 (L = S): only the layout's own rectangle is checked there
            bool aspectKept = mode != kScaleStretch || fabs((sw / sh) / (L.lw / L.lh) - 1.0) < 1e-6;
            for (size_t i = 0; i < L.elems.size(); i++) {
                const Elem& e = L.elems[i];
                float x0, y0, x1, y1;
                LayoutToScreen(t, e.x, e.y - e.h, x0, y0);
                LayoutToScreen(t, e.x + e.w, e.y, x1, y1);
                r.checks++;
                float tol = eps * (sw > sh ? sw : sh);
                if (x0 < -tol || y0 < -tol || x1 > sw + tol || y1 > sh + tol)
                    Fail(r, r.offScreen, "[%s] off screen at %dx%d %s (right / top edge %.3f)", e.sec.c_str(),
                         kSizes[s][0], kSizes[s][1], kModes[mode], x1 > sw ? x1 : y1);
                if (e.w > 0.5f && e.h > 0.5f) {
                    // the screen width the aspect asks for, from the screen height; tolerance: float rounding of
                    // the corners (1e-6 of the coordinates) plus a thousandth of a pixel
                    double la = e.w / e.h, sa = (x1 - x0) / (y1 - y0);
                    double want = aspectKept ? 1.0 : (double)t.tx / t.ty;
                    double tolpx = 1e-3 + 4e-6 * (sw > sh ? sw : sh);
                    double k = la * want;       // the screen w / h the aspect asks for: the shorter side from the longer
                    double err = k >= 1.0 ? fabs((y1 - y0) - (x1 - x0) / k) : fabs((x1 - x0) - (y1 - y0) * k);
                    if (err > tolpx)
                        Fail(r, r.aspect, "[%s] aspect changed at %dx%d %s (factor %.6f)", e.sec.c_str(),
                             kSizes[s][0], kSizes[s][1], kModes[mode], sa / la);
                }
                if (!aspectKept && mode == kScaleStretch &&
                    fabs((double)t.tx / t.ty - ((double)sw / L.lw) / ((double)sh / L.lh)) > 1e-5)
                    Fail(r, r.aspect, "[%s] Stretch factor not Sw/Lw : Sh/Lh at %dx%d %s (%.6f)", e.sec.c_str(),
                         kSizes[s][0], kSizes[s][1], kModes[mode], t.tx / t.ty);
                float bx, by;
                inv(t, x1, y1, bx, by);
                float lx = mode == kScaleNative ? e.x + e.w : e.x + e.w, ly = e.y;
                if (fabs(bx - lx) > 1e-3f * (1.0f + fabs(lx)) || fabs(by - ly) > 1e-3f * (1.0f + fabs(ly)))
                    Fail(r, r.mouse, "[%s] mouse round trip at %dx%d %s (%.4f)", e.sec.c_str(), kSizes[s][0],
                         kSizes[s][1], kModes[mode], bx - lx);
            }
            if (mode == kScaleNative)
                continue;
            // the loading route: loading layout 1024 x 768, same scale mode, flipped with the UI layout height
            tf(1024.0f, 768.0f, sw, sh, mode, load);
            for (size_t i = 0; i < L.route.size(); i++) {
                float xs, ys;
                LoadingPathToScreen(load, L.routeH, L.route[i].x, L.route[i].y, xs, ys);
                r.checks++;
                if (xs < 0 || ys < 0 || xs > sw || ys > sh)
                    Fail(r, r.route, "route point %s off screen at %dx%d %s (y %.1f)", L.route[i].src.c_str(),
                         kSizes[s][0], kSizes[s][1], kModes[mode], ys);
            }
        }
    }
    return r;
}

// ---- off = 1.4b
static int CheckIdentity(const Layout& L, TransformFn tf, bool print)
{
    int bad = 0;
    // the vanilla configuration: no file
    DisplayConfig c;
    ParseDisplayConfig(c, false, 0);
    int sw, sh;
    ResolveSize(c.width, c.height, 1920, 1080, 0, 0, sw, sh);
    struct { float lw, lh, sw, sh; const char* what; } cases[] = {
        { (float)c.layoutW, (float)c.layoutH, (float)sw, (float)sh, "vanilla (no communitypatches.ini)" },
        { L.lw, L.lh, L.lw, L.lh, "the screen = the layout" },
    };
    for (int k = 0; k < 2; k++) {
        for (int mode = 0; mode < 3; mode++) {
            UiTransform t;
            tf(cases[k].lw, cases[k].lh, cases[k].sw, cases[k].sh, k == 0 ? c.scaleMode : mode, t);
            float f100, f104, d8, dc;
            UiCameraFields(t, f100, f104, d8, dc);
            volatile float iw = 1.0f / cases[k].sw, ih = 1.0f / cases[k].sh;   // stored: no x87 excess precision
            volatile float v100 = f100, v104 = f104;
            bool ok = t.identity && v100 == iw && v104 == ih && d8 == 0.0f && dc == 0.0f;
            for (size_t i = 0; ok && i < L.elems.size(); i++) {
                float xs, ys, xl, yl;
                LayoutToScreen(t, L.elems[i].x, L.elems[i].y, xs, ys);
                ScreenToLayout(t, xs, ys, xl, yl);
                ok = xs == L.elems[i].x && ys == L.elems[i].y && xl == xs && yl == ys;
            }
            if (k == 0) {
                // 1.4b's loading route: flipped with the real screen height (768) at the 1024 x 768 loading layout
                UiTransform ld;
                tf(1024.0f, 768.0f, (float)sw, (float)sh, c.scaleMode, ld);
                float xs, ys;
                LoadingPathToScreen(ld, (float)c.layoutH, 59.0f, 690.0f, xs, ys);
                ok = ok && xs == 59.0f && ys == 768.0f - 690.0f;
            }
            if (!ok) {
                bad++;
                if (print)
                    printf("FAIL off = 1.4b: %s, %s: not the identity (tx %.9g ty %.9g bx %g by %g)\n", cases[k].what,
                           kModes[k == 0 ? c.scaleMode : mode], t.tx, t.ty, t.bx, t.by);
            }
            if (k == 0)
                break;
        }
    }
    return bad;
}

// ---- broken variants (teeth)
static void BrokenFitMax(float lw, float lh, float sw, float sh, int mode, UiTransform& t)
{
    ComputeUiTransform(lw, lh, sw, sh, mode, t);
    if (mode == kScaleFit) {
        float s = sw / lw > sh / lh ? sw / lw : sh / lh;        // max: crops instead of fitting
        t.tx = t.ty = s;
        t.bx = (float)(int)((sw - lw * s) * 0.5f);
        t.by = (float)(int)((sh - lh * s) * 0.5f);
    }
}
static void BrokenStretchOneScale(float lw, float lh, float sw, float sh, int mode, UiTransform& t)
{
    ComputeUiTransform(lw, lh, sw, sh, mode, t);
    if (mode == kScaleStretch)
        t.ty = t.tx;                                            // the x scale for both axes
}
static void BrokenFitNoAspect(float lw, float lh, float sw, float sh, int mode, UiTransform& t)
{
    ComputeUiTransform(lw, lh, sw, sh, mode, t);
    if (mode == kScaleFit) {
        t.tx = sw / lw;                                         // per-axis scales in Fit: the aspect is lost
        t.ty = sh / lh;
        t.bx = t.by = 0;
    }
}
static void BrokenIdentity(float lw, float lh, float sw, float sh, int mode, UiTransform& t)
{
    ComputeUiTransform(lw, lh, sw, sh, mode, t);
    t.tx += 1e-3f;
    t.identity = false;
}
static void BrokenInverse(const UiTransform& t, float xs, float ys, float& xl, float& yl)
{
    xl = (xs - t.bx) / t.tx;
    yl = (ys - t.by) / t.tx;                                    // the x scale for y
}

static bool ReadLayout(const char* path, Layout& L)
{
    FILE* f = fopen(path, "r");
    if (!f)
        return false;
    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        char name[512] = "";
        Elem e;
        Pt p;
        if (line[0] == 'L' && sscanf(line + 2, "%f %f %f %511[^\n]", &L.lw, &L.lh, &L.routeH, name) >= 3)
            L.name = name;
        else if (line[0] == 'E' && sscanf(line + 2, "%f %f %f %f %511[^\n]", &e.x, &e.y, &e.w, &e.h, name) >= 4) {
            e.sec = name;
            L.elems.push_back(e);
        } else if (line[0] == 'P' && sscanf(line + 2, "%f %f %511[^\n]", &p.x, &p.y, name) >= 2) {
            p.src = name;
            L.route.push_back(p);
        }
    }
    fclose(f);
    return true;
}

int main(int argc, char** argv)
{
    int failed = 0;
    for (int a = 1; a < argc; a++) {
        Layout all;
        if (!ReadLayout(argv[a], all)) {
            printf("FAIL cannot read %s\n", argv[a]);
            failed++;
            continue;
        }
        // the reference (1.4b draws the file 1:1): the elements inside the layout; the others are off screen in
        // the original as well (parked, hidden or scrolled items) and are only counted
        Layout L = all;
        L.elems.clear();
        for (size_t i = 0; i < all.elems.size(); i++)
            if (Inside(all.elems[i], all.lw, all.lh))
                L.elems.push_back(all.elems[i]);
        // the route in the reference: flipped with the UI layout height at a 1:1 loading layout
        int routeBad = 0;
        for (size_t i = 0; i < L.route.size(); i++) {
            float y = L.routeH - L.route[i].y;
            if (L.route[i].x < 0 || L.route[i].x > 1024 || y < 0 || y > L.routeH)
                routeBad++;
        }
        Result r = CheckLayout(L, ComputeUiTransform, ScreenToLayout);
        int id = CheckIdentity(L, ComputeUiTransform, true);
        printf("%s (layout %gx%g): %d elements, %d inside the layout (checked), %d outside (also off screen in the "
               "reference); %d route points (%d off screen in the reference); %ld checks over %d sizes x 3 modes: "
               "%ld off screen, %ld aspect, %ld mouse, %ld route; off = 1.4b: %s\n",
               L.name.c_str(), L.lw, L.lh, (int)all.elems.size(), (int)L.elems.size(),
               (int)(all.elems.size() - L.elems.size()), (int)L.route.size(), routeBad, r.checks, kNumSizes,
               r.offScreen, r.aspect, r.mouse, r.route, id ? "FAILED" : "identity");
        if (r.first[0])
            printf("  first: %s\n", r.first);
        if (r.offScreen || r.aspect || r.mouse || r.route || id || routeBad)
            failed++;
        // teeth
        struct { TransformFn tf; InverseFn inv; const char* what; int kind; } teeth[] = {
            { BrokenFitMax, ScreenToLayout, "Fit with max(Sw/Lw, Sh/Lh)", 0 },
            { BrokenStretchOneScale, ScreenToLayout, "Stretch with one scale", 0 },
            { BrokenFitNoAspect, ScreenToLayout, "Fit without the aspect", 0 },
            { ComputeUiTransform, BrokenInverse, "mouse inverse with the x scale for y", 0 },
            { BrokenIdentity, ScreenToLayout, "identity off by 1e-3", 1 },
        };
        int caught = 0, n = (int)(sizeof(teeth) / sizeof(teeth[0]));
        for (int k = 0; k < n; k++) {
            bool hit;
            if (teeth[k].kind == 1)
                hit = CheckIdentity(L, teeth[k].tf, false) > 0;
            else {
                Result b = CheckLayout(L, teeth[k].tf, teeth[k].inv);
                hit = b.offScreen + b.aspect + b.mouse + b.route > 0;
            }
            if (hit)
                caught++;
            else
                printf("FAIL teeth: %s not detected on %s\n", teeth[k].what, L.name.c_str());
        }
        // the route flipped with the loading layout height (768) instead of the UI layout height: the first
        // modernization builds' bug (RESOLUTION_DESIGN.md, the loading route); detectable where a route point lies
        // below 768 from the top (GWX's Path=211,1001 and LoadingPathDefault 59,999)
        bool deep = false;
        for (size_t i = 0; i < L.route.size(); i++)
            deep = deep || L.route[i].y > 768.0f;
        if (deep) {
            Layout b = L;
            b.routeH = 768.0f;
            n++;
            if (CheckLayout(b, ComputeUiTransform, ScreenToLayout).route > 0)
                caught++;
            else
                printf("FAIL teeth: the route flipped with 768 not detected on %s\n", L.name.c_str());
        }
        printf("  teeth: %d of %d broken transforms detected\n", caught, n);
        if (caught != n)
            failed++;
    }
    printf("%s\n", failed ? "FAILED" : "passed");
    return failed ? 1 : 0;
}
