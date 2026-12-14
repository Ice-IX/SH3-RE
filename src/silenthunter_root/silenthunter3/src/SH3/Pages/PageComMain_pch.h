// PageComMain_pch.h -- PageComMain.cpp's own precompiled header (/YcPageComMain_pch.h, Pages/PageComMain_pch.cpp;
// SH3/build.json "tu_options" "Pages/PageComMain.cpp" "pch").
//
// The original PageComMain.obj was a /Yu object with ATL inside the precompiled header: sh3.exe has none of the
// selectany objects (_AtlWinModule, _strthunks) and their imports that a TU including ATL itself emits.  Which headers
// the original precompiled besides ATL is unknown.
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
