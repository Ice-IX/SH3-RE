// StdAfx.h - precompiled header of Utils.dll (StdAfx.cpp: /YcStdAfx.h).
//
// Evidence (docs/utils.md): the original's std::logic_error::what (0x10001ac0, InitManager.cpp)
// calls the imported basic_string::c_str instead of inlining it, which is what cl 13.10 does
// when <stdexcept> comes from a precompiled header.  PCH users: InitManager.cpp, TimeCompr.cpp.
#include <math.h>
#include <windows.h>
#include "../Kernel/Kernel.h"
#include "UtilsInterfaces.h"
#include <list>
#include "../MessageNet/IMessageNet.h"
#include <map>
