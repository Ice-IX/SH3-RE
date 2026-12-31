// Main.cpp -- WinMain, the window procedure and the frame loop of sh3.exe.
#include <winsock2.h>     // WSAStartup/WSACleanup are called through __imp_ (linked against wsock32.lib)
#include <windows.h>
#include <stdio.h>
#include <float.h>
#include "../game/MathInline.h"   // SetVector, FtoU, RoundToUInt
#include "../Kernel/Kernel.h"
#include "MPMaster.h"
#include "input.h"
#include "Timer.h"
#include "Window.h"
#include "Game.h"
#ifdef CP_ENABLED                           // community-patch options (docs/community-patches/PLAN.md, WP2)
#include "../CommunityPatches/CPTycho.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_GWX_SCREENSHOT_FORMAT(vanilla)   vanilla
#endif
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_VIDEO_CONFIG(w, h, fs, rec)
#define MOD_CREATE_WINDOW(win, w, h, fs)    win->Create(w, h, 32, fs)
#define MOD_AFTER_DEVICE(hwnd)
#define MOD_LAYOUT_W(w)                     w
#define MOD_LAYOUT_H(h)                     h
#endif
#include "../Stability/StabFile.h"
#include "../Stability/StateDump.h"    // [Debug] StateDump
#include "../Stability/LoadTimeHooks.h"    // [Debug] LoadTimeLog: a load ends with the first frame after it
#include <stdlib.h>                     // atexit (A3-G1-14)
#include "../Modernization/FloatState.h"   // SH3_FRAME_MXCSR (STAGE3_PLAN 3b)
#include "../ModApi/ModHooks.h"   // the mod API (MOD_API_STEP1_WORKPLAN.md): empty macros unless SH3MOD_ENABLED
STAB_SWITCH(FixDeviceResetRetry, 0)     // KRN-70
static bool s_bDeviceGone = false;      // KRN-70: the game was closed because the device could not be restored
// A3-G1-14 (A): WinMain switches the screen saver off system-wide and restored it only at its own end; the
// exit(0) paths (CareerUtils.cpp) skipped that.  With the fixes on the restore is also registered with atexit.
static BOOL s_stabScreenSaver = FALSE;
static bool s_stabScreenSaverOff = false;
static void __cdecl StabRestoreScreenSaver()
{
    if (s_stabScreenSaverOff) {
        s_stabScreenSaverOff = false;
        SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, s_stabScreenSaver, NULL, 0);
    }
}
#ifndef WM_MOUSEWHEEL
#define WM_MOUSEWHEEL 0x020A     // needs _WIN32_WINNT >= 0x0400 in the 2003 SDK
#endif
class CExeDir { public: CExeDir(); char m_path[512]; };   // the executable's directory; constructing it makes it the current directory
static void IgnoreMessage(char*);
// FUNCTION: SH3 0x00401690
CExeDir::CExeDir()
{
    GetModuleFileNameA(NULL, m_path, sizeof(m_path));
    char* sep = strrchr(m_path, '/');
    if (sep || (sep = strrchr(m_path, '\\')) != NULL)
        m_path[strlen(m_path) - strlen(sep) + 1] = '\0';
    SetCurrentDirectoryA(m_path);
}

// Global names are ours; the real names are unknown.
CWindow* g_Window;          // 0x543c10
HINSTANCE g_Instance;       // 0x543c14
bool g_bRecord;             // 0x543c18 sequence capture: every 4th frame to Sh3_Seq###_######.bmp
bool g_bDisplayFps;         // 0x543c19 Ctrl+F8
bool g_bActivated;          // 0x543c1a the application has the focus
bool g_bFS;                 // 0x543c1b full screen (main.cfg [VIDEO] FullScreen)
bool g_bCheat;              // 0x543c1c Ctrl+F1 toggle; nothing reads it
// Dynamic initializers / atexit destructors (they sit at the end of .text):
// FUNCTION: SH3 0x0051a250
CExeDir g_ExeDir;
// FUNCTION: SH3 0x0051a260
// FUNCTION: SH3 0x0051bd90
CGameInput g_GameInput;
// FUNCTION: SH3 0x0051a280
// FUNCTION: SH3 0x0051bdb0
CIniFile g_MainCfg(NULL, false);
void ShowEngineMessage(char* msg) { MessageBoxA(NULL, msg, "Engine Message", MB_OK); }   // unused (removed by /OPT:REF)
// Writes the frame buffer to a 24-bit .bmp file (F11; every 4th frame while a
// sequence capture runs).  The pixel data is written as returned by the engine
// (GetScreenPixels delivers bottom-up RGB rows).
// FUNCTION: SH3 0x004016f0
void SaveScreenshot(const char* fileName)
{
    int width, height;
    GetViewport(width, height);
    BITMAPINFOHEADER info;
    info.biSize = sizeof(info);
    info.biWidth = width;
    info.biHeight = height;
    info.biPlanes = 1;
    info.biBitCount = 0;
    info.biCompression = 0;
    info.biSizeImage = 0;
    info.biXPelsPerMeter = 0;
    info.biYPelsPerMeter = 0;
    info.biClrUsed = 0;
    info.biClrImportant = 0;
    int pixels = width * height; void* data = EngAlloc(pixels * 4, __FILE__, __LINE__);
    STAB_RET(!data) PixelFormat format = PixelFormat_RGB;     // SH3A-30
    DataType type = DataType_UnsignedByte;
    GetScreenPixels(0, 0, width, height, data, &format, &type);
    if (format == PixelFormat_RGB) {
        info.biBitCount = 24;
        FILE* f = fopen(fileName, "wb");
        if (f) {
            BITMAPFILEHEADER header;
            header.bfType = 'MB';
            header.bfSize = STAB_SEL(54 + StabBmpStride(width) * height, pixels * 3 + 56);    // (sic: 2 more than the two headers; SH3A-30)
            header.bfReserved1 = 0; header.bfReserved2 = 0;
            header.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
            fwrite(&header, 1, sizeof(header), f);
            fwrite(&info, 1, sizeof(info), f);
            STAB_DO(StabWriteBmpRows(f, data, width, height)) STAB_ORIG(fwrite(data, width, height * 3, f))   // SH3A-30: padded rows
            fclose(f);
        }
    }
    EngFree(data);
}

// FUNCTION: SH3 0x00401830
LRESULT CALLBACK MainWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_ACTIVATEAPP:
        g_GameInput.Init(); StabInputReset(); /* A3-G1-10 / -11: nothing pending across a focus change */ g_bActivated = wParam != 0; if (g_pGame) g_pGame->Activate(g_bActivated); break;
    case WM_CLOSE:
        if (g_pGame->CanClose()) { delete g_pGame; g_pGame = NULL; Close3DEngine(); delete g_Window; }   // (SH3A-16, not a bug: CanClose 0x402d70 never reads `this`, so a close before CGame exists exits cleanly)
        break;
    case WM_DESTROY: PostQuitMessage(0); break;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        g_GameInput.SetKey(wParam, 1.0f);
        if (wParam == VK_F1 || wParam == VK_F4 || g_GameInput.keys[VK_CONTROL] != 0.0f) {
            switch (wParam) {
            case VK_F1: if (g_GameInput.keys[VK_CONTROL] != 0.0f) g_bCheat = !g_bCheat; break;
            case VK_F4: return DefWindowProcA(hWnd, msg, wParam, lParam);    // Alt+F4
            case VK_F8: g_bDisplayFps = !g_bDisplayFps; break;
            case VK_F11: {                                                  // screenshot
                SYSTEMTIME t; GetLocalTime(&t);
                char name[128]; sprintf(name, CP_GWX_SCREENSHOT_FORMAT("SH3Img@%u-%u-%u_%u.%u.%u_%u.bmp"), t.wDay, t.wMonth, t.wYear, t.wHour,
                        t.wMinute, t.wSecond, t.wMilliseconds);
                SaveScreenshot(name); break; }
            }
        }
        break;
    case WM_CHAR: g_GameInput.PutChar(wParam); break;
    case WM_KEYUP:
    case WM_SYSKEYUP: g_GameInput.SetKey(wParam, 0.0f); break;
    case WM_MOUSEWHEEL: if ((short)HIWORD(wParam) < 0) g_GameInput.m_wheel = -1.0f; else g_GameInput.m_wheel = 1.0f; break;
    case WM_LBUTTONDBLCLK: g_GameInput.SetKey(6, 1.0f); break;
    case WM_LBUTTONUP: g_GameInput.SetKey(VK_LBUTTON, 0.0f); break;
    case WM_LBUTTONDOWN: g_GameInput.SetKey(VK_LBUTTON, 1.0f); break;
    case WM_RBUTTONUP: g_GameInput.SetKey(VK_RBUTTON, 0.0f); break;
    case WM_RBUTTONDOWN: g_GameInput.SetKey(VK_RBUTTON, 1.0f); break;
    default: return DefWindowProcA(hWnd, msg, wParam, lParam);
    }
    return 0;
}

// Pumps the message queue and runs one frame.  Returns false on WM_QUIT.
// FUNCTION: SH3 0x00401c10
bool DoFrame()
{
    // FUNCTION: SH3 0x0051bdc0
    static sMaterial s_fpsMaterial(0x50, 0, 0.0f, 0.0f, 0.0f, 0, NULL, NULL);
    SH3_SET_X87_PC(); SH3_FRAME_MXCSR();     // 3b: x87 precision 53-bit in VS2022 (64 in VC7.1), and the SSE control register (Modernization/FloatState.h)
    memcpy(g_GameInput.prevKeys, g_GameInput.keys, sizeof(g_GameInput.keys));
    StabInputFrameStart();   // A3-G1-10, A3-G1-11: last frame's deferred releases, an unconsumed double click (input.cpp)
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) return false;
        TranslateMessage(&msg); DispatchMessageA(&msg);
    }
    if (!g_bActivated) Sleep(15);  g_Timer.Update(0);   // channel 0 measures the frame
    float dt = g_Timer.GetSeconds(0);
    unsigned fps;
    if (dt > 0.0f) {
        fps = RoundToUInt(1.0f / dt);

    } else fps = 0;
    g_Timer.Reset(); g_Timer.Update(1);
    if (dt <= 0.0f) dt = 1.0f / 60.0f; else if (dt > 1.0f / 6.0f) dt = 1.0f / 6.0f;   // frame time in seconds, at most 1/6 s per frame
    if (g_bRecord) dt = 0.01f; if (StateDumpFrame(&dt)) { memset(g_GameInput.keys, 0, sizeof(g_GameInput.keys)); g_GameInput.m_wheel = 0.0f; g_GameInput.m_charHead = g_GameInput.m_charTail; }   // a sequence capture runs on a fixed 100 Hz clock, whatever the real frame rate ([Debug] StateDump: the same clock during a dump run, keys and mouse buttons ignored)
    if (g_bActivated) g_GameInput.Update(dt);
    if (g_pGame) g_pGame->Update(dt, true);   // simulation + menus + rendering of one frame
    if (CmdTraceOn()) CmdLog("frame end faces=%d vertices=%d objects=%d", sCamera::FrameFaces, sCamera::FrameVertices, sCamera::FrameObjects);   // [Debug] CommandLog
    sCamera* cam = sCamera::camlist;
    if (cam && g_bDisplayFps) {
        cam->BeginDrawPrimitive(&s_fpsMaterial, 4, false);
        cam->DrawBitmap(475.0f, (float)cam->viewportBottom - cam->viewportTop, 60.0f, 12.0f, -1.0f, 1.0f, 1.0f, 1.0f,
                        1.0f, 0.0f, 0.0f, 1.0f, 1.0f);
        cam->EndDrawPrimitive();
        char text[256]; sprintf(text, "%u FPS", fps);
        cam->WriteText(478, cam->viewportBottom - cam->viewportTop - 10, -1, text, 0xffffffff, -1);
    }
    LT_FRAME();     // [Debug] LoadTimeLog: the end of the first frame after a load ends it (LoadTimeHooks.h)
    return true;
}
char g_szAppName[] = "SilentHunter3", g_szWndClass[] = "3D-Engine";    // 0x53b2b8, 0x53b2c8 (.data)
// FUNCTION: SH3 0x00401e90
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nShowCmd)
{
    static unsigned s_sequenceNo;
    HANDLE mutex = CreateMutexA(NULL, FALSE, g_szAppName);
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND other = FindWindowA(g_szWndClass, NULL); if (other) SetForegroundWindow(other);   // already running
        return 0;
    }
    BOOL screenSaver;
    SystemParametersInfoA(SPI_GETSCREENSAVEACTIVE, 0, &screenSaver, 0);
    SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, FALSE, NULL, 0);
    STAB_DO(s_stabScreenSaver = screenSaver; s_stabScreenSaverOff = true; atexit(StabRestoreScreenSaver))   // A3-G1-14
    sInput::Input = &g_GameInput;
    unsigned frame = 0, width = 0;
    g_Instance = hInstance;
    WORD startDirBuf[MAX_PATH / 2] = { 0 }; char* startDir = (char*)startDirBuf;   // (16-bit first store)
    GetCurrentDirectoryA(MAX_PATH, startDir); SetCurrentDirectoryA(g_ExeDir.m_path); CP_STARTUP(g_ExeDir.m_path); SH3MOD_STARTUP(g_ExeDir.m_path) StateDumpStartup(g_ExeDir.m_path);   // (community-patch build: options before the plugins; [Debug] StateDump: statedump_ini.txt, after the mods' requiresOff)
    CActLoader* actLoader = new (__FILE__, __LINE__) CActLoader;

    // The .act plugins (DLLs in the game directory and its parent) are loaded before
    // anything else and stay loaded until the game exits.
    //
    // Seed the engine's random generator from the performance counter.
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    RandomSeed(counter.LowPart);

    // "/<width>" on the command line: that resolution, sequence capture on, no FPS display
    unsigned height;
    if (*lpCmdLine == '/') {
        sscanf(lpCmdLine, "/%u", &width);
        g_bRecord = true;
        g_bDisplayFps = false;
    }
    switch (width) {
    case 320: height = 240; break;
    case 640: height = 480; break;
    case 768: height = 576; break;
    case 800: height = 600; break;
    default:
        width = 1024;
        height = 768;
        break;
    }

    // main.cfg lives in the user's directory; the game's copy is the default.
    // SetUserPath() establishes the per-user directory (FileManager.dll); the
    // file is copied there only if it does not exist yet (bFailIfExists).
    SetUserPath();
    char cfgPath[1024];
    sprintf(cfgPath, "%s\\data\\cfg\\main.cfg", GetUserPath());
    // (keeps the user's settings across patches)

    CopyFileA("data\\cfg\\main.cfg", cfgPath, TRUE);
    g_MainCfg.CreateIniData(cfgPath);
    GetGameplaySettings()->Init();
    WriteMessage = IgnoreMessage;   // the engine's log output is discarded

    // The window is created with the configured mode before the 3D engine starts;
    // [VIDEO] FullScreen=Yes switches the display mode in CWindow::Create.

    g_bFS = g_MainCfg.GetPrivateProfileYesNo("VIDEO", "FullScreen", false); MOD_VIDEO_CONFIG(width, height, g_bFS, g_bRecord)   // (modernization build: communitypatches.ini [Display])
    g_Window = new (__FILE__, __LINE__) CWindow(hInstance, MainWndProc, g_szAppName, g_szWndClass);
    MOD_CREATE_WINDOW(g_Window, width, height, g_bFS);   // g_Window->Create(width, height, 32, g_bFS) (modernization build: also the borderless window)

    char logo[1024], intro[1024];
    sprintf(logo, "data\\Movies\\Intro\\Logo.wmv");
    sprintf(intro, "data\\Movies\\Intro\\Intro.wmv");
    PlayIntro(logo, intro, hInstance, g_Window->m_hWnd);   // (Intro.dll; skippable)

    // Init3DEngine(width, height, bpp, fullscreen, window, ?, ?)

    // The engine renders into the window created above; on failure only the
    // window is torn down and the cleanup below runs.

    if (!Init3DEngine(width, height, 32, g_bFS, (intptr_t)g_Window->m_hWnd, true, 256)) {
        MessageBoxA(g_Window->m_hWnd, "Can not initialize 3D engine", "Error", MB_OK);
        delete g_Window;
    } else {
        if (g_MainCfg.GetPrivateProfileYesNo("VIDEO", "Synchronized", false))
            SetSwapInterval(1);
        WSADATA wsa;
        WSAStartup(2, &wsa); MOD_AFTER_DEVICE(g_Window->m_hWnd)   // (modernization build: the real back-buffer size, the d3d9.dll check)
        g_GameInput.m_hWnd = g_Window->m_hWnd;
        // One frame is pumped before the game object exists (DoFrame skips it while
        // g_pGame is NULL); the game then runs until WM_QUIT.
        if (DoFrame()) {
            new (__FILE__, __LINE__) CGame(MOD_LAYOUT_W(width), MOD_LAYOUT_H(height), g_Window->m_hWnd);    // sets g_pGame (modernization build: the layout size)
            while (DoFrame()) {
                // (Idle()'s 2 = the device was reset: "RequestQuit" only sets the refresh flags, it does not quit.)
                // KRN-70 (B, FixDeviceResetRetry): 3 = Kernel gave up on a lost device that cannot be reset any more
                // (OTLENG_dx.CPP RecoverDevice): close the game the normal way (WM_CLOSE) and say why afterwards.
                // The original never gets 3 (a failed reset returned 0 and the game ran on without a picture).
                if (!g_pGame->TakeRestartRequest()) {
                    int r = g_pGame->Idle();
                    if (r == 2)
                        { RequestQuit(); SH3MOD_EV_DEVICE_RESET() }   // the mod API: SH3EV_DEVICE_RESET
                    else if (r == 3 && STAB_FIX(FixDeviceResetRetry) && g_Window) {
                        s_bDeviceGone = true;
                        PostMessageA(g_Window->m_hWnd, WM_CLOSE, 0, 0);
                    }
                }
                // Shift+F11 toggles the sequence capture
                sInput* input = sInput::Input;
                if (input->keys[VK_SHIFT] != 0.0f && input->keys[VK_F11] > input->prevKeys[VK_F11]) {
                    if (g_bRecord) {
                        g_bRecord = false;
                    } else {
                        if (MessageBoxA(NULL, "Do you want to start a sequence capture?", "Sequence capture",
                                        MB_OKCANCEL) == IDOK)
                            g_bRecord = true;
                        if (g_bRecord) {
                            ++s_sequenceNo;
                            frame = 0;
                        }
                    }
                }
                if (g_bRecord && (frame++ & 3) == 0) {
                    char name[256];
                    sprintf(name, "Sh3_Seq%03u_%06u.bmp", s_sequenceNo, frame >> 2);
                    SaveScreenshot(name);
                }
            }
        }
    }

    if (GetMultiplayerMaster())
        GetMultiplayerMaster()->ReleaseRemoteLobby();
    SH3MOD_SHUTDOWN()   // the mod API: SH3EV_SHUTDOWN, SH3Mod_Shutdown, the mods unloaded
    WSACleanup();
    SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, screenSaver, NULL, 0);
    s_stabScreenSaverOff = false;   // A3-G1-14: restored here, nothing left for the atexit handler
    if (s_bDeviceGone)      // KRN-70: after the window and the device are gone, so that the box is visible
        MessageBoxA(NULL, "The graphics device was lost and could not be restored, so the game was closed.\n"
                    "Progress since the last save is lost.", "Silent Hunter III", MB_OK | MB_ICONEXCLAMATION);
    delete actLoader;
    if (mutex)
        CloseHandle(mutex);
    return 0;
}


// The engine's message hook is silenced (folded by /OPT:ICF with other empty functions).
static void IgnoreMessage(char*)
{
}
