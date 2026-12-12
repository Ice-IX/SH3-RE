// gameinfo_types.h -- the declarations CGameInfo's own declaration (gameinfo.h) needs: the base headers,
// PAD, the player unit's layout as gameinfo.cpp reads it.  Split out of gameinfo_decls.h (cleanup C5) so
// that gameinfo.h can be included without sh3's Game.h / Mission headers; gameinfo_decls.h (gameinfo.cpp's
// other declarations) includes this file.  Layouts only as far as gameinfo.cpp observes them.
#ifndef GAME_GAMEINFO_TYPES_H
#define GAME_GAMEINFO_TYPES_H

#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"

#include "../MessageNet/IMessageNet.h"
#include "../SimData/SimData.h"
#include "../Utils/Utils.h"

// PAD(from, to): unknown bytes between two known member offsets (keeps the layouts exact).
#define PAD(from, to) char _pad_##from[(to) - (from)]

class CGameInfo;
class CGameSim;                         // (CGameInfo holds and takes it by pointer)
#include "../Mission/Logging.h"     // CLogbook (CGameInfo::m_log, m_log2: by value)

// The player's submarine unit (CGameSim::m_pPlayer); an sRuntimeInstance.
// SDepthInfo: m_depth + the unit's m_94 is the boat's vertical position (negative below the
// surface: > 0.1 counts as surfaced, < -15 / -17 trigger the depth reports); m_74 + m_94 >
// -1.2 is the periscope-depth test.  Units: scene units, presumably 10 m each as the scene
// coordinates elsewhere (then -1.2 = 12 m periscope depth, -15 / -17 = 150 / 170 m).
struct SDepthInfo { PAD(0, 0x74); float m_74; PAD(0x78, 0x80); float m_depth; };   // +0x80
struct SFloodArray { PAD(0, 0xb4); };
struct SFlood { int m_count; int *m_flags; PAD(8, 0x20); };
struct SFloodHolder { PAD(0, 0xb4); SFlood m_comp[2]; };   // +0xb4, stride 0x20
struct SDamageRec { PAD(0, 0x2c); sObject *m_parent; PAD(0x30, 0xa4); float *m_pDamage; PAD(0xa8, 0x134); int m_134; PAD(0x138, 0x13c); int m_13c; int _140; int m_144; int _148; int m_14c; int _150; int m_154; };
struct SDamageNode { PAD(0, 4); SDamageNode *next; PAD(8, 0xc); SDamageRec *m_rec; };
struct SHullInfo { PAD(0, 0xb4); float m_maxHull; float m_hull; PAD(0xbc, 0x170); int m_170; };
struct CPlayerUnit
{
    PAD(0, 0x28);
    SDepthInfo *m_pDepth;           // +0x28
    PAD(0x2c, 0x90);
    union {
        float m_pos[3];             // +0x90  world position (sObject::world.t)
        struct { float m_90; float m_94; float m_98; };
    };
    PAD(0x9c, 0xa0);
    sRuntimeInstance *m_pModel;     // +0xa0
    PAD(0xa4, 0x2bc);
    SDamageNode *m_damage;          // +0x2bc
    PAD(0x2c0, 0x494);
    SFloodHolder *m_flood;          // +0x494
    sRuntimeInstance *Inst() { return (sRuntimeInstance *)this; }
};


#endif // GAME_GAMEINFO_TYPES_H
