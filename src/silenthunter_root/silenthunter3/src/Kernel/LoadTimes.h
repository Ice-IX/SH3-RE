// LoadTimes.h - communitypatches.ini [Debug] LoadTimeLog=1: wall-clock times of the game's loads, written to
// LoadTimes.log next to sh3.exe (docs/stability/LOAD_TIMES.md).  [Debug] LateBindingCheck=1 (with LoadTimeLog=1):
// the late-binding solver's index (LateBindIndex.cpp, [Stability] FixLateBindingIndex) is checked against the
// original search on every lookup; a disagreement is written to the same log.
//
// Kernel.dll owns the switches, the records and the file (Kernel/LoadTimes.cpp).  The other images reach it through
// ONE export of Kernel.dll, Sh3LoadTimeApi, which returns the table below.  They look the export up with
// GetProcAddress (SH3LoadTimesGet, at their own initialisation, after Kernel.dll's), so an image without our
// Kernel.dll (a test program, an original Kernel.dll) gets NULL and logs nothing.  With LoadTimeLog=0 every hook
// is one test of a pointer (or of a flag) that is NULL (0): nothing is timed, allocated or written.
//
// Nothing here changes what the game does: the records are written to the log only; the memory for them comes from
// a private heap (HeapCreate), so even the game's heap sees the same allocations as with the log off.
//
// Hooks (what is timed where):
//   sh3.exe       the loads and their phases (SH3/Pages/PageGame.cpp, PageMuseum.cpp, game/scene.cpp), the first
//                 frame after a load (SH3/Main.cpp DoFrame): LoadBegin / Phase / LoadReady / Frame
//   FileManager   CIniFile::CreateIniData (kind ini), CTextFile from AssignFile to its close (kind text, with the
//                 time spent in NewLine), FileRead (kind read)
//   Kernel        cAnswer::Load (kind scene: one .dat/.sim/.zon/.dsd/.cam/.anm/... file, with the time of the
//                 late-binding passes it ran), sTexture::Load of a TGA (kind texture), every
//                 sRuntimeInstance::SolveLateBindings call (Runtime.cpp)
#ifndef KERNEL_LOADTIMES_H
#define KERNEL_LOADTIMES_H

#include <windows.h>

#define SH3_LOADTIMES_VERSION 1
#define SH3_LOADTIMES_EXPORT "Sh3LoadTimeApi"   // (sorts after SetMultiSampling: the new exports keep their ordinals)

// file kinds (SH3LoadTimes::File)
enum {
    LT_SCENE = 0,       // Kernel cAnswer::Load: a scene file (bytes: the file's chunk data)
    LT_INI,             // FileManager CIniFile::CreateIniData (bytes: the characters read)
    LT_TEXT,            // FileManager CTextFile, open to close (bytes: the read position at the close; inner: NewLine)
    LT_TEXTURE,         // Kernel sTexture::Load of a TGA image (bytes: the texture's memory)
    LT_READ,            // FileManager FileRead (bytes: the bytes read)
    LT_KINDS
};

struct sBind;
typedef void (__cdecl *SH3BindCallback)(sBind *b);     // a late-binding callback (sRuntimeInstance::Bind)

struct SH3LoadTimes
{
    int version;                    // SH3_LOADTIMES_VERSION
    int logOn;                      // [Debug] LoadTimeLog
    int bindCheck;                  // [Debug] LateBindingCheck
    // a load: kind ("mission", "save", "museum", "library"), the multiplayer master's mode (-1: none); the load
    // ends at the first Frame() after LoadReady() (sh3.exe's DoFrame), and the log is written then
    void (__cdecl *LoadBegin)(const char *kind, int mode);
    void (__cdecl *LoadReady)(void);
    void (__cdecl *Frame)(void);
    // a phase of the current load (nested; name: a string literal of the caller)
    void (__cdecl *PhaseBegin)(const char *name);
    void (__cdecl *PhaseEnd)(void);
    // one file: kind (LT_*), name, bytes, the time (QueryPerformanceCounter ticks) and the part of it spent in
    // the kind's inner step (scene: late binding; text: NewLine)
    void (__cdecl *File)(int kind, const char *name, unsigned int bytes, LONGLONG ticks, LONGLONG inner);
    // the test harness only (src/tests/Kernel/test_late_binding.cpp; sh3.exe never calls it): 1 = the late-binding
    // index keeps the LAST object it meets for an ID, a deliberately wrong index for the test's teeth
    void (__cdecl *SetBindTestOrder)(int lastWins);
    // the test harness only: Kernel's own late-binding callbacks (0 AssignBinding, 1 CloneGeometry,
    // 2 AddVisibleSector; else NULL), which the index treats as not changing the searched world
    SH3BindCallback (__cdecl *BindCallback)(int which);
};

typedef const SH3LoadTimes *(__cdecl *SH3LoadTimesFn)(void);

static inline LONGLONG LtNow()
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

#ifdef KERNEL_EXPORTS
// ---- inside Kernel.dll (LoadTimes.cpp) ----
extern "C" int g_krnLtOn;           // [Debug] LoadTimeLog
extern "C" int g_krnLbCheck;        // [Debug] LateBindingCheck
extern "C" int g_krnLbTestOrder;    // SetBindTestOrder (the test harness only)

// One sRuntimeInstance::SolveLateBindings call (Runtime.cpp).
struct KrnLbPass
{
    int once;                       // 1: Bind's solve (the first pending binding only), 0: a full pass
    int solver;                     // 0: the original search, 1: the index ([Stability] FixLateBindingIndex)
    unsigned int pendingIn;         // bindings pending at the call
    unsigned int resolved;          // resolved (and deleted) by it
    unsigned int pendingOut;        // pending after it
    unsigned int listLookups;       // searches of a list (FindBypID, mode 0)
    unsigned int globalLookups;     // GlobalFind searches (four lists and their sub-objects, mode 1)
    unsigned int listMisses, globalMisses;
    unsigned int builds;            // indexes built (a list, or the global lists)
    unsigned int indexed;           // objects met while building them
    unsigned int dirty;             // callbacks after which the indexes were rebuilt (the world may have changed)
    unsigned int mismatches;        // LateBindingCheck: lookups where the index and the search disagreed
    int visitsKnown;                // 1: `visits` is exact (the index knows each object's place in the search order)
    unsigned long long visits;      // objects the original search visits for these lookups
    LONGLONG ticks;
};
void KrnLtFile(int kind, const char *name, unsigned int bytes, LONGLONG ticks, LONGLONG inner);
void KrnLtBindPass(const KrnLbPass *p);
void KrnLtText(const char *line);           // a line of the current load's report (LateBindingCheck findings)
const char *KrnLtSceneEnter(const char *file);   // cAnswer::Load: the scene file being loaded; returns the outer one
void KrnLtSceneLeave(const char *outer);
extern LONGLONG g_krnLtSceneBind;           // late-binding ticks of the scene file being loaded
// LateBindIndex.cpp: SolveLateBindings with the index ([Stability] FixLateBindingIndex) and / or the log's counters
void KrnSolveLateBindings(bool once, bool index);
SH3BindCallback KrnLbCallback(int which);
#else
// The table of Kernel.dll, or NULL (no such export: not our Kernel.dll; or a table of another version).
static inline const SH3LoadTimes *SH3LoadTimesGet()
{
    HMODULE k = GetModuleHandleA("Kernel.dll");
    SH3LoadTimesFn fn = k ? (SH3LoadTimesFn)GetProcAddress(k, SH3_LOADTIMES_EXPORT) : 0;
    const SH3LoadTimes *t = fn ? fn() : 0;
    return t && t->version == SH3_LOADTIMES_VERSION ? t : 0;
}
// The table when the log is on, else NULL: what the hooks of an image test.
static inline const SH3LoadTimes *SH3LoadTimesLog()
{
    const SH3LoadTimes *t = SH3LoadTimesGet();
    return t && t->logOn ? t : 0;
}
#endif

#endif
