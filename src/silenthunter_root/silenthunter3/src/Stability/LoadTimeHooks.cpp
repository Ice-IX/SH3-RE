// LoadTimeHooks.cpp -- sh3.exe's side of communitypatches.ini [Debug] LoadTimeLog (LoadTimeHooks.h,
// Kernel/LoadTimes.h, docs/stability/LOAD_TIMES.md).  In the Stability folder because build_exe.py and
// vs/gen_projects.py compile every .cpp of it into sh3.exe; it has nothing to do with the stage-2 fixes.
//
// The table of Kernel.dll is looked up once, when sh3.exe initialises (Kernel.dll, which sh3.exe imports, read the
// key when it loaded); g_sh3LtOn is 1 only when the key is on.
#include "../Kernel/LoadTimes.h"
#include "LoadTimeHooks.h"

static const SH3LoadTimes *s_lt = SH3LoadTimesLog();
int g_sh3LtOn = s_lt != 0;
static int s_state;                 // 0 no load, 1 a load is open, 2 its functions returned (it ends at the next frame)

// kind 0: CPageGame::ResetAlpha's load, named by the multiplayer master's mode (PageGame.cpp)
void LtHookLoadBegin(const char *kind, int mode)
{
    if (!s_lt)
        return;
    if (!kind)
        kind = mode == 0 ? "mission or patrol start (mode 0)" : mode == 3 ? "in-mission save (mode 3)" :
               mode == 1 ? "multiplayer game (mode 1)" : mode == 2 ? "replay (mode 2)" : "game";
    s_lt->LoadBegin(kind, mode);
    s_state = 1;
}
void LtHookLoadReady()
{
    if (!s_lt)
        return;
    s_lt->LoadReady();
    if (s_state)
        s_state = 2;
}
void LtHookFrame()
{
    if (!s_lt)
        return;
    s_lt->Frame();
    if (s_state == 2)
        s_state = 0;
}
void LtHookPhase(const char *name) { if (s_lt) s_lt->PhaseBegin(name); }
void LtHookPhaseEnd() { if (s_lt) s_lt->PhaseEnd(); }
int LtHookGuardBegin(const char *kind)
{
    if (!s_lt)
        return 0;
    if (s_state == 1) {
        s_lt->PhaseBegin(kind);
        return 2;
    }
    LtHookLoadBegin(kind, -1);
    return 1;
}
void LtHookGuardEnd(int how)
{
    if (how == 2)
        LtHookPhaseEnd();
    else if (how == 1)
        LtHookLoadReady();
}
