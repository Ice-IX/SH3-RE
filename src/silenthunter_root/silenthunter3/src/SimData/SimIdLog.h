// SimIdLog.h - [Debug] MessageLog, SimData's part (stage 3a WP8 diagnostics, docs/modernization/WP8_MESSAGELOG.md):
// every mission-object network ID that CMissObjID registers or releases, in SimDataIDs.log next to sh3.exe.
// A save load replays messages that name mission objects by these IDs, so v2.0 and stage 3a must hand them out in
// the same order; the first line where the two builds' logs differ shows where they part.  Included by SimData.cpp
// only.  With the key off (the default): one test of a cached int per constructor / destructor, no file.
//
// Line: "<+|-> <seq> id=<id>.<machine> off=<this - obj> vt=<module>+<rva of *obj> ret=<module>+<rva of the caller>
//       [obj=<obj>]"
// off tells the classes apart (CUnit / CRandomUnitGroup(Inst) 0x38, CUnitGroup / CObjective / CTrigger / CEvent 8);
// vt is the object's vtable at that moment (during construction: the base built so far); ret is the code that
// constructed or destroyed it (the derived constructor / destructor, or the function they were inlined into).
// A release whose object is not the one registered for that ID marks a copied CMissObjID.
#ifndef SIMDATA_SIMIDLOG_H
#define SIMDATA_SIMIDLOG_H

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../Stability/IniValue.h"     // StabSwitchValue

extern "C" void *_ReturnAddress(void);
#pragma intrinsic(_ReturnAddress)

static int s_simIdLogOn = -1;           // -1: the ini not read yet
static FILE *s_simIdLogFile = 0;
static unsigned int s_simIdLogSeq = 0;

static void SimIdLogOpen()
{
    s_simIdLogOn = 0;
    char path[MAX_PATH + 32];
    DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return;
    char *slash = strrchr(path, '\\');
    if (!slash)
        return;
    strcpy(slash + 1, "communitypatches.ini");
    char v[16];
    GetPrivateProfileStringA("Debug", "MessageLog", "", v, sizeof(v), path);
    if (!StabSwitchValue(v, 0))         // MessageNet's rules (MsgLog.h): 1/0, on/off, true/false, yes/no
        return;
    strcpy(slash + 1, "SimDataIDs.log");
    s_simIdLogFile = fopen(path, "wb");
    if (s_simIdLogFile)
        s_simIdLogOn = 1;
}

static inline int SimIdLogOn()
{
    if (s_simIdLogOn < 0)
        SimIdLogOpen();
    return s_simIdLogOn;
}

// "<module>+<rva>" for a code or data address
static void SimIdLogWhere(char *out, size_t size, const void *p)
{
    MEMORY_BASIC_INFORMATION mbi;
    char name[MAX_PATH];
    if (p && VirtualQuery(p, &mbi, sizeof(mbi)) && mbi.AllocationBase &&
        GetModuleFileNameA((HMODULE)mbi.AllocationBase, name, MAX_PATH)) {
        const char *base = strrchr(name, '\\');
        _snprintf(out, size - 1, "%s+%x", base ? base + 1 : name, (unsigned)((const char *)p - (const char *)mbi.AllocationBase));
    } else
        _snprintf(out, size - 1, "%08x", (unsigned)(size_t)p);
    out[size - 1] = 0;
}

static void SimIdLogLine(char op, const void *self, const void *obj, unsigned short id, unsigned char machine,
                         const void *caller)
{
    char vt[MAX_PATH + 16], ret[MAX_PATH + 16];
    const void *vtable = 0;
    if (obj && !IsBadReadPtr(obj, sizeof(void *)))
        vtable = *(const void *const *)obj;
    SimIdLogWhere(vt, sizeof(vt), vtable);
    SimIdLogWhere(ret, sizeof(ret), caller);
    fprintf(s_simIdLogFile, "%c %u id=%04x.%02x off=%d vt=%s ret=%s obj=%08x\n", op, ++s_simIdLogSeq, id, machine,
            (int)((const char *)self - (const char *)obj), vt, ret, (unsigned)(size_t)obj);
    fflush(s_simIdLogFile);
}

#define SIMIDLOG_REGISTER(self, obj, sid) \
    do { if (SimIdLogOn()) SimIdLogLine('+', self, obj, (sid).id, (sid).machine, _ReturnAddress()); } while (0)
#define SIMIDLOG_RELEASE(self, obj, sid) \
    do { if (SimIdLogOn()) SimIdLogLine('-', self, obj, (sid).id, (sid).machine, _ReturnAddress()); } while (0)

#endif // SIMDATA_SIMIDLOG_H
