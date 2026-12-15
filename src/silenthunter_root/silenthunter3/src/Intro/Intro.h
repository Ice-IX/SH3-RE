// Intro.h - public interface of Intro.dll (plays the intro movies).
// Original header name unknown.  Imported by sh3.exe with __declspec(dllimport).
#ifndef INTRO_INTRO_H
#define INTRO_INTRO_H

#if _MSC_VER > 1000
#pragma once
#endif

#include <windows.h>

#ifdef INTRO_EXPORTS
#define INTRO_API __declspec(dllexport)
#else
#define INTRO_API __declspec(dllimport)
#endif

// Plays the startup movies into the game window before the 3D engine starts.  sh3.exe (Main.cpp)
// passes the logo movie and the intro movie (.wmv files under data\Movies\Intro); the return
// value is not used there.  Intro.dll's source is Intro.cpp / Windowless.cpp (re/archive/docs/intro.md).
INTRO_API long PlayIntro(char *movie, char *, HINSTANCE hInstance, HWND hWnd);

#endif // INTRO_INTRO_H
