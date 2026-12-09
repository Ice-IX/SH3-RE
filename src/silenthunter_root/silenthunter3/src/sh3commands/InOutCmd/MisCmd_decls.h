// MisCmd_decls.h -- sh3.exe-side declarations used by MisCmd.cpp.
// Only the members observed from sh3commands are declared; names are
// reconstructed (see Mission\*.h, menubase\menumanagers.cpp, SH3\Game.h of the
// sh3.exe sources for the same classes).  Addresses are those of vanilla 1.4b.
#ifndef SH3COMMANDS_MISCMD_DECLS_H
#define SH3COMMANDS_MISCMD_DECLS_H

#include "../_pending_engine_decls.h"

// ITimeComprManager / GetTimeComprManager come from Utils.h.

// ------------------------------------------------------------------ contacts
#include "../../Mission/MisContacts.h"     // sUnitContact, g_pContactList, g_pOwnContact, g_pContactsMgr

#include "../../Mission/ContactSettings.h"

float BearingTo(class CEarthCoords *from, float heading, CEarthCoords *to);  // 0x490a10 (RadioReports.cpp)
bool IsBowAspect(CEarthCoords *pos, float *heading, CEarthCoords *viewer, float limit);   // 0x490a70
bool IsSternAspect(CEarthCoords *pos, float *heading, CEarthCoords *viewer, float limit); // 0x490ac0
bool IsSurfaceType(int unitType);      // 0x467300

// SH3 Game.cpp: sends a message to a game object (here: a radio message about a contact) (0x402b50).
struct sRuntimeInstance; sRuntimeInstance *SendGameMessage(unsigned id, int msg, unsigned p1, unsigned p2, int *result);

// ------------------------------------------------------------------- strings
class CMenuStrings
{
public:
    virtual char *GetString(int i);             // 0x4ca800
};
extern CMenuStrings g_MenuStrings;      // 0x566058

// --------------------------------------------------------------------- game
struct sMessageData
{
    int type;
    int value;
    int extra[5];
};

class CGameSim;
// CGameInfo, and gameinfo_decls.h's views of the game (CGame, g_pGame) and of its simulation (CGameSim:
// m_7ec the units config with its log book at +0x27e8, m_pGameInfo; was this file's CGameInterface / CCareer view)
#include "../../game/gameinfo.h"
#include "../../Mission/MisUnitsConfig.h"   // CMisUnitsConfig (CGameSim::m_units: the patrol log m_log3)

#include "../../Menu/RadioReports.h"
extern CRadioReports *g_pRadioReports;  // 0x55408c

// The gui dials manager (Menu library, ../Menu/Gui/Dials.h, data/menu/cfg/Dials.cfg).  The dial
// values read here: m_values[0] speed (+0x10), [34] fog (+0x98), [35] wind speed (+0x9c),
// [36] rain (+0xa0), [39] visibility (+0xac).
#include "../../Menu/Gui/GuiDials.h"

#endif
