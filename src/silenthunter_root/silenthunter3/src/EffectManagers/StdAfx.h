// StdAfx.h - precompiled header of EffectManagers.act (StdAfx.cpp: /YcStdAfx.h).
//
// Evidence (docs/effectmanagers.md): std::logic_error::what (0x10001a20) calls the imported
// basic_string::c_str instead of inlining it, and the std exception classes' members come after
// the source functions, as in Utils.dll's InitManager.cpp (docs/utils.md): <stdexcept> comes from
// a precompiled header (/Yu).  sh3match compiles the TUs without the PCH.
#include <map>
#include <string>
