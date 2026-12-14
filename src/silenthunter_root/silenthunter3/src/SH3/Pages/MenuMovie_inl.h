// MenuMovie_inl.h -- MenuMovie.cpp's includes in front of its first function; the TU's own precompiled header ends here
// (/YcMenuMovie_inl.h, SH3/build.json "tu_options" "Pages/MenuMovie.cpp").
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
