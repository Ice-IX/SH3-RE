// ArgLog.cpp - communitypatches.ini [Debug] ArgLog=N (TEST_PLAN.md T2, record and replay): the recorder behind
// ArgLog.h's SH3_ARGLOG.  Compiled ONLY into the instrumented build (VS2022: build_vs.cmd -ArgLog, the project's
// item is conditional on SH3ArgLog; VC7.1: build_dll.py --arglog adds it to Kernel's plain TUs, the recipe's
// arglog_tus); the shipped Kernel.dll has none of it.
//
// N = 0 or no key: off (SH3ArgLogOn stays 0; every recorded function costs one test of it).  N > 0: ArgLog.bin next
// to sh3.exe, at most N records.  Per function (by name) the first PER_FN_FIRST distinct inputs (a 64-bit FNV-1a
// hash of the record drops repeats), then further distinct inputs only at the function's call numbers 2^k and
// 3 * 2^(k-1) (a logarithmic sample of the rest of the session: a hot function such as MatrixProduct meets its first
// few hundred inputs while the game loads), at most PER_FN_MAX in all.
//
// ArgLog.bin: "SH3ARGL1", then per record: u16 name length, the name ("Kernel!MatrixProduct"), u32 call number of
// that function (1 = its first call while recording), u16 items length, the items (ArgLog.h's SH3ArgRec).
// The file is flushed every 256 records and closed when the cap is reached or the DLL unloads.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../Stability/IniValue.h"     // StabUIntValue

extern "C" {
__declspec(dllexport) int SH3ArgLogOn = 0;
__declspec(dllexport) void __cdecl SH3ArgLogRecord(const char *fn, const unsigned char *items, unsigned int size);
}

enum { MAX_FN = 256, SET = 1024, PER_FN_FIRST = 256, PER_FN_MAX = 384 };

struct FnState {
    unsigned __int64 key;               // hash of the name (0: free slot)
    unsigned int calls, kept;
    unsigned __int64 seen[SET];         // hashes of the kept inputs (open addressing; 0 = empty)
};

static FnState s_fn[MAX_FN];
static FILE *s_f = 0;
static unsigned int s_n = 0, s_max = 0;
static CRITICAL_SECTION s_cs;
static char s_buf[1 << 16];

static unsigned __int64 Fnv(const unsigned char *p, unsigned int n, unsigned __int64 h)
{
    for (unsigned int i = 0; i < n; i++) {
        h ^= p[i];
        h *= 0x100000001b3ui64;
    }
    return h;
}

static void Open()
{
    char path[MAX_PATH + 32];
    DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return;
    char *slash = strrchr(path, '\\');
    if (!slash)
        return;
    strcpy(slash + 1, "communitypatches.ini");
    char v[40];
    GetPrivateProfileStringA("Debug", "ArgLog", "0", v, sizeof(v), path);
    unsigned int max = 0;
    if (!StabUIntValue(v, &max) || max == 0)        // not an unsigned integer, or 0: off
        return;
    strcpy(slash + 1, "ArgLog.bin");
    s_f = fopen(path, "wb");
    if (!s_f)
        return;
    setvbuf(s_f, s_buf, _IOFBF, sizeof(s_buf));
    fwrite("SH3ARGL1", 1, 8, s_f);
    s_max = max;
    InitializeCriticalSection(&s_cs);
    SH3ArgLogOn = 1;
}

static void Close()
{
    if (s_f) {
        fclose(s_f);
        s_f = 0;
    }
    SH3ArgLogOn = 0;
}

// is call number c of a function (past its first PER_FN_FIRST inputs) a sample point: 2^k or 3 * 2^(k-1)
static bool Sample(unsigned int c)
{
    if ((c & (c - 1)) == 0)
        return true;
    return c % 3 == 0 && ((c / 3) & (c / 3 - 1)) == 0;
}

extern "C" void __cdecl SH3ArgLogRecord(const char *fn, const unsigned char *items, unsigned int size)
{
    if (!SH3ArgLogOn || size == 0xffffffffu)
        return;
    unsigned int nlen = (unsigned int)strlen(fn);
    unsigned __int64 key = Fnv((const unsigned char *)fn, nlen, 0xcbf29ce484222325ui64) | 1;
    EnterCriticalSection(&s_cs);
    if (!s_f) {
        LeaveCriticalSection(&s_cs);
        return;
    }
    unsigned int i = (unsigned int)key % MAX_FN;
    for (unsigned int k = 0; k < MAX_FN && s_fn[i].key && s_fn[i].key != key; k++)
        i = (i + 1) % MAX_FN;
    FnState *st = &s_fn[i];
    if (st->key != key && st->key) {        // the table is full (more than MAX_FN functions): not recorded
        LeaveCriticalSection(&s_cs);
        return;
    }
    st->key = key;
    unsigned int call = ++st->calls;
    if (st->kept >= PER_FN_MAX || (st->kept >= PER_FN_FIRST && !Sample(call))) {
        LeaveCriticalSection(&s_cs);
        return;
    }
    unsigned __int64 h = Fnv(items, size, key) | 1;
    unsigned int j = (unsigned int)(h % SET);
    while (st->seen[j] && st->seen[j] != h)
        j = (j + 1) % SET;
    if (st->seen[j] == h) {                 // this input again
        LeaveCriticalSection(&s_cs);
        return;
    }
    st->seen[j] = h;
    st->kept++;
    unsigned short n16 = (unsigned short)nlen, s16 = (unsigned short)size;
    fwrite(&n16, 2, 1, s_f);
    fwrite(fn, 1, nlen, s_f);
    fwrite(&call, 4, 1, s_f);
    fwrite(&s16, 2, 1, s_f);
    fwrite(items, 1, size, s_f);
    if ((++s_n & 0xff) == 0)
        fflush(s_f);
    if (s_n >= s_max)                       // the cap: close the file, no more records
        Close();
    LeaveCriticalSection(&s_cs);
}

// the ini read when Kernel.dll loads (the CRT runs this object's initializers), the file closed when it unloads
static struct ArgLogInit {
    ArgLogInit() { Open(); }
    ~ArgLogInit() { Close(); }
} s_argLogInit;
