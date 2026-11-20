// Log.cpp - logging/tracing (Utils.dll 0x10006c40-0x10006c63): compiled out in the
// release DLL; WriteLog and Trace are the same empty function (folded by /OPT:ICF).
#include "UtilsInternal.h"
#include "UtilsMisc.h"

extern HINSTANCE g_hInstance;      // Utils.cpp

// .bss 0x10010df0-0x10010dfb.  The module handle has a dynamic initializer (0x100080c0, one
// of the 7 __xc entries); the dword at 0x10010df4 is not referenced by any surviving code.
static int s_nLogMode;
int g_nLogLevel;
static HINSTANCE s_hLogModule = g_hInstance;

// FUNCTION: UTILS 0x10006c40
void Trace(char const *fmt, ...)
{
}

void WriteLog(char const *fmt, ...)
{
}

// FUNCTION: UTILS 0x10006c50
void InitLog(int mode, HINSTANCE module)
{
    s_hLogModule = module;
    s_nLogMode = mode;
}
