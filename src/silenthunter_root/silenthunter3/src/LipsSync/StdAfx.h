// StdAfx.h - precompiled header of LipsSync.act (StdAfx.cpp: /YcStdAfx.h; LipsSync.cpp uses it).
//
// Evidence (docs/lipssync.md):
//  * std::logic_error::what (0x10002566) and LipsSync::Action call the imported
//    basic_string::c_str instead of inlining it, as in StateMachineCtl.act and Utils.dll's
//    InitManager.cpp: the STL comes from a precompiled header (/Yu);
//  * LipsSyncClass's constructor and LipsSync::Load are compiled after the PCH's std exception
//    members and the first template instances (0x100025d2, 0x10002788), while CPhrase and
//    LipsSyncMngClass stay in place: the controller's header (LipsSyncCtl.h) is part of the PCH,
//    its inline functions get their IL at the end of the TU, and their users are deferred.  The
//    engine operators are not in it (CPhrase, ??_GLipsSyncMngClass would be deferred too):
//    LipsSync.cpp includes EngOperators.h after it.
//  * the map/list head-node _Buynode() is one end sweep late (after the list's _Insert and the
//    tree's erase, 0x10002b6b/0x10002fcd): placement operator new (<new>, a PCH inline) has its
//    IL after both _Construct<_Nodeptr> instances (cl-emission-order.md "Head-node _Buynode()").
//
// FITTED: the include list below is a fit, not evidence.  Where c1xx merges a PCH inline among
// the end-of-TU template instances depends on the memory use of the whole PCH and TU.  The
// head node is late only with many non-template inline functions ahead of <new>; <fvec.h> (the
// SSE vector classes, ~300 inlines) is the one VC7.1 header that gives that here (re/tools/
// ls_relsearch.py: placement new IL#30 -> #181, after _Construct #168/#177; residue 13,963 ->
// 13,264).  Its contents and position (anywhere before <map>) are not attested.  <windows.h>,
// <math.h> and Kernel.h are the usual PCH contents of the other reconstructed DLLs (Utils).
// sh3match compiles the TUs without the PCH (what stays a DIFF there).
#include <windows.h>
#include <math.h>
#define KERNEL_DEFER_OPERATORS      // LipsSync.cpp includes EngOperators.h itself
#include "../Kernel/Kernel.h"
#include "LipsSync.h"
#include <fvec.h>                   // FITTED (see above)
#include <map>
#include <list>
#include <string>
#include "LipsSyncCtl.h"
