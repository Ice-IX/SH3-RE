// LoadTimes.cpp - communitypatches.ini [Debug] LoadTimeLog / LateBindingCheck (LoadTimes.h; user guide
// docs/stability/LOAD_TIMES.md): the records of the loads and LoadTimes.log next to sh3.exe.
//
// The switches are read once, by this object's static initializer when Kernel.dll loads (before any image that
// imports Kernel.dll initialises).  With LoadTimeLog=0 nothing below runs except Sh3LoadTimeApi (the table) and
// the ini read.  Memory: a private heap (HeapCreate), never the C runtime's, so the game's own allocations are the
// same with the log on.  The file is written with CreateFileA / WriteFile at the end of each load (the first frame
// after it) and when Kernel.dll unloads (the game's exit); the first write of a run starts the file anew.
//
// Report of one load (seconds; "inner" = the late-binding passes of a scene file, NewLine of a text file):
//   == load <n>: <kind> (mode <m>)  <total> s from the start to the first frame
//   phases           the sh3.exe phases, nested, with their times
//   files by kind    count, bytes, time and inner time per kind and file extension
//   slowest files    the 20 slowest files in full
//   late binding     the totals of the full passes and of Bind's single solves, then one line per full pass
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "../Stability/IniValue.h"     // StabSwitchValue
#include "LoadTimes.h"

extern "C" {
int g_krnLtOn = 0;
int g_krnLbCheck = 0;
int g_krnLbTestOrder = 0;
}
LONGLONG g_krnLtSceneBind = 0;

namespace
{
int s_logOn, s_check;               // the ini values (LtReadSettings)

// [Debug] LoadTimeLog and LateBindingCheck from communitypatches.ini next to sh3.exe (StabSwitchValue: 1/0, on/off,
// true/false, yes/no; anything else keeps the default, 0)
static void LtReadSettings()
{
    s_logOn = 0;
    s_check = 0;
    char path[MAX_PATH + 32];
    DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return;
    path[n] = 0;
    char *slash = strrchr(path, '\\');
    if (!slash)
        return;
    strcpy(slash + 1, "communitypatches.ini");
    char v[40];
    GetPrivateProfileStringA("Debug", "LoadTimeLog", "", v, sizeof(v), path);
    s_logOn = StabSwitchValue(v, 0);
    GetPrivateProfileStringA("Debug", "LateBindingCheck", "", v, sizeof(v), path);
    s_check = StabSwitchValue(v, 0);
}

// ------------------------------------------------------------------ memory (a private heap)
HANDLE s_heap;
void *LtAlloc(size_t n)
{
    if (!s_heap)
        s_heap = HeapCreate(0, 0, 0);
    return s_heap ? HeapAlloc(s_heap, HEAP_ZERO_MEMORY, n) : 0;
}
void *LtGrow(void *p, size_t n)
{
    if (!p)
        return LtAlloc(n);
    return HeapReAlloc(s_heap, HEAP_ZERO_MEMORY, p, n);
}
void LtFree(void *p)
{
    if (p && s_heap)
        HeapFree(s_heap, 0, p);
}

// a growable text buffer
struct Text
{
    char *p;
    size_t n, cap;
    void Add(const char *s, size_t len)
    {
        if (n + len + 1 > cap) {
            size_t c = cap ? cap * 2 : 0x10000;
            while (c < n + len + 1)
                c *= 2;
            char *q = (char *)LtGrow(p, c);
            if (!q)
                return;
            p = q;
            cap = c;
        }
        memcpy(p + n, s, len);
        n += len;
        p[n] = 0;
    }
    void F(const char *fmt, ...)
    {
        char line[1024];
        va_list a;
        va_start(a, fmt);
        int k = _vsnprintf(line, sizeof(line) - 1, fmt, a);
        va_end(a);
        line[sizeof(line) - 1] = 0;
        if (k < 0 || k > (int)sizeof(line) - 1)
            k = (int)strlen(line);
        Add(line, (size_t)k);
    }
    void Clear() { n = 0; if (p) p[0] = 0; }
};

// ------------------------------------------------------------------ the records of one load
enum { kMaxPhases = 512, kMaxDepth = 24, kTop = 20, kMaxAgg = 96 };
struct Phase { const char *name; int depth; LONGLONG start, ticks; };
struct FileRec { int kind; char name[120]; unsigned int bytes; LONGLONG ticks, inner; };
struct Agg { int kind; char ext[8]; unsigned int n; unsigned long long bytes; LONGLONG ticks, inner; };
struct PassRec { KrnLbPass p; char scene[72]; };
struct Sum
{
    unsigned int n, pendingInMax, builds, dirty, mismatches;
    unsigned long long pendingIn, resolved, listLookups, globalLookups, listMisses, globalMisses, indexed, visits;
    unsigned int visitsUnknown;
    LONGLONG ticks;
    void Add(const KrnLbPass &p)
    {
        n++;
        pendingIn += p.pendingIn;
        if (p.pendingIn > pendingInMax)
            pendingInMax = p.pendingIn;
        resolved += p.resolved;
        listLookups += p.listLookups;
        globalLookups += p.globalLookups;
        listMisses += p.listMisses;
        globalMisses += p.globalMisses;
        builds += p.builds;
        indexed += p.indexed;
        dirty += p.dirty;
        mismatches += p.mismatches;
        if (p.visitsKnown)
            visits += p.visits;
        else
            visitsUnknown++;
        ticks += p.ticks;
    }
};
struct Load
{
    bool open, ready;
    char kind[24];
    int mode, number;
    LONGLONG start;
    Phase phases[kMaxPhases];
    int nPhases, stack[kMaxDepth], depth, lostPhases;
    Agg agg[kMaxAgg];
    int nAgg;
    FileRec top[kTop];
    int nTop;
    unsigned int files;
    PassRec *passes;
    unsigned int nPasses, capPasses;
    Sum full, once;
    Text notes;                     // LateBindingCheck findings
    unsigned int noteLines;
};

Load *s_load;                       // the current load (or the records between loads: open == false)
int s_loads;                        // loads begun in this run
LONGLONG s_freq = 1;
bool s_fileStarted;                 // LoadTimes.log written once in this run (later writes append)
Text s_out;
const char *s_scene;                // the scene file cAnswer::Load is loading
LONGLONG s_firstTick;

double Sec(LONGLONG t) { return (double)t / (double)s_freq; }

void ResetLoad(Load *l)
{
    PassRec *keep = l->passes;
    unsigned int cap = l->capPasses;
    char *np = l->notes.p;
    size_t ncap = l->notes.cap;
    memset(l, 0, sizeof(*l));
    l->passes = keep;
    l->capPasses = cap;
    l->notes.p = np;
    l->notes.cap = ncap;
    l->notes.Clear();
    l->mode = -1;
}

const char *KindName(int k)
{
    static const char *const names[LT_KINDS] = { "scene", "ini", "text", "texture", "read" };
    return k >= 0 && k < LT_KINDS ? names[k] : "?";
}

void Ext(const char *name, char *ext)
{
    const char *dot = 0;
    for (const char *p = name; *p; p++)
        if (*p == '.')
            dot = p;
        else if (*p == '/' || *p == '\\')
            dot = 0;
    int i = 0;
    if (dot)
        for (dot++; *dot && i < 7; dot++)
            ext[i++] = (char)(*dot >= 'A' && *dot <= 'Z' ? *dot + 32 : *dot);
    ext[i] = 0;
}

void WriteOut()
{
    if (!s_out.n)
        return;
    char path[MAX_PATH + 32];
    DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return;
    path[n] = 0;
    char *slash = strrchr(path, '\\');
    if (!slash)
        return;
    strcpy(slash + 1, "LoadTimes.log");
    HANDLE h = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, 0, s_fileStarted ? OPEN_ALWAYS : CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE)
        return;
    s_fileStarted = true;
    SetFilePointer(h, 0, 0, FILE_END);
    DWORD w;
    WriteFile(h, s_out.p, (DWORD)s_out.n, &w, 0);
    CloseHandle(h);
    s_out.Clear();
}

void PassLine(const PassRec &r, unsigned int i)
{
    const KrnLbPass &p = r.p;
    s_out.F("  pass %u  %.6f s  pending %u -> %u  resolved %u  list %u (miss %u)  global %u (miss %u)", i,
            Sec(p.ticks), p.pendingIn, p.pendingOut, p.resolved, p.listLookups, p.listMisses, p.globalLookups,
            p.globalMisses);
    if (p.visitsKnown)
        s_out.F("  visits %I64u", p.visits);
    if (p.solver)
        s_out.F("  index builds %u objects %u dirty %u", p.builds, p.indexed, p.dirty);
    if (p.mismatches)
        s_out.F("  MISMATCHES %u", p.mismatches);
    s_out.F("  file %s\r\n", r.scene[0] ? r.scene : "-");
}

void SumLine(const char *what, const Sum &s)
{
    s_out.F("  %-6s calls %u  %.3f s  pending at entry: sum %I64u max %u  resolved %I64u  list lookups %I64u "
            "(miss %I64u)  global lookups %I64u (miss %I64u)", what, s.n, Sec(s.ticks), s.pendingIn, s.pendingInMax,
            s.resolved, s.listLookups, s.listMisses, s.globalLookups, s.globalMisses);
    if (s.n && !s.visitsUnknown)
        s_out.F("  objects visited by the search %I64u", s.visits);
    else if (s.n && s.visitsUnknown < s.n)
        s_out.F("  objects visited by the search %I64u (known for %u of the calls)", s.visits, s.n - s.visitsUnknown);
    if (s.builds)
        s_out.F("  index builds %u (objects %I64u, after a callback %u)", s.builds, s.indexed, s.dirty);
    if (s.mismatches)
        s_out.F("  MISMATCHES %u", s.mismatches);
    s_out.Add("\r\n", 2);
}

// The report of the current load (or of what was recorded between loads) into the file; the records are cleared.
void Report(bool frame)
{
    Load *l = s_load;
    if (!l)
        return;
    if (!l->open && !l->files && !l->nPhases && !l->full.n && !l->once.n && !l->noteLines)
        return;
    LONGLONG now = LtNow();
    if (!s_fileStarted && !s_out.n) {
        s_out.F("# SH3 load times (communitypatches.ini [Debug] LoadTimeLog; docs/stability/LOAD_TIMES.md)\r\n");
        s_out.F("# Kernel.dll %s, LateBindingCheck=%d, QueryPerformanceFrequency %I64d\r\n",
#if _MSC_VER >= 1900
                "VS2022",
#else
                "VC7.1",
#endif
                s_check, (long long)s_freq);
    }
    if (l->open)
        s_out.F("\r\n== load %d: %s (mode %d)  %.3f s from the start to %s\r\n", l->number, l->kind, l->mode,
                Sec(now - l->start), frame ? "the first frame" : (l->ready ? "the exit (no frame)" : "an unfinished end"));
    else
        s_out.F("\r\n== between loads (up to %.3f s after the start of the log)\r\n", Sec(now - s_firstTick));
    if (l->nPhases) {
        s_out.F("phases:\r\n");
        for (int i = 0; i < l->nPhases; i++) {
            const Phase &p = l->phases[i];
            s_out.F("  %*s%9.3f s  %s%s\r\n", p.depth * 2, "", Sec(p.ticks >= 0 ? p.ticks : now - p.start), p.name,
                    p.ticks >= 0 ? "" : " (not ended)");
        }
        if (l->lostPhases)
            s_out.F("  (%d more phases not recorded)\r\n", l->lostPhases);
    }
    if (l->files) {
        s_out.F("files by kind (%u files):\r\n", l->files);
        for (int i = 0; i < l->nAgg; i++) {
            const Agg &a = l->agg[i];
            s_out.F("  %-7s %-6s n %6u  bytes %12I64u  %9.3f s", KindName(a.kind), a.ext[0] ? a.ext : "-", a.n,
                    a.bytes, Sec(a.ticks));
            if (a.kind == LT_SCENE)
                s_out.F("  (late binding %.3f s)", Sec(a.inner));
            else if (a.kind == LT_TEXT)
                s_out.F("  (NewLine %.3f s)", Sec(a.inner));
            s_out.Add("\r\n", 2);
        }
        s_out.F("slowest %d files:\r\n", l->nTop);
        for (int i = 0; i < l->nTop; i++) {
            const FileRec &f = l->top[i];
            s_out.F("  %9.3f s  %-7s %10u B", Sec(f.ticks), KindName(f.kind), f.bytes);
            if (f.inner)
                s_out.F("  (inner %.3f s)", Sec(f.inner));
            s_out.F("  %s\r\n", f.name);
        }
    }
    if (l->full.n || l->once.n) {
        s_out.F("late binding (sRuntimeInstance::SolveLateBindings):\r\n");
        SumLine("full", l->full);
        SumLine("once", l->once);
        for (unsigned int i = 0; i < l->nPasses; i++)
            PassLine(l->passes[i], i + 1);
        if (l->nPasses < l->full.n)
            s_out.F("  (%u more full passes not listed)\r\n", l->full.n - l->nPasses);
    }
    if (l->noteLines) {
        s_out.F("LateBindingCheck:\r\n");
        s_out.Add(l->notes.p, l->notes.n);
    }
    WriteOut();
    ResetLoad(l);
}

bool Ready()
{
    if (!g_krnLtOn)
        return false;
    if (!s_load) {
        LARGE_INTEGER f;
        if (QueryPerformanceFrequency(&f) && f.QuadPart > 0)
            s_freq = f.QuadPart;
        s_firstTick = LtNow();
        s_load = (Load *)LtAlloc(sizeof(Load));
        if (!s_load) {
            g_krnLtOn = 0;
            return false;
        }
        ResetLoad(s_load);
    }
    return true;
}

// ------------------------------------------------------------------ the table's functions
void __cdecl ApiLoadBegin(const char *kind, int mode)
{
    if (!Ready())
        return;
    Report(false);                  // an unfinished load, or what came before
    Load *l = s_load;
    l->open = true;
    l->number = ++s_loads;
    l->mode = mode;
    strncpy(l->kind, kind ? kind : "?", sizeof(l->kind) - 1);
    l->start = LtNow();
}

void __cdecl ApiLoadReady()
{
    if (Ready() && s_load->open)
        s_load->ready = true;
}

void __cdecl ApiFrame()
{
    if (Ready() && s_load->open && s_load->ready)
        Report(true);
}

void __cdecl ApiPhaseBegin(const char *name)
{
    if (!Ready())
        return;
    Load *l = s_load;
    if (l->nPhases >= kMaxPhases || l->depth >= kMaxDepth) {
        l->lostPhases++;
        if (l->depth < kMaxDepth)
            l->stack[l->depth] = -1;
        l->depth++;
        return;
    }
    Phase &p = l->phases[l->nPhases];
    p.name = name ? name : "?";
    p.depth = l->depth;
    p.ticks = -1;
    l->stack[l->depth++] = l->nPhases++;
    p.start = LtNow();
}

void __cdecl ApiPhaseEnd()
{
    LONGLONG now = LtNow();
    if (!Ready())
        return;
    Load *l = s_load;
    if (l->depth <= 0)
        return;
    l->depth--;
    int i = l->depth < kMaxDepth ? l->stack[l->depth] : -1;
    if (i >= 0)
        l->phases[i].ticks = now - l->phases[i].start;
}

void __cdecl ApiFile(int kind, const char *name, unsigned int bytes, LONGLONG ticks, LONGLONG inner)
{
    KrnLtFile(kind, name, bytes, ticks, inner);
}

void __cdecl ApiSetBindTestOrder(int lastWins)
{
    g_krnLbTestOrder = lastWins != 0;
}

SH3BindCallback __cdecl ApiBindCallback(int which)
{
    return KrnLbCallback(which);
}

SH3LoadTimes s_api = { SH3_LOADTIMES_VERSION, 0, 0, ApiLoadBegin, ApiLoadReady, ApiFrame, ApiPhaseBegin,
                       ApiPhaseEnd, ApiFile, ApiSetBindTestOrder, ApiBindCallback };

// when Kernel.dll loads (the ini read) and unloads (the last report)
struct Init
{
    Init()
    {
        LtReadSettings();
        g_krnLtOn = s_logOn;
        g_krnLbCheck = s_logOn && s_check;     // (its findings go to the log)
        s_api.logOn = s_logOn;
        s_api.bindCheck = g_krnLbCheck;
    }
    ~Init()
    {
        if (g_krnLtOn && s_load) {
            Report(false);
            g_krnLtOn = 0;
        }
    }
} s_init;
}   // namespace

// ------------------------------------------------------------------ Kernel's own hooks
void KrnLtFile(int kind, const char *name, unsigned int bytes, LONGLONG ticks, LONGLONG inner)
{
    if (!Ready())
        return;
    Load *l = s_load;
    if (!name)
        name = "(no name)";
    l->files++;
    char ext[8];
    Ext(name, ext);
    int i;
    for (i = 0; i < l->nAgg && !(l->agg[i].kind == kind && !strcmp(l->agg[i].ext, ext)); i++)
        ;
    if (i == l->nAgg) {
        if (l->nAgg < kMaxAgg) {
            l->nAgg++;
            l->agg[i].kind = kind;
            strcpy(l->agg[i].ext, ext);
        } else {
            for (i = 0; i < l->nAgg && !(l->agg[i].kind == kind && !strcmp(l->agg[i].ext, "*")); i++)
                ;
            if (i == l->nAgg)
                i = l->nAgg - 1;    // (full: counted with the last kind)
        }
    }
    Agg &a = l->agg[i];
    a.n++;
    a.bytes += bytes;
    a.ticks += ticks;
    a.inner += inner;
    // the slowest kTop, slowest first
    if (l->nTop == kTop && l->top[kTop - 1].ticks >= ticks)
        return;
    int k = l->nTop < kTop ? l->nTop++ : kTop - 1;
    while (k > 0 && l->top[k - 1].ticks < ticks) {
        l->top[k] = l->top[k - 1];
        k--;
    }
    FileRec &f = l->top[k];
    f.kind = kind;
    strncpy(f.name, name, sizeof(f.name) - 1);
    f.name[sizeof(f.name) - 1] = 0;
    f.bytes = bytes;
    f.ticks = ticks;
    f.inner = inner;
}

void KrnLtBindPass(const KrnLbPass *p)
{
    if (!Ready())
        return;
    Load *l = s_load;
    if (p->once) {
        l->once.Add(*p);
        return;
    }
    l->full.Add(*p);
    if (l->nPasses >= l->capPasses) {
        unsigned int c = l->capPasses ? l->capPasses * 2 : 1024;
        if (c > 200000)
            return;                 // (a load with more passes than this: the rest are only summed)
        PassRec *q = (PassRec *)LtGrow(l->passes, c * sizeof(PassRec));
        if (!q)
            return;
        l->passes = q;
        l->capPasses = c;
    }
    PassRec &r = l->passes[l->nPasses++];
    r.p = *p;
    r.scene[0] = 0;
    if (s_scene) {
        strncpy(r.scene, s_scene, sizeof(r.scene) - 1);
        r.scene[sizeof(r.scene) - 1] = 0;
    }
}

void KrnLtText(const char *line)
{
    if (!Ready())
        return;
    Load *l = s_load;
    if (l->noteLines >= 1000) {
        if (l->noteLines++ == 1000)
            l->notes.F("  (more findings not listed)\r\n");
        return;
    }
    l->noteLines++;
    l->notes.F("  %s\r\n", line);
}

const char *KrnLtSceneEnter(const char *file)
{
    const char *outer = s_scene;
    s_scene = file;
    return outer;
}

void KrnLtSceneLeave(const char *outer)
{
    s_scene = outer;
}

// The table (LoadTimes.h).  Always returned, also with both switches off (logOn / bindCheck say so).
extern "C" __declspec(dllexport) const SH3LoadTimes *__cdecl Sh3LoadTimeApi(void)
{
    return &s_api;
}
