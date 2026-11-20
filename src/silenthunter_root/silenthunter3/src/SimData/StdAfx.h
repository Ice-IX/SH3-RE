// StdAfx.h -- common includes of the SimData.dll sources (SIMDATA_EXPORTS build).
//
// Order matters for cl's /Yu code emission (re/docs/simdata.md): inline functions defined in
// the PCH *ahead of* SimData.h's classes (windows.h, math.h, <map>) delay the generation of the
// classes' compiler-generated members (??_E, adjustor thunks) to the end of every object.  So
// SimData.h comes right after the engine headers, and windows.h and math.h after it.  <map> is not in
// the PCH at all: UnitNames.cpp and Mission.cpp include it (logic_error::what with c_str inlined, no
// 68th import; head-node _Buynode before the value one; re/docs/simdata.md "Fourth pass").
#ifndef SIMDATA_STDAFX_H
#define SIMDATA_STDAFX_H

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

// First, through /I ../../../LIB/Include, so that the template bodies' __FILE__ is
// "../../../LIB/Include\TVector.h" as in SimData.dll (SimData.h includes it again by its own
// path; the include guard keeps this first instance).
#include "TVector.h"
// The engine operators new/delete are defined by every TU after this header (outside the PCH,
// see SimExternalData.h): /Yu defers every function that uses a PCH inline.
#define KERNEL_DEFER_OPERATORS
// No client-view inline bodies from Kernel.h (Transform3D's ctor): a PCH inline defined ahead of
// SimData.h's classes moves their ??_E to the end of every object (+7.5 KB of residue).
#define KERNEL_NO_CLIENT_INLINE_BODIES
#include "../Kernel/Kernel.h"
#include "SimData.h"
#include "../FileManager/FileManager.h"
#include <windows.h>
#include <math.h>

#endif // SIMDATA_STDAFX_H
