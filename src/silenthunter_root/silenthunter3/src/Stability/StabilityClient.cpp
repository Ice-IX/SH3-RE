// StabilityClient.cpp -- the DLL side of Stability.h (STAB_ENABLED builds only: re/tools/build_all_dlls.py
// --stability adds it to every DLL that uses a STAB_ macro).  The value comes from sh3.exe's
// SH3_StabilityEnabled export (Stability.cpp), looked up once; an exe without it (an original sh3.exe) means
// the fixes are on.
#ifdef STAB_ENABLED
#include <windows.h>
#include "Stability.h"

extern "C" int __cdecl StabOn(void)
{
    static int s_stabOn = -1;
    if (s_stabOn < 0) {
        typedef int (__cdecl *StabFn)(void);
        StabFn fn = (StabFn)GetProcAddress(GetModuleHandleA(NULL), "SH3_StabilityEnabled");
        s_stabOn = fn ? fn() != 0 : 1;
    }
    return s_stabOn;
}
#endif
