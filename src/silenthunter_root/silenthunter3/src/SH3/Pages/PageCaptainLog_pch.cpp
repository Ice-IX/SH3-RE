// PageCaptainLog_pch.cpp -- creates PageCaptainLog.cpp's own precompiled header (/YcPagesF_ext.h; SH3/build.json "tu_options"
// "Pages/PageCaptainLog.cpp" "pch"): the TU's only include, PagesF_ext.h.  FITTED (emission order): under /Yu every inline of
// the PCH gets its IL at the end of the TU and the TU's own IL volume is its ten functions, so the PCH leaves (operator new /
// delete, the vftable-only inline virtuals) are compiled behind Back; Message (new CLogText -> operator new) and
// ??_GCPageCaptainLog (operator delete) are end-phase functions, ??_G first, as in sh3.exe (ctor 0x475e00 .. Draw 0x476320,
// ??_G 0x476370, Message 0x4763b0; re/docs/cl-emission-order.md "??_G and late callees" case (b)).  With the shared Pages
// StdAfx.h (Game.h + PagesL_ext.h) PagesF_ext.h stays TU volume and the leaves land between Action and Message: Message is
// then compiled in place and ??_G last.  Code of every function unchanged.
#include "PagesF_ext.h"
