// Ftol.h - D13 (docs/modernization/STAGE3C_WORKPLAN.md): x86's float-to-integer results on x64.
//
// The x86 images convert a value that arrives on the x87 stack (the (int) of floor(x) or of any call that returns a
// float / double: cl keeps such a value in st0) through vs\shared\ftol_compat.cpp's helpers (_ftol2, _ftol2_sse,
// _ftoui2, _ftoul2_legacy ...): VC7.1's conversion, the 64-bit truncation toward zero with the indefinite value
// 0x8000000000000000 for NaN, infinity and |x| >= 2^63, of which a narrower cast keeps the low bits. So (int)3e9 is
// -1294967296 and (int)1e20 is 0 there. x64 converts inline (cvttsd2si r32: 0x80000000 for every value outside the int
// range) and would give other results for those values. vs\ftol_sites.py lists the x86 call sites of those helpers per
// function; each such cast is written SH3_FTOL(x) (or the form of its type below):
//
//   x86: exactly the cast as before (the same code: the value still goes through the x87 helper);
//   x64: cvttsd2si with a 64-bit destination (_mm_cvttsd_si64: the same 64-bit truncation and the same indefinite
//        value), then the low bits. A float or double value converts to double exactly, and the x87 path's rounding
//        and precision control do not matter: every double of magnitude 2^52 or more is an integer, and the values
//        where x87 rounding could reach the indefinite value (+-(2^63 - 0.5)) exist only at 64-bit precision.
//
// src/tests/Modernization/run_ftol.py proves x64 equal to x86 (edge cases and a random sample of every form).
// The VC7.1 build (no _M_X64) gets the plain casts.
#ifndef SH3_FTOL_H
#define SH3_FTOL_H

#if defined(_M_X64)
#include <emmintrin.h>
static __forceinline __int64 sh3_ftol64(double x) { return _mm_cvttsd_si64(_mm_set_sd(x)); }
#define SH3_FTOL(x)   ((int)sh3_ftol64(x))                      // (int)            _ftol2_sse / _ftol2
#define SH3_FTOS(x)   ((short)sh3_ftol64(x))                    // (short)          _ftol2_sse / _ftol2
#define SH3_FTOUL(x)  ((unsigned int)sh3_ftol64(x))             // (unsigned)       _ftoui2 / _ftoul2_legacy
#define SH3_FTOLL(x)  (sh3_ftol64(x))                           // (__int64)        _ftol2
#define SH3_FTOULL(x) ((unsigned __int64)sh3_ftol64(x))         // (unsigned __int64) _ftoul2_legacy
#else
#define SH3_FTOL(x)   ((int)(x))
#define SH3_FTOS(x)   ((short)(x))
#define SH3_FTOUL(x)  ((unsigned int)(x))
#define SH3_FTOLL(x)  ((__int64)(x))
#define SH3_FTOULL(x) ((unsigned __int64)(x))
#endif

#endif
