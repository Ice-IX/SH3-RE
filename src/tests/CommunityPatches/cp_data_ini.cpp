// cp_data_ini.cpp -- the parser side of run_cp_data.py (TEST_PLAN.md T7: the GWX and OneAlex data the community
// patches read, parsed by our code).  FileManager's CIniFile (IniFile.cpp, as in FileManager.dll: STAB_ENABLED; this
// exe links Stability.cpp with STAB_EXE, so [Stability] IniParserFix comes from the communitypatches.ini next to it,
// as sh3.exe's does) answers the runner's queries.  The values a feature takes come from these getters, so a key our
// parser does not find, or finds with another text than the file states, is a fallback to the caller's default.
//
// Usage: cp_data_ini.exe <queries>, one query per line (tab-separated):
//   F <file>               open a file (CIniFile::CreateIniData)            -> F <file> <1|0>
//   S <section> <key>      GetPrivateProfileStringPtr (a sentinel default)  -> S <section> <key> <1|0> <value>
//   I <section> <key>      GetPrivateProfileInt (a sentinel default)        -> I <section> <key> <1|0> <value>
//   D <section> <key>      GetPrivateProfileFloat (a sentinel default)      -> D <section> <key> <1|0> <value>
//   G <section> <key>      GetPrivateProfileDouble (a sentinel default)     -> G <section> <key> <1|0> <value>
#define FILEMANAGER_EXPORTS
#define FM_USE_INIFILE
#define FM_USE_TEXTFILE
#include "../../silenthunter_root/silenthunter3/src/FileManager/FileManager.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

extern "C" void *fake_unused = 0;
extern "C" void fake_unused_fn() {}
static void *FakeAlloc(unsigned int n, char const *, int) { return malloc(n); }
static void FakeFree(void *p) { free(p); }
extern "C" void *fake_EngAlloc = (void *)&FakeAlloc;
extern "C" void *fake_EngFree = (void *)&FakeFree;
void GetFileCallback(sVirtual **cb, unsigned int *param)
{
    if (cb) *cb = 0;
    if (param) *param = 0;
}

static void Out(const char *s)
{
    // values are printed with tabs / newlines escaped (a menu text may hold '|' -> '\n')
    for (; *s; s++) {
        if (*s == '\n') fputs("\\n", stdout);
        else if (*s == '\t') fputs("\\t", stdout);
        else if (*s == '\r') fputs("\\r", stdout);
        else if (*s == '\\') fputs("\\\\", stdout);
        else putchar(*s);
    }
}

int main(int argc, char **argv)
{
    if (argc < 2)
        return 2;
    FILE *q = fopen(argv[1], "r");
    if (!q)
        return 2;
    static char line[4096];
    static char sentinel[] = "\x01<missing>";
    CIniFile *ini = 0;
    while (fgets(line, sizeof(line), q)) {
        line[strcspn(line, "\r\n")] = 0;
        char *f[3] = { 0, 0, 0 };
        int n = 0;
        for (char *p = line; n < 3; n++) {
            f[n] = p;
            p = strchr(p, '\t');
            if (!p) { n++; break; }
            *p++ = 0;
        }
        if (!f[0] || !f[1])
            continue;
        if (f[0][0] == 'F') {
            delete ini;
            ini = new CIniFile(0, false);
            bool ok = ini->CreateIniData(f[1]);
            printf("F\t%s\t%d\n", f[1], ok ? 1 : 0);
            continue;
        }
        if (!ini || !f[2])
            continue;
        printf("%s\t%s\t%s\t", f[0], f[1], f[2]);
        if (f[0][0] == 'S') {
            char *v = ini->GetPrivateProfileStringPtr(f[1], f[2], sentinel);
            printf("%d\t", v != sentinel ? 1 : 0);
            Out(v != sentinel && v ? v : "");
        } else if (f[0][0] == 'I') {
            const int kSent = 0x7ead1e55;
            int v = ini->GetPrivateProfileInt(f[1], f[2], kSent);
            printf("%d\t%d", v != kSent ? 1 : 0, v);
        } else if (f[0][0] == 'G') {
            const double kSent = -123456.75;
            double v = ini->GetPrivateProfileDouble(f[1], f[2], kSent);
            printf("%d\t%.17g", v != kSent ? 1 : 0, v);
        } else if (f[0][0] == 'D') {
            const float kSent = -123456.75f;
            float v = ini->GetPrivateProfileFloat(f[1], f[2], kSent);
            printf("%d\t%.9g", v != kSent ? 1 : 0, v);
        }
        printf("\n");
    }
    delete ini;
    fclose(q);
    return 0;
}
