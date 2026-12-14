// SunHalo_pch.h -- SunHalo.cpp's own precompiled header (/YcSunHalo_pch.h in SunHalo_pch.cpp, /Yu in SunHalo.cpp;
// game/build.json "tu_options").
#ifndef GAME_SUNHALO_PCH_H
#define GAME_SUNHALO_PCH_H
// (sh3.exe, game library.)
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "SunHalo.h"

// Never called.
inline sOcclusionQuery *NewOcclusionQuery() { return new sOcclusionQuery; }

#endif
