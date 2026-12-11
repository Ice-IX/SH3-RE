// SimScene.h - the sim controllers' owner, sh3.exe's scene (game/GameSim.h CGameSim), for the TUs that read
// its members.  Ours (cleanup C5).  GameSim.h includes IMessageNet.h through /I ../MessageNet/ (added to
// SH3Sim for it: vcxproj, build.json).
#ifndef SIM_SIMSCENE_H
#define SIM_SIMSCENE_H
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>          // SYSTEMTIME (CGameSim::m_time)
#include "../game/GameSim.h"
#endif
