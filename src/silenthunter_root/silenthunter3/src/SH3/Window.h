// Window.h -- the game's top-level Win32 window and display-mode handling.
// Class name reconstructed.  sh3.exe (Window.cpp).  WinMain creates the window before the 3D
// engine starts; the engine then renders into m_hWnd.  Windowed mode is centred on the
// desktop and clipped to its size; full screen changes the display mode, and the destructor
// restores the desktop mode found at start-up.
#pragma once

#include <windows.h>

class CWindow {
public:
    CWindow(HINSTANCE instance, WNDPROC wndProc, const char* title, const char* className);
    ~CWindow();
    // (Re)creates the window; switches the display mode for full screen.
    void Create(unsigned width, unsigned height, unsigned bpp, bool fullscreen);

    WNDCLASSA m_class;          // +0x00
    unsigned m_desktopWidth;    // +0x28  display mode found at start-up
    unsigned m_desktopHeight;   // +0x2c
    unsigned m_desktopBpp;      // +0x30
    DEVMODEA m_mode;            // +0x34  current display mode
    HINSTANCE m_instance;       // +0xd0
    HWND m_hWnd;                // +0xd4
    const char* m_title;        // +0xd8
    bool m_fullscreen;          // +0xdc
};
