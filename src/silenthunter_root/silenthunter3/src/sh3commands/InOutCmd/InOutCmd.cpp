// InOutCmd.cpp -- InOutCmd, the base class of the command handlers (SH3Commands.h): the last
// object of the sh3commands library, 0x517500-0x51758f.  Reconstructed; addresses refer to the
// vanilla 1.4b sh3.exe.  File name from the directory (no __FILE__ string).
//
// Split from AI_SM_Actions.cpp: in sh3.exe it is an object of its own, behind AI_SM_Actions.obj
// (its .rdata, the InOutCmd vftable 0x532dc8, follows AI_SM_Actions.obj's last literal 0x532dbc).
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
