// MissionBase.h -- engine headers used by every Mission TU (replaces the former
// _pending_engine_decls.h / _pending_IMessageNet.h / _pending_TVector.h stand-ins).
#ifndef MISSIONBASE_H
#define MISSIONBASE_H

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

// First, through /I ../../../lib/include, so that the template bodies' __FILE__ is
// "../../../lib/include\TVector.h" as in sh3.exe (SimData.h includes it again by path;
// the include guard keeps this first instance).
#include "../../../lib/include/TVector.h"   // (relative: gameinfo_types.h brings it into SH3Sim, which has no lib/include path)
#include "../Kernel/Kernel.h"
#include "IMessageNet.h"          // via /I ../MessageNet/: __FILE__ = "../MessageNet/IMessageNet.h"
#include "../SimData/SimData.h"
#include "../FileManager/FileManager.h"
#include "../Utils/Utils.h"
#include "../StateMachine/StateMachine.h"
#include "../MissionEngine/MissionEngine.h"

// Placement new for in-place construction (no <new>: sh3.exe has no placement delete).
#ifndef __PLACEMENT_NEW_INLINE
#define __PLACEMENT_NEW_INLINE
inline void *__cdecl operator new(size_t, void *p) { return p; }   // (size_t = unsigned int on x86; x64 requires size_t)
#endif

#endif // MISSIONBASE_H
