// AI_SM_Actions_decls.h -- StateMachine.dll and sh3.exe-side declarations used
// by AI_SM_Actions.cpp.  Only what this TU observes; names are reconstructed.
// Addresses are those of vanilla 1.4b sh3.exe.
#ifndef SH3COMMANDS_AI_SM_ACTIONS_DECLS_H
#define SH3COMMANDS_AI_SM_ACTIONS_DECLS_H

#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../_pending_engine_decls.h"

// ======================================================== StateMachine.dll
// (silenthunter3/src/StateMachine/StateMachine.h, headers effort; decorated
// names as imported by sh3.exe)
//   ??0CGraphElem@SME@@QAE@XZ, ??1CGraphElem@SME@@UAE@XZ,
//   ?SetName@CGraphElem@SME@@UAEXPAD@Z, ?GetName@CGraphElem@SME@@UAEPADXZ,
//   ?RegisterAction@CAction@SME@@SA_NPADPAV12@W4EActionType@2@@Z, ??0CActionRegister@SME@@QAE@XZ, ??1CActionRegister@SME@@QAE@XZ
#define SME_ACTION_PLAIN  // SME::CAction without a DeleteMe of its own (StateMachine.h); DECLARE_SM_ACTION declares it per class
#include "../../StateMachine/StateMachine.h"

#define SM_OWNER(owner) ((SME::IStateMachine *)(owner))   // the owner of a running state machine (CAction::Execute's first argument); its user data is the unit

// IVariables / GetDefaultSet (Utils.dll thunk) come from Utils.h.

// ================================================================ sh3.exe
#include "menuruntime.h"                    // CMenuStrings, g_MenuStrings 0x566058 (../Menubase/ via /I)

struct sMessageData;
#include "../../game/gameinfo_decls.h"   // CGameInfo, CGameSim (SH3Commands' target; its m_gameInfo posts the log messages)

// The player's own contact (g_pOwnContact).
#include "../../Mission/MisContacts.h"

// Crew/AI helpers (sh3.exe, cdecl).
bool IsCrewOrderAccepted(int cmd, int member);      // 0x4a2ae0
bool IsCameraFollowing(void *unit);                 // 0x4a2a60
bool InitUnitOrders(void *unit);                    // 0x4a2a00
bool GetUnitPendingOrder(void *unit, int *cmd, int *state);   // 0x4a2a90

#endif
