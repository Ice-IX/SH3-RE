// Modernization.cpp -- native resolution and automatic UI scaling (design: docs/modernization/
// RESOLUTION_DESIGN.md; user guide: docs/modernization/RESOLUTION.md).  The runtime side of the hooks
// declared in Modernization.h; the pure computations are in ModCalc.cpp (unit-tested).
//
// Rules this file keeps (the build mode re/tools/build_cp.py checks the first two):
//  * only functions sh3.exe already imports (no new import-table entry): Kernel's GetViewport and the
//    sCamera members, CIniFile's virtuals, user32 / kernel32 calls WinMain and CWindow already make, and
//    msvcr71's fopen / fread / fwrite / fclose / sprintf / _strnicmp;
//  * all state in this TU (plain data, static initialisation only);
//  * no __asm; every pointer is checked; when the configuration is not read (or the transform is the
//    identity) every hook does what sh3.exe 1.4b does.
#ifdef MOD_ENABLED
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "../SH3/Window.h"
#include "../SH3/input.h"
#include "Modernization.h"
#include "ModCalc.h"

using namespace mod;

// sCamera fields by offset (Kernel.h's sh3.exe view hides most of them behind padding)
#define MODCAM(cam, off)     (*(float*)((char*)(cam) + (off)))
#define MODCAMI(cam, off)    (*(int*)((char*)(cam) + (off)))
enum {
    kCamL = 0xb4, kCamT = 0xb8, kCamR = 0xbc, kCamB = 0xc0,                  // viewport fractions
    kCamVpL = 0xc4, kCamVpT = 0xc8, kCamVpR = 0xcc, kCamVpB = 0xd0,          // viewport pixels
    kCamOx = 0xd8, kCamOy = 0xdc, kCamSx = 0xe4, kCamAsp = 0xe8, kCamSy = 0xec,
    kCamInvSx = 0xf0, kCamInvAsp = 0xf4, kCamPixX = 0x100, kCamPixY = 0x104
};

static const char kLogName[] = "SH3Modernization.log";

struct ModState
{
    bool configured;        // main.cfg read (not a sequence capture)
    bool started;           // the device exists, S is known
    bool legacyWrapper;     // a d3d9.dll resized a vanilla-size request: behave as sh3.exe 1.4b does
    bool uiActive;          // the UI transform is not the identity
    bool viewActive;        // the 3D view remap does something (UI transform or Hor+)
    bool inMenuPass;
    bool suspended;         // Mod_UiSuspend .. Mod_UiResume (a render target or screen-pixel drawing)
    bool logOpen;
    VideoConfig cfg;
    int mode;               // the resolved WindowMode (never kWindowAuto)
    int desktopW, desktopH;
    unsigned reqW, reqH;    // the size given to the window and to Init3DEngine
    int sw, sh;             // the real back-buffer size
    float lw, lh;           // the layout size L
    UiTransform ui;
    float uf100, uf104, ud8, udc;   // the UI camera fields
    // the last view Mod_SceneSetParameters applied (keeps the remap from compounding frame by frame)
    void* vcam;
    bool vvalid;
    View vlog, vapp;
    // Mod_ViewEnterLayout: the camera and its fields before / after (as raw 32-bit words)
    void* ecam;
    int esaved[11], evirtual[11];
};
static const int kEnterOff[] = { kCamVpL, kCamVpT, kCamVpR, kCamVpB, kCamAsp, kCamInvSx, kCamInvAsp, kCamPixX,
                                 kCamPixY, kCamOx, kCamOy };
enum { kEnterFields = sizeof(kEnterOff) / sizeof(kEnterOff[0]) };
static ModState g;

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

// ---------------------------------------------------------------- first-run keys
static char s_cfgIn[0x10000];
static char s_cfgOut[0x10000 + 0x400];

void Mod_WriteDefaultKeys(const char* cfgPath)
{
    if (!cfgPath || !*cfgPath)
        return;
    char msg[600];
    FILE* f = fopen(cfgPath, "rb");
    if (!f) {
        sprintf(msg, "main.cfg not found (%.400s): [VIDEO] keys not written, vanilla settings", cfgPath);
        Log(msg);
        return;
    }
    int len = (int)fread(s_cfgIn, 1, sizeof(s_cfgIn), f);
    bool full = len == (int)sizeof(s_cfgIn);
    fclose(f);
    if (len < 0 || full) {
        Log("main.cfg is larger than 64 KB: [VIDEO] keys not written");
        return;
    }
    int added = 0;
    int n = AddMissingVideoKeys(s_cfgIn, len, s_cfgOut, sizeof(s_cfgOut), &added);
    if (n < 0) {
        Log("main.cfg: no room for the [VIDEO] keys: not written");
        return;
    }
    if (!added)
        return;
    f = fopen(cfgPath, "wb");
    if (!f) {
        Log("main.cfg is read-only: [VIDEO] keys not written (vanilla values are used)");
        return;
    }
    bool ok = (int)fwrite(s_cfgOut, 1, n, f) == n;
    fclose(f);
    sprintf(msg, "main.cfg: %d missing [VIDEO] key(s) written with the vanilla values%s", added,
            ok ? "" : " (WRITE ERROR)");
    Log(msg);
}

// ---------------------------------------------------------------- configuration
static const char* Key(CIniFile* ini, const char* key, char* buf, int size)
{
    if (!ini->EntryExists("VIDEO", key))
        return NULL;
    buf[0] = 0;
    ini->GetPrivateProfileString("VIDEO", key, "", buf, (unsigned short)size);
    buf[size - 1] = 0;
    return buf;
}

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

void Mod_ReadVideoConfig(CIniFile* ini, unsigned& width, unsigned& height, bool& fullscreen, bool record)
{
    if (!ini)
        return;
    if (record) {
        Log("sequence capture (/<width> on the command line): resolution and UI scaling off");
        return;
    }
    char b[8][64];
    ParseVideoConfig(g.cfg, Key(ini, "Width", b[0], 64), Key(ini, "Height", b[1], 64),
                     Key(ini, "WindowMode", b[2], 64), Key(ini, "RefreshRate", b[3], 64),
                     Key(ini, "UIScaleMode", b[4], 64), Key(ini, "UILayoutSize", b[5], 64),
                     Key(ini, "FOVMode", b[6], 64), Key(ini, "AntiAliasing", b[7], 64));
    char msg[400];
    if (g.cfg.warnings) {
        sprintf(msg, "main.cfg [VIDEO]: invalid values replaced or clamped (flags 0x%x): Width/Height %d..%d x "
                "%d..%d or 0, WindowMode Auto|Fullscreen|Borderless|Windowed, UIScaleMode Stretch|Fit|Native, "
                "UILayoutSize W,H, FOVMode Vanilla|HorPlus", g.cfg.warnings, kMinWidth, kMaxWidth, kMinHeight,
                kMaxHeight);
        Log(msg);
    }
    if (g.cfg.antiAliasing)
        Log("AntiAliasing is reserved and not implemented yet (it waits for the Kernel.dll reconstruction)");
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
        g.mode = fullscreen ? kWindowFullscreen : kWindowWindowed;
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
    g.lw = (float)g.cfg.layoutW;
    g.lh = (float)g.cfg.layoutH;
    g.configured = true;
    sprintf(msg, "requested %d x %d, %s%s, UI %s, layout %d x %d, FOV %s (desktop %d x %d)", w, h,
            WindowModeName(g.mode), g.cfg.windowMode == kWindowAuto ? " (Auto: [VIDEO] FullScreen)" : "",
            ScaleModeName(g.cfg.scaleMode), g.cfg.layoutW, g.cfg.layoutH,
            g.cfg.fovMode == kFovHorPlus ? "HorPlus" : "Vanilla", g.desktopW, g.desktopH);
    Log(msg);
}

static void CreateBorderless(CWindow* win, unsigned w, unsigned h)
{
    if (win->m_hWnd)
        DestroyWindow(win->m_hWnd);
    win->m_hWnd = NULL;
    UnregisterClassA(win->m_class.lpszClassName, win->m_instance);
    RegisterClassA(&win->m_class);
    int x = ((int)win->m_desktopWidth - (int)w) / 2;
    int y = ((int)win->m_desktopHeight - (int)h) / 2;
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
    bool wrapper = false;
    HMODULE d3d = GetModuleHandleA("d3d9.dll");
    char dllPath[MAX_PATH], exePath[MAX_PATH];
    if (d3d && GetModuleFileNameA(d3d, dllPath, MAX_PATH) && GetModuleFileNameA(NULL, exePath, MAX_PATH)) {
        dllPath[MAX_PATH - 1] = exePath[MAX_PATH - 1] = 0;
        int a = DirLength(dllPath), b = DirLength(exePath);
        wrapper = a == b && _strnicmp(dllPath, exePath, a) == 0;
        if (wrapper) {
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
    if (resized && g.reqW == 1024 && g.reqH == 768 && g.lw == 1024.0f && g.lh == 768.0f &&
        g.cfg.scaleMode != kScaleNative) {
        // vanilla keys with the wrapper: what sh3.exe 1.4b does with it (the wrapper's UI and loading-screen
        // handling, no transform here)
        g.legacyWrapper = true;
        Log("vanilla [VIDEO] values with a resizing d3d9.dll: sh3.exe 1.4b behaviour (no UI transform)");
        return;
    }
    if (g.cfg.scaleMode == kScaleNative) {
        g.lw = (float)sw;
        g.lh = (float)sh;
    }
    ComputeUiTransform(g.lw, g.lh, (float)sw, (float)sh, g.cfg.scaleMode, g.ui);
    UiCameraFields(g.ui, g.uf100, g.uf104, g.ud8, g.udc);
    g.uiActive = !g.ui.identity;
    g.viewActive = g.uiActive || (g.cfg.fovMode == kFovHorPlus &&
                                  (float)sw * (float)g.cfg.layoutH != (float)sh * (float)g.cfg.layoutW);
    g.started = true;
    sprintf(msg, "screen %d x %d, layout %g x %g, %s: scale %g x %g, origin %g, %g%s", sw, sh, g.lw, g.lh,
            ScaleModeName(g.cfg.scaleMode), g.ui.tx, g.ui.ty, g.ui.bx, g.ui.by,
            g.uiActive ? "" : " (identity: vanilla drawing)");
    Log(msg);
}

static bool Layout()
{
    return g.configured && !g.legacyWrapper;
}

unsigned Mod_GameWidth(unsigned width)
{
    return Layout() ? (unsigned)g.lw : width;
}

unsigned Mod_GameHeight(unsigned height)
{
    return Layout() ? (unsigned)g.lh : height;
}

float Mod_LayoutW(float vanilla)
{
    return Layout() ? g.lw : vanilla;
}

float Mod_LayoutH(float vanilla)
{
    return Layout() ? g.lh : vanilla;
}

void Mod_LayoutViewport(int& w, int& h)
{
    if (Layout()) {
        w = (int)g.lw;
        h = (int)g.lh;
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
    }
    return length;
}

// ---------------------------------------------------------------- mouse
void Mod_MouseToLayout(int& x, int& y)
{
    if (!g.uiActive)
        return;
    float xl, yl;
    ScreenToLayout(g.ui, (float)x, (float)y, xl, yl);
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
    LayoutToScreen(g.ui, (float)x, (float)y, xs, ys);
    in->SetCursorClientPos(RoundToInt(xs), g.sh - RoundToInt(ys));
}

// ---------------------------------------------------------------- UI mapping on a camera
static bool IsUiState(void* c)
{
    return MODCAM(c, kCamPixX) == g.uf100 && MODCAM(c, kCamPixY) == g.uf104 && MODCAM(c, kCamOx) == g.ud8 &&
           MODCAM(c, kCamOy) == g.udc;
}

// the camera's viewport is the whole back buffer (not a 3D view, not a render target)
static bool IsFullScreenCamera(void* c)
{
    View v;
    v.l = MODCAM(c, kCamL);
    v.t = MODCAM(c, kCamT);
    v.r = MODCAM(c, kCamR);
    v.b = MODCAM(c, kCamB);
    return IsFullViewport(v) && MODCAMI(c, kCamVpR) - MODCAMI(c, kCamVpL) == g.sw &&
           MODCAMI(c, kCamVpB) - MODCAMI(c, kCamVpT) == g.sh;
}

static void ApplyUi(void* c)
{
    if (IsUiState(c) || !IsFullScreenCamera(c))
        return;
    if (MODCAM(c, kCamOx) != 0.0f || MODCAM(c, kCamOy) != 0.0f)
        return;                                         // an off-centre projection: not a 2D camera
    MODCAM(c, kCamPixX) = g.uf100;
    MODCAM(c, kCamPixY) = g.uf104;
    MODCAM(c, kCamOx) = g.ud8;
    MODCAM(c, kCamOy) = g.udc;
}

void Mod_UiApply(void* cam)
{
    if (cam && g.uiActive && g.inMenuPass && !g.suspended)
        ApplyUi(cam);
}

void Mod_UiForce(void* cam)
{
    if (cam && g.uiActive)
        ApplyUi(cam);
}

void Mod_UiNative(void* cam)
{
    if (!cam || !g.uiActive || !IsUiState(cam))
        return;
    // what sCamera::SetParameters computes for the camera's viewport (offsets 0)
    MODCAM(cam, kCamPixX) = 1.0f / (float)(MODCAMI(cam, kCamVpR) - MODCAMI(cam, kCamVpL));
    MODCAM(cam, kCamPixY) = 1.0f / (float)(MODCAMI(cam, kCamVpB) - MODCAMI(cam, kCamVpT));
    MODCAM(cam, kCamOx) = 0.0f;
    MODCAM(cam, kCamOy) = 0.0f;
}

void Mod_UiSuspend(void* cam)
{
    if (!g.uiActive)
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

float Mod_UiHeight(void* cam, float vanilla)
{
    return cam && g.uiActive && IsUiState(cam) ? g.lh : vanilla;
}

int Mod_UiSpanX(void* cam, int vanilla)
{
    return cam && g.uiActive && IsUiState(cam) ? (int)g.lw : vanilla;
}

int Mod_UiSpanY(void* cam, int vanilla)
{
    return cam && g.uiActive && IsUiState(cam) ? (int)g.lh : vanilla;
}

void Mod_MenuBegin(void* cam)
{
    g.inMenuPass = true;
    g.suspended = false;
    if (!cam || !g.uiActive)
        return;
    // the GWX wrapper's black clear: nothing stale stays outside the layout box (Fit) or the 3D viewports
    ((sCamera*)cam)->ClearViewport(1, 0, 0);
    ApplyUi(cam);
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
    v.l = MODCAM(c, kCamL);
    v.t = MODCAM(c, kCamT);
    v.r = MODCAM(c, kCamR);
    v.b = MODCAM(c, kCamB);
    v.sx = MODCAM(c, kCamSx);
    v.sy = MODCAM(c, kCamSy);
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
    if (g.vvalid && g.vcam == cam) {
        // the camera still holds what this function applied last time: start from the logical view again
        if (l == g.vapp.l && t == g.vapp.t && r == g.vapp.r && b == g.vapp.b) {
            in.l = g.vlog.l;
            in.t = g.vlog.t;
            in.r = g.vlog.r;
            in.b = g.vlog.b;
        }
        if (sx == g.vapp.sx)
            in.sx = g.vlog.sx;
    }
    View out;
    ComputeView(g.ui, g.cfg.fovMode, (float)g.cfg.layoutW, (float)g.cfg.layoutH, in, out);
    g.vcam = cam;
    g.vlog = in;
    g.vapp = out;
    g.vvalid = true;
    cam->SetParameters(out.l, out.t, out.r, out.b, zFar, zNear, out.sx, out.sy, ox, oy);
}

float Mod_RenderTargetAspect()
{
    return g.viewActive && g.vvalid && g.vlog.sy != 0.0f ? g.vapp.sy / g.vlog.sy : 1.0f;
}

void Mod_SceneEnd(sCamera* cam)
{
    // the horizontal scale is the plugins' (zoom, CameraParams restore): give them the logical one back
    if (cam && g.viewActive && g.vvalid && g.vcam == cam && MODCAM(cam, kCamSx) == g.vapp.sx)
        MODCAM(cam, kCamSx) = g.vlog.sx;
}

void Mod_ViewEnterLayout(void* cam)
{
    if (!cam || !g.viewActive)
        return;
    View in, out;
    ReadView(cam, in);
    ComputeView(g.ui, g.cfg.fovMode, (float)g.cfg.layoutW, (float)g.cfg.layoutH, in, out);
    float rc[4];
    LayoutViewportRect(g.ui, out, rc);
    int vl = RoundToInt(rc[0]), vt = RoundToInt(rc[1]), vr = RoundToInt(rc[2]), vb = RoundToInt(rc[3]);
    if (vr <= vl || vb <= vt || out.sx == 0.0f)
        return;
    float asp = ViewAspect(out, (float)g.sw, (float)g.sh);
    if (asp == 0.0f)
        return;
    // what the reticle / marker code reads (ProjectToViewport, ViewportTo3D, the viewport rectangle): the
    // view the scene renders, expressed in layout pixels
    // kept so that Mod_UiResume can undo it if the camera plugin does not restore the camera (the query
    // unanswered: no CameraParams on the active camera)
    g.ecam = cam;
    for (int i = 0; i < kEnterFields; i++)
        g.esaved[i] = MODCAMI(cam, kEnterOff[i]);
    MODCAMI(cam, kCamVpL) = vl;
    MODCAMI(cam, kCamVpT) = vt;
    MODCAMI(cam, kCamVpR) = vr;
    MODCAMI(cam, kCamVpB) = vb;
    MODCAM(cam, kCamAsp) = asp;
    MODCAM(cam, kCamInvSx) = 1.0f / out.sx;
    MODCAM(cam, kCamInvAsp) = 1.0f / asp;
    MODCAM(cam, kCamPixX) = 1.0f / (float)(vr - vl);
    MODCAM(cam, kCamPixY) = 1.0f / (float)(vb - vt);
    MODCAM(cam, kCamOx) = 0.0f;
    MODCAM(cam, kCamOy) = 0.0f;
    for (int i = 0; i < kEnterFields; i++)
        g.evirtual[i] = MODCAMI(cam, kEnterOff[i]);
}

// after the bracket's restore query: if the camera still holds the layout-pixel view, put it back
static void LeaveLayout(void* cam)
{
    if (!g.ecam || g.ecam != cam)
        return;
    g.ecam = NULL;
    for (int i = 0; i < kEnterFields; i++)
        if (MODCAMI(cam, kEnterOff[i]) != g.evirtual[i])
            return;                                     // restored by the plugin
    for (int i = 0; i < kEnterFields; i++)
        MODCAMI(cam, kEnterOff[i]) = g.esaved[i];
}

sObject* Mod_CameraPick(sCamera* cam, int x, int y, bool (__cdecl* filter)(sObject*))
{
    if (!cam)
        return NULL;
    if (!g.viewActive)
        return cam->Pick(x, y, 0, 0, 0, filter);
    int xs = x, ys = y;
    if (g.uiActive) {
        float fx, fy;
        LayoutToScreen(g.ui, (float)x, (float)y, fx, fy);
        xs = RoundToInt(fx);
        ys = RoundToInt(fy);
    }
    float save[6] = { MODCAM(cam, kCamPixX), MODCAM(cam, kCamPixY), MODCAM(cam, kCamOx), MODCAM(cam, kCamOy),
                      MODCAM(cam, kCamSx), MODCAM(cam, kCamAsp) };
    Mod_UiNative(cam);
    View in, out;
    ReadView(cam, in);
    if (IsFullViewport(in) && in.sx != 0.0f) {
        // the ray of the projection the scene renders (Hor+)
        ComputeView(g.ui, g.cfg.fovMode, (float)g.cfg.layoutW, (float)g.cfg.layoutH, in, out);
        MODCAM(cam, kCamSx) = out.sx;
        MODCAM(cam, kCamAsp) = ViewAspect(out, (float)g.sw, (float)g.sh);
    }
    sObject* o = cam->Pick(xs, ys, 0, 0, 0, filter);
    MODCAM(cam, kCamPixX) = save[0];
    MODCAM(cam, kCamPixY) = save[1];
    MODCAM(cam, kCamOx) = save[2];
    MODCAM(cam, kCamOy) = save[3];
    MODCAM(cam, kCamSx) = save[4];
    MODCAM(cam, kCamAsp) = save[5];
    return o;
}

#endif
