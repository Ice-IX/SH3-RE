// PageTDC_pch.cpp -- creates PageTDC.cpp's own precompiled header (/YcPagesG_ext.h; SH3/build.json "tu_options"
// "Pages/PageTDC.cpp" "pch"): the TU's first include, PagesG_ext.h.  FITTED (emission order): under /Yu every inline
// of the PCH gets its IL at the end of the TU, so ??_GCPageTDC (waiting for operator delete) and the functions that
// use the CTDC / CSubTargeting inline accessors (ResetAlpha, OnOpen, UpdateMode, OnTubeCheck, then Action and
// Message, which call them) are end-phase functions, as in sh3.exe (??_G 0x47ff50 after LoadSalvos;
// re/docs/cl-emission-order.md "??_G and late callees" case (b)).  The page TUs' StdAfx.h does not hold CTDC.
#include "PagesG_ext.h"
