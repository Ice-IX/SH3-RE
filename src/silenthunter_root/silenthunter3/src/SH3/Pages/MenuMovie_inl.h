// MenuMovie_inl.h -- MenuMovie.cpp's includes in front of its first function; the TU's own precompiled header ends here
// (/YcMenuMovie_inl.h, SH3/build.json "tu_options" "Pages/MenuMovie.cpp").
// FITTED (emission order): <math.h> and <string> in front of PagesC_ext.h. With PagesC_ext.h alone c1xx releases the PCH
// inlines between the TU's functions (operator new behind the second constructor, ~MenuStaticBmp behind Load); with
// <math.h> only, behind DrawLogText; with both they follow the last function of the TU, as sh3.exe's order needs
// (the release point is keyed to the inline functions the PCH defines in front of them; which system headers the
// original's precompiled header held is not recoverable).
#pragma once
#include <math.h>
#include <string>
#include "PagesC_ext.h"

// float -> int for 0 <= f < 2^23 (mantissa of f + 2^23); the engine's helper (Kernel/KernelImpl.h has the same body).
inline unsigned int FastFtoi(float f)
{
    f += 8388608.0f;
    return *(unsigned int *)&f & 0x7fffff;
}
