// PageFore_pch.cpp -- creates PageFore.cpp's own precompiled header (/YcPageFore_inl.h; SH3/build.json "tu_options"
// "Pages/PageFore.cpp" "pch").  FITTED (emission order, the PageCaptainLog / PageTDC device): under /Yu the PCH inlines get
// their IL at the end of the TU, so ??_GCPageFore (operator delete) and Message (CheckedFore) are end-phase functions with
// ??_G first, as in sh3.exe (Refresh 0x456720, ??_G 0x456750, Message 0x456790).  Code of every function unchanged.
#include "PageFore_inl.h"
