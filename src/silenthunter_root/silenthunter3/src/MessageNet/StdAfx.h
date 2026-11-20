// StdAfx.h - precompiled header of MessageNet.dll (StdAfx.cpp builds it with /Yc, every
// other TU uses it with /Yu).
//
// The PCH matters for the binary: cl generates the implicit (copy ctor, operator=,
// default ctor) and in-class inline members of the dllexport classes of IMessageNet.h
// only in the /Yc object, so they all come last in the DLL (0x10005ac0-0x10005d04), as
// in MissionEngine.dll (docs/missionengine.md, docs/messagenet.md).
#ifndef MESSAGENET_STDAFX_H
#define MESSAGENET_STDAFX_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <math.h>
// <shlwapi.h> (not in the project's Platform SDK copy): the one function the DLL uses
extern "C" __declspec(dllimport) void __stdcall PathStripPathA(char *pszPath);

#include "IMessageNet.h"

#endif // MESSAGENET_STDAFX_H
