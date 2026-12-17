/* vorbis_ftoi_sse2.h - forced into every libvorbis 1.3.7 source file of the VS2022 build
   (vs\thirdparty\build_third_party.py; ours, not part of libvorbis).

   libvorbis's lib/os.h picks its float -> int conversion vorbis_ftoi (the PCM samples of ov_read, the floor and
   lookup code) by compiler and target: for 32-bit MSVC an inline-asm x87 `fld` / `fistp`, for x64 MSVC the SSE2
   `_mm_cvtsd_si32(_mm_load_sd(&f))`.  Both round to nearest under the default control words, but the x87 one
   keeps the images' x87 state in play; the VS2022 x86 images are /arch:SSE2 (docs/modernization/STAGE3_PLAN.md,
   "libvorbis 1.0 -> 1.3.7").  This header includes os.h once with the target seen as x64, so os.h's own SSE2
   path is taken; every later `#include "os.h"` is a no-op through its include guard.  The library's sources are
   not changed.

   The system headers that os.h (and misc.h / codec.h / ogg.h, which it includes) read are included first, with
   the real target macros, so only os.h's own `#if` sees the switch.  x64 builds take os.h's SSE2 path anyway:
   nothing is done there. */
#ifndef SH3_VORBIS_FTOI_SSE2_H
#define SH3_VORBIS_FTOI_SSE2_H
#if defined(_MSC_VER) && defined(_M_IX86) && !defined(_M_X64)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <malloc.h>
#include <memory.h>
#include <emmintrin.h>
#include <ogg/os_types.h>
#include <ogg/ogg.h>
#pragma push_macro("_M_IX86")
#undef _M_IX86
#define _M_X64 100
#include "os.h"
#undef _M_X64
#pragma pop_macro("_M_IX86")
#if !defined(_M_IX86)
#error vorbis_ftoi_sse2.h: _M_IX86 was not restored
#endif
#endif
#endif
