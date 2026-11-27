#define INOUTCMD_CLASS_NAME_ARG  // (opt-in of SH3Commands.h as the other command objects: OrdersQueueClass takes its name from g_OrdersQueueClass; fableL7)  AI_SM_Actions.cpp -- crew orders queue (OrdersQueue command handler) and the
// StateMachine.dll actions of the crew AI graphs.  (The InOutCmd base class that
// used to end this file is InOutCmd.cpp, an object of its own.)
// Reconstructed; addresses refer to the vanilla 1.4b sh3.exe.
#include "AI_SM_Actions.h"
#ifdef STAB_ENABLED                         // stage-2 fixes (Stability/Stability.h)
#include "../../Stability/Stability.h"
#include "../StabFmt.h"
#else                                       // the byte-identical build: the original tokens (no include: it takes a $L number)
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)         stmt;
#define STAB_SEL(fixed, orig)   orig
#endif
#line 7
// Referenced by SH3Commands.cpp (g_CmdModules) to link this module.
int g_AI_SM_ActionsLink;

// Registers the actions with StateMachine.dll for the lifetime of the module.
class CAIActionRegister : public SME::CActionRegister
{
public:
    CAIActionRegister();
};

// Dynamic initializers and atexit destructors of the two globals (the order of
// the four annotations only steers sh3match's binding of identical bodies):
// FUNCTION: SH3 0x0051bcd0  dynamic initializer of g_ActionRegister
// FUNCTION: SH3 0x0051cf50  atexit destructor of g_OrdersQueueClass
CAIActionRegister g_ActionRegister;

// FUNCTION: SH3 0x0051bcf0  dynamic initializer of g_OrdersQueueClass
// FUNCTION: SH3 0x0051cf60  atexit destructor of g_ActionRegister
OrdersQueueClass g_OrdersQueueClass("OrdersQueue");  // the name from here: its literal is the last of the object's .rdata (sh3.exe 0x532dbc)

OrdersQueue::Params OrdersQueue::s_params[MAX_QUEUED_ORDERS];
int OrdersQueue::s_orders[MAX_QUEUED_ORDERS];
short OrdersQueue::s_strings[CMD_COUNT];
inline void A_L1(); inline void A_L2(); inline void A_L2b(); inline void A_L3(); inline void A_L3b(); inline void A_L3c();  // FITTED (emission order, fableL15 measured / fableL20 applied): empty late inline chains, defined on the last lines. sh3.exe's object reads as four walks of this file: GetStation .. QueueOrder in place; ??_GOrdersQueue, CreateInstance, Report (A_L1) one walk late; the action classes' DeleteMe / ??_G lump (AI_SM_Actions.h), OnContextChanged, Execute, PopOrder, PeekOrder (A_L2) two; the register constructor (its __LINE__s say it stands here, in front of every function) and the five late Execute (A_L3) three. What the functions wait for in the original is not known.


// FUNCTION: SH3 0x00517130
CAIActionRegister::CAIActionRegister()
{   A_L3();  // FITTED: late inline (emission order, see line 30; no code)
    SME::CAction::RegisterAction("Order", new(__FILE__, __LINE__) COrderAction, SME::EActionType_0);
    SME::CAction::RegisterAction("Camera", new(__FILE__, __LINE__) CCameraAction, SME::EActionType_0);
    SME::CAction::RegisterAction("OrderPositiveVal", new(__FILE__, __LINE__) COrderPositiveValAction, SME::EActionType_0);
    SME::CAction::RegisterAction("OrderNegativeVal", new(__FILE__, __LINE__) COrderNegativeValAction, SME::EActionType_0);
    SME::CAction::RegisterAction("EndOrder", new(__FILE__, __LINE__) CEndOrderAction, SME::EActionType_1);
    SME::CAction::RegisterAction("OrderMngInit", new(__FILE__, __LINE__) COrderMngInitAction, SME::EActionType_1);


    SME::CAction::RegisterAction("TrueDebug", new(__FILE__, __LINE__) CTrueDebugAction, SME::EActionType_0);
    SME::CAction::RegisterAction("EndOrderDebug", new(__FILE__, __LINE__) CEndOrderDebugAction, SME::EActionType_1);
}

// Runtime class (DECLARE_INOUTCMD_CLASS in AI_SM_Actions.h):
// FUNCTION: SH3 0x00516740
// OrdersQueueClass::GetClassID
// FUNCTION: SH3 0x005168a0
// OrdersQueue::IsKindOf (defined in front of Reset, at its address)
// FUNCTION: SH3 0x00516750
// OrdersQueueClass::IsKindOf
// FUNCTION: SH3 0x00516ae0
// OrdersQueueClass::CreateInstance

// Inline members (AI_SM_Actions.h):
// FUNCTION: SH3 0x00516ab0
// OrdersQueue::`scalar deleting destructor'
// (OrdersQueue::Update is an empty `ret`, ICF-folded into sh3.exe 0x4c4d80.)

// SME::CAction members instantiated here (ICF-folded across all action classes):
// FUNCTION: SH3 0x00516ba0
// SME::CAction::DeleteMe
// FUNCTION: SH3 0x00516bb0
#if 0   // binder name marker (as MineFields.cpp's; fableL15): COrderAction::`scalar deleting destructor'. The byte-identical ??_GCAction@SME (compiled at the head of the object, dropped by the link) took the address: an order entry and a fold group without a home
_GCOrderAction()
#endif
// The 3-byte `ret 4' fold group (InOutCmd's OnContextChanged / LoadConfig defaults and others) survives here in sh3.exe: this object defines a member of it under a name of its own (fableL15 / fableL16).
// FUNCTION: SH3 0x00516bd0
// OrdersQueue::OnContextChanged (defined behind Report, at its address)

// Station (crew compartment) of a crew member, -1 if none.
// FUNCTION: SH3 0x00516780
int OrdersQueue::GetStation(int member)
{
    switch (member) {
    case 0: return 0;
    case 1: return 1;
    case 2: return 2;
    case 3: return 5;
    case 4: return 3;
    case 5: return 4;
    }
    return -1;
}

// FUNCTION: SH3 0x005167d0
bool CCameraAction::Execute(void *owner, char *args)
{
    static bool s_cameraFollowing;
    void *unit = SM_OWNER(owner)->GetUnit();
    if (!unit)
        return false;
    bool on = strcmpi(args, "on") == 0;
    bool toggled = strcmpi(args, "on_off") == 0;
    bool following = IsCameraFollowing(unit);
    bool result;
    if (toggled)
        result = s_cameraFollowing && !following;     // switched off since the last test
    else
        result = !(following ^ on);
    s_cameraFollowing = following;
    return result;
}

// FUNCTION: SH3 0x00516870
bool COrderMngInitAction::Execute(void *owner, char *args)
{
    void *unit = SM_OWNER(owner)->GetUnit();
    if (!unit)
        return false;
    InitUnitOrders(unit);
    return true;
}

// FUNCTION: SH3 0x00516890
bool CTrueDebugAction::Execute(void *owner, char *args)
{
    return true;
}
inline OrdersQueue::OrdersQueue(sRuntimeInstance **list) : InOutCmd(list) {} bool OrdersQueue::IsKindOf(unsigned int classID) { return classID == OrdersQueue::CLASS_ID || classID == InOutCmd::CLASS_ID || sController::IsKindOf(classID); }
// FUNCTION: SH3 0x005168d0
void OrdersQueue::Reset()
{
    memset(s_params, 0, sizeof(s_params));
    for (int i = 0; i < MAX_QUEUED_ORDERS; i++)
        s_orders[i] = 0;
    sController::Reset();
}

// FUNCTION: SH3 0x00516940
void OrdersQueue::LoadConfig(CIniFile *ini)
{
    memset(s_strings, -1, sizeof(s_strings));
    int nbCmds = ini->GetPrivateProfileIntA("Commands", "CommandsNb", 0);
    for (int i = 0; i < nbCmds; i++) {
        char section[32];
        sprintf(section, "Cmd%d", i);
        int cmd = CMD_ID(SH3Commands::GetCommandID(ini->GetPrivateProfileStringPtr(section, "Name", "")));
        if (cmd)
            s_strings[cmd] = ini->GetPrivateProfileIntA(section, "Str", -1);
    }
}

// FUNCTION: SH3 0x005169f0
bool OrdersQueue::QueueOrder(int cmd, int p1, int p2, int p3)
{
    int i;
    for (i = 0; i < MAX_QUEUED_ORDERS; i++)
        if (!s_orders[i])
            break;
    if (i > 0 && s_orders[i - 1] == cmd && s_params[i - 1].p[0] == p1 && s_params[i - 1].p[1] == p2
        && s_params[i - 1].p[2] == p3)
        return false;
    if (i == MAX_QUEUED_ORDERS)
        return false;
    s_orders[i] = cmd;
    s_params[i].p[0] = p1;
    s_params[i].p[1] = p2;
    s_params[i].p[2] = p3;
    return true;
}

// FUNCTION: SH3 0x00516b20
void OrdersQueue::Report(int station, int msg, int type, float value)
{   A_L1();  // FITTED: late inline (emission order, see line 30; no code)
    char text[512];
    STAB_DO(char *fmt_ = g_MenuStrings.GetString(msg); if (StabFmtOk(fmt_, "f", sizeof(text), 0)) sprintf(text, fmt_, (double)(int)value); else StabFmtPlain(text, fmt_, sizeof(text))) STAB_ORIG(sprintf(text, g_MenuStrings.GetString(msg), (double)(int)value))   // UI-12
    GAME_INTERFACE()->m_msgBox->PostLogMessage(text, station, (CGameSimView *)GAME_INTERFACE(), type, false, 0);
}
void OrdersQueue::OnContextChanged(unsigned short context) { A_L2(); }  // FITTED: late inline (emission order, see line 30; no code)
// FUNCTION: SH3 0x00516be0
void OrdersQueue::Execute(int cmd, int p1, int p2, int p3)
{   A_L2();  // FITTED: late inline (emission order, see line 30; no code)
    if (!(cmd & CMDF_CREW))
        return;
    cmd &= ~CMDF_CREW;
    int member = GetCrewMemberOfCommand(cmd);
    if (!IsCrewOrderAccepted(cmd, member)) {
        SH3Commands::PostCommand(cmd, p1, STAB_SEL(p2, 0), STAB_SEL(p3, 0));   // UI-45: with its parameters
        return;
    }
    int station = GetStation(member);
    if (station != -1) {
        CGameInterface *gi = SH3Commands::s_pSH3Commands ? (CGameInterface *)SH3Commands::s_pSH3Commands->target : 0;
        if (STAB_SEL(gi && gi->m_msgBox && !gi->m_msgBox->IsCrewSlotFilled(station), !gi->m_msgBox->IsCrewSlotFilled(station))) {   // UI-26: no interface
            Report(-1, 0x136a, -1, 0);
            return;
        }
    }
    QueueOrder(cmd, p1, p2, p3);
}

// Removes the first queued order of `member`, executes it and announces it.
// FUNCTION: SH3 0x00516c90
int OrdersQueue::PopOrder(int member, int *params)
{   A_L2();  // FITTED: late inline (emission order, see line 30; no code)
    int cmd = 0;
    int i;  // FITTED: the search loop breaks out; the cmd test after it (0 exits threaded)
    for (i = 0; member != -1 && i < MAX_QUEUED_ORDERS; i++)
        if (GetCrewMemberOfCommand(s_orders[i]) == member) {
            cmd = s_orders[i];
            // The three parameters are an array copied by a loop (c2 unrolls it; the unrolled
            for (int k = 0; k < 3; k++)     // copies keep their own address arithmetic)
                params[k] = s_params[i].p[k];
            break;
        }
    if (!cmd)
        return 0;
    for (int j = i; j < MAX_QUEUED_ORDERS - 1; j++) {
        s_orders[j] = s_orders[j + 1];
        // (the shift loop's pointer is then formed again from j: `lea eax, [ebx + ebx*2]`,
        for (int k = 0; k < 3; k++)     // not from the search loop's i * 12)
            s_params[j].p[k] = s_params[j + 1].p[k];
    }
    s_orders[MAX_QUEUED_ORDERS - 1] = 0;
    s_params[MAX_QUEUED_ORDERS - 1].p[0] = 0;
    s_params[MAX_QUEUED_ORDERS - 1].p[1] = 0;
    s_params[MAX_QUEUED_ORDERS - 1].p[2] = 0;

    EnterContext("Game");
    SH3Commands::PostCommand(cmd, params[0], params[1], params[2]);
    SH3Commands::PopContext();

    float value = *(float *)&params[0];
    switch (CMD_ID(cmd)) {
    case CMD_Set_speed:
        Report(0, 0x114a, -1, fabsf(value) * 1.94175f);
        break;
    case CMD_Rudder_amidship:
        value = 0;
    case CMD_Set_rudder:
        if (value == 0)
            Report(0, 0x404, -1, value);
        else
            Report(0, value > 0 ? 0x1130 : 0x1131, -1, fabsf(value));
        break;
    case CMD_Set_course:
        value += g_pOwnContact->heading;
        if (value < 0)
            value += 360.0f;
        if (value >= 360.0f)
            value -= 360.0f;
        Report(0, 0x114c, -1, (float)(int)value);
        break;
    }
    return cmd;
}

// Looks for a queued order of the crew member `name` (or of the member that
// executes command `name`) and publishes its parameters.
// FUNCTION: SH3 0x00516ee0
bool OrdersQueue::PeekOrder(char *name, void *unit, int *p1, int *p2, int *p3)
{   A_L2();  // FITTED: late inline (emission order, see line 30; no code)
    if (!s_orders[0])
        return false;
    bool found = false;
    int cmdId = 0;
    int member = GetCrewGroup(name);
    if (member == -1) {
        cmdId = SH3Commands::GetCommandID(name);
        member = GetCrewMemberOfCommand(cmdId);
    }
    for (int i = 0; i < MAX_QUEUED_ORDERS; i++) {
        if (!s_orders[i])
            break;
        if (member == GetCrewMemberOfCommand(s_orders[i])) {
            if (cmdId && cmdId != CMD_ID(s_orders[i]))
                break;
            int cmd = s_orders[i];
            Params p; for (int k = 0; k < 3; k++) p.p[k] = s_params[i].p[k];   // the array copied by a loop, as in PopOrder (a struct copy goes through a pointer)
            found = true;
            if (p1)
                *p1 = p.p[0];
            if (p2)
                *p2 = p.p[1];
            if (p3)
                *p3 = p.p[2];
            float value = *(float *)&p.p[0];
            IVariables *vars = GetDefaultSet();
            switch (CMD_ID(cmd)) {
            case CMD_Set_speed:
                vars->SetFloat("NewSpeed", fabsf(value) * 1.94175f);
                break;
            case CMD_Rudder_amidship:
                value = 0;
            case CMD_Set_rudder:
                vars->SetFloat("NewRudder", fabsf(value));
                break;
            case CMD_Set_depth:
                vars->SetFloat("NewDepth", value);
                break;
            case CMD_Maintain_current_depth:
                vars->SetFloat("CrtDepth", value);
                break;
            case CMD_Set_course:
                value += g_pOwnContact->heading;
                if (value < 0)
                    value += 360.0f;
                if (value >= 360.0f)
                    value -= 360.0f;
                vars->SetFloat("NewCourse", (float)(int)value);
                break;
            case CMD_Report_depth_under_keel:
                GetDefaultSet()->SetFloat("DepthUnderKeel", value);
                break;
            }
            break;
        }
    }
    return found;
}

// FUNCTION: SH3 0x005172c0
bool COrderAction::Execute(void *owner, char *args)
{   A_L3();  // FITTED: late inline (emission order, see line 30; no code)
    void *unit = SM_OWNER(owner)->GetUnit();
    if (!unit)
        return false;
    return OrdersQueue::PeekOrder(args, unit, 0, 0, 0) ? true : false;
}

// FUNCTION: SH3 0x005172f0
bool CEndOrderAction::Execute(void *owner, char *args)
{   A_L3();  // FITTED: late inline (emission order, see line 30; no code)
    void *unit = SM_OWNER(owner)->GetUnit();
    if (!unit || !SH3Commands::s_pSH3Commands)
        return false;
    int cmd, state;
    if (GetUnitPendingOrder(unit, &cmd, &state)) {
        int member = GetCrewMemberOfCommand(cmd);
        if (cmd) {
            int params[3];
            cmd = OrdersQueue::PopOrder(member, params);
            if (cmd) { int id = OrdersQueue::s_strings[CMD_ID(cmd)]; if (g_MenuStrings.GetString(id))   // FITTED (hA2): an int local for the string id (item 21)
                OrdersQueue::Report(OrdersQueue::GetStation(member), OrdersQueue::s_strings[CMD_ID(cmd)], -1,
                                    *(float *)&params[0]); }
        }
    }
    return true;
}

// FUNCTION: SH3 0x005173b0
bool COrderPositiveValAction::Execute(void *owner, char *args)
{   A_L3();  // FITTED: late inline (emission order, see line 30; no code)
    void *unit = SM_OWNER(owner)->GetUnit();
    float value;
    if (!unit)
        return false;
    if (!OrdersQueue::PeekOrder(args, unit, (int *)&value, 0, 0))
        return false;
    return value >= 0;
}

// FUNCTION: SH3 0x00517400
bool COrderNegativeValAction::Execute(void *owner, char *args)
{   A_L3();  // FITTED: late inline (emission order, see line 30; no code)
    void *unit = SM_OWNER(owner)->GetUnit();
    float value;
    if (!unit)
        return false;
    if (!OrdersQueue::PeekOrder(args, unit, (int *)&value, 0, 0))
        return false;
    return value < 0;
}

// FUNCTION: SH3 0x00517450
bool CEndOrderDebugAction::Execute(void *owner, char *args)
{   A_L3();  // FITTED: late inline (emission order, see line 30; no code)
    void *unit = SM_OWNER(owner)->GetUnit();
    if (!unit || !SH3Commands::s_pSH3Commands)
        return false;
    int cmd, state;
    if (GetUnitPendingOrder(unit, &cmd, &state)) {
        int params[3];
        if (OrdersQueue::PopOrder(GetCrewMemberOfCommand(cmd), params)) {
            char text[256] = "";
            sprintf(text, "The graph %s doesn't know this command. The source state was: %s",
                    SM_OWNER(owner)->GetGraph()->GetName(), args);
        }
    }
    return true;
}
inline void A_L1() {} inline void A_L2() { A_L2b(); } inline void A_L2b() {} inline void A_L3() { A_L3b(); } inline void A_L3b() { A_L3c(); } inline void A_L3c() {}  // FITTED (emission order, see line 30)
// (The InOutCmd base class 0x517500-0x51758f is InOutCmd.cpp, the library's last object: fableL7.)
