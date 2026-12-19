// GuardHeap.h - the test builds' guarded, poisoning heap for x64 (stage 3c: docs/modernization/STAGE3C_WORKPLAN.md
// section 12).  Never part of a shipped image: no source includes it.  The x64 test builds force it into every
// translation unit (cl /FI, with /DSH3_GUARD_HEAP) when run_all.py runs with --guard-heap (src/tests/vs2022.py: the
// CL environment variable of the x64 runs, and of the x64 Kernel.dll those runs load).
//
// It replaces malloc, calloc, realloc, free, _msize, _strdup and strdup by macros, so every allocation of the code
// compiled so goes here: Kernel's EngAlloc / EngFree (Object.cpp, Math.cpp: malloc, _msize, free) and with them every
// engine operator new / delete, the tests' EngAlloc / EngFree fakes (malloc / free), and the game's own CRT calls.
//
// Every block has a region of its own (VirtualAlloc), and
//   - its bytes are filled with 0xCD (an uninitialised pointer is 0xCDCDCDCDCDCDCDCD: not canonical, it faults);
//   - its end (rounded up to 16 bytes, so the pointer stays 16-byte aligned) touches a no-access page: a write or
//     read past the 16-byte-rounded end faults at the instruction;
//   - the up to 15 bytes between the size and the rounded end are a canary (0xFD), checked when the block is freed
//     or reallocated: an overrun into them is reported then (not at the instruction);
//   - a freed block is filled with 0xDD (a pointer read from it after the free faults) and waits in a quarantine
//     (the oldest SH3G_QUARANTINE freed regions of its size) before its region is used again; when it is, the 0xDD
//     fill is checked (a write after the free is reported).  A second free, or _msize / realloc of a freed block, is
//     reported.  A region that does not fit the quarantine is decommitted (later accesses fault).
// Every block commits a page or more, so a test that keeps many small blocks would run the machine out of commit:
// past a budget of committed guarded memory (SH3_GUARD_BUDGET_MB, default 1536; the process's blocks and its
// quarantine), new blocks come from the CRT, filled with 0xCD but without the guard page, canary or quarantine
// (SH3_GUARD_VERBOSE=1: a line when that starts).
// A block's header (magic, size, state) is at the start of its region, and a tag before the block points to it, so
// free / _msize / realloc know a block of this heap without shared state: a block can be freed by any module that
// includes this header (Kernel.dll, the test program).  A pointer that is not one (memory from the CRT itself: a
// CRT-internal allocation, a module built without this header) goes to the CRT's own function, as the shared CRT
// heap of the game allowed.  The quarantine is shared by the process's modules (a named file mapping per process).
// An underrun (a write before the block) is not detected.
//
// The header avoids <windows.h> (it is forced into every TU): it declares the few kernel32 functions it calls with
// windows.h's exact types, so a later #include <windows.h> redeclares them compatibly.
#ifndef SH3_GUARDHEAP_H
#define SH3_GUARDHEAP_H

#if defined(SH3_GUARD_HEAP) && defined(_M_X64)

#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <stdio.h>
#ifdef __cplusplus
#include <cstdlib>
#include <cstring>
extern "C" {
#endif
struct _MEMORY_BASIC_INFORMATION;
struct _EXCEPTION_POINTERS;
struct _SECURITY_ATTRIBUTES;
__declspec(dllimport) void *__stdcall VirtualAlloc(void *, unsigned __int64, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall VirtualFree(void *, unsigned __int64, unsigned long);
__declspec(dllimport) unsigned __int64 __stdcall VirtualQuery(const void *, struct _MEMORY_BASIC_INFORMATION *,
                                                              unsigned __int64);
__declspec(dllimport) unsigned int __stdcall SetErrorMode(unsigned int);
__declspec(dllimport) void *__stdcall AddVectoredExceptionHandler(unsigned long,
                                                                 long (__stdcall *)(struct _EXCEPTION_POINTERS *));
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
__declspec(dllimport) void *__stdcall CreateFileMappingA(void *, struct _SECURITY_ATTRIBUTES *, unsigned long,
                                                        unsigned long, unsigned long, const char *);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void *__stdcall MapViewOfFile(void *, unsigned long, unsigned long, unsigned long,
                                                   unsigned __int64);
__declspec(dllimport) int __stdcall SwitchToThread(void);
struct HINSTANCE__;
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(struct HINSTANCE__ *, char *, unsigned long);
long _InterlockedCompareExchange(long volatile *, long, long);
long _InterlockedExchange(long volatile *, long);
#pragma intrinsic(_InterlockedCompareExchange, _InterlockedExchange)
#ifdef __cplusplus
}
#endif

// MEMORY_BASIC_INFORMATION's x64 layout (winnt.h), read through VirtualQuery's opaque pointer
typedef struct sh3g_mbi {
    void *BaseAddress, *AllocationBase;
    unsigned long AllocationProtect;
    unsigned short PartitionId;
    unsigned __int64 RegionSize;
    unsigned long State, Protect, Type;
} sh3g_mbi;

typedef struct sh3g_hdr {
    unsigned __int64 magic[2];
    void *user;
    size_t size, rsize, commit;
    int state;                  // 1 live, 2 freed (in the quarantine)
} sh3g_hdr;

#define SH3G_PAGE       4096u
#define SH3G_MAGIC0     0x5041454844524147ull       /* "GARDHEAP" */
#define SH3G_MAGIC1     0x6B636F6C42334853ull       /* "SH3Block" */
#define SH3G_TAG        0x4741544B636F6C42ull       /* "BlockTAG": the 16 bytes before a block: tag, header */
#define SH3G_FILL       0xCD
#define SH3G_CANARY     0xFD
#define SH3G_FREED      0xDD
#define SH3G_CLASSES    16          // regions of 1..16 committed pages are reused
#define SH3G_RING       2048
#define SH3G_QUARANTINE 512         // a freed region of a class is reused after this many more were freed

// the process-wide quarantine (one per process: a named file mapping that every module's copy of this header opens)
typedef struct sh3g_pool {
    volatile long lock;
    int full_said;
    unsigned __int64 committed, budget;     // committed bytes of the guarded regions (live and quarantined); the cap
    unsigned int head[SH3G_CLASSES], count[SH3G_CLASSES];
    char *ring[SH3G_CLASSES][SH3G_RING];
} sh3g_pool;

static __inline void sh3g_fatal(const char *what, const void *p)
{
    fprintf(stderr, "%s (block %p)\n", what, p);     // after the caller's "guard heap: ..." text
    fflush(stderr);
    fflush(stdout);
    _exit(98);
}

// an access violation (first chance; a test that catches its own faults sees a line too): print where (the module
// base and offset: look it up in the map) and what was accessed; the exception goes on as before
static __inline long __stdcall sh3g_onfault(struct _EXCEPTION_POINTERS *ep)
{
    // EXCEPTION_POINTERS { EXCEPTION_RECORD *, CONTEXT * }; EXCEPTION_RECORD { DWORD code, flags; rec *; void *addr;
    // DWORD n; ULONG_PTR info[15] } (x64 offsets 0, 4, 8, 16, 24, 32)
    const unsigned char *rec = *(const unsigned char *const *)ep;
    unsigned long code = *(const unsigned long *)rec;
    void *addr = *(void *const *)(rec + 16);
    const unsigned __int64 *info = (const unsigned __int64 *)(rec + 32);
    sh3g_mbi m;
    char mod[260];
    if (code != 0xC0000005ul)
        return 0;       // EXCEPTION_CONTINUE_SEARCH
    memset(&m, 0, sizeof m);
    VirtualQuery(addr, (struct _MEMORY_BASIC_INFORMATION *)&m, sizeof m);
    if (!m.AllocationBase || !GetModuleFileNameA((struct HINSTANCE__ *)m.AllocationBase, mod, sizeof mod))
        strcpy(mod, "?");
    fprintf(stderr, "\nguard heap: access violation at %p (%s + 0x%llx), %s %p%s\n", addr, mod,
            (unsigned long long)((const char *)addr - (const char *)m.AllocationBase),
            info[0] == 1 ? "writing" : info[0] == 8 ? "executing" : "reading", (void *)info[1],
            info[1] == ~0ull ? " (a non-canonical address: 0xCDCD... is new memory, 0xDDDD... freed memory)" : "");
    fflush(stderr);
    return 0;
}

// The low 4 GB: every free region below 4 GB is reserved (no access, nothing committed), so every later allocation
// of the process (this heap's blocks, the CRT heap's growth, any VirtualAlloc) gets an address above 4 GB.  A pointer
// cut to 32 bits ((int) / (unsigned) casts of a uintptr_t, a 4-byte slot) then no longer matches, and as a pointer
// it points into the reserved low range: an access faults.  SH3_GUARD_LOW4G=0 leaves the low 4 GB alone.
static __inline void sh3g_reserve_low(void)
{
    const char *e = getenv("SH3_GUARD_LOW4G");
    char *a = (char *)0x10000;
    sh3g_mbi m;
    if (e && e[0] == '0')
        return;
    while ((unsigned __int64)a < 0x100000000ull && VirtualQuery(a, (struct _MEMORY_BASIC_INFORMATION *)&m, sizeof m)) {
        char *next = (char *)m.BaseAddress + m.RegionSize;
        if (m.State == 0x10000 /* MEM_FREE */) {
            // regions start on the 64 KB allocation granularity; the part below 4 GB
            char *b = (char *)(((unsigned __int64)m.BaseAddress + 0xFFFF) & ~0xFFFFull);
            char *t = (unsigned __int64)next > 0x100000000ull ? (char *)0x100000000ull : next;
            if (t > b)
                VirtualAlloc(b, (unsigned __int64)(t - b), 0x2000 /* MEM_RESERVE */, 0x01 /* PAGE_NOACCESS */);
        }
        if (next <= a)
            break;
        a = next;
    }
}

// the process's pool, opened once per TU; the process's first opener installs the fault handler and reserves the
// low 4 GB
static __inline sh3g_pool *sh3g_getpool(void)
{
    static sh3g_pool *pool;
    static int done;
    if (!done) {
        char name[64];
        void *h;
        done = 1;
        sprintf(name, "Local\\sh3_guard_heap_%lu", GetCurrentProcessId());
        h = CreateFileMappingA((void *)(__int64)-1, 0, 0x04 /* PAGE_READWRITE */, 0, (unsigned long)sizeof(sh3g_pool),
                               name);
        if (h) {
            int first = GetLastError() != 183;  /* ERROR_ALREADY_EXISTS */
            pool = (sh3g_pool *)MapViewOfFile(h, 0x0006 /* FILE_MAP_READ | FILE_MAP_WRITE */, 0, 0, 0);
            if (pool && !pool->budget) {
                const char *b = getenv("SH3_GUARD_BUDGET_MB");
                pool->budget = (unsigned __int64)(b && atoi(b) > 0 ? atoi(b) : 1536) << 20;
            }
            if (first) {
                SetErrorMode(0x0001 | 0x0002);  // SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX: no crash dialog
                AddVectoredExceptionHandler(1, sh3g_onfault);
                sh3g_reserve_low();
            }
        }
    }
    return pool;
}

static __inline void sh3g_lock(sh3g_pool *pl)
{
    while (_InterlockedCompareExchange(&pl->lock, 1, 0))
        SwitchToThread();
}

static __inline void sh3g_unlock(sh3g_pool *pl)
{
    _InterlockedExchange(&pl->lock, 0);
}

static __inline void *sh3g_malloc(size_t size)
{
    size_t rsize = size <= 16 ? 16 : (size + 15) & ~(size_t)15;
    size_t commit, cls;
    char *base = 0, *user;
    sh3g_hdr *h;
    sh3g_pool *pl = sh3g_getpool();
    if (size > ((size_t)1 << 40))
        return 0;
    commit = (rsize + sizeof(sh3g_hdr) + 16 + SH3G_PAGE - 1) & ~(size_t)(SH3G_PAGE - 1);
    cls = commit / SH3G_PAGE - 1;
    if (pl && cls < SH3G_CLASSES) {
        sh3g_lock(pl);
        if (pl->count[cls] > SH3G_QUARANTINE) {
            base = pl->ring[cls][pl->head[cls]];
            pl->head[cls] = (pl->head[cls] + 1) % SH3G_RING;
            pl->count[cls]--;
        }
        sh3g_unlock(pl);
    }
    if (base) {     // a region out of the quarantine: its freed block must still hold the 0xDD fill
        const unsigned char *o;
        size_t i;
        h = (sh3g_hdr *)base;
        o = (const unsigned char *)h->user;
        for (i = 0; i < h->rsize; i++)
            if (o[i] != SH3G_FREED) {
                fprintf(stderr, "\nguard heap: write after free: byte %llu of a freed block of %llu bytes",
                        (unsigned long long)i, (unsigned long long)h->size);
                sh3g_fatal("", h->user);
            }
    } else {
        int full = 0;
        if (pl) {   // the budget: past it, a CRT block (0xCD-filled, not guarded)
            sh3g_lock(pl);
            if (pl->committed + commit > pl->budget) {
                full = 1;
                if (!pl->full_said && (pl->full_said = 1, getenv("SH3_GUARD_VERBOSE")))
                    fprintf(stderr, "guard heap: %llu MB committed: later blocks are CRT blocks, not guarded\n",
                            (unsigned long long)(pl->committed >> 20));
            } else
                pl->committed += commit;
            sh3g_unlock(pl);
        }
        if (full) {
            user = (char *)malloc(size);
            if (user)
                memset(user, SH3G_FILL, size);
            return user;
        }
        base = (char *)VirtualAlloc(0, commit + SH3G_PAGE, 0x2000 /* MEM_RESERVE */, 0x01 /* PAGE_NOACCESS */);
        if (base && !VirtualAlloc(base, commit, 0x1000 /* MEM_COMMIT */, 0x04 /* PAGE_READWRITE */)) {
            VirtualFree(base, 0, 0x8000 /* MEM_RELEASE */);
            base = 0;
        }
        if (!base) {
            if (pl) {
                sh3g_lock(pl);
                pl->committed -= commit;
                sh3g_unlock(pl);
            }
            return 0;
        }
    }
    user = base + commit - rsize;
    h = (sh3g_hdr *)base;
    h->magic[0] = SH3G_MAGIC0;
    h->magic[1] = SH3G_MAGIC1;
    h->user = user;
    h->size = size;
    h->rsize = rsize;
    h->commit = commit;
    h->state = 1;
    ((unsigned __int64 *)user)[-2] = SH3G_TAG;
    ((sh3g_hdr **)user)[-1] = h;
    memset(user, SH3G_FILL, size);
    memset(user + size, SH3G_CANARY, rsize - size);
    return user;
}

// p's header; 0 when p is not a block of this heap (CRT memory)
static __inline sh3g_hdr *sh3g_find(const void *p, const char *op)
{
    const unsigned __int64 *t = (const unsigned __int64 *)p - 2;
    sh3g_hdr *h = 0;
    int bad = 0;
    if (!p || ((size_t)p & 15))
        return 0;
    __try {
        if (t[0] == SH3G_TAG) {
            h = (sh3g_hdr *)t[1];
            if (h->magic[0] != SH3G_MAGIC0 || h->magic[1] != SH3G_MAGIC1 || h->user != p)
                h = 0;
        }
    } __except (1) {
        h = 0;
        bad = 1;
    }
    if (bad) {      // the 16 bytes before p cannot be read: a decommitted block of this heap, or not heap memory
        sh3g_mbi m;
        memset(&m, 0, sizeof m);
        VirtualQuery(t, (struct _MEMORY_BASIC_INFORMATION *)&m, sizeof m);
        if (m.State == 0x2000 /* MEM_RESERVE */ && m.Type == 0x20000 /* MEM_PRIVATE */) {
            fprintf(stderr, "\nguard heap: %s of a freed (decommitted) block", op);
            sh3g_fatal("", p);
        }
        return 0;
    }
    if (h && h->state != 1) {
        fprintf(stderr, "\nguard heap: %s of a freed block (double free / use after free), size %llu", op,
                (unsigned long long)h->size);
        sh3g_fatal("", p);
    }
    return h;
}

static __inline void sh3g_check(const sh3g_hdr *h, const char *op)
{
    const unsigned char *c = (const unsigned char *)h->user + h->size;
    size_t i;
    for (i = 0; i < h->rsize - h->size; i++)
        if (c[i] != SH3G_CANARY) {
            fprintf(stderr, "\nguard heap: %s: overrun of %llu bytes into the slack of a block of %llu bytes", op,
                    (unsigned long long)(i + 1), (unsigned long long)h->size);
            sh3g_fatal("", h->user);
        }
}

static __inline void sh3g_free(void *p)
{
    sh3g_hdr *h = sh3g_find(p, "free");
    sh3g_pool *pl;
    size_t cls;
    int kept = 0;
    if (!h) {
        free(p);
        return;
    }
    sh3g_check(h, "free");
    memset(h->user, SH3G_FREED, h->rsize);
    h->state = 2;
    cls = h->commit / SH3G_PAGE - 1;
    pl = sh3g_getpool();
    if (pl && cls < SH3G_CLASSES) {
        sh3g_lock(pl);
        if (pl->count[cls] < SH3G_RING) {
            pl->ring[cls][(pl->head[cls] + pl->count[cls]) % SH3G_RING] = (char *)h;
            pl->count[cls]++;
            kept = 1;
        }
        sh3g_unlock(pl);
    }
    if (!kept) {
        if (pl) {
            sh3g_lock(pl);
            pl->committed -= h->commit;
            sh3g_unlock(pl);
        }
        VirtualFree(h, h->commit, 0x4000 /* MEM_DECOMMIT */);     // the range stays reserved: later accesses fault
    }
}

static __inline size_t sh3g_msize(void *p)
{
    sh3g_hdr *h = sh3g_find(p, "_msize");
    return h ? h->size : _msize(p);
}

static __inline void *sh3g_calloc(size_t n, size_t size)
{
    void *p;
    if (size && n > ((size_t)1 << 40) / size)
        return 0;
    p = sh3g_malloc(n * size);
    if (p)
        memset(p, 0, n * size);
    return p;
}

static __inline void *sh3g_realloc(void *p, size_t size)
{
    sh3g_hdr *h;
    void *q;
    if (!p)
        return sh3g_malloc(size);
    h = sh3g_find(p, "realloc");
    if (!h)
        return realloc(p, size);
    sh3g_check(h, "realloc");
    if (!size) {
        sh3g_free(p);
        return 0;
    }
    q = sh3g_malloc(size);
    if (q) {
        memcpy(q, p, h->size < size ? h->size : size);
        sh3g_free(p);
    }
    return q;
}

static __inline char *sh3g_strdup(const char *s)
{
    size_t n;
    char *p;
    if (!s)
        return 0;
    n = strlen(s) + 1;
    p = (char *)sh3g_malloc(n);
    if (p)
        memcpy(p, s, n);
    return p;
}

#define malloc(n)       sh3g_malloc(n)
#define calloc(n, s)    sh3g_calloc(n, s)
#define realloc(p, n)   sh3g_realloc(p, n)
#define free(p)         sh3g_free(p)
#define _msize(p)       sh3g_msize(p)
#define _strdup(s)      sh3g_strdup(s)
#define strdup(s)       sh3g_strdup(s)
#ifdef __cplusplus
namespace std { using ::sh3g_malloc; using ::sh3g_calloc; using ::sh3g_realloc; using ::sh3g_free; }
#endif

#endif // SH3_GUARD_HEAP && _M_X64
#endif // SH3_GUARDHEAP_H
