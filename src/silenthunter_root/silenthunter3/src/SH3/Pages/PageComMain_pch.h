// PageComMain_pch.h -- PageComMain.cpp's own precompiled header (/YcPageComMain_pch.h, Pages/PageComMain_pch.cpp;
// SH3/build.json "tu_options" "Pages/PageComMain.cpp" "pch").
//
// Evidence that the original PageComMain.obj was a /Yu object with ATL inside the precompiled header
// (re/docs/sh3exe-link.md, fableL2 / fableL3):
//  * atlbase.h defines `__declspec(selectany) CAtlWinModule _AtlWinModule;` and cstringt.h the `_strthunks` table.  A TU
//    that includes them itself emits both with their initializer, CComCriticalSection's members and the string thunks,
//    i.e. 12 KERNEL32 / 4 USER32 imports that only discarded code references.  sh3.exe's import order allows none of them
//    (the IAT model moves 20 .. 270 slots with one such import added) and has no such initializer; a /Yu TU emits no
//    selectany object of its PCH.
//  * The object's own import order (memmove, _strnicmp, _strlwr, strtol, free, malloc; InterlockedExchange .. FindResourceExA,
//    WideCharToMultiByte) is sh3.exe's only in the /Yu compile.
//  * atlrx.h is in the PCH too: CAtlArray<INSTRUCTION>::GrowBuffer then precedes CAtlArray<void*>::GrowBuffer as in sh3.exe
//    (0x488b30 / 0x488bf0) without an explicit instantiation.
//
// FITTED (emission order only, re/docs/cl-emission-order.md "the PCH release point"): c1xx merges the PCH inlines the TU
// needs into the TU's functions by function count.  sh3.exe has the code-page thunks in front of the constructor, AtlThrow
// behind it and the two string-resource helpers behind ResetAlpha; that needs ATL at the head of the PCH, the count of
// <utility>'s functions in front of it, and menucontrols.h / Game.h on the TU side (PageComMain.cpp).  Which headers the
// original precompiled besides ATL is unknown.
#pragma once
#include <utility>
#include <atlbase.h>                // needs the IE SDK's shlwapi.h (build.json "includes")
#include <atlstr.h>
#if _MSC_VER < 1900               // ATL 14 (VS2022) has no atlrx.h: PageComMain.cpp uses ComAccountRules.h there
#include <atlrx.h>
#endif
#undef StrDup                       // shlwapi.h's macro; SimData exports a function of this name (SimExternalData.h)
#include "../../Kernel/Kernel.h"
#include "../../FileManager/FileManager.h"
