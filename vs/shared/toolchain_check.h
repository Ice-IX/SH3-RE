/* toolchain_check.h - the second layer of the VS2022 build's toolchain pin (stage 3a; docs/BUILDING.md
 * "Visual Studio 2022 build", docs/modernization/STAGE3A_WORKPLAN.md decision 6 and section 5).
 *
 * Forced into every C and C++ translation unit of sh3.sln (/FI, vs/props/sh3.common.props). The first layer
 * is vs/Directory.Build.targets (SH3CheckToolchain), which stops an MSBuild build whose VCToolsVersion /
 * Windows SDK differ from the pin before anything compiles; this header also catches a compile outside
 * MSBuild (a hand-made cl command line, a test harness) and a toolset folder that holds another cl.
 *
 * The expected value comes from the MSBuild property SH3PinMscFullVer (vs/Directory.Build.props, passed as
 * /DSH3_PIN_MSC_FULL_VER=...); the fallback below must stay equal to it.  0 means not pinned: a contributor's build
 * with the newest installed toolset (sh3paths.ini [toolset] pinned = 0; build_vs.cmd and vs/vs_toolset.py pass 0).
 * Plain C (no C++-only syntax): Sound.act's Wave.c and the third-party C libraries include it too.
 */
#ifndef SH3_TOOLCHAIN_CHECK_H
#define SH3_TOOLCHAIN_CHECK_H

#ifndef SH3_PIN_MSC_FULL_VER
#define SH3_PIN_MSC_FULL_VER 194435230      /* cl 19.44.35230 = MSVC toolset 14.44.35207 (VS 2022 17.14) */
#endif

#if !defined(_MSC_FULL_VER)
#error "toolchain_check.h: not the Microsoft C/C++ compiler. The VS2022 build is pinned to cl 19.44.35230 (MSVC toolset 14.44.35207)."
#elif SH3_PIN_MSC_FULL_VER != 0 && _MSC_FULL_VER != SH3_PIN_MSC_FULL_VER   /* 0: not pinned (sh3paths.ini pinned = 0) */
#error "toolchain_check.h: wrong compiler version. The VS2022 build is pinned to _MSC_FULL_VER 194435230 (cl 19.44.35230, MSVC toolset 14.44.35207). Install 'MSVC v143 - VS 2022 C++ x64/x86 build tools (v14.44-17.14)' in the Visual Studio Installer (Individual components) and build through build_vs.cmd / sh3.sln, which select it (VCToolsVersion)."
#endif

/* x86 (Win32), and x64 (stage 3c: the X1 audit compiles, vs/x64/audit_compile.py; the x64 build of X2) */
#if defined(_M_ARM64) || defined(_M_ARM64EC) || (!defined(_M_IX86) && !defined(_M_X64))
#error "toolchain_check.h: the VS2022 build is x86 (Win32) or x64 only."
#endif

/* the float model (STAGE3_PLAN 3b): /arch:SSE2 (_M_IX86_FP 2), so that the x86 build computes as the x64 build; not
 * /arch:IA32 (x87) and not /arch:AVX / AVX2 (FMA, other code generation), never /fp:fast.  The images and our math
 * library sh3libm (vs/thirdparty/musl) alike.  x64 is SSE2 without a switch (no _M_IX86_FP); AVX is refused there too */
#if defined(_M_IX86) && (!defined(_M_IX86_FP) || _M_IX86_FP != 2)
#error "toolchain_check.h: compile with /arch:SSE2 (the float model of STAGE3_PLAN 3b), not /arch:IA32 / AVX / AVX2."
#endif
#if defined(__AVX__)
#error "toolchain_check.h: compile with /arch:SSE2 (the float model of STAGE3_PLAN 3b), not /arch:IA32 / AVX / AVX2."
#endif
#if defined(_M_FP_FAST)
#error "toolchain_check.h: /fp:fast is not allowed (it deletes the NaN tests of the stage-2 fixes); use /fp:precise."
#endif

#if defined(__cplusplus) && defined(_MSVC_LANG) && _MSVC_LANG < 201703L
#error "toolchain_check.h: compile C++ with /std:c++17."
#endif

/* The section of the [Stability] switch initializers (Stability/Stability.h STAB_CRT_INIT), declared in EVERY
 * translation unit, with Stability.h's attributes.  Under /LTCG the code generator places an allocate()d selectany
 * variable according to the declarations of the module it generates it in, which need not be the file that defined
 * it: when that module never declared .CRT$XCL, the variable goes into a section named after itself, outside the
 * C runtime's initializer table, and the switch is never read (stays 0, the original behaviour, whatever the ini
 * says).  It happened in the x64 SH3Sim.act (seven switches, FixAIAfterLoad among them: the user's in-game test of
 * 2026-12-20, AIAfterLoad.log), whose link starts with files that do not include Stability.h; the x86 link did
 * not show it.  re/tools/check_crt_init.py checks every image's map. */
#ifdef _WIN64
#pragma section(".CRT$XCL", read)
#else
#pragma section(".CRT$XCL", read, write)
#endif

#endif /* SH3_TOOLCHAIN_CHECK_H */
