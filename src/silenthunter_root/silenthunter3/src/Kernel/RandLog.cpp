// RandLog.cpp - communitypatches.ini [Debug] RandomLog=N (stage 3a WP8 diagnostics): every RandomSeed and Random32
// call of Kernel.dll's generator, with the caller, to RandomLog.log next to sh3.exe, at most N lines (0 = off, the
// default).  For finding the first random draw where two builds of the game part (re\tools\randlog_compare.py).
// Math.cpp's two hooks test KrnRandLogOn and call in here.
// KrnRandLogOn is 0 until a static initializer of this object reads the ini when Kernel.dll loads, so with the key
// off Random32 / RandomSeed never call in here (their code is 1.4b's plus one test).
//
// Lines: "S <n> s=<seed> ret=<module>+<rva>" (RandomSeed), "D <n> v=<value> ret=<module>+<rva>" (Random32).
// ret is the code that called the generator (with LTCG, the function Random32 was inlined into, when it was).
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../Stability/IniValue.h"     // StabUIntValue

extern "C" {
int KrnRandLogOn = 0;
void __cdecl KrnRandLogDraw(unsigned int v, void *ret);
void __cdecl KrnRandLogSeed(unsigned int s, void *ret);
}

static FILE *s_f = 0;
static unsigned int s_n = 0;
static unsigned int s_max = 0;
static char s_buf[1 << 20];

static void Open()
{
    KrnRandLogOn = 0;
    char path[MAX_PATH + 32];
    DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return;
    char *slash = strrchr(path, '\\');
    if (!slash)
        return;
    strcpy(slash + 1, "communitypatches.ini");
    char v[40];
    GetPrivateProfileStringA("Debug", "RandomLog", "0", v, sizeof(v), path);
    // 0..4294967295 on both toolchains; a value that is not an unsigned integer keeps 0, off (StabUIntValue,
    // TEST_DECISIONS.md items 3 and 4; until 2026-12-16 atol, which VC7.1 wrapped and VS2022 saturated)
    unsigned int max = 0;
    if (!StabUIntValue(v, &max) || max == 0)
        return;
    strcpy(slash + 1, "RandomLog.log");
    s_f = fopen(path, "wb");
    if (!s_f)
        return;
    setvbuf(s_f, s_buf, _IOFBF, sizeof(s_buf));
    s_max = max;
    KrnRandLogOn = 1;
}

// "<module>+<rva>"
static void Where(char *out, size_t size, const void *p)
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

static void Line(char op, const char *key, unsigned int v, void *ret)
{
    if (KrnRandLogOn <= 0)
        return;
    char w[MAX_PATH + 16];
    Where(w, sizeof(w), ret);
    fprintf(s_f, "%c %u %s=%08x ret=%s\n", op, ++s_n, key, v, w);
    if ((s_n & 0xFFFF) == 0)   // now and then, so a crash loses little
        fflush(s_f);
    if (s_n >= s_max) {        // the cap: close the file, no more calls
        fclose(s_f);
        s_f = 0;
        KrnRandLogOn = 0;
    }
}

// the ini read, when Kernel.dll loads (the CRT runs this object's initializers)
static struct RandLogInit { RandLogInit() { Open(); } } s_randLogInit;

extern "C" void __cdecl KrnRandLogDraw(unsigned int v, void *ret) { Line('D', "v", v, ret); }
extern "C" void __cdecl KrnRandLogSeed(unsigned int s, void *ret) { Line('S', "s", s, ret); }
