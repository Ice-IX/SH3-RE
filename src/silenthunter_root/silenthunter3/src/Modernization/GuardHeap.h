// GuardHeap.h - the test builds' guarded, poisoning heap for x64 (stage 3c: docs/modernization/STAGE3C_WORKPLAN.md
// section 12).  Never part of a shipped image: no source includes it.  The x64 test builds force it into every
// translation unit (cl /FI, with /DSH3_GUARD_HEAP) when run_all.py runs with --guard-heap (src/tests/vs2022.py: the
// CL environment variable of the x64 runs, and of the x64 Kernel.dll those runs load).
//
// It replaces malloc, calloc, realloc, free, _msize, _strdup and strdup by macros, so every allocation of the code
// compiled so goes here: Kernel's EngAlloc / EngFree (Object.cpp, Math.cpp: malloc, _msize, free) and with them every
// engine operator new / delete, the tests' EngAlloc / EngFree fakes (malloc / free), and the game's own CRT calls.
//
// Every block gets a region of its own (VirtualAlloc), and
//   - its bytes are filled with 0xCD (an uninitialised pointer is 0xCDCDCDCDCDCDCDCD: not canonical, it faults);
//   - its end (rounded up to 16 bytes, so the pointer stays 16-byte aligned) touches a no-access page: a write or
//     read past the 16-byte-rounded end faults at the instruction;
//   - the up to 15 bytes between the size and the rounded end are a canary (0xFD), checked when the block is freed
//     or reallocated: an overrun into them is reported then (not at the instruction);
//   - a freed block is decommitted and its address range kept reserved: a use after free faults, a second free is
//     reported.
// A block's header (magic, size) is at the start of its region; free / _msize / realloc find it with VirtualQuery,
// so a block can be freed by any module that includes this header (Kernel.dll, the test program), with no shared
// state.  A pointer that is not a guard block (memory from the CRT itself: a CRT-internal allocation, a module built
// without this header) goes to the CRT's own function, as the shared CRT heap of the game allowed.  An underrun (a
// write before the block) is not detected.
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
__declspec(dllimport) void *__stdcall VirtualAlloc(void *, unsigned __int64, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall VirtualFree(void *, unsigned __int64, unsigned long);
__declspec(dllimport) unsigned __int64 __stdcall VirtualQuery(const void *, struct _MEMORY_BASIC_INFORMATION *,
                                                              unsigned __int64);
__declspec(dllimport) unsigned int __stdcall SetErrorMode(unsigned int);
__declspec(dllimport) void *__stdcall AddVectoredExceptionHandler(unsigned long,
                                                                 long (__stdcall *)(struct _EXCEPTION_POINTERS *));
__declspec(dllimport) unsigned long __stdcall GetEnvironmentVariableA(const char *, char *, unsigned long);
__declspec(dllimport) int __stdcall SetEnvironmentVariableA(const char *, const char *);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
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
} sh3g_hdr;

#define SH3G_PAGE       4096u
#define SH3G_MAGIC0     0x5041454844524147ull       /* "GARDHEAP" */
#define SH3G_MAGIC1     0x6B636F6C42334853ull       /* "SH3Block" */
#define SH3G_FILL       0xCD
#define SH3G_CANARY     0xFD

static __inline void sh3g_fatal(const char *what, const void *p)
{
    fprintf(stderr, "\nguard heap: %s (%p)\n", what, p);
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
    if (code != 0xC0000005ul)
        return 0;       // EXCEPTION_CONTINUE_SEARCH
    memset(&m, 0, sizeof m);
    VirtualQuery(addr, (struct _MEMORY_BASIC_INFORMATION *)&m, sizeof m);
    fprintf(stderr, "\nguard heap: access violation at %p (module base %p + 0x%llx), %s %p%s\n", addr,
            m.AllocationBase, (unsigned long long)((const char *)addr - (const char *)m.AllocationBase),
            info[0] == 1 ? "writing" : info[0] == 8 ? "executing" : "reading", (void *)info[1],
            info[1] == ~0ull ? " (a non-canonical address: 0xCDCD... is the guard heap's fill of new memory)" : "");
    fflush(stderr);
    return 0;
}

static __inline void sh3g_init(void)
{
    static int done;    // one per TU; the handler once per process (an environment variable of the process)
    char v[16], me[16];
    if (!done) {
        done = 1;
        sprintf(me, "%lu", GetCurrentProcessId());      // (a child process inherits the variable: not its own)
        if (!GetEnvironmentVariableA("SH3_GUARD_HEAP_VEH", v, sizeof v) || strcmp(v, me)) {
            SetEnvironmentVariableA("SH3_GUARD_HEAP_VEH", me);
            SetErrorMode(0x0001 | 0x0002);      // SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX: no crash dialog
            AddVectoredExceptionHandler(1, sh3g_onfault);
        }
    }
}

static __inline void *sh3g_malloc(size_t size)
{
    size_t rsize = size <= 16 ? 16 : (size + 15) & ~(size_t)15;
    size_t commit, total;
    char *base, *user;
    sh3g_hdr *h;
    sh3g_init();
    if (size > ((size_t)1 << 40))
        return 0;
    commit = (rsize + sizeof(sh3g_hdr) + SH3G_PAGE - 1) & ~(size_t)(SH3G_PAGE - 1);
    total = commit + SH3G_PAGE;
    base = (char *)VirtualAlloc(0, total, 0x2000 /* MEM_RESERVE */, 0x01 /* PAGE_NOACCESS */);
    if (!base)
        return 0;
    if (!VirtualAlloc(base, commit, 0x1000 /* MEM_COMMIT */, 0x04 /* PAGE_READWRITE */)) {
        VirtualFree(base, 0, 0x8000 /* MEM_RELEASE */);
        return 0;
    }
    user = base + commit - rsize;
    h = (sh3g_hdr *)base;
    h->magic[0] = SH3G_MAGIC0;
    h->magic[1] = SH3G_MAGIC1;
    h->user = user;
    h->size = size;
    h->rsize = rsize;
    h->commit = commit;
    memset(user, SH3G_FILL, size);
    memset(user + size, SH3G_CANARY, rsize - size);
    return user;
}

// p's header; 0 when p is not a guard block (CRT memory).  A freed guard block or a pointer into one is fatal.
static __inline sh3g_hdr *sh3g_find(const void *p, const char *op)
{
    sh3g_mbi m, b;
    sh3g_hdr *h;
    if (!p)
        return 0;
    memset(&m, 0, sizeof m);
    if (!VirtualQuery(p, (struct _MEMORY_BASIC_INFORMATION *)&m, sizeof m))
        return 0;
    if (m.State != 0x1000 /* MEM_COMMIT */) {
        if (m.State == 0x2000 /* MEM_RESERVE */ && m.Type == 0x20000 /* MEM_PRIVATE */) {
            fprintf(stderr, "\nguard heap: %s of a freed block (use after free / double free)", op);
            sh3g_fatal("", p);
        }
        return 0;
    }
    if (m.Type != 0x20000 /* MEM_PRIVATE */ || !m.AllocationBase)
        return 0;
    memset(&b, 0, sizeof b);
    if (!VirtualQuery(m.AllocationBase, (struct _MEMORY_BASIC_INFORMATION *)&b, sizeof b) || b.State != 0x1000
        || (b.Protect & (0x01 | 0x100)) /* PAGE_NOACCESS, PAGE_GUARD */ || !(b.Protect & (0x02 | 0x04 | 0x20 | 0x40)))
        return 0;
    h = (sh3g_hdr *)m.AllocationBase;
    if (h->magic[0] != SH3G_MAGIC0 || h->magic[1] != SH3G_MAGIC1)
        return 0;
    if (h->user != p) {
        fprintf(stderr, "\nguard heap: %s of a pointer inside a block (block %p, size %llu)", op, h->user,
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
    if (!h) {
        free(p);
        return;
    }
    sh3g_check(h, "free");
    VirtualFree(h, h->commit, 0x4000 /* MEM_DECOMMIT */);     // the range stays reserved: later accesses fault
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
