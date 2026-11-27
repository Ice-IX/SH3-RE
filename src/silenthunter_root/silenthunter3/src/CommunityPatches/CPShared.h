// CPShared.h -- the exe side's access to the live state it exchanges with our plugins (CPLiveState,
// CPInterface.h).  The object is defined in CPInterface.cpp, zeroed at start-up (InterfaceStartup), handed to
// the plugins as CPInterface::live and partly cleared at every CGameSim::LoadScene (hooks::SceneLoad).  The
// exe's feature code uses it only through CP_SHARED, never through literal addresses.
//
// (Until 2026-11-27 this was the .pdata half of GwxCompat.h's 0x63c000 block, which the GWX-compatible build
// placed at H.sie's fixed addresses for GWX's binary-patched plugins; that build and its constants block are
// on tag v1.3 / branch SH3-Premodernization-Precrashfix.)
#ifndef CPSHARED_H
#define CPSHARED_H

#include "CommunityPatches.h"
#include "CPInterface.h"

extern CPLiveState g_cpLive;
#define CP_SHARED (g_cpLive)        // the live exe<->plugin state (CPLiveState, CPInterface.h)

#endif
