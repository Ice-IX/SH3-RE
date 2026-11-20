// SunHalo_pch.h -- SunHalo.cpp's own precompiled header (/YcSunHalo_pch.h in SunHalo_pch.cpp, /Yu in SunHalo.cpp;
// game/build.json "tu_options").  FITTED (emission order, fableL6; re/docs/cl-emission-order.md "SunHalo"):
// sh3.exe's SunHalo.obj has the constructor 0x5037f0, ~CSunHalo 0x5038f0 and then ??_GsOcclusionQuery 0x503920 in
// front of Render.  A plain compile puts the local deleting destructors of the two dllimport classes the constructor
// news (sMaterial, sOcclusionQuery) right behind the constructor.  Under /Yu operator delete is a PCH inline that
// c1xx releases behind the TU's second function, and a local ??_G that the PCH itself requested is a PCH item
// behind it: sMaterial's is one (Kernel.h's in-class constructor body), sOcclusionQuery's is not.
#ifndef GAME_SUNHALO_PCH_H
#define GAME_SUNHALO_PCH_H
// (sh3.exe, game library.  Line count kept as it was: a precompiled header.)
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "SunHalo.h"

// FITTED: never called.  It stands in for an in-class sOcclusionQuery constructor in Kernel.h (the DLL's view has
// one; the client view could take a noinline body as sMaterial's does), which puts ??_GsOcclusionQuery into the PCH.
// Kernel.h itself cannot take it: any edit there (even an #ifdef the other clients skip) moves the heap-tied thunk
// batches of SaveMsgs.cpp and MisNet.cpp (measured, fableL6).
inline sOcclusionQuery *NewOcclusionQuery() { return new sOcclusionQuery; }

#endif
