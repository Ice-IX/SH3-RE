// ModCalc.h -- the pure parts of the modernization build (native resolution and UI scaling,
// docs/modernization/RESOLUTION_DESIGN.md): main.cfg [VIDEO] value parsing, the first-run key writer,
// the UI transform from the layout size L to the screen size S and its inverse (mouse), and the 3D view
// remap (calibrated / reticle views, Hor+).  No engine dependency: the unit tests
// (src/tests/Modernization) link this TU alone.  Only compiled with MOD_ENABLED.
#ifndef MODCALC_H
#define MODCALC_H

namespace mod
{
    // ---------------------------------------------------------------- main.cfg [VIDEO]
    enum WindowMode { kWindowAuto = 0, kWindowFullscreen = 1, kWindowBorderless = 2, kWindowWindowed = 3 };
    enum ScaleMode { kScaleStretch = 0, kScaleFit = 1, kScaleNative = 2 };
    enum FovMode { kFovVanilla = 0, kFovHorPlus = 1 };

    enum { kMinWidth = 640, kMinHeight = 480, kMaxWidth = 7680, kMaxHeight = 4320 };

    // the parsed keys (before the desktop size and the display modes are known)
    struct VideoConfig
    {
        int width, height;          // 0 = desktop size
        int windowMode;             // WindowMode
        int refreshRate;            // Hz, 0 = default
        int scaleMode;              // ScaleMode
        int layoutW, layoutH;       // UILayoutSize
        int fovMode;                // FovMode
        int antiAliasing;           // reserved (not implemented: waits for the Kernel reconstruction)
        unsigned warnings;          // kWarn* bits: a value was invalid and replaced / clamped
    };
    enum { kWarnWidth = 1, kWarnHeight = 2, kWarnWindowMode = 4, kWarnScaleMode = 8, kWarnLayout = 16,
           kWarnFov = 32, kWarnRefresh = 64, kWarnAntiAliasing = 128 };

    // the values that reproduce sh3.exe 1.4b (also what the first-run writer puts into main.cfg)
    void SetVanilla(VideoConfig& c);

    // case-insensitive keyword parsers; `ok` = false (and the default returned) for anything else
    int ParseWindowMode(const char* s, bool& ok);       // Auto, Fullscreen, Borderless, Windowed
    int ParseScaleMode(const char* s, bool& ok);        // Stretch, Fit, Native
    int ParseFovMode(const char* s, bool& ok);          // Vanilla, HorPlus
    // "W,H" or "W x H" / "WxH"; false if not two positive numbers
    bool ParseSize(const char* s, int& w, int& h);
    // an integer key value ("" or garbage -> false)
    bool ParseInt(const char* s, int& v);

    // Fills c from the raw key strings (NULL = key missing -> the vanilla value).  Clamps and records
    // warnings: size 0 or [640..7680] x [480..4320]; layout [640..7680] x [480..4320]; refresh [0..1000].
    void ParseVideoConfig(VideoConfig& c, const char* width, const char* height, const char* windowMode,
                          const char* refresh, const char* scaleMode, const char* layout, const char* fov,
                          const char* antiAliasing);

    int ClampInt(int v, int lo, int hi);
    // the requested back-buffer size: 0 -> desktop, then clamped to the limits; `limitW/H` > 0 also clamps
    // to that (the desktop for windowed and borderless windows)
    void ResolveSize(int w, int h, int desktopW, int desktopH, int limitW, int limitH, int& outW, int& outH);

    // ---------------------------------------------------------------- the first-run key writer
    // The [VIDEO] keys of this build with their vanilla values, in the order they are written.
    struct DefaultKey { const char* key; const char* value; };
    int DefaultKeyCount();
    const DefaultKey& DefaultKeyAt(int i);
    // Text of main.cfg in -> out with every missing [VIDEO] key appended at the end of the [VIDEO] section
    // (after its last non-blank line; a new section at the end of the file if there is none).  Nothing
    // else changes: existing keys (case-insensitive) keep their values, comments, order, other sections
    // and the line endings (CRLF if the file uses CRLF) stay as they are.  Returns the length of out, or
    // -1 if out (cap bytes) is too small.  *added = the number of keys written.
    int AddMissingVideoKeys(const char* in, int len, char* out, int cap, int* added);

    // ---------------------------------------------------------------- UI transform (layout -> screen)
    // Screen and layout coordinates are pixels with the origin at the bottom left and y up (the engine's
    // 2D convention).  screen = (bx + x * tx, by + y * ty).
    struct UiTransform
    {
        float lw, lh, sw, sh;       // layout and screen size
        float tx, ty;               // screen pixels per layout pixel
        float bx, by;               // the layout's origin on the screen (Fit: the bars)
        int mode;                   // ScaleMode
        bool identity;              // nothing to do (L == S and no offset)
    };
    // Stretch: tx = S/L per axis.  Fit: one scale min(Sw/Lw, Sh/Lh), the layout centred (offsets
    // floored to whole pixels).  Native: L = S.
    void ComputeUiTransform(float lw, float lh, float sw, float sh, int mode, UiTransform& t);
    void LayoutToScreen(const UiTransform& t, float xl, float yl, float& xs, float& ys);
    void ScreenToLayout(const UiTransform& t, float xs, float ys, float& xl, float& yl);
    // the four 2D mapping fields of an sCamera whose viewport is the whole screen (+0x100, +0x104,
    // +0xd8, +0xdc) so that DrawBitmap / DrawPrimitive(screen) / LineTo2D take layout pixels.  The
    // offsets rely on the device's projection having _31 = _32 = 0 (the camera's last SetActive with
    // the engine's own offsets 0), which is what every caller in sh3.exe uses.
    void UiCameraFields(const UiTransform& t, float& f100, float& f104, float& d8, float& dc);
    // nearest integer (as the engine's FastFtoi for the values used here)
    int RoundToInt(float v);

    // ---------------------------------------------------------------- 3D views
    // A camera view as sCamera::SetParameters takes it: viewport fractions of the screen (l, t, r, b with
    // t < b, y up), the horizontal scale sx = tan(horizontal FOV / 2) and the vertical factor sy.
    struct View { float l, t, r, b, sx, sy; };
    bool IsFullViewport(const View& v);
    // The view the engine must be given at the screen size so that it matches the UI layout:
    //  * a partial viewport (the periscopes, the UZO, the binoculars, GWX's gun sight, the museum and
    //    event-camera windows: the data's camera viewports are framed by layout artwork) is "calibrated":
    //    the projection the data defines at the layout size, carried through the same transform as the
    //    2D overlay.  Stretch: same fractions, sy * ty / tx.  Fit: the fractions mapped into the layout
    //    box.  Hor+ never applies.
    //  * a full-screen viewport keeps the whole screen in every mode (natural aspect: the horizontal FOV
    //    of the data); with FOVMode=HorPlus the horizontal scale grows so that the vertical FOV is the
    //    one the view has at the reference size (refW x refH, the layout size).
    // Returns true for a calibrated view.
    bool ComputeView(const UiTransform& t, int fovMode, float refW, float refH, const View& in, View& out);
    // The applied view's viewport (out of ComputeView, fractions of the screen) as a rectangle in layout
    // pixels (left, top, right, bottom; y up): where sh3.exe's reticle / marker code must see it.  For a
    // calibrated view this is exactly the logical fractions times the layout size.
    void LayoutViewportRect(const UiTransform& t, const View& applied, float rect[4]);
    // The engine's aspect term for a view at a screen size (sCamera::SetParameters: +0xe8)
    float ViewAspect(const View& v, float w, float h);
}

#endif
