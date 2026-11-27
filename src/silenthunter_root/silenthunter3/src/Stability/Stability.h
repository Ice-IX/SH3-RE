// Stability.h -- the category A fixes of stage 2 (docs/stability/STABILITY_FIXES.md): crash, hang, corruption
// and leak fixes that keep the original behaviour in every case that does not fault.  One master switch,
// communitypatches.ini [Stability] Enabled (default 1; 0 = the original code paths, for comparisons).
//
// Only our changed builds define STAB_ENABLED: re/tools/build_cp.py for sh3.exe in every mode (cp, mod,
// cp+mod), re/tools/build_all_dlls.py --stability for the DLLs (build.ps1 passes it except with -Mode
// vanilla).  Without it every macro below expands to the original code, so the byte-identical sh3.exe, the
// byte-level relink layouts and the vanilla-mode DLLs are unchanged.
//
// A fix is a macro on an EXISTING line, never a new line: Main.cpp, input.cpp and many TUs pass __LINE__ to
// the allocator, so no line may move.  VC7.1 has no variadic macros, hence the fixed shapes:
//
//   STAB_RET(cond)            return;   when the fixes are on and cond holds (void functions)
//   STAB_RETV(cond, v)        return v; likewise
//   STAB_DO(stmt)             stmt runs only with the fixes on (stmt: no top-level comma)
//   STAB_SEL(fixed, orig)     an expression: fixed with the fixes on, orig otherwise (and in the
//                             reference build, where it is just (orig))
//
// Each use carries its BUG_AUDIT id in a comment on the same line.
#ifndef STABILITY_H
#define STABILITY_H

#ifdef STAB_ENABLED
// 1 when the fixes apply.  sh3.exe: Stability.cpp reads the ini once.  A DLL: StabilityClient.cpp asks the
// exe's SH3_StabilityEnabled export once (1 when the exe has none, e.g. an original exe).
extern "C" int __cdecl StabOn(void);
#define STAB_RET(cond)          if (StabOn() && (cond)) return;
#define STAB_RETV(cond, v)      if (StabOn() && (cond)) return v;
#define STAB_DO(stmt)           if (StabOn()) { stmt; }
#define STAB_SEL(fixed, orig)   (StabOn() ? (fixed) : (orig))
#else
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_SEL(fixed, orig)   (orig)
#endif

#endif  // STABILITY_H
