// GameInfoSensor_decls.h -- views of sh3.exe-side objects used by the GameInfoSensor TU
// (simulation front end, CGameInfo counters, unit objects).  Only the members observed
// here; names are descriptive guesses (sh3match infers the addresses from relocations).
// Part of the sh3.exe game library sources.
#ifndef GAME_GAMEINFOSENSOR_DECLS_H
#define GAME_GAMEINFOSENSOR_DECLS_H

#include <string.h>
#include "../Kernel/Kernel.h"
#include "IMessageNet.h"            // via /I ../MessageNet/ (__FILE__ "../MessageNet/IMessageNet.h")

#ifndef PAD
#define PAD(from, to) char _pad_##from[(to) - (from)]
#endif

// CGameInfo (gameinfo.h) and the simulation front end CGameSim (scene.h): the shared
// headers; this TU uses CGameInfo's sensor/torpedo counters (+0x1fea58..+0x1fead5) and
// CGameSim::m_player / m_gameInfo.
#include "scene.h"

// A detection entry of a sensors object (list at CSensorsObj+0xe8, linked through +4).
struct CDetection
{
    PAD(0, 4);
    CDetection *m_next;         // +0x04
    PAD(8, 0x10);
    float m_10;                 // +0x10
    unsigned char m_flags;      // +0x14  1: visual, 8: active, 0x10: ..., 0xd: any
    PAD(0x15, 0x18);
    unsigned char m_flags2;     // +0x18
    PAD(0x19, 0x4c);
    struct { PAD(0, 0x2c); void *m_unit; } *m_target;   // +0x4c  ->m_unit compared with the player
    PAD(0x50, 0x70);
    float m_70;                 // +0x70
    PAD(0x74, 0xa0);
    float m_range;              // +0xa0
};

struct CSensorParams { PAD(0, 0xb4); float m_maxRange; };   // +0xb4

// The sensors node of a unit model (id {0, 0xe3515253}).
struct CSensorsObj : public sObject
{
    PAD(0xb4, 0xd8);
    struct { PAD(0, 4); void *m_4; } *m_d8;     // +0xd8
    PAD(0xdc, 0xe8);
    CDetection *m_detections;   // +0xe8
    CSensorParams *GetSensor(int type);         // sh3.exe 0x4a50f0
};

// A unit object as seen through sController::target.
struct CUnitObj
{
    PAD(0, 0x54);
    struct CUnitNet *m_net;     // +0x54
    PAD(0x58, 0xa0);
    struct { PAD(0, 4); void *m_4; void *m_8; } *m_a0;  // +0xa0
    PAD(0xa4, 0xf8);
    float m_range;              // +0xf8
};

// The network side of a unit: IBaseObject subobject at +0x40, model at +0x80.
struct CUnitNet : public sController, public MsgNet::IBaseObject
{
    PAD(0x44, 0x80);
    sObject *m_model;           // +0x80
};

// The MessageNet stream helpers: SH3/Pages/NetStream.h CNetStream.
#include "../SH3/Pages/NetStream.h"
typedef CNetStream CSensorArchive;

#endif
