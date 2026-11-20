// NetSettings_ext.h -- declarations NetSettings.cpp needs from other TUs.  Part of sh3.exe.
#pragma once

#include "../../FileManager/FileManager.h"

// Game.cpp (owned by the Game.cpp worker), declared there locally.
#include "PageMessage.h"
extern CPageMessage* g_pExitPrompt_r3;      // 0x54499c

extern CIniFile g_MainCfg;                  // Main.cpp, 0x544698
extern char g_LastMission[];                     // 0x5fce08 (owner unknown)
