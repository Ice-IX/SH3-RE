// input.cpp -- .act plugin loading and the game's sInput implementation.
#define KERNEL_DEFER_OPERATORS  // no operator new(size) here (Game.cpp's copy is the one kept); delete: below PutChar
#include <windows.h>
#include <io.h>
#include <direct.h>
#include "input.h"
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP7)
#include "../CommunityPatches/CPStieblerCmd.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_INPUT_PUTCHAR(c)
#define CP_INPUT_MOUSE_SCALE(v)             v
#endif
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../Modernization/Modernization.h"
#else                                       // the byte-identical build: nothing (no include)
#define MOD_MOUSE_TO_LAYOUT(x, y)
#endif
#include "../Stability/Stability.h"
STAB_SWITCH(FixMediaKeyMouseLook, 1)    // SH3A-31
STAB_SWITCH(FixFastSecondClick, 0)      // A3-G1-10
STAB_SWITCH(FixOneFrameClick, 1)        // A3-G1-11
// A3-G1-11 (B, FixOneFrameClick): the window procedure stores key and button levels straight into keys[] and
// every consumer samples them once per frame, so a press and its release inside one message pump (a long frame)
// left no trace.  A key that went down in this pump keeps its level for the frame; its release is applied at the
// start of the next frame (StabInputFrameStart, after DoFrame's prevKeys copy).
// A3-G1-10 (B, FixFastSecondClick): the window class has CS_DBLCLKS, so the second press of a fast pair arrives as
// WM_LBUTTONDBLCLK, which only sets the double-click slot keys[6]: no left press, no click.  The double click is a
// designed gesture on some controls (crew slots of the barracks, the U-boat page's lists: message 0xaaaa0023; the
// arrows of a horizontal list take it as a click themselves), so the press is not added at once: when nothing
// took the double click during its frame (StabDoubleClickConsumed), it becomes a left press at the start of the
// next frame, released one frame later unless the button is still held.
static unsigned char s_stabDown[256];   // went down since the last frame start: its release waits one frame
static unsigned char s_stabUp[256];     // release to apply at the next frame start
static bool s_stabDblPending = false;   // an unconsumed WM_LBUTTONDBLCLK
static bool s_stabLeftHeld = false;     // the left button is physically down

void StabInputFrameStart()
{
    sInput* in = sInput::Input;
    if (!in)
        return;
    for (int k = 0; k < 256; k++) {
        if (s_stabUp[k]) {
            in->keys[k] = 0;
            s_stabUp[k] = 0;
        }
        s_stabDown[k] = 0;
    }
    if (s_stabDblPending) {
        s_stabDblPending = false;
        in->keys[VK_LBUTTON] = 1.0f;
        s_stabDown[VK_LBUTTON] = 1;
        if (!s_stabLeftHeld)
            s_stabUp[VK_LBUTTON] = 1;
    }
}

void StabInputReset()
{
    memset(s_stabDown, 0, sizeof(s_stabDown));
    memset(s_stabUp, 0, sizeof(s_stabUp));
    s_stabDblPending = false;
    s_stabLeftHeld = false;
}

void StabDoubleClickConsumed()
{
    s_stabDblPending = false;
}
#line 7
static const char* g_ActDirs[2] = { "", "../" };   // .act plugins are looked for in the game directory, then its parent
static char g_StartDir[256];   // 0x543b10, the first byte of sh3.exe's .bss.  The 8 bytes 0x543b08 in front of it are not a variable (fableL17; `double g_LoadTime` stood here): link starts a section group at the strictest alignment of its contributions, .data ends at 0x543b04 and SeaFFT.obj's .bss is 16-aligned (its movaps buffers), so the group starts at 0x543b10
KERNEL_API inline void* __cdecl operator new[](unsigned int size, char const* file, int line) { return EngAlloc(size, file, line); }   // Kernel exports it (??_U, absent from the IAT: inlined)
// FUNCTION: SH3 0x00401000
CActLoader::CActLoader()
{
    m_count = 0;
    IManagerInit::GetInitManager()->vf01(0xc7e74714);
    getcwd(g_StartDir, 256);
    for (unsigned i = 0; i < 2; i++) {
        if (*g_ActDirs[i]) chdir(g_ActDirs[i]);
        _finddata_t fd;
        intptr_t h = _findfirst("*.act", &fd);
        if (h != -1) {
            m_count = 1; top: while (_findnext(h, &fd) == 0) { m_count++; goto top; } m_modules = new(__FILE__, __LINE__) HMODULE[m_count];
            _findclose(h);
            h = _findfirst("*.act", &fd);
            int k = 0;
            do {
                m_modules[k++] = CP_LOAD_ACT(fd.name);   // LoadLibraryA (community-patch build: unless [General] SkipActs names it)
            } while (_findnext(h, &fd) == 0);
            _findclose(h);
        }
        if (*g_ActDirs[i]) chdir(g_StartDir);
    }
    IManagerInit::GetInitManager()->vf01(0x544533b4);
}
// What the loader does: every *.act file (a plain DLL; the plugins register their runtime
// classes from DllMain / static constructors) is loaded with LoadLibrary and stays loaded for
// the game's lifetime; nothing calls FreeLibrary.  The two vf01 calls around the scan (and the
// vf02 calls in the destructor) bracket it for the engine's init manager; the two hashes are
// ids whose meaning is not known.  Note (as in the original): m_count / m_modules are
// overwritten per directory, so with plugins in both directories the first array is lost.
// CActLoader ctor (EngAlloc's __LINE__ is 21, as in the original): two things make it match.
// * The array is allocated with `new(__FILE__, __LINE__) HMODULE[n]` (the inline operator new[]
//   above), not a direct EngAlloc call: the inlined operator changes cl's register allocation
//   (`this` in edi, _findfirst cached in ebp, i in ebx).
// * The counting loop is top-tested with a `goto` to a label in front of the `while`
//   (codegen-recipes.md item 6); a plain while/for is rotated.

// CGameInput: the game's sInput (keyboard / mouse state the engine and the plugins read
// through sInput::Input).  keys[] holds one float per virtual key (1.0 pressed, 0.0 not);
// some slots are synthetic: 5 = mouse wheel (+1 / -1 for one frame), 6 = left double click,
// 0xb0 / 0xb1 = mouse movement in x / y while the mouse is captured.
// FUNCTION: SH3 0x00401140
CGameInput::CGameInput()
{
    Init();
    m_sensX = m_sensY = 1.0f;
    m_captured = false;
    m_dragging = false;
    m_pressY = 0;
    m_pressX = 0;
    m_wheel = 0;
    m_captureLocked = false;
    m_871 = false;
    m_872 = false;
}

// FUNCTION: SH3 0x004011a0
bool CGameInput::IsMouseEnabled()
{
    return m_captured;
}

// FUNCTION: SH3 0x004011b0
void CGameInput::SetMouseSenzitivity(float x, float y)
{
    m_sensX = x;
    m_sensY = y;
}

// Centre of the window's client area (clipped to the screen), in screen coordinates.
// FUNCTION: SH3 0x004011d0
void CGameInput::GetClientCenter(int& x, int& y)
{
    RECT screen;
    screen.left = 0;
    screen.top = 0;
    screen.right = GetSystemMetrics(SM_CXSCREEN);
    screen.bottom = GetSystemMetrics(SM_CYSCREEN);
    RECT client;
    GetClientRect(m_hWnd, &client);
    ClientToScreen(m_hWnd, (POINT*)&client.left);
    ClientToScreen(m_hWnd, (POINT*)&client.right);
    IntersectRect(&client, &client, &screen);
    x = (client.left + client.right) >> 1;
    y = (client.top + client.bottom) >> 1;
}

// FUNCTION: SH3 0x00401270
void CGameInput::SetCursorClientPos(int x, int y)
{
    POINT pt;
    pt.x = x;
    pt.y = y;
    ClientToScreen(m_hWnd, &pt);
    SetCursorPos(pt.x, pt.y);
}

// FUNCTION: SH3 0x004012b0
bool CGameInput::ShowMouse(bool show, int x, int y)
{
    if (!show) {
        POINT pt;
        pt.x = x;
        pt.y = y;
        ShowCursor(FALSE);
        ClientToScreen(m_hWnd, &pt);
        SetCursorPos(pt.x, pt.y);
    } else {
        ShowCursor(show);
    }
    return show;
}

// Captures the mouse for mouse-look (cursor hidden, re-centred each frame; Update turns the
// offset from the centre into keys[0xb0] / keys[0xb1]).  Refused while m_captureLocked.
// FUNCTION: SH3 0x00401320
bool CGameInput::EnableMouse(bool capture)
{
    if (m_captureLocked) {
        m_captured = false;
        return false;
    }
    if (m_captured ^ capture) {
        m_captured = capture;
        ShowCursor(!capture);
        prevKeys[0xb0] = 0;
        keys[0xb0] = 0;
        prevKeys[0xb1] = 0;
        keys[0xb1] = 0;
        if (capture) {
            int x, y;
            GetClientCenter(x, y);
            SetCursorPos(x, y);
        }
    }
    return m_captured;
}

// FUNCTION: SH3 0x004013b0
void CGameInput::SetKey(int key, float value)
{
    // SH3A-31 (B, FixMediaKeyMouseLook): 0xb0 / 0xb1 are the synthetic mouse-look slots (Update), but also
    // VK_MEDIA_NEXT_TRACK / VK_MEDIA_PREV_TRACK, which Windows sends as WM_KEYDOWN / WM_KEYUP (MainWndProc is
    // the only caller): a media key turned the view right / down.  Ignored.
    if (STAB_FIX(FixMediaKeyMouseLook) && (key == 0xb0 || key == 0xb1))
        return;
    if ((unsigned int)key < 256) {   // A3-G1-10, A3-G1-11 (see the top of the file); nothing is marked with the switches off
        if (key == 6 && value != 0.0f) {
            s_stabLeftHeld = true;
            s_stabDblPending = STAB_FIX(FixFastSecondClick);
        } else if (key == VK_LBUTTON)
            s_stabLeftHeld = value != 0.0f;
        if (value != 0.0f) {
            if (STAB_FIX(FixOneFrameClick) && key != 6)
                s_stabDown[key] = 1;
            s_stabUp[key] = 0;
        } else if (s_stabDown[key]) {
            s_stabUp[key] = 1;
            return;
        }
    }
    keys[key] = value;
}

// Once per frame (DoFrame, while the game has the focus): Alt keys polled directly, wheel and
// double click latched for one frame, mouse position in viewport coordinates (y measured from
// the bottom), drag detection (more than 2 pixels with the left button down), and, while
// captured, the mouse-look deltas: pixels from the centre * sensitivity / (600 * dt).
// FUNCTION: SH3 0x004013d0
// (the stores through a pointer to keys keep the m_wheel load after `fstp keys[VK_RMENU]`)
void CGameInput::Update(float dt)
{
    float* k = keys;
    k[VK_LMENU] = (GetAsyncKeyState(VK_LMENU) & 0x8000) ? 1.0f : 0.0f;
    k[VK_RMENU] = (GetAsyncKeyState(VK_RMENU) & 0x8000) ? 1.0f : 0.0f;
    k[5] = m_wheel;
    m_wheel = 0;
    if (keys[VK_LBUTTON] > prevKeys[VK_LBUTTON]) {
        m_pressX = mouseX;
        m_pressY = mouseY;
    }
    if (prevKeys[6] != 0.0f)
        keys[6] = 0;
    prevKeys[6] = keys[6];

    POINT cursor;
    GetCursorPos(&cursor);
    POINT pt = cursor;
    ScreenToClient(m_hWnd, &pt);
    GetViewport(mouseX, mouseY);
    mouseX = pt.x;
    mouseY = mouseY - pt.y; MOD_MOUSE_TO_LAYOUT(mouseX, mouseY)   // (modernization build: in UI layout pixels)

    if (!m_captured) {
        if (keys[VK_LBUTTON] != 0.0f) {
            if (!m_dragging && (abs(m_pressX - mouseX) > 2 || abs(m_pressY - mouseY) > 2))
                m_dragging = true;
        } else {
            m_dragging = false;
        }
        return;
    }

    m_dragging = false;
    if (dt < 1e-6f)
        dt = 1e-6f;
    float scale = CP_INPUT_MOUSE_SCALE((1.0f / 600.0f)) / dt;   // (community-patch build: tycho.mouse_sensitivity)
    int cx, cy;
    GetClientCenter(cx, cy);
    int dx = cursor.x - cx;
    int dy = cursor.y - cy;
    keys[0xb0] = dx * m_sensX * scale;
    keys[0xb1] = dy * m_sensY * scale;
    SetCursorPos(cx, cy);
}

// The typed characters (WM_CHAR) are kept in a 16-entry ring buffer for the edit boxes.
// FUNCTION: SH3 0x004015e0
int CGameInput::GetChar()
{
    int head = m_charHead;
    if (head != m_charTail) {
        int c = m_charBuf[head];
        m_charHead = (head + 1) & 15;
        return c;
    }
    return 0;
}

// FUNCTION: SH3 0x00401610
void CGameInput::PutChar(int c)
{
    int next = (m_charTail + 1) & 15;
    if (next != m_charHead) {
        m_charBuf[m_charTail] = c; CP_INPUT_PUTCHAR(c)   // (community-patch build: Stiebler's Shift+M / Shift+N)
        m_charTail = next;
    }
}

// This TU's copy of the engine's inline operator delete is the one the linker kept; cl
// emitted it after PutChar, so it is defined here (KERNEL_DEFER_OPERATORS above).
// FUNCTION: SH3 0x00401640
inline void __cdecl operator delete(void* p) { EngFree(p); }

// FUNCTION: SH3 0x00401650
CActLoader::~CActLoader()
{
    IManagerInit::GetInitManager()->vf02(0x544533b4);
    if (m_count)
        EngFree(m_modules);
    IManagerInit::GetInitManager()->vf02(0xc7e74714);
}
