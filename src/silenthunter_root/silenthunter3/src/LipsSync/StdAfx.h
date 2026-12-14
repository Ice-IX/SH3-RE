// StdAfx.h - precompiled header of LipsSync.act (StdAfx.cpp: /YcStdAfx.h; LipsSync.cpp uses it).
//
// Evidence (docs/lipssync.md): std::logic_error::what (0x10002566) and LipsSync::Action call the
// imported basic_string::c_str instead of inlining it, as in StateMachineCtl.act and Utils.dll's
// InitManager.cpp: the STL comes from a precompiled header (/Yu).
//
// The include list is not attested: <windows.h>, <math.h> and Kernel.h are the usual PCH contents
// of the other reconstructed DLLs (Utils).
#include <windows.h>
#include <math.h>
#include "../Kernel/Kernel.h"
#include "LipsSync.h"
#include <fvec.h>                   // (not attested)
#include <map>
#include <list>
#include <string>
#include "LipsSyncCtl.h"
