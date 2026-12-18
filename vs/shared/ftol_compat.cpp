// ftol_compat.cpp - VC7.1's float -> integer conversion semantics for the VS2022 x86 build (stage 3a).
// Compiled into every image of sh3.sln (vs/props/sh3.common.props); docs/modernization/STAGE3A_WORKPLAN.md 3.3.
//
// VC7.1 /O2 calls _ftol2 for every cast of a floating-point value to an integer type, (int), (unsigned),
// (short), (__int64) and (unsigned __int64) alike: an x87 conversion of ST0 to a 64-bit integer, truncated
// toward zero, returned in edx:eax (the caller keeps the low dword for the narrower types). Out of range
// (|x| >= 2^63), NaN and infinity give the x87 "integer indefinite" 0x8000000000000000, so (int)1e20 == 0
// and (int)3e9 == -1294967296 (the low dword), which code such as Kernel.cpp:52 relies on.
//
// VS2022 /arch:IA32 calls _ftol2_sse for (int) and (short): on an SSE2 CPU that is cvttsd2si, which gives
// 0x80000000 for every out-of-range value. _ftol2 / _ftoul2_legacy (unsigned, __int64, unsigned __int64)
// stay on the x87 path. All six helper names below live in ONE member of msvcrt.lib / libcmt.lib
// (ftol2.obj), so defining only _ftol2_sse would pull that member in for _ftol2 and collide (LNK2005).
// This object therefore defines the whole set, each with VC7.1's _ftol2 result. Linked as an object, it
// is taken before the CRT library is searched, so ftol2.obj is never pulled.
//
// Since STAGE3_PLAN 3b the images are /arch:SSE2: a cast of a value in an SSE register is an inline cvttss2si /
// cvttsd2si (out of range: 0x80000000, the x64 result), (__int64) the CRT's __dtol3 (the same results as here). The
// helpers below are still called for a value on the x87 stack: (int) of a call that returns there, such as
// (int)floor(x) (sh3.exe CommunityPatches / PageBarracks, EnvSim SEnvMgr, SH3Collisions StaticObject), and from the
// same casts in libvorbis 1.3.7 (Sound.act; its rint() is floor(x + 0.5f)). Those keep VC7.1's results.
//
// The conversion: set the x87 rounding control to "chop" for one fistp, then restore the caller's control
// word. That is exact for every input (truncation does not depend on the precision control) and gives the
// same 64-bit result as VC7.1's round-and-correct _ftol2, including the indefinite value. ST0 is popped;
// eax:edx hold the result; every other register (ecx included) and the control word are preserved.
// One exception to "same as chop": VC7.1's _ftol2 first stores with the caller's rounding (round to nearest)
// and only then corrects toward zero, so an ST0 value that rounds out of range there gives the indefinite
// value although its truncation fits: +-(2^63 - 0.5), which only exists at 64-bit precision (WP8's
// differential, STAGE3A_WORKPLAN.md 6.3 results). So the caller's rounding is tried first (fist, no pop):
// if it gives the indefinite value, that is the result (for -2^63 itself chop gives the same bits).
// (It needs one x87 register more than before; VC7.1's _ftol2 also used a second one.)
// The checks against MSVCR71's results (3e9, -3e9, 4294967301, 1e20, NaN, Inf, ...) are WP8's
// differential tests (src/tests/diff).
#if defined(_M_IX86)   // x86 only (x87 helpers); an x64 compile of this file is empty: x64 casts are the compiler's inline
                       // cvttss2si / cvttsd2si (STAGE3C_WORKPLAN D13), so a test runner may link it on both (X4)

#include <windows.h>     // [Debug] FtolLog (below)
#include <stdlib.h>
#include "../../src/silenthunter_root/silenthunter3/src/Stability/IniValue.h"   // StabSwitchValue

extern "C" {

__declspec(naked) static void sh3_ftol_trunc64(void)
{
    __asm {
        sub     esp, 12                     // [esp] caller's CW, [esp+2] chop CW, [esp+4] the 64-bit result
        fld     st(0)                       // the caller's rounding first, on a copy (fist has no m64 form):
        fistp   qword ptr [esp+4]           // out of range -> the indefinite value
        cmp     dword ptr [esp+4], 0
        jne     chop
        cmp     dword ptr [esp+8], 0x80000000
        jne     chop
        fstp    st(0)                       // indefinite (or -2^63, the same bits): VC7.1's result
        mov     eax, 0
        mov     edx, 0x80000000
        add     esp, 12
        ret
chop:
        fnstcw  word ptr [esp]
        mov     ax, word ptr [esp]
        or      ax, 0x0C00                  // RC = 11b: round toward zero
        mov     word ptr [esp+2], ax
        fldcw   word ptr [esp+2]
        fistp   qword ptr [esp+4]
        fldcw   word ptr [esp]
        mov     eax, dword ptr [esp+4]
        mov     edx, dword ptr [esp+8]
        add     esp, 12
        ret
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// communitypatches.ini [Debug] FtolLog=1 (STAGE3_PLAN 3b, before the move to /arch:SSE2): every call site of an (int) or
// (short) cast (_ftol2_sse, _ftol2_sse_excpt: the two helpers VS2022 /arch:IA32 calls for them) whose value lies outside
// the int range, or is NaN / infinite, goes to FtolLog.log next to sh3.exe. Those are the casts whose result changes
// under SSE2 and x64 (cvttsd2si: 0x80000000 for all of them; here, as in VC7.1: the low dword of the 64-bit
// truncation, 0 for NaN / Inf / |x| >= 2^63). (unsigned), (__int64) and (unsigned __int64) give the same results under
// SSE2 and are not logged. A (short) cast of NaN / Inf is logged too although it gives 0 both ways (the helper cannot
// tell the two cast types apart).
//
// The fast path costs one compare after the conversion; the ini is read at the first out-of-range value only. Every
// image links its own copy of this object; all of them append to the one file (the first in the process truncates
// it). Lines (vs\ftollog_report.py names the functions from the maps):
//   "# <image> FtolLog, format 1"                     an image's first hit
//   "S <image>+<rva> v=<double bits> r=<64-bit result>"  a new call site (<rva>: the return address, after the call;
//                                                     a function that ends in the cast jumps to the helper: then
//                                                     it is its caller's, possibly in another image)
//   "C <image>+<rva> <count>"                           when the image unloads: the hits per call site
// kernel32 only (no CRT but atexit), no floating point: the x87 stack of the caller stays as it was.


static volatile LONG s_ftolState = 0;         // 0 not read yet, 1 reading, 2 on, 3 off
static volatile LONG s_ftolLock = 0;
static HANDLE s_ftolFile = INVALID_HANDLE_VALUE;
static struct FtolSite { void *ret; unsigned int count; } s_ftolSites[4096];
static unsigned int s_ftolSiteCount = 0;

static char *FtolPut(char *p, const char *s) { while (*s) *p++ = *s++; return p; }
static char *FtolHex(char *p, unsigned int v, int digits)
{
    for (int i = digits - 1; i >= 0; i--)
        *p++ = "0123456789abcdef"[(v >> (4 * i)) & 15];
    return p;
}
static char *FtolDec(char *p, unsigned int v)
{
    char t[12];
    int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) *p++ = t[--n];
    return p;
}
static void FtolWrite(const char *b, char *end)
{
    DWORD w;
    WriteFile(s_ftolFile, b, (DWORD)(end - b), &w, NULL);
}
// the image the address lies in (a cast at the end of a function jumps to the helper: the return address is then in
// its caller, which can be another image)
static char *FtolImageOf(char *p, const void *a, unsigned int *base)
{
    MEMORY_BASIC_INFORMATION mbi;
    char mod[MAX_PATH];
    DWORD m = 0;
    *base = 0;
    if (VirtualQuery(a, &mbi, sizeof(mbi)) && mbi.AllocationBase) {
        *base = (unsigned int)(size_t)mbi.AllocationBase;
        m = GetModuleFileNameA((HMODULE)mbi.AllocationBase, mod, MAX_PATH);
    }
    if (!m || m >= MAX_PATH)
        return FtolPut(p, "?");
    mod[m] = 0;
    const char *name = mod;
    for (DWORD k = 0; k < m; k++)
        if (mod[k] == '\\' || mod[k] == '/')
            name = mod + k + 1;
    for (unsigned int j = 0; name[j] && j < 60; j++)
        *p++ = name[j];
    return p;
}
static char *FtolWhere(char *p, void *ret)
{
    unsigned int base;
    p = FtolImageOf(p, ret, &base);
    *p++ = '+';
    unsigned int rva = (unsigned int)(size_t)ret - base;
    return FtolHex(p, rva, 1 + (rva > 0xF) + (rva > 0xFF) + (rva > 0xFFF) + (rva > 0xFFFF) + (rva > 0xFFFFF) +
                              (rva > 0xFFFFFF) + (rva > 0xFFFFFFF));
}

static void __cdecl FtolLogCounts(void)
{
    while (InterlockedExchange(&s_ftolLock, 1))
        Sleep(0);
    char b[160];
    for (unsigned int i = 0; i < sizeof(s_ftolSites) / sizeof(s_ftolSites[0]); i++)
        if (s_ftolSites[i].ret) {
            char *p = FtolPut(b, "C ");
            p = FtolWhere(p, s_ftolSites[i].ret);
            *p++ = ' ';
            p = FtolDec(p, s_ftolSites[i].count);
            *p++ = '\n';
            FtolWrite(b, p);
        }
    s_ftolState = 3;
    InterlockedExchange(&s_ftolLock, 0);
}

static void FtolLogOpen()
{
    char path[MAX_PATH + 32], v[16];
    DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return;
    unsigned int dir = 0;
    for (unsigned int i = 0; path[i]; i++)
        if (path[i] == '\\' || path[i] == '/')
            dir = i + 1;
    FtolPut(path + dir, "communitypatches.ini")[0] = 0;
    v[0] = 0;
    GetPrivateProfileStringA("Debug", "FtolLog", "0", v, sizeof(v), path);
    // StabSwitchValue's rules (Stability/IniValue.h): 1/0, on/off, true/false, yes/no; anything else keeps the
    // default, off (TEST_DECISIONS.md item 1)
    if (!StabSwitchValue(v, 0))
        return;
    // one file for the process: the first image to get here truncates it (a named mutex marks "already started")
    char name[48];
    FtolDec(FtolPut(name, "SH3FtolLog_"), GetCurrentProcessId())[0] = 0;
    CreateMutexA(NULL, FALSE, name);                       // kept open: the name lives as long as the process
    DWORD disp = GetLastError() == ERROR_ALREADY_EXISTS ? OPEN_ALWAYS : CREATE_ALWAYS;
    FtolPut(path + dir, "FtolLog.log")[0] = 0;
    s_ftolFile = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                             disp, FILE_ATTRIBUTE_NORMAL, NULL);
    if (s_ftolFile == INVALID_HANDLE_VALUE)
        return;
    char b[128];
    unsigned int base;
    FtolWrite(b, FtolPut(FtolImageOf(FtolPut(b, "# "), (const void *)&s_ftolState, &base), " FtolLog, format 1\n"));
    atexit(FtolLogCounts);
    s_ftolState = 2;
}

// v: the value as a double (two dwords, low first); lo / hi: the 64-bit result; ret: the cast's return address
static void __cdecl FtolLogHit(const unsigned int *v, unsigned int lo, unsigned int hi, void *ret)
{
    if (s_ftolState == 0 && InterlockedCompareExchange(&s_ftolState, 1, 0) == 0) {
        FtolLogOpen();
        if (s_ftolState != 2)
            s_ftolState = 3;
    }
    if (s_ftolState != 2)
        return;
    while (InterlockedExchange(&s_ftolLock, 1))
        Sleep(0);
    if (s_ftolState == 2) {
        const unsigned int size = sizeof(s_ftolSites) / sizeof(s_ftolSites[0]);
        unsigned int h = ((unsigned int)(size_t)ret * 2654435761u) >> 20;     // 12 bits
        while (s_ftolSites[h].ret && s_ftolSites[h].ret != ret)
            h = (h + 1) & (size - 1);
        if (s_ftolSites[h].ret)
            s_ftolSites[h].count++;
        else if (s_ftolSiteCount + 1 < size) {
            s_ftolSiteCount++;
            s_ftolSites[h].ret = ret;
            s_ftolSites[h].count = 1;
            char b[160];
            char *p = FtolWhere(FtolPut(b, "S "), ret);
            p = FtolHex(FtolHex(FtolPut(p, " v="), v[1], 8), v[0], 8);
            p = FtolHex(FtolHex(FtolPut(p, " r="), hi, 8), lo, 8);
            *p++ = '\n';
            FtolWrite(b, p);
        }
    }
    InterlockedExchange(&s_ftolLock, 0);
}

// _ftol2_sse / _ftol2_sse_excpt: the conversion, then (only for a result outside the int range) the log
__declspec(naked) static void sh3_ftol_sse(void)
{
    __asm {
        sub     esp, 8
        fst     qword ptr [esp]             // the value, for the log (ST0 stays; the conversion pops it)
        call    sh3_ftol_trunc64
        push    ecx
        mov     ecx, eax
        sar     ecx, 31
        cmp     ecx, edx                    // edx:eax the sign extension of eax: in the int range
        pop     ecx
        jne     outside
        add     esp, 8
        ret
outside:
        push    eax
        push    edx
        push    ecx                         // [esp+12] the value, [esp+20] the return address
        push    dword ptr [esp+20]          // ret
        push    edx                         // hi
        push    eax                         // lo
        lea     ecx, [esp+24]
        push    ecx                         // v
        call    FtolLogHit
        add     esp, 16
        pop     ecx
        pop     edx
        pop     eax
        add     esp, 8
        ret
    }
}

__declspec(naked) void __cdecl _ftol2(void)            { __asm jmp sh3_ftol_trunc64 }
__declspec(naked) void __cdecl _ftol2_sse(void)        { __asm jmp sh3_ftol_sse }
__declspec(naked) void __cdecl _ftol2_sse_excpt(void)  { __asm jmp sh3_ftol_sse }
__declspec(naked) void __cdecl _ftoui2(void)           { __asm jmp sh3_ftol_trunc64 }
__declspec(naked) void __cdecl _ftoul2(void)           { __asm jmp sh3_ftol_trunc64 }
__declspec(naked) void __cdecl _ftoul2_legacy(void)    { __asm jmp sh3_ftol_trunc64 }

}
#endif  // _M_IX86
