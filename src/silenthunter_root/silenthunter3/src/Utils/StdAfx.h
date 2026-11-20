// StdAfx.h - precompiled header of Utils.dll (StdAfx.cpp: /YcStdAfx.h).
//
// Evidence (docs/utils.md): the original's std::logic_error::what (0x10001ac0, InitManager.cpp)
// calls the imported basic_string::c_str instead of inlining it, and the std exception
// classes' inline members come after the multimap template instances.  Both are what cl 13.10
// does when <stdexcept> comes from a precompiled header (/Yu; docs/messagenet.md,
// docs/simdata.md).  PCH users: InitManager.cpp, TimeCompr.cpp (layouts/utils.py PCH_USERS);
// sh3match compiles the TUs without the PCH, which gives the same code.
//
// The head-node _Buynode() of std::list/_Tree is one end sweep late in the original: that
// needs placement operator new (a PCH inline here, from <new>) to get its IL *after*
// _Construct<_Nodeptr> (cl-emission-order.md "Head node _Buynode()").  Where c1xx puts a PCH
// inline among the end-of-TU template instances depends on its memory use, i.e. on the whole
// content of this header and of the TU: the list below is a FIT (docs/utils.md "Head-node
// _Buynode()"), not evidence.  Kernel.h's operators stay out of the PCH (KERNEL_DEFER_OPERATORS:
// the users include EngOperators.h themselves; as PCH inlines they would delay `allocate`).
#include <math.h>
#include <windows.h>
#define KERNEL_DEFER_OPERATORS
#include "../Kernel/Kernel.h"
#include "UtilsInterfaces.h"
#include <list>
#include "../MessageNet/IMessageNet.h"
#include <map>
