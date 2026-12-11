// SdScene.h - the sound controllers' owner as the game scene (sh3.exe's CGameSim, game/GameSim.h).  Ours
// (cleanup): the original reads its members by offset.  GameSim.h includes IMessageNet.h through
// /I ../MessageNet/, added to this project for it (vcxproj, build.json).  CGameInfo (CGameSim::m_gameInfo)
// stays an offset view here: game/gameinfo.h needs the Mission headers' include paths.
#ifndef SH3SOUND_SDSCENE_H
#define SH3SOUND_SDSCENE_H
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>          // SYSTEMTIME (CGameSim::m_time)
#include "../game/GameSim.h"

inline CGameSim *SdScene(const void *owner) { return (CGameSim *)owner; }

#endif
