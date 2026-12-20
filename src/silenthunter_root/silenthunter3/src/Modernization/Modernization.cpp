// Modernization.cpp -- native resolution and automatic UI scaling (design: docs/modernization/
// RESOLUTION_DESIGN.md; user guide: docs/modernization/RESOLUTION.md).  The runtime side of the hooks
// declared in Modernization.h; the pure computations are in ModCalc.cpp (unit-tested).
//
// The settings are the [Display] section of communitypatches.ini next to sh3.exe, read here with
// GetPrivateProfileStringA (the community-patch loader reads its own sections and ignores this one, so
// the MOD-only and the MOD+CP builds read [Display] the same way, once).  [Display] does not follow
// [General] Enabled: the resolution works with the patches off.  No file: sh3.exe 1.4b, every hook inert.
//
// Rules this file keeps (the build mode re/archive/tools/build_cp.py checks the first two):
//  * only functions sh3.exe already imports (no new import-table entry): Kernel's GetViewport and the
//    sCamera members, user32 / kernel32 calls WinMain and CWindow already make (GetPrivateProfileStringA,
//    GetFileAttributesA, GetModuleFileNameA, ...), and msvcr71's fopen / fwrite / fclose / sprintf; OUR
//    Kernel.dll's antialiasing exports are resolved with GetModuleHandleA + GetProcAddress (imported already);
//  * all state in this TU (plain data, static initialisation only);
//  * no __asm; every pointer is checked; when the file is missing (or a transform is the identity) every
//    hook does what sh3.exe 1.4b does.
#ifdef MOD_ENABLED
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "../Kernel/Kernel.h"
#include "../Kernel/MultiSample.h"      // the MSAA exports of OUR Kernel.dll (resolved at run time)
#include "../SH3/Window.h"
#include "../SH3/input.h"
#include "Modernization.h"
#include "ModCalc.h"

using namespace mod;

// The camera (Kernel.h's sCamera; the hooks get it as void* or sCamera*).
static inline sCamera* Cam(void* c) { return (sCamera*)c; }
// The fields the layout entry saves and restores as one dword each (kEnterOff below: their offsetof, so the
// table follows sCamera's layout on any target).
enum {
    kCamVpL = offsetof(sCamera, viewportLeft), kCamVpT = offsetof(sCamera, viewportTop),
    kCamVpR = offsetof(sCamera, viewportRight), kCamVpB = offsetof(sCamera, viewportBottom),
    kCamOx = offsetof(sCamera, centerX), kCamOy = offsetof(sCamera, centerY), kCamAsp = offsetof(sCamera, aspect),
    kCamInvSx = offsetof(sCamera, projX), kCamInvAsp = offsetof(sCamera, projY),
    kCamPixX = offsetof(sCamera, pixelX), kCamPixY = offsetof(sCamera, pixelY)
};

static const char kLogName[] = "SH3Modernization.log";
static const char kIniName[] = "communitypatches.ini";
enum { kMaxLoadCams = 4, kTexLinear = 8 };      // MatFlag 8: the texture's min / mag filter is linear
// cameras remembered by Mod_SceneSetParameters / Mod_ViewEnterLayout (A2-CPK-15: 16, was 4; a camera evicted from
// the view table while still in use would have its read-back values remapped again, the KRN-65 case)
enum { kMaxViewCams = 16 };

// one layout -> screen mapping (the menus, the loading screens)
struct UiMap
{
    UiTransform t;
    float f100, f104, d8, dc;       // the camera fields
    bool active;                    // not the identity
};

struct ModState
{
    bool configured;        // communitypatches.ini found (and not a sequence capture)
    bool started;           // the device exists, S is known
    bool legacyWrapper;     // a d3d9.dll resized a vanilla-size request: behave as sh3.exe 1.4b does
    bool viewActive;        // the 3D view remap does something (UI transform or Hor+)
    bool inMenuPass;
    unsigned menuIniW, menuIniH;    // the size the loaded menu_<W>_<H>.ini is named for (0: none recorded)
    bool suspended;         // Mod_UiSuspend .. Mod_UiResume (a render target or screen-pixel drawing)
    bool logOpen;
    bool bdMode;            // Borderless with a display-mode change to the configured size
    bool bdApplied;         //   ... switched (once, at window creation)
    DisplayConfig cfg;
    int mode;               // the resolved WindowMode (never kWindowAuto)
    int desktopW, desktopH;
    unsigned reqW, reqH;    // the size given to the window and to Init3DEngine
    int sw, sh;             // the real back-buffer size
    UiMap menu, load;       // UILayoutSize, LoadingLayoutSize
    void* loadCams[kMaxLoadCams];   // the loading pages' own cameras (Mod_UiForce)
    // the last view Mod_SceneSetParameters applied, per camera (keeps the remap from compounding frame by
    // frame; KRN-65: one remembered camera let a second camera's read-back values be remapped again)
    struct ViewEntry { void* cam; View log, app; unsigned used; };   // used: g.vclock at its last use
    ViewEntry vent[kMaxViewCams];
    int vlast;              // the entry applied last (Mod_RenderTargetAspect); -1: none
    unsigned vclock;        // A2-CPK-15: a new camera takes the least recently used entry when all are used (no
                            //   hook tells this file that a camera is deleted, so entries are never cleared)
    // Mod_ViewEnterLayout: per camera, its fields before / after (as raw 32-bit words) (KRN-66: one bracket
    // state let a nested or second Enter overwrite the saved fields)
    struct LayoutEntry { void* cam; int saved[11], virt[11]; };
    LayoutEntry lent[kMaxViewCams];
    int lnext;
    // AntiAliasing: the count Kernel.dll accepted (0 = none); its choice is logged once it is made (the
    // multisampled target is created at the end of the first frame)
    int aaRequested;
    bool aaPending;
};
static const int kEnterOff[] = { kCamVpL, kCamVpT, kCamVpR, kCamVpB, kCamAsp, kCamInvSx, kCamInvAsp, kCamPixX,
                                 kCamPixY, kCamOx, kCamOy };
enum { kEnterFields = sizeof(kEnterOff) / sizeof(kEnterOff[0]) };
// sCamera's field kEnterOff[i] as its 32-bit word (the float fields compared and copied bitwise)
static inline int& EnterWord(void* cam, int i) { return *(int*)((char*)Cam(cam) + kEnterOff[i]); }
static ModState g;

static ModState::ViewEntry* FindView(void* cam)
{
    for (int i = 0; i < kMaxViewCams; i++)
        if (g.vent[i].cam == cam)
            return &g.vent[i];
    return 0;
}

static ModState::LayoutEntry* FindLayout(void* cam)
{
    for (int i = 0; i < kMaxViewCams; i++)
        if (g.lent[i].cam == cam)
            return &g.lent[i];
    return 0;
}

// ---------------------------------------------------------------- log
static void Log(const char* text)
{
    FILE* f = fopen(kLogName, g.logOpen ? "ab" : "wb");
    if (!f)
        return;
    g.logOpen = true;
    fwrite(text, 1, strlen(text), f);
    fwrite("\r\n", 1, 2, f);
    fclose(f);
}

static const char* WindowModeName(int m)
{
    return m == kWindowFullscreen ? "Fullscreen" : m == kWindowBorderless ? "Borderless" :
           m == kWindowWindowed ? "Windowed" : "Auto";
}

static const char* ScaleModeName(int m)
{
    return m == kScaleFit ? "Fit" : m == kScaleNative ? "Native" : "Stretch";
}

// ---------------------------------------------------------------- configuration
static bool HasDisplayMode(int w, int h, int refresh)
{
    DEVMODEA dm;
    memset(&dm, 0, sizeof(dm));
    dm.dmSize = sizeof(dm);
    for (DWORD i = 0; EnumDisplaySettingsA(NULL, i, &dm); i++) {
        if ((int)dm.dmPelsWidth == w && (int)dm.dmPelsHeight == h && dm.dmBitsPerPel == 32 &&
            (refresh <= 0 || (int)dm.dmDisplayFrequency == refresh))
            return true;
    }
    return false;
}

// communitypatches.ini [Display] -> g.cfg; false if the file is not next to sh3.exe
static bool ReadDisplaySection()
{
    char path[MAX_PATH + 32];
    DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return false;
    path[n] = 0;
    int dir = 0;
    for (int i = 0; path[i]; i++)
        if (path[i] == '\\' || path[i] == '/')
            dir = i + 1;
    sprintf(path + dir, "%s", kIniName);
    bool present = GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
    static char buf[kDisplayKeys][96];
    const char* values[kDisplayKeys];
    for (int k = 0; k < kDisplayKeys; k++) {
        values[k] = NULL;
        if (!present)
            continue;
        buf[k][0] = 0;
        GetPrivateProfileStringA(kDisplaySection, DisplayKeyAt(k).key, "\x01", buf[k], sizeof(buf[k]), path);
        if (buf[k][0] != 1)
            values[k] = buf[k];
    }
    ParseDisplayConfig(g.cfg, present, values);
    return present;
}

// ---------------------------------------------------------------- antialiasing
// [Display] AntiAliasing > 0: the request goes to Kernel.dll before Init3DEngine through its export
// SetMultiSampling, resolved at run time (GetModuleHandleA / GetProcAddress, both already imported by
// sh3.exe: the import table stays as it is).  Only OUR Kernel.dll (re/tools/build_kernel.py) has the
// export; with the original (or GWX's) Kernel.dll the game runs without antialiasing.
static HMODULE KernelModule()
{
    return GetModuleHandleA("Kernel.dll");
}

static void RequestAntiAliasing()
{
    g.aaRequested = 0;
    g.aaPending = false;
    if (g.cfg.antiAliasing <= 0)
        return;
    char msg[300];
    HMODULE k = KernelModule();
    KernelSetMultiSamplingFn set = k ? (KernelSetMultiSamplingFn)GetProcAddress(k, KERNEL_MS_SET_NAME) : NULL;
    if (!set) {
        sprintf(msg, "AntiAliasing=%d: unavailable with this Kernel.dll (it has no %s export: the original "
                "Kernel.dll); the game runs without antialiasing", g.cfg.antiAliasing, KERNEL_MS_SET_NAME);
        Log(msg);
        return;
    }
    g.aaRequested = set(g.cfg.antiAliasing, 0);
    g.aaPending = g.aaRequested > 0;
    sprintf(msg, "AntiAliasing=%d: %d samples requested from Kernel.dll (the highest count the GPU offers up to "
            "that is used)", g.cfg.antiAliasing, g.aaRequested);
    Log(msg);
}

// once Kernel.dll has made its choice (the first frames): the count it uses
static void ReportAntiAliasing()
{
    HMODULE k = KernelModule();
    KernelGetMultiSamplingFn get = k ? (KernelGetMultiSamplingFn)GetProcAddress(k, KERNEL_MS_GET_NAME) : NULL;
    if (!get) {
        g.aaPending = false;
        return;
    }
    int quality = 0, status = 0, scale = 1;
    int n = get(&quality, &status, &scale);
    if (status == KERNEL_MS_PENDING)
        return;                         // not decided yet (asked again at the next menu pass)
    g.aaPending = false;
    char msg[300];
    if (status == KERNEL_MS_ACTIVE)
        sprintf(msg, "AntiAliasing: %d x multisampling active (requested %d, quality %d; occlusion queries counted "
                "%s)", n, g.aaRequested, quality, scale > 1 ? "in samples, scaled back to pixels" : "in pixels");
    else
        sprintf(msg, "AntiAliasing: off (requested %d): %s", g.aaRequested,
                status == KERNEL_MS_UNSUPPORTED ? "the GPU offers no multisampling for the screen and depth formats" :
                status == KERNEL_MS_CREATE_FAILED ? "the multisampled surfaces could not be created" :
                status == KERNEL_MS_SWAPCHAIN ? "the back buffer is multisampled already" : "not requested");
    Log(msg);
}

void Mod_ReadVideoConfig(unsigned& width, unsigned& height, bool& fullscreen, bool record)
{
    if (record)
        return;                     // sequence capture (/<width> on the command line): its own sizes
    if (!ReadDisplaySection())
        return;                     // no communitypatches.ini: sh3.exe 1.4b
    char msg[400];
    for (int k = 0; k < kDisplayKeys; k++)
        if (g.cfg.warnings & (1u << k)) {
            sprintf(msg, "communitypatches.ini [Display] %s: invalid value (GWX default kept) or clamped",
                    DisplayKeyAt(k).key);
            Log(msg);
        }
    RequestAntiAliasing();
    DEVMODEA dm;
    memset(&dm, 0, sizeof(dm));
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &dm)) {
        g.desktopW = (int)dm.dmPelsWidth;
        g.desktopH = (int)dm.dmPelsHeight;
    }
    if (g.desktopW <= 0 || g.desktopH <= 0) {
        g.desktopW = 1024;
        g.desktopH = 768;
    }
    g.mode = g.cfg.windowMode;
    if (g.mode == kWindowAuto)
        g.mode = fullscreen ? kWindowFullscreen : kWindowWindowed;     // the game's own FullScreen setting
    int w, h;
    if (g.mode == kWindowFullscreen) {
        ResolveSize(g.cfg.width, g.cfg.height, g.desktopW, g.desktopH, 0, 0, w, h);
        if (g.cfg.refreshRate > 0 && !HasDisplayMode(w, h, g.cfg.refreshRate)) {
            sprintf(msg, "no display mode %d x %d at %d Hz: the default refresh rate is used", w, h,
                    g.cfg.refreshRate);
            Log(msg);
            g.cfg.refreshRate = 0;
        }
        if (!HasDisplayMode(w, h, 0)) {
            sprintf(msg, "no display mode %d x %d x 32: the desktop size %d x %d is used", w, h, g.desktopW,
                    g.desktopH);
            Log(msg);
            w = g.desktopW;
            h = g.desktopH;
            if (!HasDisplayMode(w, h, 0)) {
                w = 1024;
                h = 768;
            }
        }
    } else if (g.mode == kWindowBorderless && g.cfg.width > 0 && g.cfg.height > 0 &&
               (g.cfg.width != g.desktopW || g.cfg.height != g.desktopH)) {
        // Borderless at another size than the desktop: the display mode is switched to it (temporarily,
        // CDS_FULLSCREEN: Windows restores it when the process ends; kept while the game runs, also in the
        // background) so that the frameless window fills the screen; a size the monitor does not offer ->
        // the desktop
        ResolveSize(g.cfg.width, g.cfg.height, g.desktopW, g.desktopH, 0, 0, w, h);
        if (g.cfg.refreshRate > 0 && !HasDisplayMode(w, h, g.cfg.refreshRate)) {
            sprintf(msg, "no display mode %d x %d at %d Hz: the default refresh rate is used", w, h,
                    g.cfg.refreshRate);
            Log(msg);
            g.cfg.refreshRate = 0;
        }
        if (HasDisplayMode(w, h, 0)) {
            g.bdMode = true;
        } else {
            sprintf(msg, "Borderless: no display mode %d x %d x 32: the desktop size %d x %d is used", w, h,
                    g.desktopW, g.desktopH);
            Log(msg);
            w = g.desktopW;
            h = g.desktopH;
        }
    } else {
        // a window cannot be larger than the desktop (CWindow::Create clamps the window; the back buffer
        // must have the same size, so it is clamped here; the vanilla 1024 x 768 stays as sh3.exe has it)
        bool vanillaSize = g.cfg.width == 1024 && g.cfg.height == 768;
        ResolveSize(g.cfg.width, g.cfg.height, g.desktopW, g.desktopH, vanillaSize ? 0 : g.desktopW,
                    vanillaSize ? 0 : g.desktopH, w, h);
    }
    g.reqW = (unsigned)w;
    g.reqH = (unsigned)h;
    width = g.reqW;
    height = g.reqH;
    fullscreen = g.mode == kWindowFullscreen;
    g.menu.t.lw = (float)g.cfg.layoutW;
    g.menu.t.lh = (float)g.cfg.layoutH;
    g.load.t.lw = (float)g.cfg.loadingW;
    g.load.t.lh = (float)g.cfg.loadingH;
    g.configured = true;
    sprintf(msg, "communitypatches.ini [Display]: requested %d x %d, %s%s, UI %s %d x %d, loading screens %d x %d, "
            "filter %s, FOV %s (desktop %d x %d)", w, h, WindowModeName(g.mode),
            g.cfg.windowMode == kWindowAuto ? " (Auto: main.cfg FullScreen)" : "", ScaleModeName(g.cfg.scaleMode),
            g.cfg.layoutW, g.cfg.layoutH, g.cfg.loadingW, g.cfg.loadingH,
            g.cfg.uiFilter == kFilterPoint ? "Point" : "Linear", g.cfg.fovMode == kFovHorPlus ? "HorPlus" : "Vanilla",
            g.desktopW, g.desktopH);
    Log(msg);
    if (g.cfg.eventW)
        sprintf(msg, "event camera window laid out for %d x %d (EventCameraLayoutSize)", g.cfg.eventW, g.cfg.eventH);
    else
        sprintf(msg, "event camera window laid out for the menu file's size (EventCameraLayoutSize=Auto)");
    Log(msg);
}

// the Borderless display mode: switched once before the window exists and kept while the game runs (also
// in the background: no restore on focus loss, so returning needs no mode change); restored at exit by
// CWindow's destructor, or by Windows (CDS_FULLSCREEN) if the process ends otherwise
static bool SetBorderlessMode()
{
    if (!g.bdMode || g.bdApplied)
        return true;
    DEVMODEA dm;
    memset(&dm, 0, sizeof(dm));
    dm.dmSize = sizeof(dm);
    dm.dmPelsWidth = g.reqW;
    dm.dmPelsHeight = g.reqH;
    dm.dmBitsPerPel = 32;
    dm.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_BITSPERPEL;
    if (g.cfg.refreshRate > 0) {
        dm.dmDisplayFrequency = (DWORD)g.cfg.refreshRate;
        dm.dmFields |= DM_DISPLAYFREQUENCY;
    }
    LONG r = ChangeDisplaySettingsA(&dm, CDS_FULLSCREEN);
    if (r != DISP_CHANGE_SUCCESSFUL) {
        char msg[200];
        sprintf(msg, "Borderless: the display mode change to %u x %u failed (%ld)", g.reqW, g.reqH, (long)r);
        Log(msg);
        return false;
    }
    g.bdApplied = true;
    return true;
}

static void CreateBorderless(CWindow* win, unsigned w, unsigned h)
{
    if (win->m_hWnd)
        DestroyWindow(win->m_hWnd);
    win->m_hWnd = NULL;
    if (g.bdMode) {
        if (SetBorderlessMode()) {
            // CWindow's destructor restores the desktop mode it found at start-up when m_mode differs
            win->m_mode.dmPelsWidth = w;
            win->m_mode.dmPelsHeight = h;
        } else {
            g.bdMode = false;           // the window stays at the configured size on the desktop
        }
    }
    UnregisterClassA(win->m_class.lpszClassName, win->m_instance);
    RegisterClassA(&win->m_class);
    int x = g.bdMode ? 0 : ((int)win->m_desktopWidth - (int)w) / 2;
    int y = g.bdMode ? 0 : ((int)win->m_desktopHeight - (int)h) / 2;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    win->m_hWnd = CreateWindowExA(WS_EX_APPWINDOW, win->m_class.lpszClassName, win->m_title ? win->m_title : "",
                                  WS_POPUP | WS_VISIBLE, x, y, (int)w, (int)h, NULL, NULL, win->m_instance, NULL);
    if (!win->m_hWnd) {
        Log("borderless window failed: a normal window is used");
        win->Create(w, h, 32, false);
    }
}

void Mod_CreateWindow(CWindow* window, unsigned width, unsigned height, bool fullscreen)
{
    if (!window)
        return;
    if (g.configured && g.mode == kWindowBorderless) {
        CreateBorderless(window, width, height);
        return;
    }
    if (g.configured && fullscreen && g.cfg.refreshRate > 0) {
        // the refresh rate goes into the display mode CWindow::Create would set; Create then finds the
        // mode in place and keeps it
        window->m_mode.dmPelsWidth = width;
        window->m_mode.dmPelsHeight = height;
        window->m_mode.dmBitsPerPel = 32;
        window->m_mode.dmDisplayFrequency = (DWORD)g.cfg.refreshRate;
        window->m_mode.dmFields |= DM_DISPLAYFREQUENCY;
        if (ChangeDisplaySettingsA(&window->m_mode, CDS_FULLSCREEN) == DISP_CHANGE_SUCCESSFUL) {
            window->m_fullscreen = true;
        } else {
            Log("the display mode with the refresh rate failed: the default refresh rate is used");
            window->m_mode.dmPelsWidth = window->m_desktopWidth;
            window->m_mode.dmPelsHeight = window->m_desktopHeight;
            window->m_mode.dmBitsPerPel = window->m_desktopBpp;
            window->m_mode.dmFields &= ~DM_DISPLAYFREQUENCY;
        }
    }
    window->Create(width, height, 32, fullscreen);
}

// the directory part of a path (up to and including the last separator), length
static int DirLength(const char* p)
{
    int n = 0;
    for (int i = 0; p[i]; i++)
        if (p[i] == '\\' || p[i] == '/')
            n = i + 1;
    return n;
}

static void SetupMap(UiMap& m, float lw, float lh, const char* what)
{
    ComputeUiTransform(lw, lh, (float)g.sw, (float)g.sh, g.cfg.scaleMode, m.t);
    UiCameraFields(m.t, m.f100, m.f104, m.d8, m.dc);
    m.active = !m.t.identity;
    char msg[300];
    sprintf(msg, "%s: layout %g x %g on %d x %d, %s: scale %g x %g, origin %g, %g%s", what, m.t.lw, m.t.lh, g.sw,
            g.sh, ScaleModeName(g.cfg.scaleMode), m.t.tx, m.t.ty, m.t.bx, m.t.by,
            m.active ? "" : " (identity: vanilla drawing)");
    Log(msg);
}

void Mod_AfterDevice(HWND hWnd)
{
    if (!g.configured)
        return;
    (void)hWnd;
    int sw = 0, sh = 0;
    GetViewport(sw, sh);
    char msg[700];
    if (sw <= 0 || sh <= 0) {
        sw = (int)g.reqW;
        sh = (int)g.reqH;
    }
    // a d3d9.dll in the game folder is not the system's: GWX's "SH3 enhancer" wrapper overwrites the
    // back-buffer size at CreateDevice (docs/modernization/RESOLUTION_INVESTIGATION.md section 1)
    HMODULE d3d = GetModuleHandleA("d3d9.dll");
    char dllPath[MAX_PATH], exePath[MAX_PATH];
    if (d3d && GetModuleFileNameA(d3d, dllPath, MAX_PATH) && GetModuleFileNameA(NULL, exePath, MAX_PATH)) {
        dllPath[MAX_PATH - 1] = exePath[MAX_PATH - 1] = 0;
        int a = DirLength(dllPath), b = DirLength(exePath);
        if (a == b && _strnicmp(dllPath, exePath, a) == 0) {
            sprintf(msg, "WARNING: a d3d9.dll in the game folder is loaded (%.400s). GWX's d3d9.dll wrapper "
                    "forces its own back-buffer size and rescales the loading screens; remove it (and d3d9.ini) "
                    "when this build sets the resolution (docs/modernization/RESOLUTION.md)", dllPath);
            Log(msg);
        }
    }
    bool resized = sw != (int)g.reqW || sh != (int)g.reqH;
    if (resized) {
        sprintf(msg, "WARNING: the back buffer is %d x %d, not the requested %u x %u (a d3d9.dll wrapper?): the "
                "real size is used", sw, sh, g.reqW, g.reqH);
        Log(msg);
    }
    g.sw = sw;
    g.sh = sh;
    // (the float comparisons below also give this TU the constants 1024.0f / 768.0f: the page TUs whose
    // 1024 / 768 literals became Mod_LayoutW / H calls no longer define them but keep their references,
    // build_cp.py keep_undefined_order; this TU's copies, in its own section, resolve them)
    if (resized && g.reqW == 1024 && g.reqH == 768 && g.menu.t.lw == 1024.0f && g.menu.t.lh == 768.0f &&
        g.cfg.scaleMode != kScaleNative) {
        // vanilla values with the wrapper: what sh3.exe 1.4b does with it (the wrapper's UI and loading-screen
        // handling, no transform here)
        g.legacyWrapper = true;
        Log("vanilla [Display] values with a resizing d3d9.dll: sh3.exe 1.4b behaviour (no UI transform)");
        return;
    }
    float lw = g.menu.t.lw, lh = g.menu.t.lh, dw = g.load.t.lw, dh = g.load.t.lh;
    if (g.cfg.scaleMode == kScaleNative) {
        lw = dw = (float)sw;
        lh = dh = (float)sh;
    }
    SetupMap(g.menu, lw, lh, "menus");
    SetupMap(g.load, dw, dh, "loading screens");
    g.viewActive = g.menu.active || (g.cfg.fovMode == kFovHorPlus &&
                                     (float)sw * (float)g.cfg.layoutH != (float)sh * (float)g.cfg.layoutW);
    g.started = true;
}

static bool Layout()
{
    return g.configured && !g.legacyWrapper;
}

unsigned Mod_GameWidth(unsigned width)
{
    return Layout() ? (unsigned)g.menu.t.lw : width;
}

unsigned Mod_GameHeight(unsigned height)
{
    return Layout() ? (unsigned)g.menu.t.lh : height;
}

float Mod_LayoutW(float vanilla)
{
    return Layout() ? g.menu.t.lw : vanilla;
}

float Mod_LayoutH(float vanilla)
{
    return Layout() ? g.menu.t.lh : vanilla;
}

float Mod_LoadingW(float vanilla)
{
    return Layout() ? g.load.t.lw : vanilla;
}

float Mod_LoadingH(float vanilla)
{
    return Layout() ? g.load.t.lh : vanilla;
}

// CSunHalo::Update: the visible-pixel count is multiplied by it (the halo ends up that much brighter)
float Mod_SunHaloBrightness()
{
    return g.configured ? (float)g.cfg.sunHalo : 1.0f;
}

void Mod_LayoutViewport(int& w, int& h)
{
    if (Layout()) {
        w = (int)g.menu.t.lw;
        h = (int)g.menu.t.lh;
        return;
    }
    GetViewport(w, h);
}

int Mod_MenuIniFallback(char* path, unsigned width, unsigned height, int length)
{
    if (!path)
        return length;
    if (Layout() && (width != 1024 || height != 768) && GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        char msg[300];
        sprintf(msg, "%.200s not found: the stock menu file is used (its layout size is UILayoutSize)", path);
        Log(msg);
        length = sprintf(path, "%s", "data/menu/menu_1024_768.ini");
        width = 1024;
        height = 768;
    }
    g.menuIniW = width;
    g.menuIniH = height;
    return length;
}

// The event camera window's divisor (CPageEventCamera::SaveScrollOrigin): sh3.exe divides the view item's
// position by CGame's size, which in 1.4b is the game's resolution.  Mods made with a resizing wrapper (GWX:
// menu_1024_768.ini laid out for 1920 x 1080 while the game ran at 1024 x 768) author the event view's
// rectangle for that divisor.  [Display] EventCameraLayoutSize names it; Auto: the size the loaded menu file
// is named for (the requested menu_<W>_<H>.ini, or 1024 x 768 when the stock file is used).
float Mod_MenuIniW(float vanilla)
{
    if (!Layout())
        return vanilla;
    if (g.cfg.eventW)
        return (float)g.cfg.eventW;
    return g.menuIniW ? (float)g.menuIniW : vanilla;
}

float Mod_MenuIniH(float vanilla)
{
    if (!Layout())
        return vanilla;
    if (g.cfg.eventH)
        return (float)g.cfg.eventH;
    return g.menuIniH ? (float)g.menuIniH : vanilla;
}

unsigned Mod_UiTexFlags(unsigned flags)
{
    // a scaled UI with UIFilter=Linear: its bitmaps and fonts are sampled bilinearly (MatFlag 8 makes
    // Kernel's texture setup choose D3DTEXF_LINEAR for min and mag; without it the fonts are point-sampled)
    if (Layout() && g.started && (g.menu.active || g.load.active) && g.cfg.uiFilter == kFilterLinear)
        return flags | kTexLinear;
    return flags;
}

// ---------------------------------------------------------------- mouse
void Mod_MouseToLayout(int& x, int& y)
{
    if (!g.menu.active)
        return;
    float xl, yl;
    ScreenToLayout(g.menu.t, (float)x, (float)y, xl, yl);
    x = RoundToInt(xl);
    y = RoundToInt(yl);
}

void Mod_SetCursorLayout(int x, int y)
{
    CGameInput* in = (CGameInput*)sInput::Input;
    if (!in)
        return;
    if (!Layout() || !g.started) {
        in->SetCursorClientPos(x, 0x300 - y);           // sh3.exe 1.4b (768, whatever the screen)
        return;
    }
    float xs, ys;
    LayoutToScreen(g.menu.t, (float)x, (float)y, xs, ys);
    in->SetCursorClientPos(RoundToInt(xs), g.sh - RoundToInt(ys));
}

// ---------------------------------------------------------------- UI mapping on a camera
static bool IsLoadCam(void* c)
{
    for (int i = 0; i < kMaxLoadCams; i++)
        if (g.loadCams[i] == c)
            return true;
    return false;
}

static UiMap& MapOf(void* c)
{
    return IsLoadCam(c) ? g.load : g.menu;
}

static bool IsUiState(void* c, const UiMap& m)
{
    return Cam(c)->pixelX == m.f100 && Cam(c)->pixelY == m.f104 && Cam(c)->centerX == m.d8 &&
           Cam(c)->centerY == m.dc;
}

// the camera's viewport is the whole back buffer (not a 3D view, not a render target)
static bool IsFullScreenCamera(void* c)
{
    View v;
    v.l = Cam(c)->viewLeft;
    v.t = Cam(c)->viewTop;
    v.r = Cam(c)->viewRight;
    v.b = Cam(c)->viewBottom;
    return IsFullViewport(v) && Cam(c)->viewportRight - Cam(c)->viewportLeft == g.sw &&
           Cam(c)->viewportBottom - Cam(c)->viewportTop == g.sh;
}

static void ApplyUi(void* c, const UiMap& m)
{
    if (!m.active || IsUiState(c, m) || !IsFullScreenCamera(c))
        return;
    if (Cam(c)->centerX != 0.0f || Cam(c)->centerY != 0.0f)
        return;                                         // an off-centre projection: not a 2D camera
    Cam(c)->pixelX = m.f100;
    Cam(c)->pixelY = m.f104;
    Cam(c)->centerX = m.d8;
    Cam(c)->centerY = m.dc;
}

void Mod_UiApply(void* cam)
{
    if (!cam || !g.started || g.suspended)
        return;
    if (IsLoadCam(cam))
        ApplyUi(cam, g.load);
    else if (g.inMenuPass)
        ApplyUi(cam, g.menu);
}

void Mod_UiForce(void* cam)
{
    if (!cam || !Layout() || !g.started)
        return;
    if (!IsLoadCam(cam)) {
        // a loading page is created for every mission load (CPageGame::LoadGame) and its destructor releases
        // its slot (Mod_UiRelease); should a slot still be taken by a page that is gone, the oldest entry
        // makes room, so the newest loading camera always gets the loading mapping
        int i = 0;
        while (i < kMaxLoadCams && g.loadCams[i])
            i++;
        if (i == kMaxLoadCams) {
            for (i = 1; i < kMaxLoadCams; i++)
                g.loadCams[i - 1] = g.loadCams[i];
            i = kMaxLoadCams - 1;
        }
        g.loadCams[i] = cam;
    }
    ApplyUi(cam, MapOf(cam));
}

void Mod_UiRelease(void* cam)
{
    // a loading page's destructor: its camera stops being a loading camera (the heap block, and with it the
    // address, is reused by later objects)
    for (int i = 0; i < kMaxLoadCams; i++)
        if (g.loadCams[i] == cam) {
            for (int j = i + 1; j < kMaxLoadCams; j++)
                g.loadCams[j - 1] = g.loadCams[j];
            g.loadCams[kMaxLoadCams - 1] = 0;
            return;
        }
}

void Mod_UiNative(void* cam)
{
    if (!cam || !g.started)
        return;
    UiMap& m = MapOf(cam);
    if (!m.active || !IsUiState(cam, m))
        return;
    // what sCamera::SetParameters computes for the camera's viewport (offsets 0)
    Cam(cam)->pixelX = 1.0f / (float)(Cam(cam)->viewportRight - Cam(cam)->viewportLeft);
    Cam(cam)->pixelY = 1.0f / (float)(Cam(cam)->viewportBottom - Cam(cam)->viewportTop);
    Cam(cam)->centerX = 0.0f;
    Cam(cam)->centerY = 0.0f;
}

void Mod_UiSuspend(void* cam)
{
    if (!g.started)
        return;
    Mod_UiNative(cam);
    g.suspended = true;
}

static void LeaveLayout(void* cam);

void Mod_UiResume(void* cam)
{
    if (cam)
        LeaveLayout(cam);
    g.suspended = false;
    Mod_UiApply(cam);
}

float Mod_LoadingPathHeight(void* cam, float vanilla)
{
    // only in the loading mapping (otherwise the camera's own pixels, as vanilla); see ModCalc.h
    // LoadingPathToScreen for why the flip uses the UI layout height and not the loading one
    if (!cam || !g.started || !IsLoadCam(cam) || !g.load.active || !IsUiState(cam, g.load))
        return vanilla;
    return g.menu.t.lh;
}

int Mod_UiSpanX(void* cam, int vanilla)
{
    if (!cam || !g.started)
        return vanilla;
    UiMap& m = MapOf(cam);
    return m.active && IsUiState(cam, m) ? (int)m.t.lw : vanilla;
}

int Mod_UiSpanY(void* cam, int vanilla)
{
    if (!cam || !g.started)
        return vanilla;
    UiMap& m = MapOf(cam);
    return m.active && IsUiState(cam, m) ? (int)m.t.lh : vanilla;
}

void Mod_MenuBegin(void* cam)
{
    g.inMenuPass = true;
    g.suspended = false;
    if (g.aaPending)
        ReportAntiAliasing();
    if (!cam || !g.started || !g.menu.active)
        return;
    // the GWX wrapper's black clear: nothing stale stays outside the layout box (Fit) or the 3D viewports
    ((sCamera*)cam)->ClearViewport(1, 0, 0);
    ApplyUi(cam, g.menu);
}

void Mod_MenuEnd(void* cam)
{
    Mod_UiNative(cam);
    g.inMenuPass = false;
    g.suspended = false;
}

// ---------------------------------------------------------------- 3D views
static void ReadView(void* c, View& v)
{
    v.l = Cam(c)->viewLeft;
    v.t = Cam(c)->viewTop;
    v.r = Cam(c)->viewRight;
    v.b = Cam(c)->viewBottom;
    v.sx = Cam(c)->scaleX;
    v.sy = Cam(c)->scaleY;
}

static void Compute(const View& in, View& out)
{
    ComputeView(g.menu.t, g.cfg.fovMode, (float)g.cfg.layoutW, (float)g.cfg.layoutH, in, out);
}

void Mod_SceneSetParameters(sCamera* cam, float l, float t, float r, float b, float zFar, float zNear, float sx,
                            float sy, float ox, float oy)
{
    if (!cam)
        return;
    if (!g.viewActive) {
        cam->SetParameters(l, t, r, b, zFar, zNear, sx, sy, ox, oy);
        return;
    }
    View in;
    in.l = l;
    in.t = t;
    in.r = r;
    in.b = b;
    in.sx = sx;
    in.sy = sy;
    ModState::ViewEntry* e = FindView(cam);
    if (e) {
        // the camera still holds what this function applied last time: start from the logical view again
        if (l == e->app.l && t == e->app.t && r == e->app.r && b == e->app.b) {
            in.l = e->log.l;
            in.t = e->log.t;
            in.r = e->log.r;
            in.b = e->log.b;
        }
        if (sx == e->app.sx)
            in.sx = e->log.sx;
    } else {
        e = FindView(0);
        if (!e) {
            e = &g.vent[0];
            for (int i = 1; i < kMaxViewCams; i++)     // A2-CPK-15: the least recently used, not round-robin
                if (g.vclock - g.vent[i].used > g.vclock - e->used)     // (the oldest stamp; wrap-safe)
                    e = &g.vent[i];
        }
        e->cam = cam;
    }
    e->used = ++g.vclock;
    View out;
    Compute(in, out);
    e->log = in;
    e->app = out;
    g.vlast = (int)(e - g.vent);
    cam->SetParameters(out.l, out.t, out.r, out.b, zFar, zNear, out.sx, out.sy, ox, oy);
}

float Mod_RenderTargetAspect()
{
    const ModState::ViewEntry* e = g.vlast >= 0 ? &g.vent[g.vlast] : 0;
    return g.viewActive && e && e->cam && e->log.sy != 0.0f ? e->app.sy / e->log.sy : 1.0f;
}

void Mod_SceneEnd(sCamera* cam)
{
    // the horizontal scale is the plugins' (zoom, CameraParams restore): give them the logical one back
    ModState::ViewEntry* e = cam && g.viewActive ? FindView(cam) : 0;
    if (e && Cam(cam)->scaleX == e->app.sx)
        Cam(cam)->scaleX = e->log.sx;
}

void Mod_ViewEnterLayout(void* cam)
{
    if (!cam || !g.viewActive)
        return;
    ModState::LayoutEntry* le = FindLayout(cam);
    if (le) {
        int i;
        for (i = 0; i < kEnterFields && EnterWord(cam, i) == le->virt[i]; i++)
            ;
        if (i == kEnterFields)
            return;             // a nested Enter: the camera is still in layout pixels, keep the saved view
    }
    View in, out;
    ReadView(cam, in);
    Compute(in, out);
    float rc[4];
    LayoutViewportRect(g.menu.t, out, rc);
    int vl = RoundToInt(rc[0]), vt = RoundToInt(rc[1]), vr = RoundToInt(rc[2]), vb = RoundToInt(rc[3]);
    if (vr <= vl || vb <= vt || out.sx == 0.0f)
        return;
    float asp = ViewAspect(out, (float)g.sw, (float)g.sh);
    if (asp == 0.0f)
        return;
    // kept so that Mod_UiResume can undo it if the camera plugin does not restore the camera (the query
    // unanswered: no CameraParams on the active camera)
    if (!le)
        le = FindLayout(0);
    if (!le) {
        le = &g.lent[g.lnext];
        g.lnext = (g.lnext + 1) % kMaxViewCams;
    }
    le->cam = cam;
    for (int i = 0; i < kEnterFields; i++)
        le->saved[i] = EnterWord(cam, i);
    // what the reticle / marker code reads (ProjectToViewport, ViewportTo3D, the viewport rectangle): the
    // view the scene renders, expressed in layout pixels
    Cam(cam)->viewportLeft = vl;
    Cam(cam)->viewportTop = vt;
    Cam(cam)->viewportRight = vr;
    Cam(cam)->viewportBottom = vb;
    Cam(cam)->aspect = asp;
    Cam(cam)->projX = 1.0f / out.sx;
    Cam(cam)->projY = 1.0f / asp;
    Cam(cam)->pixelX = 1.0f / (float)(vr - vl);
    Cam(cam)->pixelY = 1.0f / (float)(vb - vt);
    Cam(cam)->centerX = 0.0f;
    Cam(cam)->centerY = 0.0f;
    for (int i = 0; i < kEnterFields; i++)
        le->virt[i] = EnterWord(cam, i);
}

// after the bracket's restore query: if the camera still holds the layout-pixel view, put it back
static void LeaveLayout(void* cam)
{
    ModState::LayoutEntry* le = cam ? FindLayout(cam) : 0;
    if (!le)
        return;
    le->cam = NULL;
    for (int i = 0; i < kEnterFields; i++)
        if (EnterWord(cam, i) != le->virt[i])
            return;                                     // restored by the plugin
    for (int i = 0; i < kEnterFields; i++)
        EnterWord(cam, i) = le->saved[i];
}

// A mouse position (UI layout pixels) used against a 3D camera: the point in screen pixels, and the camera in the
// state the scene renders with (native pixel mapping; the Hor+ ray).  PickEnd restores the camera.
static void PickBegin(sCamera* cam, float x, float y, float& xs, float& ys, float save[6])
{
    xs = x;
    ys = y;
    if (g.menu.active)
        LayoutToScreen(g.menu.t, x, y, xs, ys);
    save[0] = Cam(cam)->pixelX;
    save[1] = Cam(cam)->pixelY;
    save[2] = Cam(cam)->centerX;
    save[3] = Cam(cam)->centerY;
    save[4] = Cam(cam)->scaleX;
    save[5] = Cam(cam)->aspect;
    Mod_UiNative(cam);
    View in, out;
    ReadView(cam, in);
    if (IsFullViewport(in) && in.sx != 0.0f) {
        // the ray of the projection the scene renders (Hor+)
        Compute(in, out);
        Cam(cam)->scaleX = out.sx;
        Cam(cam)->aspect = ViewAspect(out, (float)g.sw, (float)g.sh);
    }
}

static void PickEnd(sCamera* cam, const float save[6])
{
    Cam(cam)->pixelX = save[0];
    Cam(cam)->pixelY = save[1];
    Cam(cam)->centerX = save[2];
    Cam(cam)->centerY = save[3];
    Cam(cam)->scaleX = save[4];
    Cam(cam)->aspect = save[5];
}

sObject* Mod_CameraPick(sCamera* cam, int x, int y, bool (__cdecl* filter)(sObject*))
{
    if (!cam)
        return NULL;
    if (!g.viewActive)
        return cam->Pick(x, y, 0, 0, 0, filter);
    float fx, fy, save[6];
    PickBegin(cam, (float)x, (float)y, fx, fy, save);
    sObject* o = cam->Pick(RoundToInt(fx), RoundToInt(fy), 0, 0, 0, filter);
    PickEnd(cam, save);
    return o;
}

// CUnitPicker::DragTo: the drag on a clickable 3D object (the hydrophone wheel, the telegraphs ...) projects the
// mouse onto the object (Focusable3DObj::HitTest reads the camera's viewport, scaleX and aspect), so it needs the
// same screen point and camera state as the pick.  Without it a scaled UI (layout != screen size) put the point
// at layout / screen of its place: at 2560 x 1440 with a 1920 x 1080 layout, 0.75 of the way from the corner.
// pt: in, the mouse position in layout pixels; out, as the hit test leaves it (the position on the face, 0..1).
float Mod_CameraHitTest(sCamera* cam, float* pt, float (*hit)(void* obj, sCamera* cam, float* pt), void* obj)
{
    if (!cam || !g.viewActive)
        return hit(obj, cam, pt);
    float save[6];
    PickBegin(cam, pt[0], pt[1], pt[0], pt[1], save);
    pt[0] = (float)RoundToInt(pt[0]);       // the whole pixel the pick uses
    pt[1] = (float)RoundToInt(pt[1]);
    float r = hit(obj, cam, pt);
    PickEnd(cam, save);
    return r;
}

#endif
