// MisConsole.cpp -- "showall"/"minspawnradius" developer console commands, created by
// CMisConsole::Init on the "GameConsole" runtime instance.
#include "MisConsole.h"
#include "MisUnitsConfig.h"            // CMisUnitsConfig (m_d28 minimum spawn radius, m_b84 "showall"); CGameSim
extern const float g_mc52c5a0 = -1000.0f; extern const float g_mc52c5a4 = -1000.0f;   // FITTED (fableL7): the object's plain .rdata 0x52c5a0-0x52c5a8, two -1000.0f no code reads (named header constants whose uses fold: kContactUnknown and the -1000 of CrewAI's / MisTDC's run; names unknown)
// FUNCTION: SH3 0x004c9940 -- CGameConsoleCommand::~CGameConsoleCommand (out of line)

// FUNCTION: SH3 0x004c9980
char* CGameConsoleCommand::GetHelp()
{
    return m_help.m_pBuf;
}

// FUNCTION: SH3 0x004c9990
int CShowAllCmd::Execute(int* argc, char** argv, IConsoleOutput* out)   // "showall 0|1"
{
    if (!*argc) {
        out->Print("\nArgument missing");
        return -1;
    }
    if (g_pSim && g_pSim->m_units)
        g_pSim->m_units->m_b84 = *argv[0] != '0';
    return 1;
}

// FUNCTION: SH3 0x004c99e0
int CMinSpawnRadiusCmd::Execute(int* argc, char** argv, IConsoleOutput* out)   // "minspawnradius <metres>": units closer than this are not spawned
{
    if (!*argc) {
        out->Print("\nArgument missing");
        return -1;
    }
    int meters = atoi(argv[0]);
    if (g_pSim && g_pSim->m_units)
        g_pSim->m_units->m_d28 = meters;
    return 1;
}

// FUNCTION: SH3 0x004c9a40
// IInit::vf01 (Utils.h, inline: return false)
inline CMisConsole::CMisConsole() : m_pShowAll(0), m_pMinSpawn(0) { IManagerInit::GetInitManager()->Register(this, 0x544533b4, 1); }  inline CMisConsole::~CMisConsole() { delete m_pShowAll; delete m_pMinSpawn; }
// FUNCTION: SH3 0x004c9a50
bool CMisConsole::Shutdown(int)
{
    bool had = m_pShowAll != 0;
    delete m_pShowAll;
    m_pShowAll = 0;
    delete m_pMinSpawn;
    m_pMinSpawn = 0;
    return had;
}

// FUNCTION: SH3 0x004c9a90
// FUNCTION: SH3 0x004c9ab0
// FUNCTION: SH3 0x004c9b00
// (scalar deleting destructors of CConsoleCommand, CGameConsoleCommand, CShowAllCmd/CMinSpawnRadiusCmd)

// FUNCTION: SH3 0x004c9b20
bool CMisConsole::Init()
{
    sRuntimeInstance* rt = sRuntimeClass::Create("GameConsole", 0, 0, 0);
    if (rt) {
        IGameConsole* console = (IGameConsole*)rt->Message(0x3918b496, 0, 0);
        if (console) {
            // Both commands live until Shutdown() or exit.

            m_pShowAll = new(__FILE__, __LINE__) CShowAllCmd(console);

            m_pMinSpawn = new(__FILE__, __LINE__) CMinSpawnRadiusCmd(console);
            return true;
        }
    }
    return false;
}

// Registered with the init manager by its dynamic initializer; destroyed at exit.
// FUNCTION: SH3 0x0051b600
// FUNCTION: SH3 0x0051cc50
CMisConsole g_MisConsole;
