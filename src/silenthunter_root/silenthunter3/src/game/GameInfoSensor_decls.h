// GameInfoSensor_decls.h -- views of sh3.exe-side objects used by the GameInfoSensor TU
// (simulation front end, CGameInfo counters, unit objects).  Only the members observed
// here; names are descriptive guesses.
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

// The unit's fight commander (SH3Sim's cmdr_AIFight, found by its class id): its sensors (m_pArmament, obj_Sensor) and
// its contacts (m_pContacts, CAIPoint list).
#include "../Sim/AICmdr.h"
#include "../Sim/Sensor.h"

// The torpedo a CGameInfoTorpedo is attached to (its target): SH3Sim's amun_Torpedo, whose network side is a
// CSimNetCtl (m_pNet; m_pCtl the torpedo again on another machine).
#include "../Sim/Torpedo.h"
// The block amun_Torpedo::m_pTargetInfo owns (CSimAmmo, type not identified): the two pointers TargetRange tests.
// (SH3Collisions' ColisionableObject hit code compares +0 with the zone's category and +4 / +8 with the hit unit's ID[0] / ID[1].)
struct STorpA0 { int m_zoneCategory; unsigned int m_targetIdLo; unsigned int m_targetIdHi; };   // = sh3commands' STorpedoTarget (part, id[2]); x64: was three void *, reading past the 16-byte block

// The MessageNet stream helpers: SH3/Pages/NetStream.h CNetStream.
#include "../SH3/Pages/NetStream.h"
typedef CNetStream CSensorArchive;

#endif
