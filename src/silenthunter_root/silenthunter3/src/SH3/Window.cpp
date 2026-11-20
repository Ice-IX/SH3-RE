// Window.cpp -- the game's top-level Win32 window and display-mode handling (sh3.exe).
// TU name reconstructed (no __FILE__ reference survives); see TU_MAP.md.
#include <stdio.h>
#include "Window.h"

// FUNCTION: SH3 0x00402530
CWindow::CWindow(HINSTANCE instance, WNDPROC wndProc, const char* title, const char* className)
{
    m_class.style = CS_OWNDC | CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
    m_class.lpfnWndProc = wndProc;
    m_class.cbClsExtra = 0;
    m_class.cbWndExtra = 0;
    m_class.hInstance = instance;
    m_class.hIcon = NULL;
    m_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    m_class.hbrBackground = NULL;
    m_class.lpszMenuName = NULL;
    m_class.lpszClassName = className ? className : title;
    m_instance = instance;
    m_title = title;
    m_hWnd = NULL;
    memset(&m_mode, 0, sizeof(m_mode));
    m_mode.dmSize = sizeof(m_mode);
    m_mode.dmFields = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT;
    EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &m_mode);
    m_desktopWidth = m_mode.dmPelsWidth;
    m_desktopHeight = m_mode.dmPelsHeight;
    m_desktopBpp = m_mode.dmBitsPerPel;
    m_fullscreen = false;
}

// FUNCTION: SH3 0x004025e0
CWindow::~CWindow()
{
    if (m_hWnd)
        DestroyWindow(m_hWnd);
    UnregisterClassA(m_class.lpszClassName, m_instance);
    if (m_mode.dmPelsWidth != m_desktopWidth || m_mode.dmPelsHeight != m_desktopHeight ||
        m_mode.dmBitsPerPel != m_desktopBpp) {
        m_mode.dmPelsWidth = m_desktopWidth;
        m_mode.dmPelsHeight = m_desktopHeight;
        m_mode.dmBitsPerPel = m_desktopBpp;
        ChangeDisplaySettingsA(&m_mode, 0);
    }
}

// FUNCTION: SH3 0x00402650
void CWindow::Create(unsigned width, unsigned height, unsigned bpp, bool fullscreen)
{
    if (m_hWnd)
        DestroyWindow(m_hWnd);
    m_hWnd = NULL;

    if (!fullscreen) {
        if (width > m_desktopWidth)
            width = m_desktopWidth;
        if (height > m_desktopHeight)
            height = m_desktopHeight;
    }
    // Entering full screen sets the requested mode; leaving it restores the desktop's.
    if ((fullscreen &&
         (m_mode.dmPelsWidth != width || m_mode.dmPelsHeight != height || m_mode.dmBitsPerPel != bpp)) ||
        (!fullscreen && m_fullscreen &&
         (m_mode.dmPelsWidth != m_desktopWidth || m_mode.dmPelsHeight != m_desktopHeight ||
          m_mode.dmBitsPerPel != m_desktopBpp)) ||
        m_mode.dmBitsPerPel != bpp) {
        DEVMODEA saved = m_mode;
        m_mode.dmPelsWidth = fullscreen ? width : m_desktopWidth;
        m_mode.dmPelsHeight = fullscreen ? height : m_desktopHeight;
        m_mode.dmBitsPerPel = bpp;
        if (ChangeDisplaySettingsA(&m_mode, fullscreen ? CDS_FULLSCREEN : 0) != DISP_CHANGE_SUCCESSFUL) {
            m_mode = saved;
            return;
        }
        m_fullscreen = fullscreen;
    }

    UnregisterClassA(m_class.lpszClassName, m_instance);
    RegisterClassA(&m_class);
    if (fullscreen) {
        char caption[128];
        sprintf(caption, "%s", m_title);
        m_hWnd = CreateWindowExA(WS_EX_APPWINDOW, m_class.lpszClassName, caption, WS_POPUP | WS_VISIBLE,
                                 0, 0, width, height, NULL, NULL, m_instance, NULL);
    } else {
        char caption[128];
        sprintf(caption, "%s - %u x %u", m_title, width, height);
        RECT rc;
        rc.left = (m_desktopWidth - width) >> 1;
        rc.top = (m_desktopHeight - height) >> 1;
        rc.right = rc.left + width;
        rc.bottom = rc.top + height;
        AdjustWindowRectEx(&rc, WS_CAPTION | WS_VISIBLE, FALSE, WS_EX_APPWINDOW);
        m_hWnd = CreateWindowExA(WS_EX_APPWINDOW, m_class.lpszClassName, caption, WS_CAPTION | WS_VISIBLE,
                                 rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, NULL, NULL, m_instance,
                                 NULL);
    }
}
