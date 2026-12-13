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

#include "../Sensors/SensorsObj.h"   // CSensorsObj (the sensors node of a unit model), CSensorParams

// The torpedo a CGameInfoTorpedo is attached to (its target): SH3Sim's amun_Torpedo, whose network side is a
// CSimNetCtl (m_pNet; m_pCtl the torpedo again on another machine).
#include "../Sim/Torpedo.h"
// The block amun_Torpedo::m_pA0 owns (CSimAmmo, type not identified): the two pointers TargetRange tests.
struct STorpA0 { void *m_0; void *m_4; void *m_8; };

// The MessageNet stream helpers: SH3/Pages/NetStream.h CNetStream.
#include "../SH3/Pages/NetStream.h"
typedef CNetStream CSensorArchive;

#endif
