// UtilsDefs.h - export macro, size checks and forward declarations shared by the
// Utils.dll headers (see Utils.h).
#ifndef UTILS_UTILSDEFS_H
#define UTILS_UTILSDEFS_H

#if _MSC_VER > 1000
#pragma once
#endif

#ifdef UTILS_EXPORTS
#define UTILS_API __declspec(dllexport)
#else
#define UTILS_API
#endif
#ifndef ENG_STATIC_ASSERT   // compile-time checks usable by VC7.1 (no static_assert).  D10 (docs/modernization/STAGE3C_WORKPLAN.md): ENG_ASSERT_SIZE / _OFFSET = the in-memory x86 layout, checked on x86 only; ENG_ASSERT_ARCH(sizeof / offsetof, x86, x64) = checked on both (save / network / mod structures, our modules' interfaces)
#define ENG_CAT2_(a, b) a##b
#define ENG_CAT_(a, b) ENG_CAT2_(a, b)
#define ENG_STATIC_ASSERT(cond) typedef char ENG_CAT_(eng_static_assert_, __LINE__)[(cond) ? 1 : -1]
#define ENG_ASSERT_SIZE(type, size) ENG_STATIC_ASSERT(sizeof(void *) != 4 || sizeof(type) == (size))
#define ENG_ASSERT_OFFSET(type, member, off) ENG_STATIC_ASSERT(sizeof(void *) != 4 || offsetof(type, member) == (off))
#define ENG_ASSERT_ARCH(value, x86, x64) ENG_STATIC_ASSERT((value) == (sizeof(void *) == 4 ? (x86) : (x64)))
#endif

#include <stddef.h>

// Kernel.dll types (only pointers/references are needed here)
struct sVirtual;
struct sObject;
struct sController;
struct sRefTarget;
struct sRuntimeInstance;
struct sGeometry;
struct Transform3D;
struct Quat;

enum E_TimeCompr { E_TimeCompr_0 };            // time-compression cause 0..14 (TimeCompr.cpp s_ComprNames)
enum EDefaultSettings { EDefaultSettings_0 };   // realism preset 0..3: Easy, Normal, Hard, Realistic

#endif // UTILS_UTILSDEFS_H
