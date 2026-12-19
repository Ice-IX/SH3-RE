// test_fixa_mod_display.cpp -- round 2 slice fix_a, mod rows Display.WindowMode.* / Display.RefreshRate / UIFilter /
// menu_<W>_<H>.ini selection: Modernization.cpp's decision logic (the real TU and ModCalc.cpp included, MOD_ENABLED),
// without a Direct3D device or a window.
//  * Mod_ReadVideoConfig with a communitypatches.ini [Display] written next to this test's exe (where
//    ReadDisplaySection looks, as next to sh3.exe): the size handed to the window / Init3DEngine, the fullscreen flag
//    and the resolved mode for Windowed, Fullscreen (the desktop's own size: a mode every display lists), Borderless
//    at the desktop size (no mode switch) and at another size (bdMode set when the display lists it, else the
//    desktop size), Auto (the game's own FullScreen flag), a RefreshRate no display offers (7 Hz: dropped to 0), no
//    file (1.4b: nothing changed), a sequence capture (record: nothing read);
//  * Mod_UiTexFlags (UIFilter): MatFlag 8 only with a scaled layout, started, a menu / loading page active and Linear;
//  * Mod_MenuIniFallback (menu_<W>_<H>.ini): a missing file with a scaled layout at another size than 1024 x 768
//    becomes data/menu/menu_1024_768.ini with the size 1024 x 768 kept for Mod_MenuIniW / H; an existing file, the
//    vanilla size or no layout keep the path.
// The display itself is the machine's: the checks hold for any desktop (EnumDisplaySettings answers).
// LINK:
// INCLUDE: Modernization SH3 Menubase MessageNet ../../lib/include
#define MOD_ENABLED
#pragma comment(lib, "user32.lib")     // (EnumDisplaySettingsA, the real display)
#include "../../silenthunter_root/silenthunter3/src/Modernization/ModCalc.cpp"
#include "../../silenthunter_root/silenthunter3/src/Modernization/Modernization.cpp"
#include <stdio.h>

// STUBS BEGIN (build/fixa/krn/gen_stubs.py: the symbols the included TU refers to outside what the test reaches, bound to a zero block, never called)
extern "C" char fx_stub_block[0x10000] = { 0 };
extern "C" void *fx_stub_imp = fx_stub_block;
#pragma comment(linker, "/alternatename:?Create@CWindow@@QAEXIII_N@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:?SetCursorClientPos@CGameInput@@QAEXHH@Z=_fx_stub_block")
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_fx_stub_imp")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_fx_stub_imp")
#pragma comment(linker, "/alternatename:__imp_?GetViewport@@YAXAAH0@Z=_fx_stub_imp")
#pragma comment(linker, "/alternatename:__imp_?Input@sInput@@2PAU1@A=_fx_stub_imp")
#pragma comment(linker, "/alternatename:__imp_?Pick@sCamera@@QAEPAUsObject@@HHPAHPAY02M1P6A_NPAU2@@Z@Z=_fx_stub_imp")
#pragma comment(linker, "/alternatename:__imp_?SetParameters@sCamera@@QAEXMMMMMMMMMM@Z=_fx_stub_imp")
// STUBS END

static int s_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

static char s_ini[MAX_PATH];

static void Ini(const char *body)
{
    memset(&g, 0, sizeof g);
    g.vlast = -1;
    if (!body) {
        DeleteFileA(s_ini);
        return;
    }
    FILE *f = fopen(s_ini, "wb");
    fprintf(f, "[Display]\r\n%s", body);
    fclose(f);
}

static bool Listed(int w, int h)
{
    DEVMODEA dm;
    for (DWORD i = 0; memset(&dm, 0, sizeof dm), dm.dmSize = sizeof dm, EnumDisplaySettingsA(NULL, i, &dm); i++)
        if ((int)dm.dmPelsWidth == w && (int)dm.dmPelsHeight == h && dm.dmBitsPerPel == 32)
            return true;
    return false;
}

int main()
{
    DWORD n = GetModuleFileNameA(NULL, s_ini, MAX_PATH);
    while (n && s_ini[n - 1] != '\\')
        n--;
    strcpy(s_ini + n, "communitypatches.ini");
    DEVMODEA cur;
    memset(&cur, 0, sizeof cur);
    cur.dmSize = sizeof cur;
    EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &cur);
    int dw = (int)cur.dmPelsWidth, dh = (int)cur.dmPelsHeight;
    // the desktop size as a listed 32-bit mode (a resized VM window, for one, is not): the fullscreen checks
    // at the desktop size need it, else Mod_ReadVideoConfig rightly falls back
    bool deskListed = false;
    {
        DEVMODEA m;
        memset(&m, 0, sizeof m);
        m.dmSize = sizeof m;
        for (DWORD i = 0; !deskListed && EnumDisplaySettingsA(NULL, i, &m); i++)
            deskListed = (int)m.dmPelsWidth == dw && (int)m.dmPelsHeight == dh && m.dmBitsPerPel == 32;
        if (!deskListed)
            printf("note: the desktop size %dx%d is not a listed display mode: the fullscreen checks at it are skipped\n", dw, dh);
    }
    char body[512];
    unsigned w, h;
    bool fs;

    // no file: 1.4b, nothing changed
    Ini(0);
    w = 1024, h = 768, fs = true;
    Mod_ReadVideoConfig(w, h, fs, false);
    CHECK(w == 1024 && h == 768 && fs && !g.configured);
    // Windowed 800 x 600
    Ini("Width=800\r\nHeight=600\r\nWindowMode=Windowed\r\nUILayoutSize=1024,768\r\n");
    w = 1024, h = 768, fs = true;
    Mod_ReadVideoConfig(w, h, fs, false);
    CHECK(g.configured && g.mode == kWindowWindowed && w == 800 && h == 600 && !fs && !g.bdMode);
    // a sequence capture: nothing read
    Ini("Width=800\r\nHeight=600\r\nWindowMode=Windowed\r\n");
    w = 640, h = 480, fs = false;
    Mod_ReadVideoConfig(w, h, fs, true);
    CHECK(w == 640 && h == 480 && !g.configured);
    // Fullscreen at the desktop size
    sprintf(body, "Width=%d\r\nHeight=%d\r\nWindowMode=Fullscreen\r\n", dw, dh);
    Ini(body);
    fs = false;
    Mod_ReadVideoConfig(w, h, fs, false);
    CHECK(!deskListed || (g.mode == kWindowFullscreen && fs && (int)w == dw && (int)h == dh));
    // Fullscreen with a refresh rate no display offers: dropped
    sprintf(body, "Width=%d\r\nHeight=%d\r\nWindowMode=Fullscreen\r\nRefreshRate=7\r\n", dw, dh);
    Ini(body);
    Mod_ReadVideoConfig(w, h, fs, false);
    CHECK(!deskListed || (fs && g.cfg.refreshRate == 0 && (int)w == dw));
    // Borderless at the desktop size: no mode switch
    sprintf(body, "Width=%d\r\nHeight=%d\r\nWindowMode=Borderless\r\n", dw, dh);
    Ini(body);
    fs = true;
    Mod_ReadVideoConfig(w, h, fs, false);
    CHECK(g.mode == kWindowBorderless && !fs && !g.bdMode && (int)w == dw && (int)h == dh);
    // Borderless at another size: the mode switch when the display lists it, else the desktop
    int bw = dw == 800 ? 640 : 800, bh = dw == 800 ? 480 : 600;
    sprintf(body, "Width=%d\r\nHeight=%d\r\nWindowMode=Borderless\r\n", bw, bh);
    Ini(body);
    Mod_ReadVideoConfig(w, h, fs, false);
    if (Listed(bw, bh))
        CHECK(g.bdMode && (int)w == bw && (int)h == bh);
    else
        CHECK(!g.bdMode && (int)w == dw && (int)h == dh);
    CHECK(!fs);
    // Auto: the game's FullScreen flag decides
    Ini("Width=800\r\nHeight=600\r\nWindowMode=Auto\r\n");
    fs = false;
    Mod_ReadVideoConfig(w, h, fs, false);
    CHECK(g.mode == kWindowWindowed && !fs);
    sprintf(body, "Width=%d\r\nHeight=%d\r\nWindowMode=Auto\r\n", dw, dh);
    Ini(body);
    fs = true;
    Mod_ReadVideoConfig(w, h, fs, false);
    CHECK(g.mode == kWindowFullscreen && fs);

    // UIFilter -> Mod_UiTexFlags
    Ini("Width=800\r\nHeight=600\r\nWindowMode=Windowed\r\nUIFilter=Linear\r\n");
    Mod_ReadVideoConfig(w, h, fs, false);
    CHECK(Mod_UiTexFlags(1) == 1);              // not started
    g.started = true;
    CHECK(Mod_UiTexFlags(1) == 1);              // no scaled page active
    g.menu.active = true;
    CHECK(Mod_UiTexFlags(1) == (1 | kTexLinear));
    g.legacyWrapper = true;
    CHECK(Mod_UiTexFlags(1) == 1);              // a resizing d3d9.dll: 1.4b
    Ini("Width=800\r\nHeight=600\r\nWindowMode=Windowed\r\nUIFilter=Point\r\nEventCameraLayoutSize=Auto\r\n");
    Mod_ReadVideoConfig(w, h, fs, false);
    g.started = true;
    g.load.active = true;
    CHECK(Mod_UiTexFlags(1) == 1);

    // menu_<W>_<H>.ini selection
    CreateDirectoryA("data", 0);
    CreateDirectoryA("data\\menu", 0);
    FILE *f = fopen("data/menu/menu_800_600.ini", "wb");
    fclose(f);
    char path[260];
    int len = sprintf(path, "data/menu/menu_%d_%d.ini", 1280, 720);
    CHECK(Mod_MenuIniFallback(path, 1280, 720, len) == (int)strlen("data/menu/menu_1024_768.ini"));
    CHECK(!strcmp(path, "data/menu/menu_1024_768.ini") && Mod_MenuIniW(5) == 1024.0f && Mod_MenuIniH(5) == 768.0f);
    len = sprintf(path, "data/menu/menu_%d_%d.ini", 800, 600);
    CHECK(Mod_MenuIniFallback(path, 800, 600, len) == len && !strcmp(path, "data/menu/menu_800_600.ini"));
    CHECK(Mod_MenuIniW(5) == 800.0f && Mod_MenuIniH(5) == 600.0f);
    len = sprintf(path, "data/menu/menu_%d_%d.ini", 1024, 768);     // (vanilla: not checked for existence)
    CHECK(Mod_MenuIniFallback(path, 1024, 768, len) == len && !strcmp(path, "data/menu/menu_1024_768.ini"));
    CHECK(Mod_MenuIniFallback(0, 1280, 720, 7) == 7);
    Ini(0);                                     // no layout: the path kept
    len = sprintf(path, "data/menu/menu_%d_%d.ini", 1280, 720);
    CHECK(Mod_MenuIniFallback(path, 1280, 720, len) == len && !strcmp(path, "data/menu/menu_1280_720.ini"));
    CHECK(Mod_MenuIniW(5) == 5.0f);
    printf("test_fixa_mod_display: %d failure(s)\n", s_fail);
    return s_fail != 0;
}
