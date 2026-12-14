// StdAfx.h -- common includes of the SimData.dll sources (SIMDATA_EXPORTS build).
//
// SimData.h comes right after the engine headers, and windows.h and math.h after it.  <map> is
// not in the PCH: UnitNames.cpp and Mission.cpp include it.
#ifndef SIMDATA_STDAFX_H
#define SIMDATA_STDAFX_H

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

// First, through /I ../../../LIB/Include, so that the template bodies' __FILE__ is
// "../../../LIB/Include\TVector.h" as in SimData.dll (SimData.h includes it again by its own
// path; the include guard keeps this first instance).
#include "TVector.h"
// No client-view inline bodies from Kernel.h (Transform3D's ctor): a PCH inline defined ahead of
// SimData.h's classes moves their ??_E to the end of every object (+7.5 KB of residue).
#define KERNEL_NO_CLIENT_INLINE_BODIES
#include "../Kernel/Kernel.h"
#include "SimData.h"
#include "../FileManager/FileManager.h"
#include <windows.h>
#include <math.h>

#endif // SIMDATA_STDAFX_H
