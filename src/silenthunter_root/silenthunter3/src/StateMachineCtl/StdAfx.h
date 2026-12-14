// StdAfx.h - precompiled header of StateMachineCtl.act (StdAfx.cpp: /YcStdAfx.h).
//
// Evidence (docs/statemachinectl.md): std::logic_error::what (0x10001290) calls the imported
// basic_string::c_str instead of inlining it, as in Utils.dll's InitManager.cpp (docs/utils.md):
// <stdexcept> comes from a precompiled header (/Yu).
//
// The contents of the original header are not attested (<fvec.h> is not used by the code).
#include <fvec.h>
#include <map>
#include <string>
