// Stability.h -- the category A fixes of stage 2 (docs/stability/STABILITY_FIXES.md): crash, hang, corruption
// and leak fixes that keep the original behaviour in every case that does not fault.  One master switch,
// communitypatches.ini [Stability] Enabled (default 1; 0 = the original code paths, for comparisons).
//
// Only our changed builds define STAB_ENABLED: re/tools/build_cp.py for sh3.exe in every mode (cp, mod,
// cp+mod), re/tools/build_dll.py --stability for Kernel and the DLLs (build.ps1 passes it except with -Mode
// vanilla).  Without it every macro below expands to the original code, so the byte-identical sh3.exe, the
// byte-level relink layouts and the vanilla-mode DLLs are unchanged.
//
// A fix is a macro on an EXISTING line, never a new line: Main.cpp, input.cpp and many TUs pass __LINE__ to
// the allocator, so no line may move.  VC7.1 has no variadic macros, hence the fixed shapes:
//
//   STAB_RET(cond)            return;   when the fixes are on and cond holds (void functions)
//   STAB_RETV(cond, v)        return v; likewise
//   STAB_DO(stmt)             stmt runs only with the fixes on (stmt: no top-level comma)
//   STAB_ORIG(stmt)           stmt runs only with the fixes off (the original statement, replaced by a STAB_DO)
//   STAB_SEL(fixed, orig)     an expression: fixed with the fixes on, orig otherwise (and in the
//                             reference build, where it is just (orig))
//
// Each use carries its BUG_AUDIT id in a comment on the same line.
#ifndef STABILITY_H
#define STABILITY_H

#ifdef STAB_ENABLED
// 1 when the fixes apply.  sh3.exe (build_cp.py also defines STAB_EXE): Stability.cpp reads the ini once.  A DLL:
// the exe's SH3_StabilityEnabled export, asked once per translation unit (1 when the exe has none, e.g. an
// original sh3.exe); only a DLL that uses a STAB_ macro imports GetModuleHandleA / GetProcAddress for it.
#ifdef STAB_EXE
extern "C" int __cdecl StabOn(void);
// File helpers for sh3.exe fixes (Stability.cpp).  An exe fix must not reference an import its object did not
// reference before: link meets imports in object order and the import table would be reordered (build_cp.py
// checks it).  Stability.cpp is linked after every original object, so the imports it uses are met last.
extern "C" long __cdecl StabFileSize(const char *name);      // FileManager GetFileSize (0: missing)
extern "C" int __cdecl StabFileExists(const char *name);     // fopen "rb" succeeds
#else
#include <windows.h>
static int StabOn(void)
{
    static int s_stabOn = -1;
    if (s_stabOn < 0) {
        typedef int (__cdecl *StabFn)(void);
        StabFn fn = (StabFn)GetProcAddress(GetModuleHandleA(NULL), "SH3_StabilityEnabled");
        s_stabOn = fn ? fn() != 0 : 1;
    }
    return s_stabOn;
}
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
#define STAB_SEL(fixed, orig)   orig
#endif

#endif  // STABILITY_H
