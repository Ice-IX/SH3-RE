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

// ---- Mission (CGameSim::m_7ec, GameShared.h CMissionState): the per-player data of a
// multiplayer mission.  Only the fields used here; names invented.
struct CSunkUnitM {                 // a unit sunk by a player (singly linked list)
    int _00;
    CSunkUnitM* m_next;             // +0x04
    int _08;
    char* m_name;                   // +0x0c  unit name
    char* m_class;                  // +0x10  platform class
    int m_count;                    // +0x14  how many such units
    int m_type;                     // +0x18  EUnitType (0..13 warships, 100..104 merchants, per game/gameinfo.cpp)
    int m_1c;                       // +0x1c  index into the career renown table
    char _20[0x2c - 0x20];
    int m_date;                     // +0x2c
    int m_time;                     // +0x30
};
struct CSideInfoM {                 // CMissionState::m_88
    char _00[0x5c];
    int m_side;                     // +0x5c
};
struct CPlayerUnitM {               // CMissionState::m_1b8[i]
    char _00[0x58];
    char* m_name;                   // +0x58
};
struct CPlayerCfgM {                // embedded ini-like object of a player slot
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06();
    virtual void GetString(const char* section, const char* key, const char* def,
                           char* out, int size);            // slot 7 (+0x1c)
};
struct CPlayerSlotM {               // 0x12c bytes
    CPlayerCfgM m_cfg;              // +0x000
    bool m_active;                  // +0x004
    char _005[0x12c - 5];
};
struct CSunkListM {                 // 0x20 bytes
    CSunkUnitM* m_head;             // +0x00
    char _04[0x1c];
};
struct CMissionStateM {
    char _000[0x88];
    CSideInfoM* m_88;               // +0x088  own side
    char _08c[0x1b8 - 0x8c];
    CPlayerUnitM* m_1b8[32];        // +0x1b8
    CPlayerSlotM m_slots[32];       // +0x238
    char _27b8[0x2818 - 0x27b8];
    CSunkListM m_sunk[32];          // +0x2818  per player id: the units that player sank
};
#define MissionStateM() ((CMissionStateM*)g_pGame->m_sim->m_units)

// ---- gameinfo.cpp (CCareer, GameShared.h): the renown factors.
#define CareerM() ((CCareer*)g_pGame->m_sim->m_gameInfo)
