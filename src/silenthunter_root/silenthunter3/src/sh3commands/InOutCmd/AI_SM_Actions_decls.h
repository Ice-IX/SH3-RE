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

// Owner of a running state machine (first argument of CAction::Execute).
// Only the two virtuals used by the order actions are known.
class CSMOwner
{
public:
    virtual void vf00(); virtual void vf01(); virtual void vf02(); virtual void vf03();
    virtual void vf04(); virtual void vf05(); virtual void vf06(); virtual void vf07();
    virtual void vf08(); virtual void vf09(); virtual void vf10(); virtual void vf11();
    virtual SME::CGraphElem *GetGraph();        // +0x30
    virtual void vf13();
    virtual void *GetUnit();                    // +0x38 the crew member / unit object
};
#define SM_OWNER(owner) ((CSMOwner *)(owner))

// IVariables / GetDefaultSet (Utils.dll thunk) come from Utils.h.

// ================================================================ sh3.exe
class CMenuStrings
{
public:
    virtual char *GetString(int i);                 // 0x4ca800
};
extern CMenuStrings g_MenuStrings;          // 0x566058

class CGameInterface;
struct sMessageData;
class CGameInfo           // game/gameinfo.h (CGameInterface +0x83c)
{
public:
    void PostLogMessage(const char *text, int cat, struct CGameSimView *sim, int idx, bool setVals, int *vals);  // 0x4efb40
    bool IsCrewSlotFilled(int k);           // 0x4e33f0
};

class CGameInterface
{
public:
    char         _pad_0x000[0x83C];
    CGameInfo   *m_msgBox;                  // +0x83C
};

struct sUnitContact
{
    char  _pad_0x00[0x64];
    float heading;                          // +0x64 (degrees)
};
extern sUnitContact *g_pOwnContact;             // 0x554698

// Crew/AI helpers (sh3.exe, cdecl).
bool IsCrewOrderAccepted(int cmd, int member);      // 0x4a2ae0
bool IsCameraFollowing(void *unit);                 // 0x4a2a60
bool InitUnitOrders(void *unit);                    // 0x4a2a00
bool GetUnitPendingOrder(void *unit, int *cmd, int *state);   // 0x4a2a90

#endif
