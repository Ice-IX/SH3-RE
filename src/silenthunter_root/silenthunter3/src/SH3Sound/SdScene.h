// SdScene.h - the sound controllers' owner as the game scene (sh3.exe's CGameSim, game/GameSim.h).  Ours
// (cleanup): the original reads its members by offset.  GameSim.h includes IMessageNet.h through
// /I ../MessageNet/, added to this project for it (vcxproj, build.json).  Also the other game classes
// the controllers read: CGameInfo (CGameSim::m_gameInfo), EnvSim.act's weather and splash controls.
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
#include "../game/gameinfo.h"          // CGameInfo (SdMusic: m_reportState; SdSubCtl: m_bSurfaced)
#include "../EnvSim/SEnvMgr.h"         // EnvSim: the weather below the sky (ENVSIM_CLASSID; m_mgr.m_nPrecipitation)
#include "../EnvSim/GeneratorControl.h"   // FastGenHeightControl / FastGenSpeedControl (SdSplashWave)

inline CGameSim *SdScene(const void *owner) { return (CGameSim *)owner; }

#endif
