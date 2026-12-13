// SoundCmd_decls.h -- engine / sh3.exe-side declarations used by SoundCmd.cpp.
// Only the members observed from sh3commands are declared; names are
// reconstructed.  Addresses are those of vanilla 1.4b.
#ifndef SH3COMMANDS_SOUNDCMD_DECLS_H
#define SH3COMMANDS_SOUNDCMD_DECLS_H

#include "../_pending_engine_decls.h"

// ============================================================== Kernel.dll
// sCamera (and its camera list, data import ?camlist@sCamera@@2PAU1@A) come
// from Kernel.h.

// ================================================================ sh3.exe
// The game: CGame::m_sound (+0xd0) is the sound manager, driven through sVirtual::Message().
#include "../../SH3/Game.h"              // CGame, g_pGame

// Sound manager messages (sVirtual::Message ids).
enum
{
    SNDMSG_DIVE_ALARM        = 100,
    SNDMSG_GRAMOPHONE_TOGGLE = 0x66,
    SNDMSG_GRAMOPHONE_PLAY   = 0x68,
    SNDMSG_GRAMOPHONE_STOP   = 0x69,
    SNDMSG_GRAMOPHONE_NEXT   = 0x6A,
    SNDMSG_GRAMOPHONE_PREV   = 0x6B,
    SNDMSG_GET_CHANNEL       = 0x6C,    // returns an sVirtual* (sound channel)
    SNDMSG_HYDROPHONE_OFF    = 0x6D,
    SNDMSG_HYDROPHONE_VOLUME = 0x6E,
};

// Hydrophone / sonar station of the player's submarine.
#include "../../Mission/SonarStation.h"

// The player boat's controller (CSubTargeting::GetSelectionB) and its masts (unit_Submarine::m_pParts:
// [0] attack periscope, [1] observation periscope; obj_Extensible).
#include "../../Sim/Extensible.h"
#include "../../Sim/Submarine.h"

#include "../../Mission/SubTargeting.h"

// The player's own contact (g_pOwnContact); its platform is the boat's CSubmarine.
#include "../../Mission/MisContacts.h"
#include "../../Mission/PlatformsInfo.h"

#endif
