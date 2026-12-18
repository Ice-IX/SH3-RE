// PageNetSync_ext.h -- foreign declarations of the net sync TU.  Only
// PageNetSync.cpp includes this.  Part of sh3.exe.
#pragma once

#include "PagesH_ext.h"
#include "../../Utils/Utils.h"

using MsgNet::SIDNet;
using MsgNet::CMessage;
using MsgNet::CMsgStream;
using MsgNet::IBaseObject;
using MsgNet::IMessage;

// ---- the MessageNet stream helpers: NetStream.h CNetStream (Serialize(SIDNet*) 0x485d50 and ReadStr
// 0x486390 are first instantiated here).
typedef CNetStream CNetSyncStream;

// ---- the session's player list and the INetState slots used by the sync page.
// (the players: NetSettings.h INetState / CNetPlayerInfo)
#include "../../Multiplayer/Client.h"   // IClientPlayers (answer of Message(0xab0550ba)), SPlayerId

#include "../../game/font.h"   // CFont / CFontBase (font.cpp)

// ---- Mission (MisContacts.cpp): the player's own contact; its platform is the boat's CSubmarine.
#include "../../Mission/MisContacts.h"
#include "../../Mission/PlatformsInfo.h"
#include "../../Sim/Submarine.h"   // unit_Submarine (0x2e7a6593): m_fGCHeight (gc_height), m_Frame

// ---- the mission's unit table (CGameSim::m_units, CMisUnitsConfig::m_pPlayers at +0x1b8).
struct CSyncUnit {
    char _pad_00[ENG_X64_OR_X86(0x108, 0xbc)];   // (x64: CUnit::m_pObject +0x108; layout/run_views.py FOREIGN)
    sObject* m_pObject;         // +0xbc  (SimData's CUnit::m_pObject)
};
struct CSyncMission {
    char _pad_00[ENG_X64_OR_X86(0x1f8, 0x1b8)];  // (x64: CMisUnitsConfig::m_pPlayers +0x1f8)
    CSyncUnit* m_units[1];      // +0x1b8
};
struct CSyncCtl {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual void Slot16();      // +0x40
};
