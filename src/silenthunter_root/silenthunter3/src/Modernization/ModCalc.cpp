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

// s (trimmed) equals word, case-insensitive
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
    return *s == 0;
}

// [a, a + n) equals word, case-insensitive
static bool RangeIs(const char* a, int n, const char* word)
{
    int i = 0;
    for (; i < n && word[i]; i++)
        if (Lower(a[i]) != Lower(word[i]))
            return false;
    return i == n && word[i] == 0;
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
    if (*s < '0' || *s > '9')
        return false;
    int n = 0;
    while (*s >= '0' && *s <= '9') {
        if (n > 100000000)
            return false;
        n = n * 10 + (*s++ - '0');
    }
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
        if (*s < '0' || *s > '9')
            return false;
        int n = 0;
        while (*s >= '0' && *s <= '9') {
            if (n > 100000000)
                return false;
            n = n * 10 + (*s++ - '0');
        }
        v[k] = n;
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

int ClampInt(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

void SetVanilla(VideoConfig& c)
{
    c.width = 1024;
    c.height = 768;
    c.windowMode = kWindowAuto;
    c.refreshRate = 0;
    c.scaleMode = kScaleStretch;
    c.layoutW = 1024;
    c.layoutH = 768;
    c.fovMode = kFovVanilla;
    c.antiAliasing = 0;
    c.warnings = 0;
}

void ParseVideoConfig(VideoConfig& c, const char* width, const char* height, const char* windowMode,
                      const char* refresh, const char* scaleMode, const char* layout, const char* fov,
                      const char* antiAliasing)
{
    SetVanilla(c);
    int v;
    bool ok;
    if (width) {
        if (!ParseInt(width, v) || v < 0)
            c.warnings |= kWarnWidth;
        else if (v == 0)
            c.width = 0;
        else {
            c.width = ClampInt(v, kMinWidth, kMaxWidth);
            if (c.width != v)
                c.warnings |= kWarnWidth;
        }
    }
    if (height) {
        if (!ParseInt(height, v) || v < 0)
            c.warnings |= kWarnHeight;
        else if (v == 0)
            c.height = 0;
        else {
            c.height = ClampInt(v, kMinHeight, kMaxHeight);
            if (c.height != v)
                c.warnings |= kWarnHeight;
        }
    }
    if (windowMode) {
        c.windowMode = ParseWindowMode(windowMode, ok);
        if (!ok)
            c.warnings |= kWarnWindowMode;
    }
    if (refresh) {
        if (!ParseInt(refresh, v) || v < 0 || v > 1000)
            c.warnings |= kWarnRefresh;
        else
            c.refreshRate = v;
    }
    if (scaleMode) {
        c.scaleMode = ParseScaleMode(scaleMode, ok);
        if (!ok)
            c.warnings |= kWarnScaleMode;
    }
    if (layout) {
        int w, h;
        if (!ParseSize(layout, w, h))
            c.warnings |= kWarnLayout;
        else {
            c.layoutW = ClampInt(w, kMinWidth, kMaxWidth);
            c.layoutH = ClampInt(h, kMinHeight, kMaxHeight);
            if (c.layoutW != w || c.layoutH != h)
                c.warnings |= kWarnLayout;
        }
    }
    if (fov) {
        c.fovMode = ParseFovMode(fov, ok);
        if (!ok)
            c.warnings |= kWarnFov;
    }
    if (antiAliasing) {
        if (!ParseInt(antiAliasing, v) || v < 0 || v > 16)
            c.warnings |= kWarnAntiAliasing;
        else
            c.antiAliasing = v;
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

// ---------------------------------------------------------------- first-run keys
static const DefaultKey s_defaults[] = {
    { "Width", "1024" },
    { "Height", "768" },
    { "WindowMode", "Auto" },
    { "RefreshRate", "0" },
    { "UIScaleMode", "Stretch" },
    { "UILayoutSize", "1024,768" },
    { "FOVMode", "Vanilla" },
    { "AntiAliasing", "0" },
};
enum { kDefaults = sizeof(s_defaults) / sizeof(s_defaults[0]) };

int DefaultKeyCount()
{
    return kDefaults;
}

const DefaultKey& DefaultKeyAt(int i)
{
    return s_defaults[ClampInt(i, 0, kDefaults - 1)];
}

static int Append(char* out, int pos, int cap, const char* s, int n)
{
    if (pos < 0 || pos + n > cap)
        return -1;
    for (int i = 0; i < n; i++)
        out[pos + i] = s[i];
    return pos + n;
}

static int Length(const char* s)
{
    int n = 0;
    while (s[n])
        n++;
    return n;
}

int AddMissingVideoKeys(const char* in, int len, char* out, int cap, int* added)
{
    if (added)
        *added = 0;
    if (!in || len < 0 || !out || cap <= 0)
        return -1;
    bool crlf = false;
    for (int i = 0; i + 1 < len; i++)
        if (in[i] == '\r' && in[i + 1] == '\n') {
            crlf = true;
            break;
        }
    const char* eol = crlf ? "\r\n" : "\n";
    int eolLen = crlf ? 2 : 1;
    bool have[kDefaults];
    for (int k = 0; k < kDefaults; k++)
        have[k] = false;
    // scan the lines: the first [VIDEO] section's insertion point, and the keys of every [VIDEO] section
    int insert = -1;                    // offset behind the last non-blank line of the first [VIDEO]
    bool insertHasEol = true;
    bool inVideo = false, seenVideo = false, firstOpen = false;
    int pos = 0;
    while (pos < len) {
        int start = pos;
        while (pos < len && in[pos] != '\n')
            pos++;
        int end = pos;                  // line without '\n'
        bool hasEol = pos < len;
        if (hasEol)
            pos++;
        int e = end;
        if (e > start && in[e - 1] == '\r')
            e--;
        int a = start;
        while (a < e && (in[a] == ' ' || in[a] == '\t'))
            a++;
        if (a < e && in[a] == '[') {
            int b = a + 1;
            while (b < e && in[b] != ']')
                b++;
            int n0 = a + 1, n1 = b;
            while (n0 < n1 && (in[n0] == ' ' || in[n0] == '\t'))
                n0++;
            while (n1 > n0 && (in[n1 - 1] == ' ' || in[n1 - 1] == '\t'))
                n1--;
            bool video = RangeIs(in + n0, n1 - n0, "VIDEO");
            firstOpen = video && !seenVideo;
            if (firstOpen) {
                seenVideo = true;
                insert = pos;           // right behind the header (an empty section)
                insertHasEol = hasEol;
            }
            inVideo = video;
            continue;
        }
        if (!inVideo || a >= e)
            continue;                   // blank line or outside [VIDEO]
        if (firstOpen) {                // the insertion point follows the first section's last non-blank line
            insert = pos;
            insertHasEol = hasEol;
        }
        if (in[a] != ';') {
            int q = a;
            while (q < e && in[q] != '=')
                q++;
            if (q < e) {
                int k1 = q;
                while (k1 > a && (in[k1 - 1] == ' ' || in[k1 - 1] == '\t'))
                    k1--;
                for (int k = 0; k < kDefaults; k++)
                    if (RangeIs(in + a, k1 - a, s_defaults[k].key))
                        have[k] = true;
            }
        }
    }
    int missing = 0;
    for (int k = 0; k < kDefaults; k++)
        missing += !have[k];
    int o = 0;
    if (!missing)
        return Append(out, 0, cap, in, len);
    if (insert < 0) {                   // no [VIDEO] section: a new one at the end of the file
        o = Append(out, o, cap, in, len);
        if (len > 0 && in[len - 1] != '\n')
            o = Append(out, o, cap, eol, eolLen);
        o = Append(out, o, cap, "[VIDEO]", 7);
        o = Append(out, o, cap, eol, eolLen);
        insert = len;
    } else {
        o = Append(out, o, cap, in, insert);
        if (!insertHasEol)              // the section's last line ends the file without a line break
            o = Append(out, o, cap, eol, eolLen);
    }
    for (int k = 0; k < kDefaults; k++) {
        if (have[k])
            continue;
        o = Append(out, o, cap, s_defaults[k].key, Length(s_defaults[k].key));
        o = Append(out, o, cap, "=", 1);
        o = Append(out, o, cap, s_defaults[k].value, Length(s_defaults[k].value));
        o = Append(out, o, cap, eol, eolLen);
        if (added && o >= 0)
            (*added)++;
    }
    if (insert < len)
        o = Append(out, o, cap, in + insert, len - insert);
    if (o < 0 && added)
        *added = 0;
    return o;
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

void UiCameraFields(const UiTransform& t, float& f100, float& f104, float& d8, float& dc)
{
    f100 = t.tx / t.sw;
    f104 = t.ty / t.sh;
    d8 = -2.0f * t.bx / t.sw;
    dc = -2.0f * t.by / t.sh;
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
