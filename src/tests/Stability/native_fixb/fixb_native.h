// fixb_native.h -- what the fixb native tests share: sh3.exe's Stability.cpp stand-ins (Enabled and the switches
// from the environment: FIXB_ENABLED=0/1, FIXB_SWITCH=0/1 for every switch), the self-spawn that runs a test once
// per setting, and the checks.
#include <windows.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_fail;
#define CHECK(c, what) do { if (c) printf("  ok   %s\n", what); else { printf("  FAIL %s\n", what); g_fail++; } } while (0)

static int EnvInt(const char *name, int def)
{
    const char *v = getenv(name);
    return v && *v ? atoi(v) : def;
}

// Stability.cpp (sh3.exe): read by the TU's .CRT$XCL initializers (before main) and by StabOn()
extern "C" volatile int g_stabEnabled = 0;
extern "C" int __cdecl StabEnabledRead(void) { return g_stabEnabled = EnvInt("FIXB_ENABLED", 0); }
extern "C" int __cdecl StabSwitchRead(const char *name, int def) { (void)name; (void)def; return EnvInt("FIXB_SWITCH", 0); }
extern "C" long __cdecl StabFileSize(const char *name)
{
    FILE *f = fopen(name, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fclose(f);
    return n;
}
extern "C" int __cdecl StabFileExists(const char *name) { FILE *f = fopen(name, "rb"); if (f) fclose(f); return f != 0; }

// stand-ins of engine imports (run_native_fixb.py STANDINS): Kernel's Random32 calls fixb_random (a test sets it),
// CTerrainTiles::Flush does nothing, the engine's operator new(size, file, line) is malloc and remembers its last block
static unsigned (*fixb_random)(void) = 0;
static unsigned FixbRandom32(void) { if (!fixb_random) { printf("unexpected engine call: Random32\n"); exit(2); } return fixb_random(); }
static void *fixb_last_new = 0;
static unsigned fixb_last_new_size = 0;
static void *FixbNewFileLine(unsigned size, const char *f, int l) { (void)f; (void)l; fixb_last_new_size = size; return fixb_last_new = calloc(1, size); }
extern "C" void *fixb_pRandom32 = (void *)FixbRandom32;
extern "C" void *fixb_pNewFileLine = (void *)FixbNewFileLine;
extern "C" void __fastcall fixb_ThisNop(void *self, void *edx) { (void)self; (void)edx; }
// a __thiscall constructor with one argument (sRuntimeInstance(sRuntimeInstance **)): returns this
static void *__fastcall FixbCtor1(void *self, void *edx, void *a) { (void)edx; (void)a; return self; }
extern "C" void *fixb_pCtor1 = (void *)FixbCtor1;
// a cdecl log call (WriteLog(const char *, ...)): its format printed
extern "C" void __cdecl fixb_Log(const char *fmt, ...) { printf("       log: %s%s", fmt, strchr(fmt, '\n') ? "" : "\n"); }

static void WriteText(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (f) { fputs(text, f); fclose(f); }
}

// Runs this program again with the setting (Enabled, switch): its exit status is the child's failure count.
static int RunSetting(const char *self, int enabled, int sw, const char *what)
{
    char e[32], s[32];
    sprintf(e, "FIXB_ENABLED=%d", enabled);
    sprintf(s, "FIXB_SWITCH=%d", sw);
    _putenv(e);
    _putenv(s);
    printf("%s (Enabled=%d, switch=%d):\n", what, enabled, sw);
    fflush(stdout);
    intptr_t r = _spawnl(_P_WAIT, self, self, "child", NULL);
    if (r != 0) { printf("  FAIL child exit status %d\n", (int)r); return 1; }
    return 0;
}

// the test's two parts, defined by each program
static void Child(int enabled, int sw);

int main(int argc, char **argv)
{
    if (argc > 1) {
        StabEnabledRead();
        Child(EnvInt("FIXB_ENABLED", 0), EnvInt("FIXB_SWITCH", 0));
        fflush(stdout);
        return g_fail;
    }
    char self[MAX_PATH];
    GetModuleFileNameA(NULL, self, sizeof self);
    int bad = RunSetting(self, 0, 0, "Enabled=0 (1.4b)") + RunSetting(self, 1, 0, "the switch off") +
              RunSetting(self, 1, 1, "the switch on");
    printf("%s\n", bad ? "FAILED" : "all passed");
    return bad;
}
