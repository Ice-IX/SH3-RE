/* test_guardheap.c - the guarded heap itself (Modernization/GuardHeap.h, STAGE3C_WORKPLAN section 12).  Compiled by
 * run_guardheap.py with /DSH3_GUARD_HEAP and GuardHeap.h forced in, as the x64 test builds of run_all.py --guard-heap.
 *
 * Usage: test_guardheap.exe CASE    one case per run; run_guardheap.py knows the exit status each one must give:
 *   ok          the contract: fill, alignment, _msize, realloc, calloc, strdup, CRT pointers, reuse
 *   overrun     a write one past the 16-byte-rounded end: access violation at the instruction
 *   slack       a write into the canary (size 20, byte 20): reported at free (exit 98)
 *   double      a second free (exit 98)
 *   uaf_write   a write after free, seen when the region is reused (exit 98)
 *   uaf_read    a pointer read after free and followed: access violation (the 0xDD fill)
 *   uninit      a pointer read from new memory and followed: access violation (the 0xCD fill)
 *   budget      past the commit budget (SH3_GUARD_BUDGET_MB=1 here) blocks are CRT blocks: filled, sized, freed
 *   truncate    a pointer cut to 32 bits ((int) cast) and followed: access violation (the low 4 GB are reserved)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <windows.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s (line %d)\n", #c, __LINE__); fails++; } } while (0)

static void case_ok(void)
{
    size_t sizes[] = { 0, 1, 15, 16, 17, 20, 100, 4000, 4080, 4096, 5000, 65536, 100000 };
    size_t i, k;
    for (i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        unsigned char *p = (unsigned char *)malloc(sizes[i]);
        CHECK(p != 0);
        CHECK(((size_t)p & 15) == 0);
        CHECK(_msize(p) == sizes[i]);
        for (k = 0; k < sizes[i]; k++)
            if (p[k] != 0xCD) { CHECK(p[k] == 0xCD); break; }
        memset(p, 0x11, sizes[i]);
        free(p);
    }
    {
        int *c = (int *)calloc(10, sizeof(int));
        CHECK(c && c[0] == 0 && c[9] == 0);
        c = (int *)realloc(c, 20 * sizeof(int));
        CHECK(c && c[9] == 0 && _msize(c) == 20 * sizeof(int));
        c = (int *)realloc(c, 4);
        CHECK(c && c[0] == 0);
        free(c);
    }
    {
        char *s = _strdup("guard");
        CHECK(s && !strcmp(s, "guard") && _msize(s) == 6);
        free(s);
    }
    {   /* a CRT pointer (the CRT's own allocation, here through HeapAlloc on the CRT heap) goes to the CRT */
        void *q = HeapAlloc((HANDLE)_get_heap_handle(), 0, 40);
        CHECK(_msize(q) == 40);
        q = realloc(q, 80);
        CHECK(q != 0);
        free(q);
    }
    free(0);
    {   /* the low 4 GB are reserved: this heap's blocks and the CRT heap's new memory are above 4 GB */
        void *big = HeapAlloc((HANDLE)_get_heap_handle(), 0, 4 << 20);
        unsigned char *p = (unsigned char *)malloc(8);
        CHECK((unsigned long long)(size_t)p >= 0x100000000ull);
        CHECK(big && (unsigned long long)(size_t)big >= 0x100000000ull);
        CHECK(VirtualAlloc(0, 65536, MEM_RESERVE, PAGE_NOACCESS) >= (void *)0x100000000ull);
        HeapFree((HANDLE)_get_heap_handle(), 0, big);
        free(p);
    }
    for (i = 0; i < 5000; i++)     /* reuse out of the quarantine */
        free(malloc(24));
}

int main(int argc, char **argv)
{
    const char *c = argc > 1 ? argv[1] : "ok";
    setvbuf(stdout, 0, _IONBF, 0);
    if (!strcmp(c, "ok")) {
        case_ok();
        printf("guard heap: %s\n", fails ? "FAILED" : "all checks passed");
        return fails ? 1 : 0;
    }
    if (!strcmp(c, "budget")) {   /* before this process's first allocation: the budget is read then */
        static unsigned char *blocks[2000];
        int i, crt = 0;
        _putenv("SH3_GUARD_BUDGET_MB=1");
        for (i = 0; i < 2000; i++) {
            blocks[i] = (unsigned char *)malloc(100);
            CHECK(blocks[i] && blocks[i][0] == 0xCD && blocks[i][99] == 0xCD && _msize(blocks[i]) == 100);
            crt += (size_t)blocks[i] % 4096 != 4096 - 112;     /* a guarded block of 100 ends 12 bytes before a page */
        }
        CHECK(crt > 1000);          /* 1 MB: at most 256 guarded blocks of a page */
        blocks[1999] = (unsigned char *)realloc(blocks[1999], 5000);
        CHECK(blocks[1999] && blocks[1999][0] == 0xCD);
        for (i = 0; i < 2000; i++)
            free(blocks[i]);
        printf("guard heap: budget: %d of 2000 blocks from the CRT; %s\n", crt, fails ? "FAILED" : "all checks passed");
        return fails ? 1 : 0;
    }
    if (!strcmp(c, "overrun")) {
        volatile char *p = (char *)malloc(32);
        p[32] = 1;
    } else if (!strcmp(c, "slack")) {
        char *p = (char *)malloc(20);
        p[20] = 1;
        free(p);
    } else if (!strcmp(c, "double")) {
        char *p = (char *)malloc(20);
        free(p);
        free(p);
    } else if (!strcmp(c, "uaf_write")) {
        int i;
        char *p = (char *)malloc(40);
        free(p);
        p[3] = 1;
        for (i = 0; i < 2000; i++)
            free(malloc(40));
    } else if (!strcmp(c, "uaf_read")) {
        char ***p = (char ***)malloc(sizeof(char **));
        *p = (char **)malloc(8);
        free(*p);
        free(p);
        printf("%d\n", ***(volatile char ***)p);
    } else if (!strcmp(c, "uninit")) {
        char **p = (char **)malloc(sizeof(char *) * 4);
        printf("%d\n", *(volatile char *)p[3]);
    } else if (!strcmp(c, "truncate")) {
        char *p = (char *)malloc(16);
        char *q = (char *)(size_t)(int)(size_t)p;     /* the x64 bug class: (int) of a pointer-carrying uintptr_t */
        printf("%d\n", *(volatile char *)q);
    }
    printf("no fault\n");
    return 0;
}
