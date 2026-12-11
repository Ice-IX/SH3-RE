// CtlScene.h - the controllers' game root as the game scene (sh3.exe's CGameSim, game/GameSim.h).  Ours
// (cleanup): the original reads its members by offset.  GameSim.h includes IMessageNet.h through
// /I ../MessageNet/, added to this project for it (vcxproj, build.json).
#ifndef SH3CONTROLLERS_CTLSCENE_H
#define SH3CONTROLLERS_CTLSCENE_H
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>          // SYSTEMTIME (CGameSim::m_time)
#include "../game/GameSim.h"

inline CGameSim *CtlScene(const void *root) { return (CGameSim *)root; }

#endif
