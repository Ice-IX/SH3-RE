// PagesM_ext.h -- declarations the net results / classament TUs of worker M (0x48d5d0-0x49081f)
// need from code owned elsewhere.  Copied from PagesG_ext.h / PagesH_ext.h / PageNetSession.cpp
// where they exist (each block names its owner).  Only the .cpp files include this.  Part of sh3.exe.
#pragma once

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../Game.h"
#include "../GameShared.h"
#include "../_pending_game_decls.h"
#include "../../Utils/Utils.h"
#include "../../FileManager/FileManager.h"
#include "../../SimData/SimData.h"
#include "ListModel.h"

// ---- a player of the session (PageNetSession.cpp CNetPlayerInfo, worker H).
// ---- the session state (NetSettings.h INetState)
// with the player lookup slot.
#define NetStateM() GetNetState()

// ---- Mission (CGameSim::m_units): the per-player data of a multiplayer mission: m_pPlayers, m_playerSettings,
// m_playerDestroyed (the units each player sank, CDestroyedUnit).
#include "../../Mission/MisUnitsConfig.h"
#define MissionStateM() (g_pGame->m_sim->m_units)

// ---- gameinfo.cpp (CCareer, GameShared.h): the renown factors.
#define CareerM() ((CCareer*)g_pGame->m_sim->m_gameInfo)
