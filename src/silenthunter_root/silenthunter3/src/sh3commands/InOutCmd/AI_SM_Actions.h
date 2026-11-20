// AI_SM_Actions.h -- crew orders queue and the AI state machine actions that
// consume it (StateMachine.dll "Order", "EndOrder", ... actions).
//
// Crew orders (commands posted with CMDF_CREW) are not executed at once: they
// are queued here until the crew member's state machine picks them up.
#ifndef SH3COMMANDS_AI_SM_ACTIONS_H
#define SH3COMMANDS_AI_SM_ACTIONS_H

#include "../SH3Commands.h"
#include "AI_SM_Actions_decls.h"
inline void A_L2(); inline void A_L2b();  // FITTED (emission order, fableL20; AI_SM_Actions.cpp line 30): a two-level late inline chain, defined on that file's last lines. DECLARE_SM_ACTION's DeleteMe and its class operator delete (no code: the global one expanded) call it, so the action classes' DeleteMe / ??_G lump waits two walks and stands behind Report as in sh3.exe (0x516ba0 / 0x516bb0)
#define MAX_QUEUED_ORDERS 16
#define GAME_INTERFACE() (SH3Commands::s_pSH3Commands ? (CGameInterface *)SH3Commands::s_pSH3Commands->target : 0)

// ---------------------------------------------------------------------------
// State machine actions (vtables 0x532bfc..0x532c88).  Execute(owner, args)
// returns whether the action's condition holds.
// ---------------------------------------------------------------------------
#define DECLARE_SM_ACTION(Name)                                                     class Name : public SME::CAction                                                {                                                                               public:                                                                             void operator delete(void *p) { A_L2(); ::operator delete(p); } virtual void DeleteMe() { A_L2(); delete this; }                                    virtual bool Execute(void *owner, char *args);                              };

DECLARE_SM_ACTION(COrderAction)             // "Order": an order is queued for the owner
DECLARE_SM_ACTION(CCameraAction)            // "Camera" on / off / on_off
DECLARE_SM_ACTION(COrderPositiveValAction)  // "OrderPositiveVal"
DECLARE_SM_ACTION(COrderNegativeValAction)  // "OrderNegativeVal"
DECLARE_SM_ACTION(CEndOrderAction)          // "EndOrder": pops, posts and announces the order
DECLARE_SM_ACTION(COrderMngInitAction)      // "OrderMngInit"
DECLARE_SM_ACTION(CTrueDebugAction)         // "TrueDebug"
DECLARE_SM_ACTION(CEndOrderDebugAction)     // "EndOrderDebug"

// ---------------------------------------------------------------------------
// OrdersQueue - command handler of the crew orders.
//
// Execute() takes the commands posted with CMDF_CREW: if the crew member's AI
// accepts orders (and its station is manned) the order is appended to the
// queue (at most MAX_QUEUED_ORDERS, consecutive duplicates are dropped);
// otherwise the command is posted again without the crew flag.
// The "Order"/"OrderPositiveVal"/"OrderNegativeVal" actions test the queue
// (PeekOrder, which also publishes NewSpeed/NewRudder/... to the default
// variable set), "EndOrder" removes the order, posts it in the "Game" context
// and shows the confirmation message configured as CmdN.Str in Commands.cfg.
// ---------------------------------------------------------------------------
class OrdersQueue : public InOutCmd
{
public:
    enum { CLASS_ID = 0x9732e8ad };
    OrdersQueue(sRuntimeInstance **list);   // an inline of AI_SM_Actions.cpp, defined in front of IsKindOf: sh3.exe's .rdata has ??_7OrdersQueue 0x532b50 between CCameraAction::Execute's "on" and LoadConfig's "Str", so a copy of the constructor was compiled there (fableL20)
    virtual ~OrdersQueue() {}
    virtual bool IsKindOf(unsigned int classID);    // INOUTCMD_ISKINDOF's body, out of line in AI_SM_Actions.cpp: sh3.exe has it at 0x5168a0, in front of Reset (fableL14 / fableL15)
    virtual void Reset();
    virtual void LoadConfig(CIniFile *ini); virtual void OnContextChanged(unsigned short context);
    virtual void Update() {}
    virtual void Execute(int cmd, int p1, int p2, int p3);

    struct Params { int p[3]; };    // p1, p2, p3 of the order (copied by loops in PopOrder)

    static int  GetStation(int member);
    static bool QueueOrder(int cmd, int p1, int p2, int p3);
    static int  PopOrder(int member, int *params);
    static bool PeekOrder(char *name, void *unit, int *p1, int *p2, int *p3);
    static void Report(int station, int msg, int type, float value);

    static Params s_params[MAX_QUEUED_ORDERS];      // 0x630d20
    static int    s_orders[MAX_QUEUED_ORDERS];      // 0x630de0
    static short  s_strings[CMD_COUNT];            // 0x630e20 confirmation message per command ("Str")
};
template <class T> struct A_T { static T *make(sRuntimeInstance **l) { return new T(l); } }; template struct A_T<OrdersQueue>; DECLARE_INOUTCMD_CLASS(OrdersQueue)  // FITTED (emission order, fableL20): the explicit instantiation in front asks for OrdersQueue's vftable before the runtime class does, so ??_GOrdersQueue 0x516ab0 stands in front of CreateInstance 0x516ae0 as in sh3.exe (three dropped COMDATs; what asked first in the original is not known). Same line as the macro: CreateInstance's __LINE__

#endif
