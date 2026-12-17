// LoadTimeHooks.h -- sh3.exe's hooks of communitypatches.ini [Debug] LoadTimeLog (Kernel/LoadTimes.h; user guide
// docs/stability/LOAD_TIMES.md): the loads and their phases.  Kernel.dll records them and writes LoadTimes.log.
//
// With the key off every hook is one test of g_sh3LtOn (0): no call, nothing else.  The hooks sit between whole
// statements of the load functions, where no float value is live (so the VC7.1 build keeps its x87 code there).
//   LT_LOAD_BEGIN(kind, mode)  a load starts (kind 0: CPageGame's, named by the multiplayer master's mode)
//   LT_LOAD_READY()            its functions returned: the load ends at the next frame
//   LT_FRAME()                 DoFrame (the first one after LT_LOAD_READY ends the load and writes its report)
//   LT_PHASE(name) / LT_PHASE_END()   a phase of the load (nested; name: a string literal)
#ifndef STABILITY_LOADTIMEHOOKS_H
#define STABILITY_LOADTIMEHOOKS_H

extern int g_sh3LtOn;                       // LoadTimeHooks.cpp: Kernel.dll's LoadTimeLog
void LtHookLoadBegin(const char *kind, int mode);
void LtHookLoadReady();
void LtHookFrame();
void LtHookPhase(const char *name);
void LtHookPhaseEnd();

#define LT_LOAD_BEGIN(kind, mode)   do { if (g_sh3LtOn) LtHookLoadBegin(kind, mode); } while (0)
#define LT_LOAD_READY()             do { if (g_sh3LtOn) LtHookLoadReady(); } while (0)
#define LT_FRAME()                  do { if (g_sh3LtOn) LtHookFrame(); } while (0)
#define LT_PHASE(name)              do { if (g_sh3LtOn) LtHookPhase(name); } while (0)
#define LT_PHASE_END()              do { if (g_sh3LtOn) LtHookPhaseEnd(); } while (0)

// A load of its own when none is open, else a phase of the open one (a function the game calls both inside a load
// and on its own, e.g. the museum's ShowUnit); ended when the guard goes out of scope.
int LtHookGuardBegin(const char *kind);         // 1 a load, 2 a phase
void LtHookGuardEnd(int how);
struct LtLoadGuard
{
    int how;
    explicit LtLoadGuard(const char *kind) { how = g_sh3LtOn ? LtHookGuardBegin(kind) : 0; }
    ~LtLoadGuard() { if (how) LtHookGuardEnd(how); }
};

#endif
