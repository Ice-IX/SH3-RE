// UtilsInternal.h - functions shared between the Utils.dll source files (not exported).
#ifndef UTILS_UTILSINTERNAL_H
#define UTILS_UTILSINTERNAL_H

#include <windows.h>

// Log.cpp: remembers the module handle for the log/trace output.
void InitLog(int mode, HINSTANCE module);

#endif // UTILS_UTILSINTERNAL_H
