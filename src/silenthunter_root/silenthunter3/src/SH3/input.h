// input.h -- sh3.exe's input layer: the .act plugin loader and the game's sInput.
// Class names are reconstructed (no symbols/RTTI survive for sh3.exe's own classes).
#pragma once

#include <windows.h>
#include "../Kernel/Kernel.h"
#include "../Utils/Utils.h"
#include "../FileManager/FileManager.h"
#include "../Intro/Intro.h"

// Community-patch hooks (branch SH3-Community-Patches, docs/community-patches/PLAN.md).  Only the
// community-patch build (re/archive/tools/build_cp.py) defines CP_ENABLED; without it the hooks expand to the
// vanilla code.
#ifdef CP_ENABLED
#include "../CommunityPatches/CommunityPatches.h"
#define CP_STARTUP(exeDir)  CP_STARTUP_IMPL(exeDir)       // WinMain: read communitypatches.ini
#define CP_LOAD_ACT(name)   CP_LOAD_ACT_IMPL(name)        // CActLoader: honour [General] SkipActs
#else
#define CP_STARTUP(exeDir)                                // (empty: not even a (void)0, which takes a $L label number)
#define CP_LOAD_ACT(name)   LoadLibraryA(name)
#endif

// audit3 A3-G1-10 / A3-G1-11 (input.cpp): the deferred key releases and the second click of a double click.
void StabInputFrameStart();         // DoFrame, after the prevKeys copy and before the message pump
void StabInputReset();              // the window lost or got the focus (the key tables were cleared)
void StabDoubleClickConsumed();     // a control took this frame's double click: no left press is made of it

// Loads every "*.act" plugin DLL found in the game directory (and its parent)
// and keeps the module handles.  Created by WinMain.
class CActLoader {
public:
    CActLoader();
    ~CActLoader();

    int m_count;            // number of modules
    HMODULE* m_modules;
};

// sh3.exe's implementation of the engine's sInput (global object in Main.cpp,
// published through sInput::Input).  Size 0x874.
class CGameInput : public sInput {
public:
    CGameInput();
    ~CGameInput()
    {
        if (m_captured)
            EnableMouse(false);
    }

    virtual bool EnableMouse(bool enable);           // capture the mouse (relative mode)
    virtual bool IsMouseEnabled();
    virtual void SetMouseSenzitivity(float x, float y);
    virtual bool ShowMouse(bool show, int x, int y);

    void GetClientCenter(int& x, int& y);
    void SetCursorClientPos(int x, int y);
    void SetKey(int key, float value);
    void Update(float dt);
    int GetChar();
    void PutChar(int c);

    int m_charBuf[16];      // +0x80c  WM_CHAR ring buffer
    int m_charHead;         // +0x84c  read index
    int m_charTail;         // +0x850  write index
    bool m_captured;        // +0x854  mouse captured (cursor hidden, deltas in keys[0xb0/0xb1])
    bool m_dragging;        // +0x855  left button held and moved more than 2 pixels
    float m_sensX;          // +0x858
    float m_sensY;          // +0x85c
    float m_wheel;          // +0x860  wheel input accumulated by the window procedure
    int m_pressX;           // +0x864  mouse position when the left button went down
    int m_pressY;           // +0x868
    HWND m_hWnd;            // +0x86c
    bool m_captureLocked;   // +0x870  capture requests are refused while set
    bool m_unused_871;  // +0x871  set to false by the ctor, never read (all modules)
    bool m_unused_872;  // +0x872  set to false by the ctor, never read
};
#if defined(_M_X64)
HMODULE ActLoadX64(const char *name);   // input.cpp: D3, x86 plugins are skipped with a log line
#endif
