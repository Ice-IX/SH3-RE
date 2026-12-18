// AI_SM_Actions.h -- crew orders queue and the AI state machine actions that
// consume it (StateMachine.dll "Order", "EndOrder", ... actions).
//
// Crew orders (commands posted with CMDF_CREW) are not executed at once: they
// are queued here until the crew member's state machine picks them up.
#ifndef SH3COMMANDS_AI_SM_ACTIONS_H
#define SH3COMMANDS_AI_SM_ACTIONS_H

#include "../SH3Commands.h"
#include "AI_SM_Actions_decls.h"
#define MAX_QUEUED_ORDERS 16
#define GAME_INTERFACE() (SH3Commands::s_pSH3Commands ? (CGameSim *)SH3Commands::s_pSH3Commands->target : 0)

// ---------------------------------------------------------------------------
// State machine actions (vtables 0x532bfc..0x532c88).  Execute(owner, args)
// returns whether the action's condition holds.
// ---------------------------------------------------------------------------
#define DECLARE_SM_ACTION(Name)                                                     class Name : public SME::CAction                                                {                                                                               public:                                                                             void operator delete(void *p) { ::operator delete(p); } void operator delete(void *p, char const *f, int l) { ::operator delete(p, f, l); } virtual void DeleteMe() { delete this; }                                    virtual bool Execute(void *owner, char *args);                              };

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
    OrdersQueue(sRuntimeInstance **list);   // defined in AI_SM_Actions.cpp
    virtual ~OrdersQueue() {}
    virtual bool IsKindOf(unsigned int classID);    // INOUTCMD_ISKINDOF's body, out of line in AI_SM_Actions.cpp (0x5168a0)
    virtual void Reset();
    virtual void LoadConfig(CIniFile *ini); virtual void OnContextChanged(unsigned short context);
    virtual void Update() {}
    virtual void Execute(int cmd, intptr_t p1, intptr_t p2, intptr_t p3);

    struct Params { intptr_t p[3]; };    // p1, p2, p3 of the order (copied by loops in PopOrder)

    static int  GetStation(int member);
    static bool QueueOrder(int cmd, intptr_t p1, intptr_t p2, intptr_t p3);
    static int  PopOrder(int member, intptr_t *params);
    static bool PeekOrder(char *name, void *unit, int *p1, int *p2, int *p3);
    static void Report(int station, int msg, int type, float value);

    static Params s_params[MAX_QUEUED_ORDERS];      // 0x630d20
    static int    s_orders[MAX_QUEUED_ORDERS];      // 0x630de0
    static short  s_strings[CMD_COUNT];            // 0x630e20 confirmation message per command ("Str")
};
template <class T> struct A_T { static T *make(sRuntimeInstance **l) { return new T(l); } }; template struct A_T<OrdersQueue>; DECLARE_INOUTCMD_CLASS(OrdersQueue)  // A_T<OrdersQueue> is an unused instantiation (no behaviour)

#endif
