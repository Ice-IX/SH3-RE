// PageAudioSettings_pch.cpp -- creates PageAudioSettings.cpp's own precompiled header (/YcPagesD_ext.h; SH3/build.json
// "tu_options" "Pages/PageAudioSettings.cpp" "pch"): the TU's first include, PagesD_ext.h.  FITTED (emission order,
// fableL4): under /Yu every inline of the PCH gets its IL at the end of the TU, so ??_GCPageAudioSettings (waiting for
// operator delete) and the functions that use math.h's float pow / log10 (VolumeToAngle, AngleToVolume, then ResetAlpha,
// Action and Message, which call them) are end-phase functions, as in sh3.exe (??_G 0x453d40 behind SetVolume;
// re/docs/cl-emission-order.md "??_G and late callees" case (b)).
#include "PagesD_ext.h"
