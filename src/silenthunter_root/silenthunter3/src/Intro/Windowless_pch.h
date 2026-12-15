// Windowless_pch.h - the system headers of the sample's windowless.cpp (in its order), the
// precompiled header of Intro.cpp and Windowless.cpp.  The sample's project builds with an
// automatic precompiled header (/YX); here as an explicit /Yc (Windowless_pch.cpp) / /Yu pair.
// Evidence (re/archive/docs/intro.md): Intro.dll's atlconv.h / atlcore.h helpers sit between PlayIntro and
// the player, i.e. in an object of their own linked there (the PCH object), and the player's header
// inlines (AtlW2AHelper, CComPtr's destructor) come out behind its in-place functions, as PCH
// inlines of a /Yu object do.
#ifndef INTRO_WINDOWLESS_PCH_H
#define INTRO_WINDOWLESS_PCH_H

#include <dshow.h>
#include <shellapi.h>
#include <commctrl.h>
#include <commdlg.h>
#include <stdio.h>
#include <tchar.h>
#include <atlbase.h>

#include <d3d9.h>
#include <vmr9.h>

#endif // INTRO_WINDOWLESS_PCH_H
