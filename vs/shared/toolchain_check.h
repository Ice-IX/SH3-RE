/* toolchain_check.h - the second layer of the VS2022 build's toolchain pin (stage 3a; docs/BUILDING.md
 * "Visual Studio 2022 build", docs/modernization/STAGE3A_WORKPLAN.md decision 6 and section 5).
 *
 * Forced into every C and C++ translation unit of sh3.sln (/FI, vs/props/sh3.common.props). The first layer
 * is vs/Directory.Build.targets (SH3CheckToolchain), which stops an MSBuild build whose VCToolsVersion /
 * Windows SDK differ from the pin before anything compiles; this header also catches a compile outside
 * MSBuild (a hand-made cl command line, a test harness) and a toolset folder that holds another cl.
 *
 * The expected value comes from the MSBuild property SH3PinMscFullVer (vs/Directory.Build.props, passed as
 * /DSH3_PIN_MSC_FULL_VER=...); the fallback below must stay equal to it.
 * Plain C (no C++-only syntax): Sound.act's Wave.c and the third-party C libraries include it too.
 */
#ifndef SH3_TOOLCHAIN_CHECK_H
#define SH3_TOOLCHAIN_CHECK_H

#ifndef SH3_PIN_MSC_FULL_VER
#define SH3_PIN_MSC_FULL_VER 194435230      /* cl 19.44.35230 = MSVC toolset 14.44.35207 (VS 2022 17.14) */
#endif

#if !defined(_MSC_FULL_VER)
#error "toolchain_check.h: not the Microsoft C/C++ compiler. The VS2022 build is pinned to cl 19.44.35230 (MSVC toolset 14.44.35207)."
#elif _MSC_FULL_VER != SH3_PIN_MSC_FULL_VER
#error "toolchain_check.h: wrong compiler version. The VS2022 build is pinned to _MSC_FULL_VER 194435230 (cl 19.44.35230, MSVC toolset 14.44.35207). Install 'MSVC v143 - VS 2022 C++ x64/x86 build tools (v14.44-17.14)' in the Visual Studio Installer (Individual components) and build through build_vs.cmd / sh3.sln, which select it (VCToolsVersion)."
#endif

#if !defined(_M_IX86) || defined(_M_X64) || defined(_M_ARM64)
#error "toolchain_check.h: stage 3a builds x86 (Win32) only."
#endif

/* the float model (STAGE3_PLAN 3b): /arch:SSE2 (_M_IX86_FP 2), so that the x86 build computes as the x64 build; not
 * /arch:IA32 (x87) and not /arch:AVX / AVX2 (FMA, other code generation), never /fp:fast.  The images and our math
 * library sh3libm (vs/thirdparty/musl) alike */
#if !defined(_M_IX86_FP) || _M_IX86_FP != 2 || defined(__AVX__)
#error "toolchain_check.h: compile with /arch:SSE2 (the float model of STAGE3_PLAN 3b), not /arch:IA32 / AVX / AVX2."
#endif
#if defined(_M_FP_FAST)
#error "toolchain_check.h: /fp:fast is not allowed (it deletes the NaN tests of the stage-2 fixes); use /fp:precise."
#endif

#if defined(__cplusplus) && defined(_MSVC_LANG) && _MSVC_LANG < 201703L
#error "toolchain_check.h: compile C++ with /std:c++17."
#endif

/* SH3_STL_PAD: the class layouts of VC7.1 (WP7, STAGE3A_WORKPLAN.md 5.6). msvcp140's std::string, vector, list, map,
 * set and multimap are 4 bytes smaller than VC7.1's (no stored empty allocator / comparator objects), which moved every
 * later member of a class holding one -- but the reconstructed sources reach many members by fixed offsets (property
 * tables, "view" structs, raw "+ 0x70" reads, literal sizes), all VC7.1's. Each such STL member, and each class
 * derived from an STL container, is followed by SH3_STL_PAD on the same line, which restores the VC7.1 offsets and
 * sizes. VC7.1 gets an empty definition (Kernel/Kernel.h, Stability/Stability.h). Removing the pads, once every
 * fixed offset is a member name, belongs to stage 3b/3c (x64 needs that anyway). */
#define SH3_STL_PAD_CAT2(a, b) a##b
#define SH3_STL_PAD_CAT(a, b) SH3_STL_PAD_CAT2(a, b)
#define SH3_STL_PAD char SH3_STL_PAD_CAT(_sh3_vc71_stl_pad_, __LINE__)[4];

#endif /* SH3_TOOLCHAIN_CHECK_H */
