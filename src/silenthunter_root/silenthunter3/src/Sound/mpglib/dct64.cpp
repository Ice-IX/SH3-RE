// dct64.cpp - mpglib: the DCT of the subband synthesis (decode.cpp's synth_1to1).  The two functions are
// LAME 3.96.1's mpglib/dct64_i386.c unchanged (Michael Hipp; LGPL), not in this repository: the build includes
// them from the third-party folder (lame/dct64.h, written by re/tools/third_party.py extract; LICENSE-NOTES.md).
#include "mpglib.h"

// FUNCTION: SOUND 0x100094e0
//   dct64_1
// FUNCTION: SOUND 0x10009da0
//   dct64
#include "lame/dct64.h"
