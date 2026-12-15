// Windowless_pch.cpp - creates the precompiled header of Intro.cpp and Windowless.cpp
// (/YcWindowless_pch.h).  Its object is linked between Intro.obj and Windowless.obj: it is the first
// to define atlconv.h's code-page helpers (g_pfnGetThreadACP, 0x1000f040, refers to them) and
// atlcore.h's CComCriticalSection members (atls.lib's CAtlBaseModule constructor calls them), so
// Intro.dll has its copies of them (re/archive/docs/intro.md).  Its _AtlWinModule (selectany, with an
// associative initializer) is unreferenced and dropped by /OPT:REF.
#include "Windowless_pch.h"

// atlconv.h / atlcore.h helpers emitted by this object:
// FUNCTION: INTRO 0x10001050 ATL::_AtlGetThreadACPFake
// FUNCTION: INTRO 0x100010d0 ATL::_AtlGetThreadACPReal
// FUNCTION: INTRO 0x100010e0 ATL::_AtlGetThreadACPThunk
// FUNCTION: INTRO 0x10001150 ATL::CComCriticalSection::CComCriticalSection
// FUNCTION: INTRO 0x10001170 ATL::CComCriticalSection::Init
