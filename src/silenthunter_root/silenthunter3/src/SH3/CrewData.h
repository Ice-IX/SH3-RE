// CrewData.h -- the crew declarations the pages share beyond game/gameinfo_decls.h (which GameShared.h includes):
// the category ranges, the crew slot positions and quotas, the recruit pools.  Kept out of GameShared.h: the Pages
// PCH (StdAfx.h) includes GameShared.h.  Image: sh3.exe; every object is defined in game/gameinfo.cpp.
//
// Cleanup C6: this header used to lay one struct, CCrewData, over gameinfo.cpp's crew globals from 0x56e720 to
// 0x5fd91b (a link alias in the VC7.1 build, a view from g_CrewRanges in VS2022) and the pages named the globals
// through it.  sh3.exe's code reloads the campaign mode, the crew counters and the category ranges after stores to
// crew records (PageBarracks DismissTemporary 0x42e3d0, CareerUtils 0x440430 / 0x43ea60): one object to cl's alias
// analysis, which only mattered for byte matching.  The pages now use the globals themselves (their names and
// types in game/gameinfo_decls.h: g_crew, g_nOfficers .., g_submarineCfg, g_fatigueCoef, g_crewExperience ..).
#pragma once
#include "GameShared.h"

// The crew records of one category (12 categories): first / last crew record index.
struct CCrewRange { int first; int last; };
extern CCrewRange g_CrewRanges[12];             // 0x56e720
extern CCrewRange g_CrewRanges2[12];            // 0x56e6c0

// The crew panel slots per crew mode and category (gameinfo.cpp's object 0x5fd6b0; defaults 0x541ad8): .y is the
// category's number of slots, the crew quota the pages read (g_crewSlotPos[mode][cat].y; until cleanup C6 through
// the views g_CrewQuota / g_CrewLimits from 0x5fd6b4).  ArrangeCrewForSide (CampaignUtils.cpp) reads one .x.
struct SSlotPos { int x, y; };
extern SSlotPos g_crewSlotPos[4][12];           // 0x5fd6b0

// The recruit pools (selected by g_CrewPoolSel, PageBarracks), 0x6bd0 bytes each.  Defined in gameinfo.cpp: the
// original's .bss from 0x56f320 to g_PlayerName 0x5f5f60 holds 552000 bytes, twenty pools; [0] and [1] are used.
struct CCrewPool {
    int m_0;                    // +0x00  officer candidates e[0..31]
    int nA;                     // +0x04  entries e[32..]  (petty officers, at most 30)
    int nB;                     // +0x08  entries e[62..]  (seamen, at most 59)
    SCrewRec e[121];            // +0x0c
};
extern CCrewPool g_CrewPools[20];                       // 0x56f320
extern int g_CrewPoolSel;                               // 0x5fd918  which of the two recruit pools is in use
