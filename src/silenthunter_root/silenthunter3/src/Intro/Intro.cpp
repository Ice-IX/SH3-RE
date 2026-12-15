// Intro.cpp - Intro.dll, first object (0x10001000-0x10001049; name not attested): the DLL entry
// point and the export PlayIntro.  The player itself is Windowless.cpp (the DirectX 9 SDK sample
// VMR9\Windowless, cut down; re/archive/docs/intro.md).
#include "Windowless_pch.h"         // dshow.h, stdio.h, tchar.h, atlbase.h, d3d9.h, vmr9.h (/Yu)
#include "Intro.h"
#include "windowless.h"

// FUNCTION: INTRO 0x10001000
BOOL APIENTRY DllMain(HANDLE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
    return TRUE;
}

// Plays the logo movie, then the intro movie, into the game's window (hWnd), with the mouse
// cursor hidden.  Each movie ends at its end or when the player presses ESC / SPACE or clicks
// (Windowless.cpp WndMainProc).  The result of the two plays is not looked at: always 0.
// FUNCTION: INTRO 0x10001010
INTRO_API long PlayIntro(char *movie, char *movie2, HINSTANCE hInstance, HWND hWnd)
{
    ShowCursor(FALSE);
    PlayIntroMovie(movie, hInstance, hWnd);
    PlayIntroMovie(movie2, hInstance, hWnd);
    ShowCursor(TRUE);
    return 0;
}
