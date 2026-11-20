// StdAfx.h - precompiled header of StateMachineCtl.act (StdAfx.cpp: /YcStdAfx.h).
//
// Evidence (docs/statemachinectl.md):
//  * std::logic_error::what (0x10001290) calls the imported basic_string::c_str instead of
//    inlining it, and the std exception classes' members come after the source functions, as in
//    Utils.dll's InitManager.cpp (docs/utils.md): <stdexcept> comes from a precompiled header (/Yu);
//  * the std::map head-node _Buynode() is one end sweep late in both map users, after _Tree::_Insert
//    (FakeActionCtl 0x10001a00 after 0x100017f0, StateMachineWrapper 0x10004af0 after 0x10004960):
//    placement operator new (<new>, a PCH inline) has its IL after _Construct<_Nodeptr>
//    (cl-emission-order.md "Head-node _Buynode()").
//
// FITTED (2026-11-03): <fvec.h> before <map> is LipsSync.act's fit (docs/lipssync.md): the SSE
// vector classes' ~300 inline functions put placement new after the template instances (both
// heads late, the ~out_of_range ICF survivor right, residue 23,632 -> 22,986).  Its contents and
// position are not attested.  sh3match compiles the TUs without the PCH.
#include <fvec.h>                   // FITTED (see above)
#include <map>
#include <string>
