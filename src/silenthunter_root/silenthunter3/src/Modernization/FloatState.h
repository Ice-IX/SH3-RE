// FloatState.h - the SSE control register at the start of every frame (docs/modernization/STAGE3_PLAN.md 3b, the
// float model). The VS2022 build computes in SSE2 (x86) / SSE (x64), whose rounding and denormal handling live in
// MXCSR; a driver, overlay or D3D wrapper loaded into the process can change it, as they can the x87 control word,
// which DoFrame (SH3/Main.cpp) already resets each frame. SH3_FRAME_MXCSR() puts back the value every thread starts
// with: round to nearest, all exceptions masked, flush-to-zero and denormals-are-zero off (0x1F80; the sticky
// exception flags cleared with it). The VC7.1 build (x87 only) gets an empty statement.
//
// SH3_X87_PC: the x87 precision DoFrame and EnvSim's JulianDay set (_controlfp(SH3_X87_PC, _MCW_PC)). The original
// sets 64-bit (_PC_64, 0), kept by the VC7.1 build. The VS2022 build uses 53-bit (_PC_53, the user's decision
// 2026-12-08): the x87 code cl still makes under /arch:SSE2 (a float / double return value arrives in st0 and the
// expression may finish there) then rounds as SSE2 double does (not near overflow / underflow: the wider exponent);
// a chain of float operations there keeps 53 bits between the steps x64 rounds to float (X4: vs/x87_sites.py lists
// them). x64 (3c) has no x87 precision control (its _controlfp rejects _MCW_PC: the invalid-parameter handler), so
// those lines are SH3_SET_X87_PC(): _controlfp(SH3_X87_PC, _MCW_PC) on x86, nothing on x64.
#ifndef SH3_FLOATSTATE_H
#define SH3_FLOATSTATE_H

#if defined(_MSC_VER) && _MSC_VER >= 1900
#define SH3_X87_PC 0x00010000u     /* _PC_53 */
#else
#define SH3_X87_PC 0               /* _PC_64, as the original */
#endif

#if defined(_MSC_VER) && _MSC_VER >= 1900 && (defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1))
#include <xmmintrin.h>
#define SH3_MXCSR_DEFAULT 0x1F80u
#define SH3_FRAME_MXCSR() _mm_setcsr(SH3_MXCSR_DEFAULT)
#else
#define SH3_FRAME_MXCSR() ((void)0)
#endif

#if defined(_M_X64)
#define SH3_SET_X87_PC() ((void)0)
#else
#define SH3_SET_X87_PC() _controlfp(SH3_X87_PC, 0x00030000u /* _MCW_PC */)
#endif

#include "Ftol.h"     // SH3_FTOL (D13): x86's float-to-int results on x64

#endif
