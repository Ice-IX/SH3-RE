// PageNetSync_ext.h -- foreign declarations of the net sync TU (worker H).  Only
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
struct CNetPlayerName {
    char _00[3];
    char m_name[1];             // +0x03
};
struct INetPlayersS {           // answer of Message(0xab0550ba)
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05();
    virtual CNetPlayerName* GetPlayer(int world);           // slot 6 (+0x18)
};

// ---- the font of a menu item (game/font.h CFontBase; only what the sync page calls).
class CFontBase {
public:
    virtual void _v00(); virtual void _v01();
    virtual int Render(void* cam, float x, float y, float w, float h, char* text,
                       unsigned short flags, unsigned int color, float sx, float sy,
                       bool additive, int* lines, int* drawn, int firstLine);   // [2]
    int GetLinesFit(float height, float scale);                                 // 0x50de00
    int ComputeLines(float x, float y, float w, float h, char* text, unsigned short flags,
                     float sx, float sy);                                       // 0x50e280
};

// ---- Mission (MisContacts.cpp): the player's own contact.
struct sUnitContact {    
    char _00[0x114];
    struct { float _f[0x20]; float m_80; }** m_114;         // +0x114
};
extern sUnitContact* g_pOwnContact;                      // 0x554698

// ---- the mission's unit table (CGameSim::m_7ec + 0x1b8).
struct CSyncUnit {
    char _00[0xbc];
    sObject* m_bc;              // +0xbc
};
struct CSyncMission {
    char _00[0x1b8];
    CSyncUnit* m_units[1];      // +0x1b8
};
struct CSyncCtl {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual void Slot16();      // +0x40
};
