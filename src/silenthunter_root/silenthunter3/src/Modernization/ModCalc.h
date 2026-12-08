// ModCalc.h -- the pure parts of the modernization build (native resolution and UI scaling,
// docs/modernization/RESOLUTION_DESIGN.md): the communitypatches.ini [Display] keys (table, defaults,
// parsing), the UI transform from a layout size L to the screen size S and its inverse (mouse), the 2D
// camera fields, and the 3D view remap (calibrated / reticle views, Hor+).  No engine, Windows or CRT
// dependency: the unit tests (src/tests/Modernization) link this TU alone.  Only compiled with MOD_ENABLED.
#ifndef MODCALC_H
#define MODCALC_H

namespace mod
{
    // ---------------------------------------------------------------- communitypatches.ini [Display]
    enum WindowMode { kWindowAuto = 0, kWindowFullscreen = 1, kWindowBorderless = 2, kWindowWindowed = 3 };
    enum ScaleMode { kScaleStretch = 0, kScaleFit = 1, kScaleNative = 2 };
    enum FovMode { kFovVanilla = 0, kFovHorPlus = 1 };
    enum UiFilter { kFilterLinear = 0, kFilterPoint = 1 };

    enum { kMinWidth = 640, kMinHeight = 480, kMaxWidth = 7680, kMaxHeight = 4320, kMaxAntiAliasing = 16, kMaxSunHalo = 16 };

    struct DisplayConfig
    {
        int width, height;          // 0 = desktop size
        int windowMode;             // WindowMode
        int refreshRate;            // Hz, 0 = default
        int scaleMode;              // ScaleMode
        int layoutW, layoutH;       // UILayoutSize: what the menu ini is laid out for
        int loadingW, loadingH;     // LoadingLayoutSize: what the loading screens are laid out for
        int eventW, eventH;         // EventCameraLayoutSize: the event camera window's divisor (0 = Auto: the
                                    //   size the loaded menu_<W>_<H>.ini is named for)
        int uiFilter;               // UiFilter (only when the UI is scaled)
        int fovMode;                // FovMode
        int antiAliasing;           // MSAA samples: 0 = off, 2..16 (needs our Kernel.dll: SetMultiSampling)
        int sunHalo;                // the sun halo's visible-pixel count is multiplied by this (1 = as the data asks)
        unsigned warnings;          // 1 << key index: the value was invalid (default kept) or clamped
    };

    // The keys, in the order of communitypatches.ini, with the value used when the key is missing from a
    // present file (GWX's setting) and the vanilla value (no file: sh3.exe 1.4b).  The MOD_KEY lines are
    // read by the shipped-ini check script.
    struct DisplayKey { const char* key; const char* gwx; const char* vanilla; };
    enum { kKeyWidth, kKeyHeight, kKeyWindowMode, kKeyRefreshRate, kKeyUIScaleMode, kKeyUILayoutSize,
           kKeyLoadingLayoutSize, kKeyEventCameraLayoutSize, kKeyUIFilter, kKeyFOVMode, kKeyAntiAliasing,
           kKeySunHaloBrightness, kDisplayKeys };
    const DisplayKey& DisplayKeyAt(int i);
    extern const char kDisplaySection[];    // "Display"

    // no communitypatches.ini: 1024 x 768, WindowMode Auto (main.cfg's FullScreen), no scaling
    void SetVanilla(DisplayConfig& c);
    // the file is present: every missing key takes GWX's value
    void SetGwxDefaults(DisplayConfig& c);

    // case-insensitive keyword parsers; `ok` = false (and the default returned) for anything else
    int ParseWindowMode(const char* s, bool& ok);       // Auto, Fullscreen, Borderless, Windowed
    int ParseScaleMode(const char* s, bool& ok);        // Stretch, Fit, Native
    int ParseFovMode(const char* s, bool& ok);          // Vanilla, HorPlus
    int ParseUiFilter(const char* s, bool& ok);         // Linear, Point
    bool ParseSize(const char* s, int& w, int& h);      // "W,H" or "W x H"; false if not two positive numbers
    bool ParseInt(const char* s, int& v);               // "" or garbage -> false; a trailing ";..." is ignored

    // filePresent = false: SetVanilla, values ignored.  Otherwise SetGwxDefaults, then every non-NULL
    // value[k] (k = kKey*) replaces its default; invalid values keep the default, numbers are clamped
    // (sizes 0 or [640..7680] x [480..4320], layouts [640..7680] x [480..4320], refresh [0..1000]).
    void ParseDisplayConfig(DisplayConfig& c, bool filePresent, const char* const values[kDisplayKeys]);

    int ClampInt(int v, int lo, int hi);
    // the requested back-buffer size: 0 -> desktop, then clamped to the limits; `limitW/H` > 0 also clamps
    // to that (the desktop for windowed and borderless windows)
    void ResolveSize(int w, int h, int desktopW, int desktopH, int limitW, int limitH, int& outW, int& outH);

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
    // The four 2D mapping fields of an sCamera whose viewport is the whole screen (+0x100, +0x104, +0xd8,
    // +0xdc) so that DrawBitmap / DrawPrimitive(screen) take layout pixels and keep the engine's D3D9
    // half-pixel rule in screen pixels (a quad edge at layout x lands on screen bx + x * tx - 0.5, as the
    // unscaled engine puts x at x - 0.5): bitmap texels then meet pixel centres as the engine intends.
    // LineTo2D (no half-pixel term) is off by (tx - 1) / 2 screen pixels.  The offsets rely on the device
    // projection having _31 = _32 = 0 (the camera's last SetActive with the engine's own offsets 0),
    // which is what every caller in sh3.exe uses.
    void UiCameraFields(const UiTransform& t, float& f100, float& f104, float& d8, float& dc);
    // nearest integer (round half away from zero)
    int RoundToInt(float v);

    // A point of a mission's loading route (media.cfg [Loading] Path, x right / y down) on the screen.
    // CLoadingPage::Draw flips y with the real screen height (the camera's viewport bottom), not with 768
    // (the end-zone marker's literal): with sh3.exe 1.4b that is 768, with GWX's d3d9.dll wrapper it is
    // 1080, so GWX's routes are authored for a 1080-high flip (Path=211,1001 ...: 79 from the bottom) while
    // their x and the maps are in the 1024 x 768 loading layout (the wrapper's projection hack scaled them).
    // The flip height is therefore the UI layout height (the screen the mod was made for), and the point is
    // then mapped with the loading-screen transform.  (The exe draws through the camera, i.e. LayoutToScreen
    // of (x, uiLayoutH - y); this is that computation for the unit tests.)
    void LoadingPathToScreen(const UiTransform& loading, float uiLayoutH, float x, float y, float& xs, float& ys);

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
