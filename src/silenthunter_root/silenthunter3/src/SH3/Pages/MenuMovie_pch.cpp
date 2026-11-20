// MenuMovie_pch.cpp -- creates MenuMovie.cpp's own precompiled header (/YcMenuMovie_inl.h; SH3/build.json "tu_options"
// "Pages/MenuMovie.cpp" "pch").  FITTED (emission order, the PageFore / PageTDC device; codegen-recipes item 172): under /Yu
// the PCH inlines get their IL behind the TU's text, so their users are end-phase functions as in sh3.exe (the block of
// inline virtuals 0x449c70-0x449ea0 between VecScale and Load).  Code of every function unchanged.
#include "MenuMovie_inl.h"
