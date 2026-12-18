// GameShared.h -- what Game.cpp and the page TUs (SH3/Pages) share: game/gameinfo.h (CGameInfo,
// the career / patrol / crew configuration types, CGameSim) and the dummy-slot tables of Game.cpp.
// (sh3.exe.)
#pragma once

#include "../Kernel/Kernel.h"

#include "../game/gameinfo_decls.h"   // CGameInfo and its types; SCrewRec, SSubAmmoCfg, CDummySlot (gameinfo_decls.h); CGameSim
typedef CGameInfo CCareer;
intptr_t GetPlayerContactPlatform();                                                    // 0x4b27e0

// Dummy-slot tables (defined in Game.cpp; the UZO ones are declared in gameinfo_decls.h).
extern CDummySlot g_SlotsCH_im[6];      // 0x5462b8
extern CDummySlot g_SlotsRA_cn[2];      // 0x546510
