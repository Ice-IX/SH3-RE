// ModCalc.cpp -- the pure parts of the modernization build (see ModCalc.h; design and rules:
// docs/modernization/RESOLUTION_DESIGN.md).  No engine, Windows or CRT calls: the unit tests link this
// TU alone, and the exe gets no new import from it.
#ifdef MOD_ENABLED
#include "ModCalc.h"

namespace mod
{

// ---------------------------------------------------------------- small string helpers
static char Lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

static bool IsSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// s (trimmed, up to an optional ';' comment) equals word, case-insensitive
static bool WordIs(const char* s, const char* word)
{
    while (IsSpace(*s))
        s++;
    while (*word) {
        if (Lower(*s) != Lower(*word))
            return false;
        s++;
        word++;
    }
    while (IsSpace(*s))
        s++;
    return *s == 0 || *s == ';';
}

static bool ParseNumber(const char*& s, int& n)
{
    if (*s < '0' || *s > '9')
        return false;
    n = 0;
    while (*s >= '0' && *s <= '9') {
        if (n > 100000000)
            return false;
        n = n * 10 + (*s++ - '0');
    }
    return true;
}

bool ParseInt(const char* s, int& v)
{
    if (!s)
        return false;
    while (IsSpace(*s))
        s++;
    bool neg = false;
    if (*s == '-' || *s == '+')
        neg = *s++ == '-';
    int n;
    if (!ParseNumber(s, n))
        return false;
    while (IsSpace(*s))
        s++;
    if (*s && *s != ';')            // a trailing comment is not part of the value
        return false;
    v = neg ? -n : n;
    return true;
}

bool ParseSize(const char* s, int& w, int& h)
{
    if (!s)
        return false;
    int v[2] = { 0, 0 };
    for (int k = 0; k < 2; k++) {
        while (IsSpace(*s))
            s++;
        if (!ParseNumber(s, v[k]))
            return false;
        while (IsSpace(*s))
            s++;
        if (k == 0) {
            if (*s != ',' && *s != 'x' && *s != 'X' && *s != '*')
                return false;
            s++;
        }
    }
    if (*s && *s != ';')
        return false;
    if (v[0] <= 0 || v[1] <= 0)
        return false;
    w = v[0];
    h = v[1];
    return true;
}

int ParseWindowMode(const char* s, bool& ok)
{
    ok = true;
    if (s) {
        if (WordIs(s, "Auto"))
            return kWindowAuto;
        if (WordIs(s, "Fullscreen") || WordIs(s, "Exclusive"))
            return kWindowFullscreen;
        if (WordIs(s, "Borderless"))
            return kWindowBorderless;
        if (WordIs(s, "Windowed") || WordIs(s, "Window"))
            return kWindowWindowed;
    }
    ok = false;
    return kWindowAuto;
}

int ParseScaleMode(const char* s, bool& ok)
{
    ok = true;
    if (s) {
        if (WordIs(s, "Stretch"))
            return kScaleStretch;
        if (WordIs(s, "Fit"))
            return kScaleFit;
        if (WordIs(s, "Native"))
            return kScaleNative;
    }
    ok = false;
    return kScaleStretch;
}

int ParseFovMode(const char* s, bool& ok)
{
    ok = true;
    if (s) {
        if (WordIs(s, "Vanilla") || WordIs(s, "Horizontal"))
            return kFovVanilla;
        if (WordIs(s, "HorPlus") || WordIs(s, "Hor+"))
            return kFovHorPlus;
    }
    ok = false;
    return kFovVanilla;
}

int ParseUiFilter(const char* s, bool& ok)
{
    ok = true;
    if (s) {
        if (WordIs(s, "Linear") || WordIs(s, "Bilinear"))
            return kFilterLinear;
        if (WordIs(s, "Point") || WordIs(s, "Nearest"))
            return kFilterPoint;
    }
    ok = false;
    return kFilterLinear;
}

int ClampInt(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

// ---------------------------------------------------------------- the [Display] keys
const char kDisplaySection[] = "Display";

#define MOD_KEY(key, gwx, vanilla) { key, gwx, vanilla }
static const DisplayKey s_keys[kDisplayKeys] = {
    MOD_KEY("Width", "1920", "1024"),
    MOD_KEY("Height", "1080", "768"),
    MOD_KEY("WindowMode", "Borderless", "Auto"),
    MOD_KEY("RefreshRate", "0", "0"),
    MOD_KEY("UIScaleMode", "Stretch", "Stretch"),
    MOD_KEY("UILayoutSize", "1920,1080", "1024,768"),
    MOD_KEY("LoadingLayoutSize", "1024,768", "1024,768"),
    MOD_KEY("EventCameraLayoutSize", "1024,768", "Auto"),
    MOD_KEY("UIFilter", "Linear", "Linear"),
    MOD_KEY("FOVMode", "Vanilla", "Vanilla"),
    MOD_KEY("AntiAliasing", "4", "0"),
    MOD_KEY("SunHaloBrightness", "4", "1"),
};
#undef MOD_KEY

const DisplayKey& DisplayKeyAt(int i)
{
    return s_keys[ClampInt(i, 0, kDisplayKeys - 1)];
}

// applies one value; false if it is invalid (the current value stays), `clamped` set if it was clamped
static bool Apply(DisplayConfig& c, int k, const char* s, bool& clamped)
{
    int v, w, h;
    bool ok = true;
    clamped = false;
    switch (k) {
    case kKeyWidth:
    case kKeyHeight: {
        if (!ParseInt(s, v) || v < 0)
            return false;
        int lo = k == kKeyWidth ? kMinWidth : kMinHeight, hi = k == kKeyWidth ? kMaxWidth : kMaxHeight;
        int r = v == 0 ? 0 : ClampInt(v, lo, hi);
        clamped = r != v;
        (k == kKeyWidth ? c.width : c.height) = r;
        return true;
    }
    case kKeyWindowMode:
        v = ParseWindowMode(s, ok);
        if (ok)
            c.windowMode = v;
        return ok;
    case kKeyRefreshRate:
        if (!ParseInt(s, v) || v < 0)
            return false;
        c.refreshRate = ClampInt(v, 0, 1000);
        clamped = c.refreshRate != v;
        return true;
    case kKeyUIScaleMode:
        v = ParseScaleMode(s, ok);
        if (ok)
            c.scaleMode = v;
        return ok;
    case kKeyUILayoutSize:
    case kKeyLoadingLayoutSize: {
        if (!ParseSize(s, w, h))
            return false;
        int cw = ClampInt(w, kMinWidth, kMaxWidth), ch = ClampInt(h, kMinHeight, kMaxHeight);
        clamped = cw != w || ch != h;
        if (k == kKeyUILayoutSize) {
            c.layoutW = cw;
            c.layoutH = ch;
        } else {
            c.loadingW = cw;
            c.loadingH = ch;
        }
        return true;
    }
    case kKeyEventCameraLayoutSize:
        // the size the event camera window's rectangle is authored for (sh3.exe divides the view item's
        // position by it); Auto: the size the loaded menu file is named for (1.4b: CGame's resolution)
        if (s && WordIs(s, "Auto")) {
            c.eventW = 0;
            c.eventH = 0;
            return true;
        }
        if (!ParseSize(s, w, h))
            return false;
        c.eventW = ClampInt(w, kMinWidth, kMaxWidth);
        c.eventH = ClampInt(h, kMinHeight, kMaxHeight);
        clamped = c.eventW != w || c.eventH != h;
        return true;
    case kKeyUIFilter:
        v = ParseUiFilter(s, ok);
        if (ok)
            c.uiFilter = v;
        return ok;
    case kKeyFOVMode:
        v = ParseFovMode(s, ok);
        if (ok)
            c.fovMode = v;
        return ok;
    case kKeyAntiAliasing:
        // MSAA samples: 0 = off, 2..16 (Kernel.dll takes the highest count <= v the GPU offers); 1 and
        // anything else are invalid
        if (!ParseInt(s, v) || v < 0 || v == 1 || v > kMaxAntiAliasing)
            return false;
        c.antiAliasing = v;
        return true;
    case kKeySunHaloBrightness:
        if (!ParseInt(s, v) || v < 0)
            return false;
        c.sunHalo = ClampInt(v, 0, kMaxSunHalo);
        clamped = c.sunHalo != v;
        return true;
    }
    return false;
}

static void SetFrom(DisplayConfig& c, bool gwx)
{
    c.warnings = 0;
    for (int k = 0; k < kDisplayKeys; k++) {
        bool clamped;
        Apply(c, k, gwx ? s_keys[k].gwx : s_keys[k].vanilla, clamped);
    }
}

void SetVanilla(DisplayConfig& c)
{
    SetFrom(c, false);
}

void SetGwxDefaults(DisplayConfig& c)
{
    SetFrom(c, true);
}

void ParseDisplayConfig(DisplayConfig& c, bool filePresent, const char* const values[kDisplayKeys])
{
    if (!filePresent) {
        SetVanilla(c);
        return;
    }
    SetGwxDefaults(c);
    if (!values)
        return;
    for (int k = 0; k < kDisplayKeys; k++) {
        if (!values[k])
            continue;
        bool clamped;
        if (!Apply(c, k, values[k], clamped) || clamped)
            c.warnings |= 1u << k;
    }
}

void ResolveSize(int w, int h, int desktopW, int desktopH, int limitW, int limitH, int& outW, int& outH)
{
    if (desktopW <= 0 || desktopH <= 0) {
        desktopW = 1024;
        desktopH = 768;
    }
    if (w <= 0)
        w = desktopW;
    if (h <= 0)
        h = desktopH;
    if (limitW > 0 && w > limitW)
        w = limitW;
    if (limitH > 0 && h > limitH)
        h = limitH;
    outW = ClampInt(w, kMinWidth, kMaxWidth);
    outH = ClampInt(h, kMinHeight, kMaxHeight);
}

// ---------------------------------------------------------------- UI transform
int RoundToInt(float v)
{
    return v >= 0.0f ? (int)(v + 0.5f) : -(int)(0.5f - v);
}

void ComputeUiTransform(float lw, float lh, float sw, float sh, int mode, UiTransform& t)
{
    if (sw < 1.0f)
        sw = 1.0f;
    if (sh < 1.0f)
        sh = 1.0f;
    if (mode == kScaleNative || lw < 1.0f || lh < 1.0f) {
        lw = sw;
        lh = sh;
    }
    t.lw = lw;
    t.lh = lh;
    t.sw = sw;
    t.sh = sh;
    t.mode = mode;
    t.bx = t.by = 0.0f;
    if (mode == kScaleFit) {
        float s = sw / lw < sh / lh ? sw / lw : sh / lh;
        t.tx = t.ty = s;
        t.bx = (float)(int)((sw - lw * s) * 0.5f);
        t.by = (float)(int)((sh - lh * s) * 0.5f);
    } else {
        t.tx = sw / lw;
        t.ty = sh / lh;
    }
    t.identity = t.tx == 1.0f && t.ty == 1.0f && t.bx == 0.0f && t.by == 0.0f;
}

void LayoutToScreen(const UiTransform& t, float xl, float yl, float& xs, float& ys)
{
    xs = t.bx + xl * t.tx;
    ys = t.by + yl * t.ty;
}

void ScreenToLayout(const UiTransform& t, float xs, float ys, float& xl, float& yl)
{
    xl = (xs - t.bx) / t.tx;
    yl = (ys - t.by) / t.ty;
}

void LoadingPathToScreen(const UiTransform& loading, float uiLayoutH, float x, float y, float& xs, float& ys)
{
    LayoutToScreen(loading, x, uiLayoutH - y, xs, ys);
}

void UiCameraFields(const UiTransform& t, float& f100, float& f104, float& d8, float& dc)
{
    // DrawBitmap: ndc x = (2x - 1) * f100 - 1 - d8, ndc y = (2y + 1) * f104 - 1 - dc (Kernel OTLENG_dx.CPP)
    f100 = t.tx / t.sw;
    f104 = t.ty / t.sh;
    d8 = (1.0f - t.tx - 2.0f * t.bx) / t.sw;
    dc = (t.ty - 1.0f - 2.0f * t.by) / t.sh;
}

// ---------------------------------------------------------------- 3D views
bool IsFullViewport(const View& v)
{
    const float e = 1e-4f;
    return v.l <= e && v.t <= e && v.r >= 1.0f - e && v.b >= 1.0f - e;
}

float ViewAspect(const View& v, float w, float h)
{
    float d = (v.r - v.l) * w * v.sy;
    return d != 0.0f ? (v.b - v.t) * h * v.sx / d : 1.0f;
}

bool ComputeView(const UiTransform& t, int fovMode, float refW, float refH, const View& in, View& out)
{
    out = in;
    if (IsFullViewport(in)) {
        // the whole screen in every mode; Hor+ keeps the reference size's vertical FOV
        if (fovMode == kFovHorPlus && refW > 0.0f && refH > 0.0f)
            out.sx = in.sx * (t.sw / t.sh) / (refW / refH);
        return false;
    }
    // calibrated: the layout-size projection, carried through the UI transform
    if (t.mode == kScaleFit) {
        out.l = (t.bx + in.l * t.lw * t.tx) / t.sw;
        out.r = (t.bx + in.r * t.lw * t.tx) / t.sw;
        out.t = (t.by + in.t * t.lh * t.ty) / t.sh;
        out.b = (t.by + in.b * t.lh * t.ty) / t.sh;
    } else if (t.mode == kScaleStretch) {
        out.sy = in.sy * t.ty / t.tx;
    }
    return true;
}

void LayoutViewportRect(const UiTransform& t, const View& applied, float rect[4])
{
    ScreenToLayout(t, applied.l * t.sw, applied.t * t.sh, rect[0], rect[1]);
    ScreenToLayout(t, applied.r * t.sw, applied.b * t.sh, rect[2], rect[3]);
}

}   // namespace mod
#endif
