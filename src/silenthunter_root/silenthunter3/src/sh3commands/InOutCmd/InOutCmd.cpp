// InOutCmd.cpp -- InOutCmd, the base class of the command handlers (SH3Commands.h): the last
// object of the sh3commands library, 0x517500-0x51758f.  Reconstructed; addresses refer to the
// vanilla 1.4b sh3.exe.  File name from the directory (no __FILE__ string).
//
// Split from AI_SM_Actions.cpp (fableL7).  Evidence that it is an object of its own: sh3.exe's
// .rdata has AI_SM_Actions.obj's last literal "OrdersQueue" 0x532dbc (the name given to
// g_OrdersQueueClass, used by its dynamic initializer, which is compiled behind every function
// of that object) in front of the InOutCmd vftable 0x532dc8, so the first user of that vftable
// (the constructor below) was compiled in a later object; and OrdersQueueClass::CreateInstance
// 0x516ae0 calls the constructor 0x517500 from in front of it, which one object cannot do (a
// function waits for its callees of the same translation unit).  As an object of its own the
// class is in sh3.exe's order as written: constructor, the two empty inline virtuals (both
// folded into 0x516bd0), IsKindOf, Action, and the implicit destructor's `??_G` last.
#include "../SH3Commands.h"

// FUNCTION: SH3 0x00517500
InOutCmd::InOutCmd(sRuntimeInstance **list) : sController(list)
{
    m_registered = false;
}

// FUNCTION: SH3 0x00517520
bool InOutCmd::IsKindOf(unsigned int classID)
{
    return classID == CLASS_ID || sController::IsKindOf(classID);
}

// FUNCTION: SH3 0x00517550
void InOutCmd::Action(float dt)
{
    if (!m_registered) {
        m_registered = true;
        SH3Commands::RegisterCmdHandler(this);
    }
}

// FUNCTION: SH3 0x00517570
// InOutCmd::`scalar deleting destructor'
