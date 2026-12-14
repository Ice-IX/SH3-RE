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

// The player boat's simulation controller (sub-object 0x2e7a6593 of CGameSim::m_player, CGameInfo::m_playerSub):
// SH3Sim's unit_Submarine (Sim/Submarine.h, through gameinfo_decls.h).
class unit_Submarine;


#endif // GAME_GAMEINFO_TYPES_H
