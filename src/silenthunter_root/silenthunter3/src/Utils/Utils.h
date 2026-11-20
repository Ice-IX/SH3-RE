// Utils.h - public interface of Utils.dll (logging, languages, gameplay settings,
// time compression, variable sets, object libraries, scene-graph helpers).
//
// Original header names unknown.  Umbrella header: the implementation files of
// Utils.dll include only the part they need (a class definition visible in a TU
// emits its exported implicit members there).  "../Utils/TRuntime.h" (a runtime-class template
// header in this project) is attested by .act files but is not used by sh3.exe.
//
// IMPORTANT: sh3.exe calls every Utils.dll function through the import jmp thunk,
// i.e. the original header did NOT use __declspec(dllimport) for its importers.
// UTILS_API therefore expands to nothing unless UTILS_EXPORTS is defined.
#ifndef UTILS_UTILS_H
#define UTILS_UTILS_H

#if _MSC_VER > 1000
#pragma once
#endif

#include "UtilsDefs.h"
#include "UtilsMisc.h"
#include "GameplaySettings.h"
#include "UtilsInterfaces.h"
#include "DatStream.h"
#include "utlString.h"
#include "utlObject.h"

#endif // UTILS_UTILS_H
