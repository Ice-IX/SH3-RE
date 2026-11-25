// windowless.h - Intro.dll's movie player (Windowless.cpp): declarations.  The player is the
// DirectX 9 SDK sample VMR9\Windowless cut down for the game (re/docs/intro.md); names follow
// the sample.
#ifndef INTRO_WINDOWLESS_H
#define INTRO_WINDOWLESS_H

#if _MSC_VER > 1000
#pragma once
#endif

#include <windows.h>

// Plays one movie file into the game window hWnd (subclassed while it plays) and returns when
// the movie has ended or the player stopped it: 0 = played (or the VMR9 is not available),
// -1 = no file name, COM failed or the movie could not be played.  hInstance is not used.
long PlayIntroMovie(char *szFile, HINSTANCE hInstance, HWND hWnd);

#ifdef __cplusplus
struct IBaseFilter;
#endif

//
// Function prototypes (the sample's set, less the menu / dialog / title helpers it lost)
//
HRESULT InitVideoWindow(int nMultiplier, int nDivider);
HRESULT HandleGraphEvent(void);
HRESULT PlayMovieInWindow(LPTSTR szFile);

BOOL GetFrameStepInterface(void);

void MoveVideoWindow(void);
void CheckVisibility(void);
void CloseInterfaces(void);
void CloseClip(void);
void OnPaint(HWND hwnd);
void Msg(TCHAR *szFormat, ...);

HRESULT AddGraphToRot(IUnknown *pUnkGraph, DWORD *pdwRegister);
void RemoveGraphFromRot(DWORD pdwRegister);

HRESULT InitializeWindowlessVMR(IBaseFilter **ppVmr9);

//
// Constants
//
#define VOLUME_FULL     0L
#define VOLUME_SILENCE  -10000L

#define WM_GRAPHNOTIFY  WM_USER+13

enum PLAYSTATE {Stopped, Paused, Running, Init};

//
// Macros
//
#define SAFE_RELEASE(x) { if (x) x->Release(); x = NULL; }

// The sample's JIF / LIF showed a message box (Msg) on a failure; here they only return.
#define JIF(x) if (FAILED(hr=(x))) {return hr;}
#define LIF(x) if (FAILED(hr=(x))) {}

#endif // INTRO_WINDOWLESS_H
