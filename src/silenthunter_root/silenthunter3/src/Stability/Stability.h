// Stability.h -- the stage-2 fixes (docs/stability/STABILITY_FIXES.md, WRITING_FIXES.md): crash, hang, corruption
// and leak fixes.  One master switch, communitypatches.ini [Stability] Enabled (default 1; 0 = the original code
// paths).  Every build of this branch defines STAB_ENABLED (build_exe.py for sh3.exe, with STAB_EXE; build_dll.py
// and build_kernel.py unless --no-stability).  Without it StabOn() is 0 and the macros compile the fixes out, so a
// test or tool that compiles a TU without the define still gets the original code.
//
//   STAB_RET(cond)            return;   when the fixes are on and cond holds (void functions)
//   STAB_RETV(cond, v)        return v; likewise
//   STAB_DO(stmt)             stmt runs only with the fixes on (stmt: no top-level comma)
//   STAB_ORIG(stmt)           stmt runs only with the fixes off (the original statement, replaced by a STAB_DO)
//   STAB_SEL(fixed, orig)     an expression: fixed with the fixes on, orig otherwise
//   StabOn()                  the switch itself, for an `if (StabOn()) { fixed } else { original }`
//
// Each use carries its BUG_AUDIT id in a comment.
#ifndef STABILITY_H
#define STABILITY_H

// Float faithfulness (docs/stability/FLOAT_RESTORE.md): StabOn() and STAB_FIX are plain memory reads, never a call.
// VC7.1 empties the x87 stack around every call, so a check that calls (as until 2026-11-29: a lazy read) makes it
// store the float values that are live across it to float / double and reload them, where the original kept them
// in 80-bit registers.  So every value is read once, before any game code runs, by a CRT initializer that
// Stability.h puts into the section .CRT$XCL (as `#pragma init_seg(lib)` does): the C runtime calls the .CRT$XC*
// pointers in name order, so these run before every C++ static constructor (.CRT$XCU), in sh3.exe before WinMain's
// static objects (Sensors.cfg's g_SensorsConfig), in a DLL in its DllMain (process attach) before the DLL's own
// constructors.  The variables start at 0, the original paths, and are volatile: cl assumes a TU's statics still
// hold their initial values while it inlines that TU's dynamic initializers, which would fold a read made by a
// static constructor to 0.
// VS2022 (STAB_SHARED): a static pointer that no code reads is dropped, by /Zc:inline and by /LTCG (Kernel, SH3Sim)
// even under /Zc:inline-, and the switches would stay 0.  So there each module has ONE switch variable, reader and
// .CRT$XCL pointer per switch (selectany, kept by /include): the files of a module that use a switch share it (every
// STAB_SWITCH of a name has the same default).  VC7.1 keeps the static per-file form.
#if defined(STAB_ENABLED)
#pragma section(".CRT$XCL", read, write)
typedef void (__cdecl *StabInitFn)(void);
#if _MSC_VER >= 1900
#define STAB_SHARED
#define STAB_CRT_INIT(fn) \
    extern "C" __declspec(selectany) __declspec(allocate(".CRT$XCL")) StabInitFn StabCrt_##fn = fn; \
    __pragma(comment(linker, "/include:_StabCrt_" #fn))
#define STAB_VAR                extern "C" __declspec(selectany)    // the switch variables
#define STAB_INITFN             extern "C" inline                   // their readers
#define STAB_HELPER             inline                              // what the readers call
#else
#define STAB_CRT_INIT(fn)       __declspec(allocate(".CRT$XCL")) static StabInitFn fn##_crt = fn;
#define STAB_VAR                static
#define STAB_INITFN             static
#define STAB_HELPER             static
#endif
#endif
#if defined(STAB_ENABLED) && defined(STAB_EXE)
// sh3.exe: [Stability] Enabled, set by Stability.cpp's initializer; StabEnabledRead() reads it at any time (the
// first call reads the ini, also before the C runtime of sh3.exe is initialised: a DLL's DllMain).
extern "C" volatile int g_stabEnabled;
extern "C" int __cdecl StabEnabledRead(void);
static __inline int StabOn(void) { return g_stabEnabled; }
// File helpers for sh3.exe fixes (Stability.cpp).
extern "C" long __cdecl StabFileSize(const char *name);      // FileManager GetFileSize (0: missing)
extern "C" int __cdecl StabFileExists(const char *name);     // fopen "rb" succeeds
#elif defined(STAB_ENABLED)
#include <windows.h>
// A DLL: the exe's SH3_StabilityEnabled export (1 when the exe has none, e.g. an original sh3.exe), asked once per
// translation unit by its initializer (DllMain, under the loader lock: GetProcAddress and the export, which reads
// the ini with GetPrivateProfileStringA and needs none of sh3.exe's C runtime state, are safe there).
STAB_HELPER int StabEnabledRead(void)
{
    typedef int (__cdecl *StabFn)(void);
    StabFn fn = (StabFn)GetProcAddress(GetModuleHandleA(NULL), "SH3_StabilityEnabled");
    return fn ? fn() != 0 : 1;
}
STAB_VAR volatile int s_stabEnabled = 0;
STAB_INITFN void __cdecl StabInitEnabled(void) { s_stabEnabled = StabEnabledRead(); }
STAB_CRT_INIT(StabInitEnabled)
static __inline int StabOn(void) { return s_stabEnabled; }
#else
static inline int StabOn(void) { return 0; }     // compiled without the fixes
// Declared here too (N-EXE-04): PageReplay.cpp calls it in an arm behind STAB_FIX, which is the constant false in
// this configuration; the compiler drops the arm, but it must still parse.  (No definition: Stability.cpp is empty.)
extern "C" int __cdecl StabFileExists(const char *name);
#endif
// value helpers for the fixed expressions
static inline int StabClamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline int StabWrap(int v, int n) { return n > 0 ? (v % n + n) % n : 0; }   // v into 0..n-1; 0 if n <= 0
// a peer- or data-supplied relative file name that could leave its folder (absolute, a drive, "..")
static inline bool StabUnsafeRelPath(const char *n)
{
    if (!n || !n[0] || n[0] == '/' || n[0] == '\\')
        return true;
    for (const char *p = n; *p; p++)
        if (*p == ':' || (p[0] == '.' && p[1] == '.'))
            return true;
    return false;
}
static inline int StabIEq(const char *a, const char *b)       // ASCII case-insensitive equality (no CRT call)
{
    for (;; a++, b++) {
        char x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
        if (x != y)
            return 0;
        if (!x)
            return 1;
    }
}
static inline char *StabCopy(char *d, const char *s, unsigned int n)   // strcpy cut to n - 1 characters
{
    unsigned int i = 0;
    for (; i + 1 < n && s[i]; i++)
        d[i] = s[i];
    d[i] = 0;
    return d;
}
// [Stability] IniParserFix (INI-PARSER, docs/stability/GAMEPLAY_FIXES.md): a name read from a game ini value without
// its leading / trailing spaces and tabs.  StabTrimBlanks trims s in place (s is the caller's copy); StabTrimCopy
// writes the trimmed copy of s to buf and returns buf, or s itself when the trimmed text does not fit in `size`
// bytes.  NULL stays NULL.  (Loops, no CRT call: not every module imports memmove.)
static inline bool StabIsBlank(char c) { return c == ' ' || c == '\t'; }
static inline char *StabTrimBlanks(char *s)
{
    if (!s)
        return s;
    const char *b = s;
    while (StabIsBlank(*b))
        b++;
    unsigned int n = 0;
    while (b[n])
        n++;
    while (n > 0 && StabIsBlank(b[n - 1]))
        n--;
    for (unsigned int i = 0; i < n; i++)       // (forward: b >= s)
        s[i] = b[i];
    s[n] = 0;
    return s;
}
static inline char *StabTrimCopy(char *s, char *buf, unsigned int size)
{
    if (!s)
        return s;
    const char *b = s;
    while (StabIsBlank(*b))
        b++;
    unsigned int n = 0;
    while (b[n])
        n++;
    while (n > 0 && StabIsBlank(b[n - 1]))
        n--;
    if (n >= size)
        return s;
    for (unsigned int i = 0; i < n; i++)
        buf[i] = b[i];
    buf[n] = 0;
    return buf;
}
#ifdef STAB_ENABLED
#define STAB_RET(cond)          if (StabOn() && (cond)) return;
#define STAB_RETV(cond, v)      if (StabOn() && (cond)) return v;
#define STAB_DO(stmt)           if (StabOn()) { stmt; }
#define STAB_ORIG(stmt)         if (!StabOn()) { stmt; }
#define STAB_SEL(fixed, orig)   (StabOn() ? (fixed) : (orig))
#else
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)         stmt;
#define STAB_SEL(fixed, orig)   (orig)      /* parenthesised as the enabled form: STAB_SEL(...)->m (audit3 A3-COL-10) */
#endif

// Category B (docs/stability/GAMEPLAY_FIXES.md): a fix a player can notice has its own switch,
// communitypatches.ini [Stability] <Name>=1/0, on top of Enabled (Enabled=0 turns every B fix off as well).
//
//   STAB_SWITCH(Name, def)      once per file that uses the switch, at file scope: def is the default when the
//                               ini has no such key (the Default column of GAMEPLAY_FIXES.md; re/tests/
//                               test_stab_switches.py checks code, ini and list agree)
//   STAB_FIX(Name)              an expression: 1 when Enabled=1 and the switch is on
//   STAB_FIX_SEL(Name, f, o)    f when STAB_FIX(Name), o otherwise
//
// The value is read once per file and switch, by the file's .CRT$XCL initializer (before every static constructor and
// before WinMain), and then STAB_FIX reads a plain int (no call: the float-faithfulness note at StabOn above).  The
// exe reads communitypatches.ini next to sh3.exe at each request (Stability.cpp), so a switch also works in code
// that runs before WinMain (static constructors, e.g. Sensors.cfg's reader).  A switch that moved here from another section is read under its old
// name when [Stability] lacks it (Stability.cpp kOldNames: IniParserFix <- [Misc] / [GWX] IniNewSectionFix).
// an ini value as a switch: missing or empty = def; off = "0" alone or followed by a blank or an inline comment
// ("0 ; off": GetPrivateProfileString keeps the comment), or "off" / "false" / "no" (any case); any other value
// = on ("00" stays on).  A2-CPK-13
static inline int StabSwitchValue(const char *v, int def)
{
    if (!v || !v[0])
        return def != 0;
    if (v[0] == '0' && (v[1] == 0 || v[1] == ' ' || v[1] == '\t' || v[1] == ';'))
        return 0;
    char w[8];
    unsigned int i = 0;
    for (; i + 1 < sizeof(w) && v[i] && v[i] != ' ' && v[i] != '\t' && v[i] != ';'; i++)
        w[i] = v[i];
    w[i] = 0;
    if (v[i] == 0 || v[i] == ' ' || v[i] == '\t' || v[i] == ';')    // the whole first word fit
        if (StabIEq(w, "off") || StabIEq(w, "false") || StabIEq(w, "no"))
            return 0;
    return 1;
}
#if defined(STAB_ENABLED) && defined(STAB_EXE)
extern "C" int __cdecl StabSwitchRead(const char *name, int def);   // Stability.cpp
#elif defined(STAB_ENABLED)
// A DLL: the exe's SH3_StabilitySwitch export; without it (an original sh3.exe) the default.
STAB_HELPER int StabSwitchRead(const char *name, int def)
{
    typedef int (__cdecl *SwFn)(const char *, int);
    SwFn fn = (SwFn)GetProcAddress(GetModuleHandleA(NULL), "SH3_StabilitySwitch");
    return fn ? fn(name, def) != 0 : def != 0;
}
#else
static inline int StabSwitchRead(const char *, int) { return 0; }
#endif
#ifdef STAB_ENABLED
// the value read by a .CRT$XCL initializer (above: before any game code; Enabled is asked again, not taken from
// StabOn(), so the order of the initializers does not matter); STAB_FIX is a read of the volatile int
#define STAB_SWITCH(Name, def) \
    STAB_VAR volatile int s_stabSw_##Name = 0; \
    STAB_INITFN void __cdecl StabInitSw_##Name(void) { s_stabSw_##Name = StabEnabledRead() && StabSwitchRead(#Name, def); } \
    STAB_CRT_INIT(StabInitSw_##Name) \
    static __inline int StabSw_##Name() { return s_stabSw_##Name; }
#define STAB_FIX(Name)              (s_stabSw_##Name != 0)
#else
// compiled without the fixes: a constant 0, so the fixed paths drop out and the original code remains
#define STAB_SWITCH(Name, def)      static inline int StabSw_##Name() { return 0; }
#define STAB_FIX(Name)              (false && StabSw_##Name())
#endif
#define STAB_FIX_SEL(Name, f, o)    (STAB_FIX(Name) ? (f) : (o))

#endif  // STABILITY_H
