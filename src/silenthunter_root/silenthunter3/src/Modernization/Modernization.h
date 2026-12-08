// Modernization.h -- native resolution and automatic UI scaling in sh3.exe (branch SH3-Premodernization;
// docs/modernization/RESOLUTION_DESIGN.md, user guide docs/modernization/RESOLUTION.md).
//
// Only the modernization build (re/tools/build_cp.py --mode mod / cp+mod) defines MOD_ENABLED.  A host TU
// includes this header only under `#ifdef MOD_ENABLED` and defines the vanilla forms of the MOD_* macros it
// uses in its `#else` branch: each vanilla form expands to exactly the original tokens (or to nothing), so
// the byte-identical build is unchanged (the "#include trap": an include alone takes a $L label number).
// The hooks are macros on existing lines because many of the host TUs pass __LINE__ to the allocator.
//
// The settings are communitypatches.ini [Display] (next to sh3.exe).  Every entry point is safe to call
// before they are read (it then does what vanilla does), NULL-checks its pointers, and does nothing while
// a transform is the identity.  Without the file every hook takes sh3.exe 1.4b's path.
#ifndef MODERNIZATION_H
#define MODERNIZATION_H

#include <windows.h>

struct sCamera;
struct sObject;
class CWindow;

// ---- WinMain (SH3/Main.cpp)
void Mod_ReadVideoConfig(unsigned& width, unsigned& height, bool& fullscreen, bool record);
void Mod_CreateWindow(CWindow* window, unsigned width, unsigned height, bool fullscreen);
void Mod_AfterDevice(HWND hWnd);                                    // reads the real back-buffer size
unsigned Mod_GameWidth(unsigned width);                             // CGame's m_width / m_height: the
unsigned Mod_GameHeight(unsigned height);                           //   UI layout size L
// ---- input (SH3/input.cpp, menubase.cpp)
void Mod_MouseToLayout(int& x, int& y);                             // back-buffer pixels -> L
void Mod_SetCursorLayout(int x, int y);                             // MenuItem::SetFocus' cursor warp
// ---- menus (SH3/Game.cpp, menubase, Pages, game/font.cpp)
// menu_<W>_<H>.ini (sprintf'ed by the host, which keeps its own format string), else menu_1024_768.ini
int Mod_MenuIniFallback(char* path, unsigned width, unsigned height, int length);
float Mod_MenuIniW(float vanilla);      // the loaded menu file's nominal size (the event camera's divisor)
float Mod_MenuIniH(float vanilla);
void Mod_MenuBegin(void* cam);
void Mod_MenuEnd(void* cam);
void Mod_UiApply(void* cam);            // the UI mapping on the menu camera (inside the menu pass)
void Mod_UiForce(void* cam);            // the loading-screen mapping on a loading page's own 2D camera
void Mod_UiRelease(void* cam);          // a loading page's destructor: its camera is no loading camera any more
void Mod_UiNative(void* cam);           // back to the engine's own pixel mapping
void Mod_UiSuspend(void* cam);          // the engine's mapping until Mod_UiResume (render targets, screen-
void Mod_UiResume(void* cam);           //   pixel drawing), then the UI mapping again
// the height the loading route (media.cfg Path, y down) is flipped with: the UI layout height (ModCalc.h
// LoadingPathToScreen: GWX's routes are authored for its 1080-high wrapper screen)
float Mod_LoadingPathHeight(void* cam, float vanilla);
int Mod_UiSpanX(void* cam, int vanilla);        // a page's 2D viewport width / height: L in the UI mapping
int Mod_UiSpanY(void* cam, int vanilla);
// the layout width / height for a page's 1024 / 768 literal (menus: UILayoutSize; loading screens:
// LoadingLayoutSize).  The literal stays an argument (the vanilla value when nothing is configured).
float Mod_LayoutW(float vanilla);
float Mod_LayoutH(float vanilla);
float Mod_LoadingW(float vanilla);
float Mod_LoadingH(float vanilla);
void Mod_LayoutViewport(int& w, int& h);        // GetViewport for UI layout code: L
unsigned Mod_UiTexFlags(unsigned flags);        // a UI texture's MatFlags: + linear filtering when scaled
// ---- 3D views (game/scene.cpp, game/SunHalo.cpp, Menu/PeriscopeView.cpp, Pages)
float Mod_SunHaloBrightness();          // SunHaloBrightness; 1 when nothing is configured
void Mod_SceneSetParameters(sCamera* cam, float l, float t, float r, float b, float zFar, float zNear,
                            float sx, float sy, float ox, float oy);
float Mod_RenderTargetAspect();
void Mod_SceneEnd(sCamera* cam);
void Mod_ViewEnterLayout(void* cam);    // inside a camera-viewport bracket: the view in layout pixels
sObject* Mod_CameraPick(sCamera* cam, int x, int y, bool (__cdecl* filter)(sObject*));

// ---- the hook macros (MOD forms; each host's #else defines the vanilla forms)
#define MOD_VIDEO_CONFIG(w, h, fs, rec)         Mod_ReadVideoConfig(w, h, fs, rec);
#define MOD_CREATE_WINDOW(win, w, h, fs)        Mod_CreateWindow(win, w, h, fs)
#define MOD_AFTER_DEVICE(hwnd)                  Mod_AfterDevice(hwnd);
#define MOD_LAYOUT_W(w)                         Mod_GameWidth(w)
#define MOD_LAYOUT_H(h)                         Mod_GameHeight(h)
#define MOD_MOUSE_TO_LAYOUT(x, y)               Mod_MouseToLayout(x, y);
#define MOD_FOCUS_CURSOR(x, y)                  Mod_SetCursorLayout(x, y)
#define MOD_MENU_INI_PATH(path, w, h)           Mod_MenuIniFallback(path, w, h, sprintf(path, "data/menu/menu_%d_%d.ini", w, h))
#define MOD_MENU_BEGIN(cam)                     Mod_MenuBegin(cam);
#define MOD_MENU_CURSOR(cam)                    Mod_UiApply(cam);
#define MOD_MENU_END(cam)                       Mod_MenuEnd(cam);
#define MOD_UI_APPLY(cam)                       Mod_UiApply(cam),
#define MOD_UI_REAPPLY(cam)                     Mod_UiResume(cam);
#define MOD_UI_FORCE(cam)                       Mod_UiForce(cam);
#define MOD_UI_RELEASE(cam)                     Mod_UiRelease(cam);
#define MOD_UI_NATIVE(cam)                      Mod_UiSuspend(cam);
#define MOD_LOAD_PATH_H(cam, v)                 Mod_LoadingPathHeight(cam, v)
#define MOD_UI_SPAN_X(cam, v)                   Mod_UiSpanX(cam, v)
#define MOD_UI_SPAN_Y(cam, v)                   Mod_UiSpanY(cam, v)
#define MOD_UI_VIEWPORT(w, h)                   Mod_LayoutViewport(w, h)
#define MOD_UI_TEXFLAGS(f)                      Mod_UiTexFlags(f)
#define MOD_MENUINI_W(v)                        Mod_MenuIniW(v)
#define MOD_MENUINI_H(v)                        Mod_MenuIniH(v)
#define MOD_LW(v)                               Mod_LayoutW(v)
#define MOD_LH(v)                               Mod_LayoutH(v)
#define MOD_LOAD_W(v)                           Mod_LoadingW(v)
#define MOD_LOAD_H(v)                           Mod_LoadingH(v)
#define MOD_CAM_SETPARAMS(cam, a, b, c, d, e, f, g, h, i, j)   Mod_SceneSetParameters(&cam, a, b, c, d, e, f, g, h, i, j)
#define MOD_RT_ASPECT(a)                        ((a) * Mod_RenderTargetAspect())
#define MOD_SCENE_END(cam)                      Mod_SceneEnd(cam);
#define MOD_SUN_HALO(pixels)                    ((pixels) * Mod_SunHaloBrightness())
#define MOD_VIEW_ENTER_LAYOUT(cam)              Mod_ViewEnterLayout(cam);
#define MOD_CAM_PICK(cam, x, y, f)              Mod_CameraPick(cam, x, y, f)

#endif
